"""Original athletic block numerals. The shoulder styles carry into the glyph cuts."""
import shapely as sh
from shapely import affinity


def stamp(text,team):
    # Native glyph cell is 60 x 100. Keep corner cuts optically consistent
    # between strokes, and separate the two digits after expanding outlines.
    c=(12,7,14,10)[team]
    def block(l,b,r,t,cut=c):
        k=min(cut,(t-b)/2,(r-l)/2)
        return sh.Polygon([(l+k,b),(r-k,b),(r,b+k),(r,t-k),
                           (r-k,t),(l+k,t),(l,t-k),(l,b+k)])
    def digit(d):
        slot=block(19,17,41,83,3)
        high=block(19,58,41,83,3)
        low=block(19,17,41,42,3)
        full=block(0,0,60,100)
        if d=='0': return full-slot
        if d=='1': return sh.Polygon([(8,0),(54,0),(54,15),(41,15),(41,100),
            (22,100),(7,85),(7,71),(20,78),(20,15),(8,15)])
        if d=='2':
            return sh.Polygon([(0,0),(60,0),(60,18),(20,18),(20,35),(60,55),
              (60,100-c),(60-c,100),(c,100),(0,100-c),(0,70),(19,70),(19,83),
              (41,83),(41,65),(0,44)])
        if d=='3':
            return (full-sh.box(-1,17,41,42)-sh.box(-1,58,41,83)-
                    sh.Polygon([(61,41),(52,50),(61,59)]))
        if d=='4':
            return sh.Polygon([(0,24),(34,24),(34,0),(53,0),(53,24),(60,24),(60,41),
              (53,41),(53,100),(34,100),(34,41),(19,41),(19,100),(0,100)])
        if d=='5':
            return (full | sh.box(0,74,60,100))-sh.box(19,58,61,83)-sh.box(-1,17,41,41)
        if d=='6': return full-sh.box(19,58,61,83)-low
        if d=='7': return sh.Polygon([(6,0),(28,0),(60,82),(60,100),(0,100),(0,73),(18,73),(18,82),(38,82)])
        if d=='8':
            return (full-high-low-sh.Polygon([(-1,42),(7,50),(-1,58)])-
                    sh.Polygon([(61,42),(53,50),(61,58)]))
        if d=='9': return full-high-sh.box(-1,17,41,42)
        raise ValueError(d)
    g=sh.union_all([affinity.translate(digit(ch),70*i) for i,ch in enumerate(text)])
    if team==2:
        g=g.buffer(-1.8,quad_segs=2).buffer(1.8,quad_segs=2)
    g=affinity.skew(g,xs=(4,0,7,-3)[team])
    l,b,r,t=g.bounds
    return affinity.scale(affinity.translate(g,-(l+r)/2,-b),min(24.2/(r-l),.224),.217,origin=(0,0))
