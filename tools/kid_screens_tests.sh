#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/kid/screens design/kid build/gen
python3 tools/gen_aa_font.py build/gen/ui_fonts.h --preset inter-tight
python3 tools/pixelart.py build --check
/usr/bin/cc -O1 -ffp-contract=off -fwrapv -w -std=gnu99 -fsanitize=undefined -fno-sanitize=shift -Ibuild/gen -Ifirmware/src -Ifirmware/chordboy tests/kid_screens_test.c -lm -o build/kid-screens-test
UBSAN_OPTIONS=halt_on_error=1 build/kid-screens-test build/kid/screens
python3 - <<'PY'
from PIL import Image,ImageDraw
from pathlib import Path
paths=sorted(Path('build/kid/screens').glob('*.ppm'))
sheet=Image.new('RGB',(6*240,((len(paths)+5)//6)*260),'#0a0a0f');d=ImageDraw.Draw(sheet)
for i,p in enumerate(paths):
 im=Image.open(p);im.save(Path('design/kid')/(p.stem+'.png'));x=i%6*240;y=i//6*260;sheet.paste(im,(x,y));d.text((x+5,y+242),p.stem,fill='white')
sheet.save('design/kid/sheet.png',optimize=True)
for start in range(0,len(paths),12):
 page=Image.new('RGB',(720,1040),'#0a0a0f');d=ImageDraw.Draw(page)
 for j,p in enumerate(paths[start:start+12]):
  x=j%3*240;y=j//3*260;page.paste(Image.open(p),(x,y));d.text((x+5,y+242),p.stem,fill='white')
 page.save(f'design/kid/review-{start//12+1}.png',optimize=True)
PY
