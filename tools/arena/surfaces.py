"""Build Foundry Park's original paint, sign atlas and sky textures in game units."""

from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import numpy as np
import os

root = Path(__file__).resolve().parents[2]
dst = root / "art/Arena"
dst.mkdir(exist_ok=True)
r = np.random.default_rng(77)


def noise(w, h, n, m):
    a = r.standard_normal((m, n), dtype="f")
    a[:, 0] = a[:, -1]
    return np.asarray(Image.fromarray(a).resize((w, h), Image.Resampling.BICUBIC))


def word(
    canvas,
    string,
    box,
    color="#faf6e6",
    italic=0,
    edge=None,
    outline=6,
    font="Anton",
    turn=0,
):
    x, y, w, h = box
    face = ImageFont.truetype(
        str(root / "Unreal/Rushyard/Content/Data" / (font + ".ttf")), 220
    )
    b = face.getbbox(string, stroke_width=outline)
    pic = Image.new("RGBA", (b[2] - b[0] + 2, b[3] - b[1] + 2))
    ImageDraw.Draw(pic).text(
        (1 - b[0], 1 - b[1]),
        string,
        font=face,
        fill=color,
        stroke_width=outline if edge else 0,
        stroke_fill=edge,
    )
    if italic:
        delta = int(pic.height * italic)
        pic = pic.transform(
            (pic.width + delta, pic.height),
            Image.Transform.AFFINE,
            (1, italic, -delta, 0, 1, 0),
            Image.Resampling.BICUBIC,
        )
    if turn:
        pic = pic.rotate(turn, expand=True)
    pic = pic.resize((int(w), int(h)), Image.Resampling.LANCZOS)
    canvas.paste(pic, (int(x), int(y)), pic)


def star(d, x, y, radius, fill):
    d.polygon(
        [
            (
                x + np.sin(i * np.pi / 5) * radius * (0.45 if i % 2 else 1),
                y - np.cos(i * np.pi / 5) * radius * (0.45 if i % 2 else 1),
            )
            for i in range(10)
        ],
        fill,
    )


ink = "#081727"
teal = "#01c5ab"
gold = "#ffb13a"
cream = "#fff7df"
ice = "#cae0ed"
teams = [
    ("HOUSTON", "HOU", "#ab1c38", "#ffac42"),
    ("INDIANAPOLIS", "IND", "#312ba5", "#b4d7ff"),
    ("JACKSONVILLE", "JAX", "#00665f", "#ffbd65"),
    ("TENNESSEE", "TEN", "#193c65", "#67ccfe"),
]


