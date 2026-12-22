"""Regenerate the original temporary LiveArea artwork (requires Pillow)."""
from pathlib import Path
from PIL import Image, ImageDraw
root = Path(__file__).resolve().parents[1] / "assets/sce_sys"
live = root / "livearea/contents"
live.mkdir(parents=True, exist_ok=True)
BG = "#101720"
PANEL = "#192430"
ACCENT = "#69d4aa"
LINE = "#344150"
FG = "#edf2f8"
def radio_mark(im, cx, cy, size):
    d = ImageDraw.Draw(im)
    w = max(3, size // 13)
    for i in (1, 2, 3):
        radius = size * i / 7
        d.arc((cx-radius, cy-radius, cx+radius, cy+radius), 208, 332, fill=ACCENT, width=w)
    r = size / 13
    d.ellipse((cx-r, cy-r, cx+r, cy+r), fill=FG)
    d.line((cx,cy+r,cx,cy+size/3), fill=FG,width=w)
def save(im, path):
    indexed = im.quantize(colors=256)
    palette = indexed.getpalette()
    indexed.putpalette(palette + [0] * (768 - len(palette)))
    indexed.save(path, bits=8, optimize=True)
icon=Image.new("RGB",(128,128),BG)
radio_mark(icon,64,68,112)
save(icon,root/"icon0.png")
bg=Image.new("RGB",(840,500),BG)
d=ImageDraw.Draw(bg)
d.rectangle((0,0,839,9),fill=ACCENT)
d.line((40,450,799,450),fill=LINE,width=2)
radio_mark(bg,420,240,290)
save(bg,live/"bg0.png")
gate=Image.new("RGB",(280,158),PANEL)
d=ImageDraw.Draw(gate)
d.rectangle((0,0,279,157),outline=LINE,width=2)
radio_mark(gate,140,85,140)
save(gate,live/"startup.png")

# Same original artwork, amber instead of green, to distinguish the separate
# system-test application from the known-good normal app.
from shutil import copyfile
system = root.parent / "system/sce_sys"
for name in ("icon0.png", "livearea/contents/bg0.png", "livearea/contents/startup.png"):
    target = system / name
    target.parent.mkdir(parents=True, exist_ok=True)
    with Image.open(root / name) as im:
        pal = im.getpalette()
        for i in range(0, len(pal), 3):
            if pal[i:i+3] == [105, 212, 170]:
                pal[i:i+3] = [228, 181, 78]
        im.putpalette(pal)
        im.save(target, bits=8, optimize=True)
copyfile(live / "template.xml", system / "livearea/contents/template.xml")
