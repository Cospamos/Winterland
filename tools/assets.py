# Картинки для сцены: python tools/assets.py -> assets/*.png и assets/assets.txt (сетка 1920x1080, нужны numpy и pillow)
import os, math, random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageChops

DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets'); os.makedirs(DIR, exist_ok=True)
OW, OH, S = 1920, 1080, 2
W, H, U = OW * S, OH * S, S
rnd = random.Random(2027)
meta = []

def lerp(a, b, t): return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))
def lerp_i(a, b, t): return tuple(int(v) for v in lerp(a, b, t))
def noise1(n, cells, seed):
    r = np.random.default_rng(seed); p = r.random(cells + 2)
    x = np.linspace(0, cells, n, endpoint=False); i = x.astype(int); f = x - i; f = f * f * (3 - 2 * f)
    return p[i] * (1 - f) + p[i + 1] * f
def ridge(seed, cells, octaves=5):
    y = np.zeros(W); a = 1; t = 0
    for o in range(octaves):
        y += a * noise1(W, cells * 2 ** o, seed + o); t += a; a *= .5
    return y / t
def canvas(): return Image.new('RGBA', (W, H), (0, 0, 0, 0))
def save(name, im):
    b = im.getbbox(); b = [max(0, b[0] // S * S - 2 * S), max(0, b[1] // S * S - 2 * S), min(W, -(-b[2] // S) * S + 2 * S), min(H, -(-b[3] // S) * S + 2 * S)]
    im = im.crop(b); im = im.resize((im.width // S, im.height // S), Image.LANCZOS); im.save(os.path.join(DIR, name + '.png'))
    meta.append(f'S {name} {b[0] / S:g} {b[1] / S:g} {im.width} {im.height}')
def small(name, w, h, draw):                 # отдельная картинка w x h, рисуется с запасом резкости
    k = 8; im = Image.new('RGBA', (w * k, h * k), (0, 0, 0, 0)); draw(ImageDraw.Draw(im), k)
    im.resize((w * 2, h * 2), Image.LANCZOS).save(os.path.join(DIR, name + '.png')); meta.append(f'S {name} 0 0 {w} {h}')

# --- горы (дымка у подножия вмешана в цвет)
im = canvas(); xs = np.arange(0, W, 2)
for seed, base, amp, c, snow in [(3, .58, .22, (38, 70, 84), (122, 156, 166)), (21, .64, .17, (24, 52, 62), (92, 126, 134))]:
    r = ridge(seed, 5, 7); y = (base - amp * (r - .35)) * H
    m = Image.new('L', (W, H)); ImageDraw.Draw(m).polygon([(int(x), y[x]) for x in xs] + [(W, H), (0, H)], fill=255)
    im.paste(c + (255,), (0, 0), m)
    jag = noise1(W, 260, seed + 40) * 46 * U + 12 * U; high = np.clip((base * H - y) / (amp * H) * 2.2, 0, 1.6)
    sn = Image.new('L', (W, H)); ImageDraw.Draw(sn).polygon([(int(x), y[x]) for x in xs] + [(int(x), y[x] + jag[x] * high[x]) for x in xs[::-1]], fill=255)
    im.paste(snow + (255,), (0, 0), ImageChops.multiply(sn, m))
a = np.asarray(im).astype(float).copy(); fog = (np.exp(-((np.arange(H) / H - .70) / .06) ** 2) * 90)[:, None, None] * np.array([.75, .8, .7])
a[:, :, :3] = 255 - (255 - a[:, :, :3]) * (255 - fog) / 255
a[int(H * .80):] = 0; save('mount', Image.fromarray(a.clip(0, 255).astype('uint8'), 'RGBA'))

def fir(im, x, y, h, body, snow, seed, wide=1., sk=1., deep=1.):
    """Ель ярусами: каждый ярус - расклешённая юбка с плавными свисающими лапами, по краю лежит снег. sk - сколько снега (0..1), deep - глубина лап"""
    far = h < 130 * U; K = 1 if far else 2; r = random.Random(seed); q = h * K                     # рисуется крупнее и ужимается
    w2 = int(q * .36 * wide); X = w2; T = q * .03; loc = Image.new('RGBA', (w2 * 2, int(q * 1.06)), (0, 0, 0, 0)); d = ImageDraw.Draw(loc); px = q / 1280
    mix = lambda c, t: lerp_i(body, c, t); dark = mix((0, 8, 16), .55); lite = mix((150, 206, 150), .34)
    d.polygon([(X - q * .012, T + q * .6), (X + q * .012, T + q * .6), (X + q * .024, T + q), (X - q * .024, T + q)], fill=lerp_i(body, (62, 40, 28), .7))
    n = 6 if far else max(7, min(9, int(h / (90 * U)) + 4)); hs = [((i + 1) / n) ** 1.05 for i in range(n)]
    for i in range(n - 1, -1, -1):                        # снизу вверх: верхний ярус лежит на нижнем
        t = hs[i]; prev = hs[i - 1] if i else 0; hub = T + q * .92 * (prev * .80 if i else 0); rim = T + q * .92 * (t - .035); hh = rim - hub; hw = q * .245 * wide * (.10 + .90 * t) * r.uniform(.95, 1.05); step = q * .92 * (t - prev); dep = step * .34 * deep / hh; tilt = r.uniform(-.02, .02)
        nl = 3 if i == 0 else 4 if far or i < 3 else 5 if i < n * .6 else 6; cut = [-1.]
        for a in range(nl): cut.append(cut[-1] + r.uniform(.85, 1.15))
        cut = [-1 + 2 * (c + 1) / (cut[-1] + 1) for c in cut]; amp = [r.uniform(.85, 1.15) for _ in range(nl)]
        def lobe(u):                                      # лапы: плавные, чуть заострённые книзу
            for a in range(nl):
                if u <= cut[a + 1] or a == nl - 1: w = (u - cut[a]) / (cut[a + 1] - cut[a]); return amp[a] * (1 - abs(2 * w - 1) ** 1.45), a, w
        def at(u, v, dy=0): return (X + u * hw * (.10 if i else .02) + u * hw * (.90 if i else .98) * max(0, v) ** 1.30 * (1 + tilt * u), hub + hh * v + step * .34 * (.5 + .5 * deep) * math.sqrt(max(0, 1 - u * u)) * min(1, v) + dy)
        us = [-1 + 2 * a / 96 for a in range(97)]
        def skirt(k, dy, col): d.polygon([at(-1, v / 12, dy) for v in range(13)] + [at(u, 1 + dep * lobe(u)[0] * k, dy) for u in us] + [at(1, v / 12, dy) for v in range(12, -1, -1)], fill=col)
        base = lerp_i(dark, body, .80 + .20 * t)
        if i < n - 1: skirt(1.05, step * .16, lerp_i(dark, (0, 0, 0), .12))         # тень на нижнем ярусе
        skirt(1.10, step * .05, lerp_i(dark, base, .25)); skirt(1, 0, base)
        for a in range(nl):                               # объём каждой лапы: свет слева сверху
            c0, c1 = cut[a], cut[a + 1]; mid = (c0 + c1) / 2; g = .85 - .55 * (mid + 1) / 2
            for kk, cc in ((.80, .22), (.50, .46)) if not far else ((.70, .25),):
                hw_ = (c1 - c0) / 2 * kk; um = mid - (c1 - c0) * .06; v0 = .50; v1 = 1 + dep * amp[a] * .80; L = []; R = []
                for b in range(13): z = b / 12; e = math.sin(math.pi * min(1, z * .90 + .04)) ** .8 * hw_; v = v0 + (v1 - v0) * z; L.append(at(um - e, v)); R.append(at(um + e, v))
                d.polygon(L + R[::-1], fill=lerp_i(base, lite, cc * g * 1.5))
        if not far:
            for _ in range(int(hw / (7 * px))):           # хвоя короткими мягкими штрихами
                u = r.uniform(-.93, .93); v = r.uniform(.45, .98); l = r.uniform(.05, .10); d.line([at(u, v), at(u + .012 * u, v + l)], fill=lerp_i(base, lite if r.random() < .65 else dark, r.uniform(.25, .60)), width=max(2, int(4 * px)))
        if snow:
            pick = [r.random() < .42 + .60 * sk for _ in range(nl)]; pick[0] = pick[-1] = True; th_ = (.26 + .16 * sk) * step / hh; gap = step * .10 / hh; sh = lerp_i(snow, (64, 104, 146), .48); hi = lerp_i(snow, (255, 255, 255), .55)
            runs = []; a = 0
            while a < nl:                                 # соседние лапы - одна общая подушка
                b = a
                while b < nl and pick[b]: b += 1
                if b > a: runs.append((cut[a] + (.0 if a == 0 else .03), cut[b] - (.0 if b == nl else .03))); a = b
                else: a += 1
            for u0, u1 in runs:
                sd = r.uniform(0, 6)
                def pillow(k, lift, low, col):
                    up, dn = [], []; m = max(16, int(40 * (u1 - u0)))
                    for b in range(m + 1):
                        z = b / m; ed = min(1, min(z, 1 - z) * (u1 - u0) / .16); e = math.sqrt(max(0, 1 - (1 - ed) ** 2)); u = u0 + (u1 - u0) * z; lb = lobe(u)[0]; c = 1 + dep * lb * .62 - gap; top = 1 + dep * lb * .16 - gap - th_ * (1 + .16 * math.sin(u * 9 + sd) + .10 * math.sin(u * 21 + sd)); mid = c - (c - top) * .45
                        dy = -lift * th_ * hh; up.append(at(u, mid + (top - mid) * e * k, dy)); dn.append(at(u, mid + (c - mid) * e * low, dy))
                    d.polygon(up + dn[::-1], fill=col)
                pillow(1, -.20, 1.05, sh); pillow(1, 0, .90, snow)
                if not far: pillow(.86, .10, -.10, hi)
    if K > 1: loc = loc.resize((loc.width // K, loc.height // K), Image.LANCZOS)
    x0 = int(x - loc.width / 2); y0 = int(y - h - T / K); cx = max(0, -x0); cy = max(0, -y0); loc = loc.crop((cx, cy, min(loc.width, W - x0), min(loc.height, H - y0)))
    if loc.width > 0 and loc.height > 0: im.alpha_composite(loc, (x0 + cx, y0 + cy))
def hill(im, base, amp, seed, top, bot, cells=3):
    r = ridge(seed, cells, 2); y = (base - amp * (r - .5)) * H
    m = Image.new('L', (W, H)); ImageDraw.Draw(m).polygon([(int(x), y[x]) for x in xs] + [(W, H), (0, H)], fill=255)
    t = np.clip((np.arange(H) / H - base) / (1 - base), 0, 1)[:, None]
    g = np.array(top) * (1 - t) + np.array(bot) * t
    im.paste(Image.fromarray(np.repeat(g[:, None, :], W, 1).astype('uint8')).convert('RGBA'), (0, 0), m); return y

# --- лес и два дальних холма
im = canvas(); d = ImageDraw.Draw(im)
for i in range(150):
    x = rnd.random() * W; h = rnd.uniform(60, 120) * U
    fir(im, x, H * .725 + rnd.uniform(-8, 14) * U, h, (18, 50, 54), None, i)
h1 = hill(im, .725, .05, 201, (126, 160, 170), (70, 104, 122)); d = ImageDraw.Draw(im)
for i in range(46):
    x = rnd.choice([rnd.uniform(0, .30), rnd.uniform(.70, 1)]) * W
    fir(im, x, h1[min(W - 1, int(x))] + rnd.uniform(4, 34) * U, rnd.uniform(120, 210) * U, (15, 48, 46), (132, 166, 174), 500 + i, 1.05, .8)
h2 = hill(im, .80, .04, 230, (158, 184, 190), (84, 114, 134)); save('mid', im)

# --- домики: стёкла прозрачные (за ними ходят люди), снег на крыше живой, его рисует программа
def house(idx, x, w, wall, roofc):
    im = canvas(); d = ImageDraw.Draw(im)
    y = h2[int(x)] + 16 * U; h = w * .52; rh = w * .46; ov = w * .10; th = w * .11; dn = w * .022        # dn - крыша опущена на стены
    cx = x + w * .24
    d.rectangle([cx - w * .05, y - h - rh * .95, cx + w * .05, y - h - rh * .3], fill=(84, 48, 42))
    for i in range(5): d.line([cx - w * .05, y - h - rh * (.88 - i * .11), cx + w * .05, y - h - rh * (.88 - i * .11)], fill=(66, 36, 32), width=2)
    d.rounded_rectangle([cx - w * .065, y - h - rh * 1.02, cx + w * .065, y - h - rh * .90], w * .03, fill=(232, 240, 242))
    d.rectangle([x - w / 2, y - h, x + w / 2, y], fill=wall)
    for i in range(1, 7): d.line([x - w / 2, y - h * i / 7, x + w / 2, y - h * i / 7], fill=lerp_i(wall, (0, 0, 0), .3), width=max(1, int(2 * U)))
    # фронтон доходит до самой крыши: щели нет
    d.polygon([(x - w * .5, y - h + 1), (x - w * .5, y - h - w * .03), (x, y - h - rh - th * .7), (x + w * .5, y - h - w * .03), (x + w * .5, y - h + 1)], fill=lerp_i(wall, (0, 0, 0), .15))
    e0, r0 = y - h + ov * .8 + dn, y - h - rh - th * .3 + dn
    d.polygon([(x - w / 2 - ov, e0), (x, r0), (x + w / 2 + ov, e0), (x + w / 2 + ov, e0 - th * .55), (x, r0 - th * .8), (x - w / 2 - ov, e0 - th * .55)], fill=roofc)
    d.line([(x - w / 2 - ov, e0 - th * .10), (x, r0 - th * .10), (x + w / 2 + ov, e0 - th * .10)], fill=lerp_i(roofc, (255, 220, 180), .22), width=int(th * .2), joint='curve')
    holes = []
    def win(wx, wy, ww, wh):
        d.rectangle([wx - ww / 2 - 3 * U, wy - wh / 2 - 3 * U, wx + ww / 2 + 3 * U, wy + wh / 2 + 3 * U], fill=(70, 40, 30))
        d.rectangle([wx - ww / 2, wy - wh / 2, wx + ww / 2, wy + wh / 2], fill=(0, 0, 0, 0))
        d.line([wx, wy - wh / 2, wx, wy + wh / 2], fill=(120, 70, 40), width=int(3 * U)); d.line([wx - ww / 2, wy, wx + ww / 2, wy], fill=(120, 70, 40), width=int(3 * U))
        d.rounded_rectangle([wx - ww / 2 - 5 * U, wy + wh / 2, wx + ww / 2 + 5 * U, wy + wh / 2 + 6 * U], 3 * U, fill=(236, 243, 245))
    win(x - w * .27, y - h * .52, w * .19, h * .40); win(x + w * .27, y - h * .52, w * .19, h * .40); win(x, y - h - rh * .32, w * .13, w * .13)
    d.rounded_rectangle([x - w * .085, y - h * .74, x + w * .085, y], w * .02, fill=(150, 40, 38))
    wy_ = y - h * .52; q = w * .042; d.ellipse([x - q, wy_ - q, x + q, wy_ + q], outline=(60, 140, 80), width=int(q * .55)); d.ellipse([x - q * .3, wy_ + q * .6, x + q * .3, wy_ + q * 1.2], fill=(240, 60, 60))
    d.ellipse([x + w * .055, y - h * .34, x + w * .07, y - h * .34 + w * .015], fill=(236, 200, 110))
    # гирлянда приколота к нижнему краю крыши и провисает между гвоздиками; огоньки - на проводе
    R_ = w / 2 + ov; roof_y = lambda u: r0 + (e0 - r0) * abs(u); wire = lambda t: (x + (2 * t - 1) * R_ * .97, roof_y((2 * t - 1) * .97) + 1.5 * U + 6 * U * abs(math.sin(math.pi * 6 * t)))
    d.line([wire(i / 144) for i in range(145)], fill=(34, 70, 52), width=int(1.6 * U), joint='curve')
    save(f'house{idx}', im); meta.append(f'H {x / S:g} {y / S:g} {w / S:g} {dn / S:g}')
    cols = [(255, 80, 70), (255, 205, 80), (90, 220, 130), (90, 170, 255)]
    for i in range(13):
        lx, ly = wire(i / 12); c = cols[i % 4]; meta.append(f'L {idx} {lx / S:g} {ly / S + 1.5:g} 3.6 {c[0]} {c[1]} {c[2]}')
for i, (x, w, wall, roof) in enumerate([(.085, 190, (104, 62, 42), (70, 40, 34)), (.225, 230, (122, 74, 46), (74, 42, 34)), (.735, 236, (110, 66, 44), (70, 40, 34)), (.885, 200, (128, 80, 50), (74, 42, 34))]):
    house(i, x * W, w * U, wall, roof)

# --- ближний холм с тенью ёлки
im = canvas(); h3 = hill(im, .885, .03, 260, (196, 214, 218), (96, 126, 148), 2)
tx, ty, th = W * .48, H * .925, 640 * U
sh = Image.new('L', (W // 4, H // 4)); ImageDraw.Draw(sh).ellipse([(tx - th * .30) / 4, (ty - 22 * U) / 4, (tx + th * .30) / 4, (ty + 26 * U) / 4], fill=150)
al = im.getchannel('A'); im.paste((52, 78, 98, 255), (0, 0), sh.filter(ImageFilter.GaussianBlur(10 * U / 4)).resize((W, H), Image.BICUBIC)); im.putalpha(al); save('front', im)

# --- главная ёлка (огоньки отдельно)
im = canvas(); d = ImageDraw.Draw(im)
fir(im, tx, ty, th, (22, 88, 58), (204, 222, 226), 77, 1.24, .30); d = ImageDraw.Draw(im)
# украшения кладутся по настоящему контуру ёлки: ширина - по её маске, лишнее за краем обрезается
mask = im.getchannel('A').point(lambda v: 255 if v > 200 else 0); ma = np.asarray(mask) > 0
row = np.array([max(tx - a.argmax(), len(a) - a[::-1].argmax() - tx) if a.any() else 0 for a in ma])
def half(y): y = int(y); return float(row[max(0, y - 14 * U):y + 14 * U].max())
def inside(x, y, r): return all(ma[min(H - 1, int(y + r * math.sin(a))), int(x + r * math.cos(a))] for a in np.linspace(0, 2 * math.pi, 12, endpoint=False))
cols = [(255, 70, 64), (255, 204, 84), (80, 190, 255), (255, 120, 200), (110, 235, 140)]
gar = Image.new('RGBA', (W, H), (0, 0, 0, 0)); gd = ImageDraw.Draw(gar); bulbs = []
for g in range(7):
    y0 = ty - th + th * (.14 + .115 * g); slope = 26 * U + half(y0) * .16
    ya, yb = (y0, y0 + slope) if g % 2 else (y0 + slope, y0); xa, xb = tx - half(ya) - 2 * U, tx + half(yb) + 2 * U
    pts = [(xa + (xb - xa) * t, ya + (yb - ya) * t + math.sin(t * math.pi) * (xb - xa) * .10) for t in np.linspace(0, 1, 160)]
    gd.line(pts, fill=(214, 164, 62), width=int(3 * U)); ok = [p for p in pts if inside(p[0], p[1], 7 * U)]; n = 4 + g * 2
    for i in range(n):
        p = ok[int((i + .5) / n * (len(ok) - 1))]; c = cols[(i + g) % 5]; bulbs.append(p); meta.append(f'L 9 {p[0] / S:g} {p[1] / S:g} 5.5 {c[0]} {c[1]} {c[2]}')
gar.putalpha(ImageChops.multiply(gar.getchannel('A'), im.getchannel('A'))); im.alpha_composite(gar); d = ImageDraw.Draw(im)
rb = random.Random(9); put = []
for i in range(400):
    t = rb.uniform(.13, .90) ** .75; y = ty - th + th * .92 * t; x = tx + rb.uniform(-.80, .80) * half(y); r = rb.uniform(9, 14) * U
    if t > .93 or any((x - a_) ** 2 + (y - b_) ** 2 < (46 * U) ** 2 for a_, b_ in put) or not inside(x, y, r * 1.1) or any((x - a_) ** 2 + (y - b_) ** 2 < (17 * U) ** 2 for a_, b_ in bulbs): continue
    put.append((x, y)); c = rb.choice([(206, 38, 44), (222, 168, 52), (206, 38, 44), (196, 208, 214), (44, 110, 170)])
    d.ellipse([x - r, y - r, x + r, y + r], fill=lerp_i(c, (0, 0, 0), .25)); d.ellipse([x - r * .92, y - r * .95, x + r * .75, y + r * .72], fill=c)
    d.ellipse([x - r * .5, y - r * .6, x - r * .05, y - r * .15], fill=lerp_i(c, (255, 255, 255), .75)); d.rectangle([x - r * .2, y - r * 1.2, x + r * .2, y - r * .9], fill=(240, 206, 110))
save('tree', im); meta.append(f'T {tx / S:g} {ty / S:g} {th / S:g}')

# --- подарки: коробка и крышка с бантом отдельно
for i, (gx, gw, gh, c, rib) in enumerate([(-.20, 84, 62, (190, 36, 42), (250, 214, 110)), (-.115, 62, 86, (30, 104, 72), (240, 240, 235)), (.10, 96, 58, (222, 170, 60), (180, 34, 40)), (.195, 66, 74, (44, 92, 150), (250, 214, 110)), (-.03, 58, 44, (236, 236, 228), (190, 36, 42))]):
    x = tx + gx * th; w = gw * U; h = gh * U; y = ty + 26 * U
    im = canvas(); d = ImageDraw.Draw(im)
    d.rounded_rectangle([x - w / 2, y - h, x + w / 2, y], 4 * U, fill=c); d.rectangle([x + w * .28, y - h, x + w / 2, y - 2 * U], fill=lerp_i(c, (0, 0, 0), .16)); d.rectangle([x - 6 * U, y - h, x + 6 * U, y], fill=rib)
    d.rectangle([x - w / 2, y - h, x + w / 2, y - h + 3 * U], fill=lerp_i(c, (0, 0, 0), .35)); save(f'box{i}', im)
    im = canvas(); d = ImageDraw.Draw(im)
    d.rectangle([x - w / 2 - 4 * U, y - h - 4 * U, x + w / 2 + 4 * U, y - h + 11 * U], fill=lerp_i(c, (255, 255, 255), .12)); d.rectangle([x - 6 * U, y - h - 4 * U, x + 6 * U, y - h + 11 * U], fill=rib)
    for s_ in (-1, 1): d.ellipse([x + s_ * 13 * U - 13 * U, y - h - 21 * U, x + s_ * 13 * U + 13 * U, y - h - 3 * U], outline=rib, width=int(6 * U))
    d.ellipse([x - 6 * U, y - h - 14 * U, x + 6 * U, y - h - 2 * U], fill=rib); save(f'lid{i}', im)
    meta.append(f'G {x / S:g} {y / S:g} {gw} {gh}')

# --- передние ели
for i, (x, h) in enumerate([(-.005, 520), (.022, 260), (.965, 380), (1.01, 580), (.90, 220)]):
    im = canvas(); fir(im, x * W, H * 1.0 + 6 * U, h * U, (22, 76, 68), (184, 210, 218), 900 + i, 1.12, 1.15, 1.75); save(f'pine{i}', im); meta.append(f'P {x * OW:g} {OH + 6} {h}')

# --- игрушки 48x48 и белочка
def E(d, k, x, y, rx, ry, c): d.ellipse([(x - rx) * k, (y - ry) * k, (x + rx) * k, (y + ry) * k], fill=c)
def R(d, k, x0, y0, x1, y1, r, c): d.rounded_rectangle([x0 * k, y0 * k, x1 * k, y1 * k], r * k, fill=c)
def P(d, k, pts, c): d.polygon([(x * k, y * k) for x, y in pts], fill=c)
def teddy(d, k):
    b, l, dk = (164, 104, 60), (222, 176, 124), (60, 36, 26)
    for s in (-1, 1): E(d, k, 24 + s * 9, 7, 5, 5, b); E(d, k, 24 + s * 9, 7, 2.6, 2.6, l); E(d, k, 24 + s * 13, 27, 4.5, 6.5, b); E(d, k, 24 + s * 9, 42, 6.5, 5.5, b); E(d, k, 24 + s * 9, 42.5, 3.4, 3.2, l)
    E(d, k, 24, 32, 12.5, 12, b); E(d, k, 24, 33, 7.5, 7.5, l); E(d, k, 24, 13.5, 12, 11, b); E(d, k, 24, 17, 5.6, 4.4, l); E(d, k, 24, 15, 2.2, 1.6, dk)
    for s in (-1, 1): E(d, k, 24 + s * 5, 11, 1.5, 1.7, dk)
    P(d, k, [(24, 24), (16, 20.5), (16, 27.5)], (206, 40, 46)); P(d, k, [(24, 24), (32, 20.5), (32, 27.5)], (206, 40, 46)); E(d, k, 24, 24, 2, 2, (240, 90, 90))
def car(d, k):
    P(d, k, [(12, 27), (17, 16), (33, 16), (39, 27)], (206, 44, 44)); P(d, k, [(16, 26), (19.5, 18.5), (24, 18.5), (24, 26)], (176, 220, 240)); P(d, k, [(26, 26), (26, 18.5), (31.5, 18.5), (35, 26)], (176, 220, 240))
    R(d, k, 3, 25, 45, 38, 5, (226, 58, 54)); R(d, k, 3, 33, 45, 38, 2, (180, 36, 40)); E(d, k, 43, 29.5, 2, 2.4, (255, 226, 130))
    for x in (13, 35): E(d, k, x, 39, 6.2, 6.2, (36, 38, 44)); E(d, k, x, 39, 3, 3, (206, 212, 218))
def duck(d, k):
    y, o = (250, 206, 66), (240, 136, 40)
    P(d, k, [(4, 24), (14, 27), (12, 36)], y); E(d, k, 22, 34, 17, 11.5, y); E(d, k, 32, 17, 10.5, 10.5, y); P(d, k, [(40, 14), (47.5, 18), (40, 22)], o); E(d, k, 35, 14, 1.9, 2.3, (34, 34, 38)); E(d, k, 35.6, 13.2, .7, .8, (255, 255, 255)); E(d, k, 19, 33, 9, 5.5, (232, 176, 44))
def rocket(d, k):
    P(d, k, [(17, 30), (8, 41), (18, 39)], (206, 44, 44)); P(d, k, [(31, 30), (40, 41), (30, 39)], (206, 44, 44)); P(d, k, [(20, 39), (24, 48), (28, 39)], (255, 176, 60))
    E(d, k, 24, 23, 9, 21, (232, 238, 242)); P(d, k, [(17, 10), (24, 1.5), (31, 10)], (206, 44, 44)); E(d, k, 24, 18, 4.6, 4.6, (44, 92, 150)); E(d, k, 24, 18, 3, 3, (150, 214, 246)); R(d, k, 18, 36, 30, 40, 1.5, (120, 130, 140))
def robot(d, k):
    g, b = (150, 168, 184), (84, 104, 124)
    R(d, k, 23, 1, 25, 7, 1, b); E(d, k, 24, 2.6, 2.4, 2.4, (240, 70, 70)); R(d, k, 13, 6, 35, 21, 4, g); R(d, k, 16, 10, 32, 17, 3, (30, 40, 52)); E(d, k, 20, 13.5, 2, 2, (90, 230, 240)); E(d, k, 28, 13.5, 2, 2, (90, 230, 240))
    R(d, k, 11, 22, 37, 39, 4, g); R(d, k, 5, 23, 10, 36, 2.5, b); R(d, k, 38, 23, 43, 36, 2.5, b); R(d, k, 14, 39, 21, 47, 2, b); R(d, k, 27, 39, 34, 47, 2, b)
    for i, c in enumerate([(240, 80, 70), (250, 206, 80), (96, 214, 120)]): E(d, k, 18 + i * 6, 30, 2, 2, c)
def ball(d, k):
    E(d, k, 24, 27, 20, 20, (224, 56, 60)); P(d, k, [(5.5, 20), (42.5, 20), (44, 27), (42.5, 34), (5.5, 34), (4, 27)], (244, 244, 240)); P(d, k, [(4.6, 24), (43.4, 24), (43.4, 30), (4.6, 30)], (52, 120, 190)); E(d, k, 17, 14.5, 5, 3, (255, 190, 186))
def train(d, k):
    g, r = (40, 124, 84), (206, 48, 48)
    R(d, k, 27, 10, 43, 34, 2, r); R(d, k, 25, 7, 45, 12, 2, (120, 30, 36)); R(d, k, 31, 15, 40, 23, 1.5, (176, 220, 240)); R(d, k, 5, 19, 30, 34, 5, g); R(d, k, 9, 8, 15, 21, 1.5, (40, 44, 50)); R(d, k, 7, 6, 17, 10, 1.5, (240, 200, 90)); R(d, k, 3, 33, 45, 38, 2, (40, 44, 50))
    for x, q in ((11, 5), (23, 5), (37, 7)): E(d, k, x, 46 - q, q, q, (240, 200, 90)); E(d, k, x, 46 - q, q * .5, q * .5, (120, 30, 36))
def doll(d, k):                              # щелкунчик
    R(d, k, 17, 1, 31, 12, 2, (36, 40, 48)); R(d, k, 15, 10, 33, 13, 1, (240, 200, 90)); R(d, k, 17, 12, 31, 24, 4, (246, 212, 180)); E(d, k, 21, 17, 1.2, 1.4, (40, 40, 46)); E(d, k, 27, 17, 1.2, 1.4, (40, 40, 46)); P(d, k, [(19, 20), (29, 20), (24, 27)], (240, 240, 236))
    R(d, k, 15, 24, 33, 38, 2, (206, 40, 46)); R(d, k, 10, 24, 15, 37, 2, (180, 32, 40)); R(d, k, 33, 24, 38, 37, 2, (180, 32, 40)); R(d, k, 23, 24, 25, 38, 0, (240, 200, 90)); R(d, k, 17, 38, 23, 47, 1, (44, 84, 150)); R(d, k, 25, 38, 31, 47, 1, (44, 84, 150))
for i, f in enumerate([teddy, car, duck, rocket, robot, ball, train, doll]): small(f'toy{i}', 48, 48, f)
def sq_body(d, k):                           # смотрит вправо, 44x56
    b, l, dk = (190, 98, 44), (246, 214, 176), (44, 28, 24)
    P(d, k, [(20, 12), (21, 1), (27, 9)], b); P(d, k, [(28, 9), (32, 0), (34, 11)], b); E(d, k, 20, 42, 12.5, 14, b); E(d, k, 24, 42, 7, 11, l); E(d, k, 27, 17, 11.5, 10, b); E(d, k, 32, 20.5, 6.5, 5, l); E(d, k, 38, 18.5, 1.8, 1.5, dk)
    E(d, k, 28.6, 15, 2.2, 2.6, dk); E(d, k, 29.4, 14, .8, .9, (255, 255, 255)); E(d, k, 30, 35, 6.5, 2.8, b); E(d, k, 38, 34, 4.2, 4.8, (150, 92, 44)); P(d, k, [(33.4, 32), (42.6, 32), (41, 28.5), (35, 28.5)], (96, 58, 34)); E(d, k, 28, 53, 7.5, 2.8, b)
def sq_tail(d, k):                           # корень внизу справа, 30x50
    b, l = (176, 86, 38), (222, 140, 78)
    E(d, k, 14, 16, 12, 14, b); E(d, k, 16, 32, 11, 15, b); E(d, k, 22, 42, 7, 7, b); E(d, k, 13, 14, 7, 9, l); E(d, k, 15, 29, 5, 11, l)
small('sqbody', 44, 56, sq_body); small('sqtail', 30, 50, sq_tail)
def tuft(d, k):                              # пучок хвои перед белкой 72x30
    for i in range(9):
        x = 6 + i * 7.5; top = 7 - 5 * math.sin(i / 8 * math.pi) + (i % 2) * 3; P(d, k, [(x - 8, 30), (x, top), (x + 8, 30)], (20, 74 + (i % 3) * 7, 52))
        if i % 2: P(d, k, [(x - 2.4, top + 6), (x, top - 1), (x + 2.4, top + 6)], (206, 224, 226))
small('tuft', 72, 30, tuft)
for name, y in (('h1', h1), ('h2', h2), ('h3', h3)): meta.append('Y ' + name + ' ' + ' '.join(f'{y[min(W - 1, i * 8 * S)] / S:.1f}' for i in range(241)))
open(os.path.join(DIR, 'assets.txt'), 'w').write('\n'.join(meta) + '\n')
