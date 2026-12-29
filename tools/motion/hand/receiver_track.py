"""Extract HALPE26 measurements for football receptions from DVIDS sources.

Use the native silent reference video files named <video ID>.mp4 outside the
repository. The crop centres below were annotated in a 16:9 contact sheet,
with the width specified per take. They isolate the intended player even in
traffic. A crop is not a joint, and each pose is inferred from its own frame.
"""
from pathlib import Path
import argparse
import json
import sys
import cv2
import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import track
from track_feet import LANDMARKS

ROOT=Path(__file__).resolve().parents[3]
LAB=ROOT/'art/MotionLab'
SOURCE=Path.home()/'.cache/rushyard-athlete/film-evidence/receiving'
PROVIDERS={
  629070:('Army Football B-Roll 2','army-football-b-roll-2',
          'Carmine Cocchia and Richard Odell, United States Military Academy at West Point, via DVIDS'),
  947001:('125th Army-Navy Football Game Slowmotion B-Roll',
          '125th-army-navy-football-game-slowmotion-b-roll',
          'Sgt. James Stanfield, U.S. Marine Corps, via DVIDS'),
}
# Frame, horizontal and vertical centre, height in the annotation image.
# Keep the camera cut and late contact pile outside the tracked window.
SHOTS=[
    (629070,2868,320,'jump','visible',
     'High reception off two feet, rightward travel. Raises a knee during flight. A defender hides the far leg as the receiver lands.',
     [(2850,120,108,67),(2856,132,103,64),(2861,133,101,72),(2865,141,87,79),
      (2868,146,83,76),(2871,148,83,76),(2876,147,92,76),(2880,145,104,72),(2886,135,111,53)]),
    (629070,3508,320,'jump','visible',
     'End-zone catch under pressure. Receiver plants, reaches overhead and pulls the ball down through contact. Late roll excluded from the pose fit.',
     [(3490,135,106,73),(3496,125,105,74),(3500,124,100,85),(3504,125,92,94),
      (3508,142,87,101),(3511,161,94,92),(3515,169,105,69),(3519,174,110,49),(3526,172,118,50)]),
    (629070,4226,288,'jump','visible',
     'Downfield extension. The receiver springs forward and closes both hands in flight. This is a layout, not a vertical jump.',
     [(4208,134,77,100),(4214,130,77,102),(4218,125,79,94),(4222,145,76,108),
      (4226,161,70,122),(4231,161,81,135),(4235,162,99,128),(4239,159,119,97),(4244,148,131,88)]),
    (629070,4984,320,'jump','visible',
     'Leaping interception. The defender receives with both arms extended. Replay timing. An opponent crosses the legs during the tuck.',
     [(4966,95,149,90),(4971,127,145,91),(4976,147,144,93),(4980,158,130,111),
      (4984,174,118,114),(4988,181,108,106),(4993,195,92,96),(4997,201,92,89),(5002,220,91,98)]),
    (947001,5339,288,'gather','partial',
     'Plant, receive near the right shoulder and turn upfield. Ball reaches the near glove at 5339. The camera is behind the receiver and his far glove is hidden. Replay sampled at 2x for the game.',
     [(5303,54,78,121),(5310,63,78,122),(5318,61,75,126),(5326,70,75,126),
      (5332,78,75,127),(5339,82,73,129),(5346,88,72,130),(5354,96,75,133),
      (5362,96,76,137),(5370,98,76,138),(5375,104,76,140)]),
]


def correct_wrists(poses,start):
    """Rear camera. Preserve the machine observations alongside measured marks.

    The far wrist is hidden. The near glove is visible through contact,
    but the model often locks onto the forearm. Keys below were manually
    marked on a 220 px square view of x=634:1846, y=0:1206 of the source.
    The marked point is the cuff of the glove. Between keys we interpolate
    linearly. Discard invisible observations and leave depth to game IK.
    """
    keys=[
        (5303,87,114),(5306,85,111),(5309,91,101),(5312,97,103),
        (5315,94,103),(5318,96,105),(5321,98,104),(5324,105,104),
        (5327,116,104),(5330,117,103),(5333,126,100),(5336,127,95),
        (5339,128,95),(5342,126,98),
    ]
    frames,xs,ys=zip(*keys)
    left,right=[LANDMARKS.index(side+'_wrist') for side in ('left','right')]
    original=[[pose[left].copy(),pose[right].copy()] for pose in poses]
    for offset,pose in enumerate(poses):
        index=start+offset
        if index<5360:
            pose[left][2]=0.
        if index<=frames[-1]:
            pose[right]=[round(634+np.interp(index,frames,xs)*1212/220,3),
                         round(np.interp(index,frames,ys)*1206/220,3),.8]
        else:
            pose[right][2]=0.
    return dict(joints=['left_wrist','right_wrist'],raw=original,
        rightWristKeys=keys,method='Cuff annotations from film with linear interpolation. Hidden wrists masked.')


