"""Check the imported local tracks and quantify source projection differences separately."""
import argparse,csv,hashlib,json,re
import numpy as np
from scipy.spatial.transform import Rotation
from build import INDEX,OUT,ROOT,parents,rest,HERE
import refs
def projection(xyz,measurements):
    # One fixed view per take, horizontal rotation in 5 degree increments.
    # Only the lead actor. Original samples only, with no nearest-pose search.
    seq=np.full((len(measurements),12,2),np.nan)
    for k,frame in enumerate(measurements):
        if frame:
            for j,pair in enumerate(frame[0][5:17]):
                if pair:seq[k,j]=pair
    visible=np.isfinite(seq[:,:,0])
    eligible=visible[:,[0,1,6,7]].all(1)&(visible.sum(1)>=8)
    ii=np.where(eligible)[0]
    if not len(ii):return {},[]
    js=np.rint(ii*(len(xyz)-1)/max(1,len(seq)-1)).astype(int)
    pose=xyz[js][:,[17,37,18,38,20,40,3,7,4,8,5,9],:]
    measured=seq[ii]
    def center(x):
        raw=x-x[:,6:8].mean(1,keepdims=True)
        scale=np.median(np.linalg.norm(raw[:,:2].mean(1),axis=1))
        return raw/max(1e-6,scale)
    src=center(measured)
    best=float('inf')
    for angle in range(-180,180,5):
        a=np.radians(angle)
        sim=center(np.stack([np.cos(a)*pose[:,:,0]-np.sin(a)*pose[:,:,1],-pose[:,:,2]],-1))
        dist=np.linalg.norm(src-sim,axis=-1)
        loss=np.nanmean(dist)
        if loss<best:
            best=loss;view=angle;res=dist
    ok=res<=.2
    valid=np.isfinite(res)
    good=ok.sum(1)==valid.sum(1)
    metric=dict(view=view,scored=len(ii),total=len(seq),points=int(valid.sum()),passed=int(good.sum()),within=int(ok.sum()),meanError=round(float(best),3))
    details=[[int(i),int(j),int(n),int(y),round(float(d),4)] for i,j,n,y,d in zip(ii,js,valid.sum(1),ok.sum(1),np.nanmean(res,axis=1))]
    return metric,details

def audit(bins,log):
    listing=json.loads((OUT/'list.json').read_text())
    if log:assert len(listing)==len(INDEX) and set(INDEX)=={m['id'] for m in listing}
    records=set()
    if log:
        records={(k,int(n)) for k,n in re.findall(r'HandKey checked (HK_\w+) (\d+)',log.read_text(errors='replace'))}
        assert len(records)==sum(m['actors'] for m in listing)
    refs.extract()
    digests={}
    count=0
    nkeys=0
    details=[]
    rows=[]
    for m in listing:
        name=m['id']
        source=(OUT/(name+'.js')).read_text()
        d=json.loads(source.split(',',1)[1][:-2])
        assert d['files']==m['files']
        h=hashlib.sha256()
        keys=sum(len(k) for k in d['keys'])
        nkeys+=keys
        for key,actor in zip(m['files'],d['actors'],strict=True):
            arr=(bins/(key+'.bin')).read_bytes()
            h.update(arr)
            data=np.frombuffer(arr,'<f4').reshape(m['frames'],56,7)
            if log:assert (key,m['frames']) in records
            assert np.all(np.isfinite(data)) and np.max(abs(np.linalg.norm(data[:,:,3:],axis=-1)-1))<1e-5
            local=Rotation.from_quat(data[:,:,3:].reshape(-1,4)).as_matrix().reshape(-1,56,3,3)
            result=data[:,:,:3].astype(float)/100
            for b,p in enumerate(parents):
                if p>=0:
                    result[:,b]=result[:,p]+np.einsum('tij,tj->ti',local[:,p],result[:,b])
                    local[:,b]=local[:,p]@local[:,b]
            result[:,:,1]*=-1
            err=np.max(abs(result-np.array(actor)))
            assert err<.0001,(name,err)
            count+=m['frames']
        sig=h.hexdigest()
        if sig in digests:print('shared bone tracks',name,digests[sig])
        digests[sig]=name
        if d['ball'] is not None:
            ball=np.loadtxt(ROOT/f'Unreal/Rushyard/Content/Data/HandBall/{name}.csv',delimiter=',')
            assert len(ball)==m['frames'] and np.max(abs(ball/np.array([100,-100,100])-d['ball']))<.0001
        measurements=refs.reftrack(m['ref'])
        report,diff=projection(np.array(d['actors'][0]),measurements)
        first=refs.parse(m['ref'])[1]
        for i,j,n,y,err in diff:details.append([name,i+first,j,n,y,err])
        m['comparison']=report
        m['handKeys']=keys
        rows.append([name,m['name'],m['category'],m['actors'],keys,m['frames'],m['ref'],*(m.get('review') or ['pending','']),report.get('scored',0),report.get('passed',0),report.get('points',0),report.get('within',0)])
    for file,header,values in [('motions','id,name,category,players,authored_keys,frames,film,review,note,scoreable_frames,tight_frames,visible_points,tight_points',rows),('by-frame','id,film_frame,animation_frame,points,within_20pct_torso,mean_error_torsos',details)]:
        with (OUT/(file+'.csv')).open('w') as f:
            w=csv.writer(f);w.writerow(header.split(','));w.writerows(values)
    src=(OUT/'catalog.js').read_text()
    library=json.loads(src.split('=',1)[1][:-1]);library['motions']=listing
    (OUT/'catalog.js').write_text('const hand='+json.dumps(library,separators=(',',':'))+';')
    (OUT/'list.json').write_text(json.dumps(listing,indent=1))
    print(len(listing),'clips,',len(digests),'unique sets of bone curves,',nkeys,'keyed poses,',count,'actor frames,',len(details),'measurable reference frames including repeated excerpts,',len(records),'checked UE assets')

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('bins',type=refs.Path)
    p.add_argument('--log',type=refs.Path)
    a=p.parse_args()
    audit(a.bins,a.log)
