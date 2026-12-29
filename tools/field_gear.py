"""South game meshes. Build all equipment in the shared rig's rest space, in metres."""
from math import sin, cos, pi, exp
import numpy as np


def equip(g, team, build):
    loft, vertex, face = (g[k] for k in ('loft', 'vertex', 'face'))
    verts, shaders, polys = (g[k] for k in ('verts', 'shaders', 'polys'))
    accent = 'Gold' if team != 1 else 'Band'
    tape = ('Ice', 'Jersey', 'Band', 'Ice')[team]

    def surface(bone, point, material, cols, rows, flip=False):
        prev = []
        for j in range(rows+1):
            row = []
            for i in range(cols+1):
                p = point(i/cols, j/rows)
                row.append(vertex(p, bone() if callable(bone) else bone))
                if not i or not j:
                    continue
                ix = [prev[i-1], prev[i], row[i], row[i-1]]
                tex = [(x/cols, y/rows) for x,y in ((i-1,j-1),(i,j-1),(i,j),(i-1,j))]
                if flip:
                    ix.reverse()
                    tex.reverse()
                face(ix, material(i-1,j-1) if callable(material) else material, tex)
            prev = row

    # Compression sleeves replace exposed skin on selected arms. This skin
    # follows the elbow blend exactly instead of clipping through a second tube.
    for i, poly in enumerate(polys):
        if shaders[i] != 'Skin':
            continue
        y,z = np.mean([verts[k] for k in poly],axis=0)[1:]
        if 95 < z < 141 and abs(y)>19 and (build==3 or (build==1 and y<0) or (build==2 and y>0)):
            shaders[i] = ('Band' if team in (0,2) else 'Ice') if build!=2 else 'Jersey'

    # Separate injection moulded jaw cup, rolled edge and recessed vents.
    loft('Helmet',[(z,rx,ry,x,0) for z,rx,ry,x in (
        (1.636,.008,.025,.182),(1.638,.024,.045,.186),
        (1.652,.037,.061,.187),(1.657,.038,.062,.187),
        (1.683,.035,.060,.187),(1.687,.036,.061,.187),
        (1.691,.029,.056,.186),(1.688,.018,.045,.182))],
        ['Carbon','Ice','Band','Ice','Ice','Ice','Carbon'],32)
    from mathutils.bvhtree import BVHTree
    from mathutils.geometry import barycentric_transform
    from mathutils import Vector
    triangles=[(p[0],p[j],p[j+1]) for p,m in zip(polys,shaders) if m=='Pants'
               for j in range(1,len(p)-1)]
    trousers=BVHTree.FromPolygons(verts,triangles,all_triangles=True)
    unit=[Vector(row) for row in np.eye(3)]
    weights = {}
    for sign,tag in ((1,'A'),(-1,'B')):
        arm='Fore'+tag
        for high in (False,True):
            def harness(u,v):
                # Buckle to cup, each strap is a curved ribbon with piped edges.
                return (.176-u*(.153 if high else .191),
                        sign*(.057+.089*sin(u*pi*.5)+.002*sin(pi*v)),
                        1.662+(.012 if high else -.008)+u*(.097 if high else .033)+.015*(v-.5))
            surface('Helmet',harness,lambda i,j: 'Ice' if j in (1,2,3) else 'Carbon',12,5,sign<0)
            x,y,z=harness(1,.5)
            g['egg']('Helmet','Buckle',(x,y,z),(.011,.006,.011),10)
            g['egg']('Helmet','Ink',(x,y+sign*.005,z),(.005,.003,.005),8)
        for j in range(2):
            g['egg']('Helmet','Carbon',(.224-j*.0025,sign*(.014+j*.012),1.672),
                     (.0016,.0024,.0055),8)

        # Sculpted kneecap with rolled edge and segmented thigh bolster.
        # Use the body's own triangles for the foundation and interpolate
        # their skin weights to avoid a hard edge at the knee bend.
        for knee in (True,False):
            def pad(u,v):
                w=(2*u-1)
                h=(2*v-1)
                y=sign*((.160-.021*h if knee else .135-.008*h)
                        +w*(.049 if knee else .072)*(1-.18*h**4))
                z=(.556 if knee else .736)+h*(.059 if knee else .092)*(1-.12*w**4)
                p,_,index,_=trousers.ray_cast((38,y*100,z*100),(-1,0,0),47)
                if p is None:
                    raise ValueError(('Missing pad foundation',y,z))
                tri=triangles[index]
                factors=barycentric_transform(p,*(Vector(verts[k]) for k in tri),*unit)
                weights.clear()
                for k,portion in zip(tri,factors):
                    for b,value in g['bind'][k].items():
                        weights[b]=weights.get(b,0.)+max(0,portion)*value
                crown=(1-w**6)*(1-h**6)
                gap=1-.48*exp(-((h-.2*w)/.08)**2) if not knee else 1
                return (p.x*.01-.003+.018*crown*gap,y,z)
            surface(weights.copy,pad,'Pants',10,16,sign<0)

        # Contoured wrist tape and flexible elbow protection. The QB wears
        # a laminated play card on his non-throwing side.
        card=build==0 and sign==1
        guard=card or build==3 or (build==2 and sign==-1)
        if guard:
            loft(arm,[(z,r,r*.95,x,sign*y) for z,r,x,y in (
                (.987,.038,.053,.349),(.997,.047,.051,.349),
                (1.007,.049,.048,.348),(1.02,.050,.045,.345),
                (1.085,.061,.029,.338),(1.105,.064,.026,.336),
                (1.113,.064,.025,.334),(1.121,.057,.025,.333))],
                ['Band',accent,'Band','Carbon' if card else tape,'Band',accent,'Band'],28)
            def panel(u,v):
                t=(u-.5)*1.68+.17
                radius=.052+.014*v+.002*sin(pi*u)
                return .049-.022*v+radius*sin(t),sign*(.348-.013*v+radius*cos(t)),1.003+.102*v
            def grid(i,j):
                if i in (0,11) or j in (0,15):return 'Carbon'
                if not card:return 'Band' if i in (3,8) else tape
                if j in (4,10,14):return ('Gold' if j==14 else 'Jersey')
                if i in (4,8) or (i+j)%4==0:return 'Buckle'
                return 'Ice'
            surface(arm,panel,grid,12,16,sign>0)
        if build in (2,3):
            loft('Bicep'+tag,[(z,r,r*.91,x,sign*y) for z,r,x,y in (
                (1.269,.060,.013,.318),(1.274,.074,.013,.316),
                (1.286,.076,.013,.315),(1.312,.084,.013,.305),
                (1.317,.084,.013,.304),(1.322,.065,.013,.303))],
                ['Band',tape,'Band',accent,'Band'],32)

    # Contoured side inserts and piping repeat the club's sleeve geometry.
    # Reuse the exact jersey tension field so the panels sit on the cloth.
    for side in (-1,1):
        def rib(u,v):
            t=side*(pi/2+(u-.5)*(.68-.27*v)+.12*sin(v*pi))
            z=1.056+.343*v
            rx,ry=g['shell'](z)
            return g['jersey']((.024+(rx+.003)*cos(t),(ry+.003)*sin(t),z),t,0)
        surface('Base',rib,lambda i,j: accent if i in (0,9) else
                'Band' if i in (1,2,7,8) or j<4 else 'Jersey',10,36,side<0)

    # Rounded belt webbing replaces the bead-like belt loops.
    for j in range(12):
        def belt(u,v):
            a=j*pi/6+(u-.5)*.118
            lift=.008*sin(pi*v)
            return (.02+(.172+lift)*cos(a),(.203+lift)*sin(a),1.003+.057*v)
        surface('Base',belt,'Pants',3,6)
    if build==0:
        # Short folded QB towel, tucked through the right rear belt loop.
        def cloth(u,v):
            t=pi+.62+.50*(u-.5)+.065*(1-v)
            hang=(1-v)
            r=.180+.017*hang+.009*sin(4*pi*u+hang*1.3)
            return (.02+r*cos(t),1.15*r*sin(t),1.039-hang*(.213+.022*u))
        surface('Base',cloth,lambda i,j: 'Band' if j in (1,3) else accent if j==2 else 'Ice',12,17)
