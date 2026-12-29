"""Compare the same wrap policy with ground response enabled and disabled."""
import json
from compare import game, HOLDOUT, ROOT

def check():
    previous=json.loads((ROOT/'Training/releases/tackle-01/unreal.json').read_text())
    results=[]
    for lane in [.32,-.25,-.50,1.40]+[x for x in HOLDOUT if x not in (-.25,-.50,.32)]:
        row=next(r for r in previous if r['lane']==lane)
        passive=game(lane,True,False) if lane in (-.25,.32) else row['trained']
        active=game(lane,True,True)
        assert passive.get('first')==active.get('first')
        assert active['result']!='unresolved'
        if lane in (-.25,.32):
            assert active['result']=='down' and active['gripMs']>passive['gripMs']
        if lane==-.50:
            assert active['result']=='recovered'
        results.append(dict(lane=lane,passive=passive,active=active))
        print(results[-1],flush=True)
    (ROOT/'Training/releases/tackle-01/ground.json').write_text(json.dumps(results,indent=2)+'\n')

if __name__=='__main__':check()
