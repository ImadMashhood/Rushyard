"""Draw projected tracks and the independent labels without source pixels."""
import json
import matplotlib
matplotlib.use("Agg")
from matplotlib import pyplot as plt
import numpy as np
from dropkick import marks, project, out, rtm_ids, gem_ids, ids

def compare_plot():
    pred = {'RTM': np.load(out / 'halpe.npy')[:,rtm_ids,:2],
            'GEM': project()[:,gem_ids]}
    score = json.loads((out / 'metrics.json').read_text())
    fig, axes = plt.subplots(2, 4, figsize=(13.4,7.1), facecolor='#111925')
    fig.subplots_adjust(.022,.14,.98,.83,.035,.09)
    fig.text(.025,.937,'Dropkick    /    Side view',color='white',fontsize=19,fontweight='bold')
    fig.text(.025,.89,'White rings mark hand-labeled joints.   •   Each row uses the same scale and camera framing.',
             color='#c6d2e1',fontsize=11)
    for row, (name,q) in enumerate(pred.items()):
        color = ('#65e4cc','#ffb072')[row]
        title = ('RTMPose 2D','GEM-X 3D projected')[row]
        for col, frame in enumerate([146,158,165,176]):
            k = int(frame-ids[0])
            p = q[k]
            ax = axes[row,col]
            ax.set_facecolor('#1b2737')
            ax.set_aspect('equal')
            for side in (0,1):
                for a in ([0,1,2],[0,3,4,5,6]):
                    xx,yy=p[a,side].T
                    ax.plot(xx,yy,'o-',color=color,lw=2.7,ms=4,alpha=.55+.45*side)
            for a in [0,3]:
                ax.plot(*p[a].T, color=color,lw=2)
            ref=np.vstack(list(marks[frame].values()))
            ax.scatter(*ref.T,s=72,edgecolors='white',linewidths=1.4,facecolors='none')
            xc,yc=ref.mean(0)
            ax.set_xlim(xc-153,xc+153)
            ax.set_ylim(yc+161,yc-130)
            ax.set_xticks([])
            ax.set_yticks([])
            for sp in ax.spines.values(): sp.set_visible(False)
            ax.text(.044,.91,title,transform=ax.transAxes,color=color,fontsize=10,fontweight='bold')
            if row==0:
                phase=('Approach','Launch','First contact','Recoil')[col]
                ax.set_title(f'{frame}   {phase}',color='white',fontsize=11,pad=8)
        err=score[name]['all']['mean_px']
        fig.text(.025+.49*row,.083,f'{title}    {err:.2f} px mean error',color=color,fontsize=13,fontweight='bold')
    fig.text(.025,.036,'87 labels across 12 frames at 640 × 360.    •    Adapted from Dropkick – pro wrestling move by ROEwrestling, CC BY 3.0.',
             color='#c6d2e1',fontsize=10)
    fig.savefig(out/'comparison.png',dpi=120)
    plt.close(fig)

if __name__ == '__main__':
    compare_plot()