def extract(model,source,shot,draw=None):
    video,event,ref_w,style,visibility,notes,keys=shot
    movie=source/f'{video}.mp4'
    cap=cv2.VideoCapture(str(movie),cv2.CAP_FFMPEG,[cv2.CAP_PROP_N_THREADS,2])
    if not cap.isOpened():
        raise IOError(movie)
    fps=cap.get(cv2.CAP_PROP_FPS)
    w,h=[int(cap.get(k)) for k in (cv2.CAP_PROP_FRAME_WIDTH,cv2.CAP_PROP_FRAME_HEIGHT)]
    # An explicit retiming for the DVIDS slow motion reel. The native camera
    # speed was not published. This playback ratio is a game-side choice.
    effective_fps = fps*2 if video==947001 else fps
    radius=round(.6*effective_fps)
    start=event-radius
    assert keys[0][0]<=start and keys[-1][0]>=event+radius
    cap.set(cv2.CAP_PROP_POS_FRAMES,start)
    scale=w/ref_w
    poses=[]
    images=[]
    for index in range(start,event+radius+1):
        ok,img=cap.read()
        if not ok or round(cap.get(cv2.CAP_PROP_POS_FRAMES))!=index+1:
            raise IOError(f'{movie}: frame {index}')
        frames,*paths=zip(*keys)
        cx,cy,size=(scale*np.interp(index,frames,seq) for seq in paths)
        box=np.array([cx-.375*size,cy-.5*size,cx+.375*size,cy+.5*size])
        points=track.pose(model,img,box)
        poses.append([[round(float(v),4) for v in p] for p in points])
        if draw is not None and (index-event)%(radius//6)==0:
            side=int(size*1.45)
            M=np.array([[260/side,0,130-cx*260/side],[0,260/side,130-cy*260/side]])
            tile=cv2.warpAffine(img,M,(260,260))
            images.append((len(poses)-1,tile,M))
    correction=correct_wrists(poses,start) if video==947001 else None
    compare=[]
    for offset,tile,M in images:
        points=np.asarray(poses[offset])
        for a,b in track.BONES+[(15,20),(16,21),(15,24),(16,25)]:
            line=points[[a,b]]
            if line[:,2].min()<=0: continue
            pa,pb=np.round(line[:,:2]*M[0,0]+M[:,2]).astype(int)
            cv2.line(tile,tuple(pa),tuple(pb),(30,215,80) if line[:,2].min()>.40 else (0,90,245),2)
        cv2.putText(tile,str(start+offset),(12,24),0,.65,(255,255,255),2)
        compare.append(tile)
    cap.release()
    if compare:
        cv2.imwrite(str(draw/f'fit-{event}.jpg'),np.vstack([
            np.hstack(compare[j:j+5]+[np.zeros_like(compare[0])]*(5-len(compare[j:j+5])))
            for j in range(0,len(compare),5)]))
    title,slug,credit=PROVIDERS[video]
    fit_end = {(629070,2868):2876,(629070,3508):3514,(629070,4226):4231}.get((video,event),event+radius)
    return dict(correction=correction,fitEnd=fit_end,effectiveFps=effective_fps,start=start,first=start,event=event,eventIndex=radius,fps=fps,video=video,
        width=w,height=h,title=title,attribution=credit,cleared=True,
        url=f'https://www.dvidshub.net/video/{video}/{slug}',notes=notes,kind='catch',
        form=style,visibility=visibility,frames=poses)


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--film',type=Path,default=SOURCE)
    ap.add_argument('--preview',type=Path)
    args=ap.parse_args()
    if args.preview:
        args.preview.mkdir(parents=True,exist_ok=True)
    cv2.setNumThreads(1)
    model=track.session('feet',Path.home()/'.cache/rushyard-motion',2)
    tracks=[]
    for shot in SHOTS:
        entry=extract(model,args.film,shot,args.preview)
        tracks.append(entry)
        print(entry['video'],entry['event'],len(entry['frames']),'frames',flush=True)
    data=dict(joints=LANDMARKS,model=track.MODELS['feet'],tracks=tracks)
    (LAB/'GameCatches.json').write_text(json.dumps(data,separators=(',',':'))+'\n')


if __name__=='__main__': main()
