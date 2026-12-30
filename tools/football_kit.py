"""South uniform tailoring. Source coordinates in metres, Blender bind in cm.

Each club has a different cut across the shoulder, not just a palette swap.
All cloth panels share the original 15 material slots and bind skeleton.
"""
from math import cos, sin, exp, pi, sqrt
import numpy as np
from mathutils.bvhtree import BVHTree


def dress(g, team):
    vertex, face, loft = g['vertex'], g['face'], g['loft']
    bind, verts = g['bind'], g['verts']
    polys, mats = g['polys'], g['shaders']
    # Read the original cloth surfaces before adding tailoring. Ray casts
    # to the skinned pants follow the actual quadriceps and hip silhouette.
    side_panels = []
    for p, mat in zip(polys, mats):
        if mat == 'Pants' and any('Thigh'+s in bind[p[0]] for s in 'AB'):
            side_panels.append(p)
    pants = BVHTree.FromPolygons(verts, side_panels)
    # Face centroids for the equipment panel layout, batched by polygon size.
    values = np.asarray(verts, dtype=float)*.01
    centers = np.empty((len(polys), 3))
    sizes = np.fromiter(map(len,polys),dtype=int)
    for n in set(sizes):
        at = np.flatnonzero(sizes==n)
        centers[at] = values[[polys[i] for i in at]].mean(axis=1)
    first=None
    for i,(x,y,z) in enumerate(centers):
        mat=mats[i]
        y=abs(y)
        if mat == 'Jersey' and z>1.045 and 'Base' in bind[polys[i][0]]:
            # Reinforced chest panel and inset mesh on each flank. Preserve
            # a clear 27 cm lettering area at both front and back.
            # Work in fabric rings and columns rather than XYZ thresholds.
            # This keeps each seam continuous when the player twists.
            if first is None: first=polys[i][0]
            row,col=divmod(polys[i][0]-first,80)
            side=min(col%40,39-col%40)
            if row<3:mats[i]='Band'
            elif row<57:
                if side>=18: mats[i]='Band'
                elif side==17: mats[i]='Gold' if team in (0,2) else 'Ice'
            elif team!=1 and side>=8 and row>=(69,0,76,71)[team]:
                mats[i]='Band'
        elif mat=='Glove' and z<.916:
            # Palm, fingertips, padded knuckles and cuffs.
            if z<.763: mats[i]='Gold' if team in (0,2) else 'Ice'
            elif y<.318 and z<.865: mats[i]='Carbon'
            elif y>.351 and z>.835: mats[i]='Jersey'
            elif y>.345 and .813<z<.835: mats[i]='Gold'
        elif mat=='Boot':
            # Layered heel counter and angled instep panels on the cleat.
            if x<-.017 and z<.134: mats[i]='Band'
            elif z>.137 and x<.061: mats[i]='Jersey'
            elif abs(y-.219)<.023 and .059<x<.136 and z>.085:
                mats[i]='Ice'
            elif z<.116 and .063<z and -.008<x<.15:
                d=x+1.07*(z-.064)
                if .069<d<.094: mats[i]='Gold'
                elif .038<d<.057: mats[i]='Jersey'
        elif mat=='Sole':
            if z<.022: mats[i]='Buckle' if team==1 else 'Gold'
            elif .032<z<.044: mats[i]='Band'
        elif mat=='Gold' and 'Helmet' in bind[polys[i][0]]:
            if team==1: mats[i]='Jersey'
            elif team==3: mats[i]='Band'

    def grid(bone, sample, colors, nu, nv, reverse=False):
        """An indexed cloth patch with even, non-overlapping material bands."""
        prev=[]
        for j in range(nv+1):
            row=[]
            for i in range(nu+1):
                row.append(vertex(sample(i/nu,j/nv),bone))
                if i and j:
                    ids=[prev[i-1],prev[i],row[i],row[i-1]]
                    uv=[(i-1,j-1),(i,j-1),(i,j),(i-1,j)]
                    if reverse: ids.reverse();uv.reverse()
                    face(ids, colors(i-1,j-1) if callable(colors) else colors,
                         [(a*.10,b*.10) for a,b in uv])
            prev=row

    # Split V ribbing extends beyond the jersey collar. Bias the front
    # opening toward the sternum to preserve the neck in a braced pose.
    def rib(co,t,j):
        x,y,z=co
        drop=max(0,1-1.96*abs(sin(t)))*max(0,cos(t))
        return x+drop*.042,y,z-.080*drop
    loft('Base',[(1.627,.120,.170,.024,0),(1.632,.118,.167,.024,0),
                 (1.638,.114,.155,.024,0),(1.646,.106,.130,.024,0),
                 (1.651,.099,.114,.024,0),(1.65,.082,.085,.024,0)],
         ['Band','Gold' if team!=1 else 'Ice','Band','Jersey','Carbon'],72,rib)

    # Shoulder caps use a reinforced outer shell with a pronounced roll
    # over the deltoid. Ring heights vary around the arm so the artwork
    # is part of the sleeve surface, with no separate floating decal.
    shape=np.array([
        [1.351,.058,.294],[1.360,.086,.297],[1.375,.089,.297],
        [1.390,.093,.295],[1.413,.099,.293],[1.439,.103,.289],
        [1.448,.100,.286],[1.456,.105,.285],[1.470,.116,.281],
        [1.515,.124,.268],[1.550,.125,.260],[1.579,.125,.251],
        [1.596,.122,.245],[1.613,.115,.229],[1.628,.094,.201],
        [1.638,.058,.168],[1.640,.006,.146]])
    def cap(z,t,sign):
        r=np.interp(z,shape[:,0],shape[:,1])
        axis=np.interp(z,shape[:,0],shape[:,2])
        tension=exp(-((z-1.457)/.024)**2)
        r+=.0025*tension*sin(z*379+2*cos(t*3))
        # Flatten the pad crown, roll its lip, then taper into the cuff.
        load=exp(-((z-1.548)/.078)**2)
        axis+=.011*load
        r+=.007*load-.006*exp(-((z-1.446)/.025)**2)
        r+=.0035*exp(-((z-1.505-.029*cos(t))/.010)**2)
        r+=.002*exp(-((z-1.405)/.052)**2)*sin(304*z+7*cos(t))
        return (.013+r*cos(t),sign*(axis+.91*r*sin(t)),
                z+.012*cos(t)*max(0,1-(z-1.355)*5))
    g['cap_vertices']=[]
    for sign,tag in [(1,'A'),(-1,'B')]:
        start=len(verts)
        arm='Bicep'+tag
        if team==0:
            # Two notched points curl up the pad and taper into a gold edge.
            def lead(t):
                return 1.432+.105*abs(cos(t))**2
            def width(t):
                return .009+.042*sin(t)**2
            bands=[(1.351,'Jersey'),(1.361,'Band'),(1.370,'Gold'),
                   (1.376,'Jersey'),(1.391,'Jersey'),
                   (lambda t:lead(t)-.008,'Ice'),(lead,'Band'),
                   (lambda t:lead(t)+width(t),'Gold'),
                   (lambda t:lead(t)+width(t)+.014,'Jersey'),
                   (1.590,'Band'),(1.640,None)]
        elif team==1:
            bands=[(1.351,'Jersey'),(1.361,'Band'),(1.377,'Ice'),
                   (1.386,'Jersey'),(1.594,'Jersey'),(1.640,None)]
        elif team==2:
            bands=[(1.351,'Jersey'),(1.361,'Gold'),(1.369,'Band'),
                   (1.395,'Ice'),(1.403,'Jersey'),
                   (lambda t:1.458+.040*cos(t)**2,'Gold'),
                   (lambda t:1.472+.041*cos(t)**2,'Band'),(1.640,None)]
        else:
            bands=[(1.351,'Jersey'),(1.361,'Band'),(1.376,'Ice'),
                   (1.384,'Gold'),(1.399,'Ice'),(1.405,'Band'),
                   (1.423,'Jersey'),(lambda t:1.483+.045*cos(t)**2,'Ice'),
                   (lambda t:1.494+.045*cos(t)**2,'Band'),(1.640,None)]
        for (lo,mat),(hi,_) in zip(bands,bands[1:]):
            def height(k,t):
                return k(t) if callable(k) else k
            n=max(1,round(max(height(hi,t)-height(lo,t) for t in (0,pi/2))/.010))
            def sample(u,v):
                t=u*2*pi
                return cap(height(lo,t)*(1-v)+height(hi,t)*v,t,sign)
            grid(arm,sample,mat,48,n,sign<0)
        # Two vertical arcing racing bars over the Indy pads.
        if team==1:
            for row in (0,1):
                for back in (False,True):
                    def race(u,v):
                        z=1.427+v*.197
                        t=(-.43+.52*row+.37*u)+.37*(v-.56)
                        if back:t=pi-t
                        x,y,h=cap(z,t,sign)
                        return x+.0035*cos(t),y+.0035*sign*sin(t),h
                    grid(arm,race,'Ice' if row==0 else 'Gold',5,25,(sign<0)!=back)
        elif team==2:
            # Open animal rosettes in two sizes, broken at different angles.
            for k,(t,z,r) in enumerate(((.35,1.533,.019),(.67,1.568,.015),(.99,1.517,.019),
                    (1.25,1.559,.013),(1.64,1.508,.014),(1.85,1.554,.022),
                    (2.12,1.508,.014),(2.40,1.544,.019),(2.74,1.574,.014),(2.81,1.526,.012))):
                def rosette(u,v):
                    a=2*pi*(u*.855+k*.33)
                    radius=(.50+.50*v)*r*(1+.16*sin(3*a+.5*k))
                    phi=t+cos(a)*radius/.109
                    x,y,h=cap(z+.90*radius*sin(a),phi,sign)
                    return x+.003*cos(phi),y+.003*sign*sin(phi),h
                grid(arm,rosette,'Gold' if k%3==0 else 'Jersey',13,1,sign>0)
        g['cap_vertices'].extend(range(start,len(verts)))
        # Wrist strap, contrasting seams and stitched elbow cuff.
        loft('Fore'+tag,[(z,r,.81*r,x,sign*.35) for z,r,x in
             ((.924,.051,.074),(.928,.052,.073),(.945,.050,.069),(.949,.048,.067))],
             ['Band','Gold' if team!=1 else 'Jersey','Band'],28)
        # Thigh taping follows the existing leg mesh. The strip normals
        # face outwards and the fitted knee stays clear of the shin pivot.
        def stripe(u,v):
            z=.56+v*.445
            w=(.070,.077,.050,.081)[team]
            if team==0:w*=.20+.8*sqrt(v)
            x=.033+.017*sin(v*pi)+(u-.5)*w
            p,_,_,_=pants.ray_cast((x*100,sign*48,z*100),(0,-sign,0),45)
            if p is None:raise RuntimeError(f'No pants surface at {x},{z}')
            return x,p.y*.01+sign*.003,z
        strips=(('Ice','Gold','Gold','Gold','Gold','Band','Jersey','Jersey'),
                ('Jersey','Jersey','Jersey','Ice','Ice','Jersey','Jersey','Jersey'),
                ('Gold','Jersey','Jersey','Jersey','Jersey','Jersey','Jersey','Gold'),
                ('Ice','Jersey','Jersey','Band','Gold','Gold','Ice','Jersey'))[team]
        grid('Thigh'+tag,stripe,lambda i,j:strips[i],8,28,sign>0)

    # Match the original shell using a radial trace. Contrast pinstripes
    # remain clear of the helmet badge, mask supports and dark visor.
    shell=BVHTree.FromPolygons(verts,[p for p,m in zip(polys,mats) if m=='Shell'])
    for sign in (-1,1):
        def pinstripe(u,v):
            t=.51+v*3.06
            y=sign*(2.57+u*(.82 if team in (0,3) else .53))
            x,z=cos(t),sin(t)
            p,_,_,_=shell.ray_cast((4+30*x,y,177+30*z),(-x,0,-z),22)
            if p is None: raise RuntimeError(f'No shell surface at {t}')
            return ((p.x+x*.16)*.01,y*.01,(p.z+z*.16)*.01)
        grid('Helmet',pinstripe,('Ice','Band','Gold','Gold')[team],2,64,sign<0)


    # Cut the stripes directly into the calf panels. Their vertices carry
    # the original shin and ankle weights, so there is no bulky over-sock
    # mesh or gap when the player plants or flexes his foot.
    colors=(('Jersey','Gold','Band'),('Jersey','Ice','Jersey'),
            ('Jersey','Gold','Band'),('Band','Gold','Band'))[team]
    stripes=[(.324,colors[0]),(.347,'Ice'),(.355,colors[1]),
             (.368,'Ice'),(.376,colors[2]),(.400,'Ice'),(.490,'Pants')]
    base='Band' if team==2 else 'Ice'
    def cut(ring,h):
        top,low=[],[]
        a=ring[-1]
        for b in ring:
            za,zb=verts[a][2],verts[b][2]
            if (za<h)!=(zb<h):
                t=(h-za)/(zb-za)
                w={k:(1-t)*bind[a].get(k,0)+t*bind[b].get(k,0)
                   for k in sorted(bind[a].keys()|bind[b].keys())}
                pt=vertex((np.array(verts[a])*(1-t)+np.array(verts[b])*t)*.01,w)
                low.append(pt);top.append(pt)
            (low if zb<h else top).append(b)
            a=b
        return low,top

    old=list(polys)
    original=list(mats)
    coords=g['coords']
    uv=coords[:]
    polys.clear();mats.clear();coords.clear()
    offset=0
    for p,mat in zip(old,original):
        count=len(p)
        if mat=='Ice' and min(verts[i][2] for i in p)<52:
            strip=base
            for h,above in stripes:
                lo,p=cut(p,h*100)
                if len(lo)>=3:face(lo,strip)
                if not p:break
                strip=above
            if len(p)>=3:face(p,strip)
        else:
            face(p,mat,uv[offset:offset+len(p)])
        offset+=count