def badge(sheet, team, center, size):
    name = teams[team][0].lower()
    emblem = Image.open(root / "art/identity" / (name + ".png")).convert("RGBA")
    emblem = emblem.crop(emblem.getbbox())
    emblem.thumbnail((size, size), Image.Resampling.LANCZOS)
    sheet.paste(emblem, (center[0]-emblem.width//2, center[1]-emblem.height//2), emblem)


def grain(im, name, k=1):
    w, h = im.size
    field = np.array(im)
    g = k * (
        noise(w, h, 31, 23) * 2.8
        + noise(w, h, 100, 128) * 1.5
        + noise(w, h, w // 3, h // 4) * 2.8
        + r.standard_normal((h, w), dtype="f") * 6
    )
    for i in range(3):
        field[:, :, i] = (field[:, :, i] + g).clip(0, 255)
    Image.fromarray(field).save(dst / (name + ".png"))


def pitch():
    W, H = 4096, 2048
    # The texture spans the live rectangle exactly. Paint in centimetres,
    # with independent scales for the length and width of the grass.
    sx, sy = W / 9144, H / 4876.8

    def xy(x, y):
        return round(x*sx), round((y+2438.4)*sy)

    turf = Image.new("RGB", (W, H), "#216a45")
    d = ImageDraw.Draw(turf)
    for i in range(20):
        d.rectangle([xy(457.2*i,-2438.4), xy(457.2*(i+1),2438.4)],
                    ["#416a39", "#4b7441"][i % 2])

    def line(x1, y1, x2, y2, t=10.16, fill="#eceee0"):
        d.line([xy(x1,y1), xy(x2,y2)], fill, max(1, round(sx*t)))

    for i in range(1,100):
        x = i * 91.44
        if i % 5 == 0:
            line(x,-2438.4,x,2438.4)
        else:
            for side in (-1,1):
                for y in (281.94,2357.12):
                    line(x,side*y,x,side*(y+60.96))
        if i % 10 == 0:
            for side in (-1,1):
                # Split the digits around the yard line, readable from either sideline.
                for j,digit in enumerate(str(min(i,100-i))):
                    mid=x+side*(j*2-1)*80
                    u,v=xy(mid-65,side*1615-91.44)
                    word(turf,digit,(u,v,130*sx,182.88*sy),cream,edge="#194632",
                         outline=7,turn=180 if side<0 else 0)
                if i!=50:
                    dx=1 if i<50 else -1
                    d.polygon([xy(x-dx*164,side*1615-25),xy(x-dx*164,side*1615+25),
                               xy(x-dx*206,side*1615)],cream)
    for x in (182.88,8961.12):
        line(x,-30.48,x,30.48)
    # The midfield shield faces the main play camera, up the X axis.
    crest = Image.new("RGBA", (1024, 1024))
    c = ImageDraw.Draw(crest)
    for a, fill in [(1, ink), (0.966, cream), (0.915, ink), (0.856, "#07585b")]:
        c.polygon(
            [
                (512 + x * a, 500 + y * a)
                for x, y in [
                    (-465, -285),
                    (0, -465),
                    (465, -285),
                    (400, 210),
                    (0, 475),
                    (-400, 210),
                ]
            ],
            fill,
        )
    c.polygon([(512, 123), (902, 260), (852, 651), (512, 891)], "#094456")
    star(c, 512, 252, 99, gold)
    for side in (-1, 1):
        for i in range(3):
            c.polygon(
                [
                    (512 + side * x, 247 + i * 25 - y)
                    for x, y in [(111, 10), (262, -30), (249, -45), (111, -6)]
                ],
                cream,
            )
    c.polygon([(105, 365), (929, 316), (879, 635), (63, 681)], ink)
    word(crest, "AFD", (150, 348, 720, 302), cream, 0.18)
    c.polygon(
        [
            (484, 678),
            (601, 678),
            (527, 752),
            (581, 752),
            (415, 860),
            (479, 770),
            (437, 770),
        ],
        gold,
    )
    crest = crest.rotate(-90).resize((372, 350), Image.Resampling.LANCZOS)
    turf.paste(crest, (1862, 849), crest)
    for side in (-1, 1):
        for j in [685.8, 8458.2]:
            u, v = xy(j - 95, side * 862 - 240)
            word(
                turf,
                "7 ON 7",
                (u, v, 190 * sx, 480 * sy),
                "#c8dace",
                0.16,
                turn=-90 if j == 685.8 else 90,
            )
    # Paint and mowing streaks only. All wear comes from live turf contact.
    a = np.asarray(turf).copy()
    x = np.arange(W, dtype="f")[None, :]
    y = np.arange(H, dtype="f")[:, None]
    # Reserve the former wear noise seeds so later assets still rebuild identically.
    for shape in ((69, 87), (166, 234)):
        r.standard_normal(shape, dtype="f")
    stripe = noise(W, H, 900, 11) * 2.3 + noise(W, H, 33, 84) * 1.9
    # Uneven illumination across the field from the high sideline arrays.
    u = (x - W * 0.5) / (W * 0.5)
    v = (y - H * 0.5) / (H * 0.5)
    wash = (
        0.91
        - 0.12 * v**4
        - 0.12 * u**4
        + 0.026 * np.cos(u * 12 + v * 1.1)
        + 0.025 * np.sin(v * 9 - u * 2)
    )
    for j in range(3):
        a[:, :, j] = (a[:, :, j] * wash + stripe).clip(0, 255)
    grain(Image.fromarray(a), "Pitch", 1.26)
    if os.getenv("FOUNDRY_PITCH_ONLY"): return
    ends = Image.new("RGB", (2048, 1024))
    d = ImageDraw.Draw(ends)
    for n, (name, code, col, accent) in enumerate(teams):
        y = n * 256
        d.rectangle((0, y, 2048, y + 255), col)
        for side in [-1, 1]:
            for k in range(3):
                x = 1024 + side * (928 - k * 35)
                d.polygon([(x,y), (x+side*65,y+128), (x,y+255),
                           (x-side*21,y+255), (x+side*44,y+128), (x-side*21,y)],
                          accent if k==1 else ink)
            badge(ends,n,(1024+side*731,y+128),197)
        word(ends, name, (420, y + 36, 1208, 184), cream, 0.09, ink, 12)
    grain(ends, "Endzones", 1.4)
    apron = Image.new("RGB", (4096, 2048), "#182e39")
    d = ImageDraw.Draw(apron)
    for side in (-1, 1):
        y = 1024 + side * 832
        for x in range(-102, 4200, 79):
            d.polygon(
                [(x, y - 20), (x + 46, y - 20), (x + 30, y + 20), (x - 16, y + 20)],
                "#243b44",
            )
        for xc in (450, 3646):
            word(
                apron,
                "FOUNDRY  PARK",
                (xc - 205, y - 31, 410, 62),
                ice,
                0.15,
                ink,
                9,
                turn=180 if side < 0 else 0,
            )
    for side in [-1, 1]:
        y = 1024 + side * 764
        for j in range(2):
            x = 2048 + (2 * j - 1) * 1300
            d.rectangle(
                (x - 165, y - 44, x + 165, y + 44),
                "#132430",
                outline="#4e666c",
                width=3,
            )
            word(
                apron,
                "TEAM   AREA",
                (x - 132, y - 20, 264, 40),
                "#759295",
                0.08,
                turn=180 if side < 0 else 0,
            )
        for x in range(830, 3370, 33):
            d.line((x, y + side * 136, x + 17, y + side * 145), "#6f5731", 5)
    grain(apron, "Apron", 0.88)


def signs():
    im = Image.new("RGB", (4096, 2048), ink)
    d = ImageDraw.Draw(im)
    for j, (name, code, col, accent) in enumerate(teams):
        x = j * 1024
        d.rectangle((x, 0, x + 1023, 511), col)
        for i in range(16):
            a=x+int(63*i)
            d.polygon([(max(x,a-193),496),(a,12),(a+6,12),(max(x,a-187),496)],ink)
        d.polygon([(x,0),(x+515,0),(x+318,510),(x,510)], ink)
        d.polygon([(x+516,0),(x+543,0),(x+346,510),(x+319,510)], accent)
        badge(im,j,(x+213,234),365)
        word(im, code, (473+x,62,509,286),cream,0.06,ink,8)
        word(im, name, (449+x,384,521,74),cream,0,ink,6,font="Barlow")
        d.rectangle((x,495,x+1023,511),accent)
        d.rectangle((x, 512, x + 1023, 766), col)
        word(im, name, (x + 66, 542, 877, 193), cream, 0.13)
    for i in range(10):
        word(im, str(i), (i * 256 + 8, 791, 240, 330))
    for i, st in enumerate(["1ST", "2ND", "3RD", "4TH"]):
        word(im, st, (2560 + i * 384 + 20, 842, 344, 218), gold, 0.12)
    texts = [
        ("F O U N D R Y     P A R K", cream),
        ("RUSHYARD", cream),
        ("AFD   SOUTH", gold),
        ("SEVEN   ON   SEVEN", ice),
    ]
    for i, (text, color) in enumerate(texts):
        x = i * 1024
        word(im, text, (x + 38, 1172, 948, 203), color, 0.15)
        d.rectangle(
            (x, 1408, x + 1023, 1663), ["#121e2a", "#172638", "#101724", "#1a283b"][i]
        )
        for s in range(3):
            t = x + 35 + s * 61
            d.polygon(
                [(t, 1620), (t + 67, 1452), (t + 111, 1452), (t + 44, 1620)],
                color if i % 2 == 0 else ice,
            )
        word(
            im,
            ["BREAKAWAY", "FOUNDRY", "AFD SOUTH", "RUSHYARD"][i],
            (x + 286, 1452, 674, 168),
            color if i % 2 == 0 else ice,
            0.15,
        )
        star(d, x + 122, 1792, 95, [teal, gold, cream, gold][i])
        word(
            im,
            ["FIRST TO 7", "MAKE NOISE", "GAME DAY", "TOUCHDOWN"][i],
            (x + 242, 1716, 745, 152),
            cream,
            0.1,
        )
    for i in range(16):
        word(im, str(i + 101), (i * 256 + 14, 1936, 226, 96), ice, 0.1)
    im.save(dst / "Board.png")


def sky():
    """Bake the northern half of Poly Haven's CC0 Industrial Sunset (Pure Sky).
    https://polyhaven.com/a/industrial_sunset_puresky
    """
    import hashlib
    import subprocess
    hdr = Path.home() / ".cache/rushyard-athlete/sunset/sky.hdr"
    hdr.parent.mkdir(parents=True, exist_ok=True)
    sha = "bbc9ac6d2bc103ad7f4b3db6e7736717e0f9c6dc9af3300c2e4fdda9b7a247e8"
    if not hdr.exists() or hashlib.sha256(hdr.read_bytes()).hexdigest() != sha:
        tmp = hdr.with_suffix(".part")
        subprocess.run(["curl", "-fL", "--retry", "2", "-o", str(tmp),
                        "https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/8k/industrial_sunset_puresky_8k.hdr"], check=True)
        if hashlib.sha256(tmp.read_bytes()).hexdigest() != sha:
            raise ValueError("Unexpected sky panorama checksum")
        tmp.replace(hdr)
    subprocess.run(["magick", str(hdr), "-crop", "8192x2048+0+0", "+repage",
                    "-resize", "4096x1024!", "-evaluate", "Multiply", "0.28",
                    "-gamma", "2.2", "-depth", "8", "PNG24:" + str(dst / "Dusk.png")], check=True)


def night():
    sky()
    # Grid of occupied and dark floors for facades, with individual blinds.
    high = Image.new("RGB", (1024, 1024), "#0a1324")
    d = ImageDraw.Draw(high)
    for i in range(32):
        for j in range(48):
            x = i * 32
            y = j * 21
            col = (
                r.choice(["#ffb76a", "#5788ba", "#ffdca6", "#81b1dc", "#455f89"])
                if r.random() < 0.40
                else r.choice(["#122239", "#122235", "#182739"])
            )
            d.rectangle((x + 3, y + 2, x + 28, y + 17), col)
            d.line((x + 12, y + 1, x + 12, y + 18), "#1e2936", 1)
            if r.random() < 0.47:
                d.rectangle(
                    (x + 3, y + 1, x + 28, y + int(r.integers(3, 14))), "#213551"
                )
    high.save(dst / "Windows.png")
    # Fine synthetic fibres in tangent space.
    w = 1024
    blades = Image.new("RGB", (w, w), "#ababab")
    d = ImageDraw.Draw(blades)
    for x0, y0, l, delta, c in r.integers(
        (0, 0, 3, -3, 20), (w, w, 13, 6, 254), size=(169000, 5)
    ):
        q = int(c)
        d.line(
            (int(x0), int(y0), int(x0 + delta), int(y0 + l)), (q, q, q), int(l % 2 + 1)
        )
    blades.save(dst / "Filament.png")
    relief = noise(w, w, w, w // 3) + 0.4 * noise(w, w, w // 2, w // 5)
    gx, gy = np.gradient(relief)
    normals = np.dstack((gx * 0.63, gy * 0.32, np.ones_like(gx)))
    normals /= np.linalg.norm(normals, axis=-1, keepdims=True)
    Image.fromarray(np.uint8((normals + 1) * 127.5)).save(dst / "Fibre.png")


def market():
    # 1024 x 256 header, 1024 x 256 menu. Four tenants, two per atlas row.
    atlas=Image.new("RGB",(2048,1024),"#11161d")
    d=ImageDraw.Draw(atlas)
    stalls=[
        ("IRON PIT","SMOKE HOUSE","#702525","#ffb352",("BRISKET","RIB PLATE","BURNT ENDS","PULLED PORK")),
        ("THE SLICE","STONE BAKED","#006251","#a8f4de",("MARGHERITA","HOT HONEY","FIVE CHEESE","PEPPERONI")),
        ("YARD BIRD","HOT CHICKEN","#eaa135","#29101c",("HOT WINGS","TENDERS","HOT WRAP","CRISPY SLAW")),
        ("NORTH END","COFFEE CLUB","#243352","#ffcfa1",("COLD BREW","ESPRESSO","CAPPUCCINO","LATTE"))]
    for k,(name,sub,bg,fg,dishes) in enumerate(stalls):
        x,y=k%2*1024,k//2*512
        d.rectangle((x,y,x+1023,y+255),bg)
        d.rectangle((x+11,y+11,x+1012,y+244),outline=fg,width=4)
        for a in (x+98,x+924):
            d.ellipse((a-52,y+76,a+52,y+180),outline=fg,width=4)
            star(d,a,y+128,40,fg)
        word(atlas,name,(x+187,y+28,650,146),fg,.09 if k in (0,2) else 0)
        word(atlas,sub,(x+305,y+187,414,44),fg,font="Barlow")
        for i,dish in enumerate(dishes+("HOUSE FRIES","ICED TEA","LEMONADE","SODA")):
            a,b=x+(i//4)*512,y+256+(i%4)*64
            d.rectangle((a+8,b+1,a+501,b+59),"#1b2534")
            word(atlas,dish,(a+22,b+9,len(dish)*23,40))
            word(atlas,str(13-i),(a+418,b+9,42,40),"#f9ad49")
    atlas.save(dst / "Market.png")


if os.getenv("FOUNDRY_MARKET_ONLY"):
    market()
    raise SystemExit

if os.getenv("FOUNDRY_SKY_ONLY"):
    sky()
    raise SystemExit

pitch()
if not os.getenv("FOUNDRY_PITCH_ONLY"):
    signs()
    market()
    night()
