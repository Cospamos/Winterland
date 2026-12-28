# Draws the README pictures into ../docs: animated header, garland, download button, footer.
# usage: readme_art.py <night scene 1920x1080>   (WinterlandScene.exe --shot file.png 18 25)
import base64, io, math, random, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT = Path(__file__).resolve().parent.parent / 'docs'; F = 'C:/Windows/Fonts/'; rnd = random.Random(7)
BULBS = ['#ff544c', '#ffd166', '#60dc8c', '#62b4ff', '#ff82cd']

def uri(img, kind, **k):
    b = io.BytesIO(); img.save(b, kind, **k); return f'data:image/{kind.lower()};base64,' + base64.b64encode(b.getvalue()).decode()

def garland(w, n, sag=44, top=3):
    step = w / n; d = f'M0,{top}' + ''.join(f' Q{(i + .5) * step:.1f},{sag} {(i + 1) * step:.1f},{top}' for i in range(n)); s = f'<path d="{d}" fill="none" stroke="#3f8a6b" stroke-width="2.6"/>'; k = 0
    for i in range(n):
        for t in (.16, .39, .61, .84):
            x = (i + t) * step; y = (1 - t) ** 2 * top + 2 * t * (1 - t) * sag + t * t * top; c = BULBS[k % 5]; dur = 2.2 + .7 * (k % 3)
            s += (f'<g><circle cx="{x:.1f}" cy="{y + 8:.1f}" r="15" fill="{c}" opacity=".28"/><rect x="{x - 2.5:.1f}" y="{y - 1:.1f}" width="5" height="5" fill="#3f8a6b"/><ellipse cx="{x:.1f}" cy="{y + 9:.1f}" rx="5" ry="6.8" fill="{c}"/>'
                  f'<ellipse cx="{x - 1.4:.1f}" cy="{y + 6.6:.1f}" rx="1.5" ry="2.2" fill="#fff" opacity=".7"/><animate attributeName="opacity" values="1;.35;1" dur="{dur}s" begin="-{.45 * k:.2f}s" repeatCount="indefinite"/></g>'); k += 1
    return s

def snow(w, h, n):
    s = ''
    for _ in range(n):
        r = rnd.uniform(1.2, 3.8); x = rnd.uniform(0, w); d = 17 - r * 2.4 + rnd.uniform(0, 4); q = rnd.uniform(8, 26)
        s += (f'<circle r="{r:.1f}" cx="{x:.0f}" cy="-8" fill="#fff" opacity="{rnd.uniform(.35, .9):.2f}"><animate attributeName="cy" values="-8;{h + 8}" dur="{d:.1f}s" begin="-{rnd.uniform(0, d):.1f}s" repeatCount="indefinite"/>'
              f'<animate attributeName="cx" values="{x - q:.0f};{x + q:.0f};{x - q:.0f}" dur="{rnd.uniform(5, 9):.1f}s" repeatCount="indefinite"/></circle>')
    return s

def svg(name, w, h, body, defs='', label=''):
    (OUT / name).write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" aria-label="{label}"><defs>{defs}</defs>{body}</svg>', encoding='utf-8', newline='\n')

def title(sub):
    img = Image.new('RGBA', (1240, 520)); d = ImageDraw.Draw(img); big = ImageFont.truetype(F + 'segoeprb.ttf', 168); small = ImageFont.truetype(F + 'seguisb.ttf', 45)
    def put(dr, c1, c2): dr.text((30, 0), 'Winterland', font=big, fill=c1); [dr.text((40, 270 + 62 * i), t, font=small, fill=c2) for i, t in enumerate(sub)]
    sh = Image.new('RGBA', img.size); put(ImageDraw.Draw(sh), (6, 18, 38, 255), (6, 18, 38, 255)); sh = sh.filter(ImageFilter.GaussianBlur(12)); img = Image.alpha_composite(img, sh); img = Image.alpha_composite(img, sh); put(ImageDraw.Draw(img), (255, 255, 255, 255), (255, 214, 120, 255)); return img.crop(img.getbbox())

def header(name, scene, sub):
    W, H = 1280, 580; pic = scene.crop((0, 130, 1920, 1000)).resize((W, H), Image.LANCZOS); t = title(sub); tw = 520; th = round(t.height * tw / t.width)
    body = f'<g clip-path="url(#r)"><image href="{uri(pic, "JPEG", quality=86)}" width="{W}" height="{H}"/><image href="{uri(t, "PNG", optimize=True)}" x="44" y="66" width="{tw}" height="{th}"/>{snow(W, H, 70)}{garland(W, 10)}</g>'
    svg(name, W, H, body, f'<clipPath id="r"><rect width="{W}" height="{H}" rx="26"/></clipPath>', 'Winterland - ' + ' '.join(sub))

def button(name, text):
    f = ImageFont.truetype(F + 'segoeuib.ttf', 60); w = f.getlength(text); im = Image.new('RGBA', (int(w) + 8, 90)); ImageDraw.Draw(im).text((2, 0), text, font=f, fill='white'); tw = im.width / 2.5; W = round(tw + 96); cap = 'M2,17 C0,8 6,1 18,1 C70,-1 230,-1 282,1 C294,1 300,8 298,17 C297,22 293,21 290,16 C286,11 278,11 272,15 C262,21 250,17 240,12 C224,8 206,9 194,14 C182,19 170,16 158,11 C142,7 124,8 112,14 C100,20 88,17 76,11 C62,7 46,10 36,15 C28,19 18,13 12,14 C7,15 3,22 2,17 Z'
    body = f'<rect x="2" y="6" width="{W - 4}" height="68" rx="19" fill="url(#g)" stroke="#ffd9d0" stroke-opacity=".5"/><path d="{cap}" fill="#f4fafe" stroke="#c3d8e6" stroke-width=".8" transform="scale({W / 300:.3f},1.15)"/><path d="M34,36 v16 m-7,-7 l7,7 l7,-7 M25,58 h18" fill="none" stroke="#fff" stroke-width="3.6" stroke-linecap="round" stroke-linejoin="round"/><image href="{uri(im, "PNG", optimize=True)}" x="60" y="30" width="{tw:.0f}" height="36"/>'
    svg(name, W, 78, body, '<linearGradient id="g" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#e8433f"/><stop offset="1" stop-color="#a81e2c"/></linearGradient>', text)

def footer():
    W, H = 1280, 150
    body = (f'<g clip-path="url(#r)"><rect width="{W}" height="{H}" fill="url(#g)"/>{snow(W, H, 34)}<path d="M0,112 C160,76 300,96 460,108 C640,122 760,80 930,92 C1080,102 1180,124 {W},106 V{H} H0 Z" fill="#c9dfea" opacity=".6"/>'
            f'<path d="M0,128 C190,138 330,104 520,116 C720,130 860,132 1010,114 C1130,102 1210,112 {W},124 V{H} H0 Z" fill="#f1f8fc"/>{garland(W, 10)}</g>')
    svg('footer.svg', W, H, body, f'<clipPath id="r"><rect width="{W}" height="{H}" rx="26"/></clipPath><linearGradient id="g" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#0b1b33"/><stop offset="1" stop-color="#1d5c66"/></linearGradient>', 'snow')

scene = Image.open(sys.argv[1]).convert('RGB'); OUT.mkdir(exist_ok=True)
header('header.svg', scene, ['A living winter', 'on your Windows desktop']); header('header.ru.svg', scene, ['Живая зима', 'на рабочем столе Windows'])
button('download.svg', 'Download for Windows'); button('download.ru.svg', 'Скачать для Windows'); svg('garland.svg', 1280, 40, garland(1280, 10, 38)); footer()
