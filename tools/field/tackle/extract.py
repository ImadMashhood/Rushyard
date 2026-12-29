"""Extract two independent 77-joint tracks per play using the same video clock."""
import os,sys,gc
from pathlib import Path
import cv2
import numpy as np
import torch
from gem.inference.body_video import (load_body_video_config, motion_intrinsics, body_release,
    load_native77_detector, load_pose_checkpoint, extract_body_features, camera_motion,
    load_predictor, run_motion)
from gem.motion.geometry import MotionGeometry
# DVIDS 629070, zero-based frame, then carrier and defender xy centres + crop size at 320x180.
TAKES={
 'sideline':(3499,[
 (3496,130,105,101,176,111,88),(3499,121,104,100,165,109,88),(3502,122,105,105,163,107,91),
 (3506,132,97,112,165,108,105),(3510,152,99,108,182,106,102),
 (3514,164,105,102,191,106,101),(3518,173,116,85,193,102,97),(3522,179,124,77,188,109,80)]),
 'pocket':(3024,[
 (3018,120,99,104,154,105,78),(3026,122,94,101,145,106,80),
 (3034,119,96,97,133,106,84),(3042,110,98,95,125,108,82),
 (3050,91,104,89,110,114,89),(3058,75,120,78,95,124,78)]),
 'chase':(5470,[
 (5467,166,89,151,219,82,150),(5471,174,88,152,227,90,157),
 (5475,192,85,166,231,97,133),(5479,190,86,165,234,100,140),
 (5483,172,93,158,248,127,110),(5487,171,96,144,266,139,114)]),
 'rear':(2397,[
 (2386,124,96,127,81,105,111),(2391,117,92,135,75,108,114),
 (2396,126,90,134,90,107,105),(2401,129,89,132,100,105,111),
 (2406,140,97,125,106,104,102),(2411,137,98,123,102,112,105),
 (2417,131,105,112,96,118,100)]),
 'high':(5318,[
 (5312,118,99,142,166,128,125),(5316,108,113,143,172,123,135),
 (5320,122,118,147,194,122,136),(5324,149,117,141,222,118,135),
 (5326,159,109,161,222,116,155),(5328,158,116,150,218,114,131)]),
}
def read(source,rows):
    f=cv2.VideoCapture(str(source))
    assert f.isOpened() and f.get(3)==1024 and f.get(4)==576
    ids=np.arange(rows[0][0],rows[-1][0]+1)
    f.set(1,int(ids[0]))
    frames=[cv2.cvtColor(f.read()[1],cv2.COLOR_BGR2RGB) for _ in ids]
    f.release()
    r=np.array(rows)
    boxes=np.stack([np.interp(ids,r[:,0],p) for p in r.T[1:]],1).reshape(-1,2,3)
    return frames,(boxes*3.2).astype('f'),ids

@torch.inference_mode()
def main(source,out,gem):
    out.mkdir(parents=True,exist_ok=True)
    data={n:read(source,r) for n,(_,r) in TAKES.items()}
    solve(data,out,gem,{n:t[0] for n,t in TAKES.items()})

@torch.inference_mode()
def solve(data,out,gem,marks,fps=30.):
    cfg=load_body_video_config(gem/'docs/configs/body_video_native77.yaml')
    batch=2
    K=motion_intrinsics(1024,576)
    for part in ['kp','feat']:
        print(part,flush=True)
        if part=='kp':
            opt=cfg['observations']
            model=load_native77_detector(opt['checkpoint'],release_id=opt['release_id'],device='cuda',batch_size=batch)
        else:
            model=load_pose_checkpoint(cfg['pose']['checkpoint'],body_release(cfg),device='cuda')
        for n,(frames,b,_) in data.items():
            for role in range(b.shape[1]):
                file=out/f'{n}-{role}-{part}.npy'
                if file.exists():continue
                if part=='kp': values=model.predict(frames,b[:,role])
                else: values,_=extract_body_features(frames,b[:,role],K,model,batch_size=batch,device='cuda')
                np.save(file,values.numpy())
                print(n,role,values.shape,flush=True)
        del model
        gc.collect()
        torch.cuda.empty_cache()
    opt=cfg['motion']
    model=load_predictor(opt['checkpoint'],opt,stats_path=opt['stats'],device='cuda')
    geo=MotionGeometry(gem/'assets/soma',device='cuda',chunk_size=8)
    for n,(frames,b,ids) in data.items():
        length=len(ids)
        boxes=np.concatenate(((b[:,:,:2]-b[:,:,2:]*.45).min(1),(b[:,:,:2]+b[:,:,2:]*.45).max(1)),1)
        try: camera=camera_motion(frames,K.numpy(),boxes,mode='background')
        except ValueError as e:
            print(n,e,flush=True)
            camera=camera_motion(frames,K.numpy(),boxes,mode='static')
        xyz=[];observations=[]
        for role in range(b.shape[1]):
            def get(part):return torch.from_numpy(np.load(out/f'{n}-{role}-{part}.npy'))[None]
            seq=dict(condition_spec=opt['condition_spec'],length=torch.tensor([length]),
                f_imgseq=get('feat'),kp2d_native77=get('kp'),bbx_xys=torch.tensor(b[:,role])[None],
                K_fullimg=K.expand(length,3,3)[None].clone(),cam_angvel=camera['cam_angvel'][None],
                frame_times=(torch.arange(length,dtype=torch.float64)/fps)[None],sampling_fps=float(fps))
            result=run_motion(model,seq,device='cuda')
            joints=geo(result['pred_soma_params_incam'])['joints'][0].numpy()
            xyz.append(joints);observations.append(seq['kp2d_native77'][0].numpy())
        print(n,np.shape(xyz),flush=True)
        np.savez_compressed(out/f'{n}.npz',xyz=xyz,observed=observations,ids=ids,hit=marks[n],K=K.numpy(),boxes=b)
if __name__=='__main__':
    torch.set_num_threads(3)
    main(*map(Path,sys.argv[1:]))
