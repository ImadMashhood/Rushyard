"""Render the original vector marks to the two UV layouts used by Rushyard.
Requires Python 3, PyGObject, pycairo and librsvg 2.46 or newer.
"""
from pathlib import Path
import cairo
import gi
gi.require_version('Rsvg', '2.0')
from gi.repository import Rsvg

ROOT = Path(__file__).resolve().parent
TEAMS = ('Houston','Indianapolis','Jacksonville','Tennessee')
CROPS = ((14,80,612,498),(625,90,615,498),(0,0,1254,1254),(566,731,680,435))
SIZE = 1254

def canvas(width,height):
    return cairo.Context(cairo.ImageSurface(cairo.FORMAT_ARGB32,width,height))

def save(ctx,name):
    ctx.get_target().write_to_png(str(ROOT/(name+'.png')))

def draw(ctx,i,rect):
    x,y,w,h=rect
    mark=Rsvg.Handle.new_from_file(str(ROOT/(TEAMS[i].lower()+'.svg')))
    area=Rsvg.Rectangle()
    area.x,area.y,area.width,area.height=x,y,w,h
    ctx.save()
    ctx.rectangle(x,y,w,h)
    ctx.clip()
    mark.render_document(ctx,area)
    ctx.restore()

def ink(ctx,hexcolor):
    ctx.set_source_rgb(*(i/255 for i in bytes.fromhex(hexcolor)))

def title(ctx,text,x,y,size,color):
    ctx.select_font_face('Noto Sans',cairo.FONT_SLANT_NORMAL,cairo.FONT_WEIGHT_BOLD)
    ctx.set_font_size(size)
    ink(ctx,color)
    ctx.move_to(x,y)
    ctx.show_text(text)

def preview():
    ctx=canvas(980,738)
    ink(ctx,'10151f')
    ctx.paint()
    for i,city in enumerate(TEAMS):
        x,y=490*(i%2),369*(i//2)
        ink(ctx,'17212c')
        ctx.rectangle(x+10,y+10,470,349)
        ctx.fill()
        draw(ctx,i,(x+65,y+24,360,262))
        title(ctx,city.upper(),x+35,y+329,21,'f4f6fc')
        colors=(ROOT/(city.lower()+'.svg')).read_text().split('palette ')[1].split(' -->')[0].split()
        for j,c in enumerate(colors):
            ink(ctx,c)
            ctx.rectangle(x+326+31*j,y+309,31,21)
            ctx.fill()
    save(ctx,'preview')

def render(scale=2):
    sheets=[canvas(SIZE*scale,SIZE*scale) for _ in range(2)]
    for ctx in sheets: ctx.scale(scale,scale)
    for i,city in enumerate(TEAMS):
        draw(sheets[int(i==2)],i,CROPS[i])
        ctx=canvas(1536,1536)
        draw(ctx,i,(0,0,1536,1536))
        save(ctx,city.lower())
    # Keep the Jacksonville quadrant complete for asset browsers. The game
    # uses the full single-club portrait sheet instead.
    draw(sheets[0],2,(18,630,535,575))
    for ctx,name in zip(sheets,('crests','cougars')):save(ctx,name)
    preview()

if __name__=='__main__':
    render()
