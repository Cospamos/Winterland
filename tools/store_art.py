# Draws the package icons into ../src/store/images from ../src/common/logo.png
from pathlib import Path
from PIL import Image
R = Path(__file__).resolve().parent.parent; logo = Image.open(R / 'src/common/logo.png').convert('RGBA'); logo = logo.crop(logo.getbbox()); out = R / 'src/store/images'
def put(name, w, h, part):
    im = Image.new('RGBA', (w, h)); k = min(w, h) * part / max(logo.size); p = logo.resize((max(1, round(logo.width * k)), max(1, round(logo.height * k))), Image.LANCZOS); im.alpha_composite(p, ((w - p.width) // 2, (h - p.height) // 2)); im.save(out / f'{name}.png', optimize=True)
for s in (100, 125, 150, 200, 400):
    k = s / 100; put(f'Square44x44Logo.scale-{s}', round(44 * k), round(44 * k), 1); put(f'StoreLogo.scale-{s}', round(50 * k), round(50 * k), 1)
    if s < 400: put(f'Square150x150Logo.scale-{s}', round(150 * k), round(150 * k), .66); put(f'Wide310x150Logo.scale-{s}', round(310 * k), round(150 * k), .7)
for s in (16, 20, 24, 32, 40, 48, 64, 256):
    for v in ('', '_altform-unplated', '_altform-lightunplated'): put(f'Square44x44Logo.targetsize-{s}{v}', s, s, 1)
