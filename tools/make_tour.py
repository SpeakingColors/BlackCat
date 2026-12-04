#!/usr/bin/env python3
"""Builds the visual tour data of the manual from the approved mockup and a render of the real window.
Usage: python3 tools/make_tour.py <real-window.png>   (render with: BlackCatRender out.png)
Writes docs/screenshot.png, docs/tour/window.png (numbered badges), docs/tour/{tube,mid,eq}.png and docs/tour/controls.json.
Needs: node (reads the mockup's control table), Pillow."""
import json, re, subprocess, sys
from PIL import Image, ImageDraw, ImageFont
shot = sys.argv[1]
src = open('docs/mockup/index.html', encoding='utf-8').read()
lay = json.load(open('docs/layout.json'))
def block(name):
    return re.search(r'\nvar %s=(\{.*?\n\}|\[.*?\n?\]);' % name, src, re.S).group(1)
js = "var DEF=%s;var KN=%s;var SG=%s;var FACT=%s;console.log(JSON.stringify({DEF:DEF,KN:KN,SG:SG,FACT:FACT}));" % tuple(block(n) for n in ['DEF', 'KN', 'SG', 'FACT'])
open('/tmp/tour_x.js', 'w').write(js)
d = json.loads(subprocess.run(['node', '/tmp/tour_x.js'], capture_output=True, text=True, check=True).stdout)
KN, SG, DEF = d['KN'], d['SG'], d['DEF']
band = {'g': dict(label='GAIN', dec=1, unit=' dB'), 'f': dict(label='FREQ', min=20, max=20000, dec=0, unit=' Hz'), 'q': dict(label='Q', min=0.3, max=3, dec=2, unit='')}
tips = {'bg': 'Boost of this band, passed through the tube stage', 'cg': 'Cut of this band, clean solid state',
        'f': 'Centre frequency of this band. You can also drag its node on the curve', 'q': 'Bandwidth: higher is narrower'}
def info(key):
    if key in KN:
        k = KN[key]; return k['label'], k['min'], k['max'], k['dec'], k.get('unit', ''), k['tip']
    b = key[0] == 'b'; w = key[2]; bd = band[w]
    if w == 'g': return 'GAIN', 0 if b else -8, 8 if b else 0, 1, ' dB', tips['bg' if b else 'cg'] + (' (range 8 dB, 16 dB with 2X)')
    return bd['label'], bd['min'], bd['max'], bd['dec'], bd['unit'], tips[w]
def fmt(v, dec): return ('%.*f' % (dec, v)).rstrip('0').rstrip('.') if dec else str(int(v))
panels = {'tube': [], 'mid': [], 'eq': []}
name = {'Tube': 'tube', 'Mid': 'mid', 'Eq': 'eq'}
layh = open('src/ui/Layout.h').read()
cont = dict(re.findall(r'\{"(\w+)", (Tube|Mid|Eq),', layh))
badges = []
n = 0
for k in lay['knobs']:
    key = k['key']; lab, lo, hi, dec, unit, tip = info(key)
    p = name[cont[key]]; n += 1
    default = DEF[key]
    nm = lab if key not in ('b1g',) else lab
    pre = ''
    if key[0] in 'bc' and key[1] in '123' and len(key) == 3: pre = ('B' if key[0] == 'b' else 'C') + key[1] + ' '
    panels[p].append(dict(n=n, name=(pre + lab.title()).strip(), range='%s to %s%s, default %s%s' % (fmt(lo, dec), fmt(hi, dec), unit, fmt(default, dec), unit), tip=tip, rect=k['dial']))
for s in lay['segs']:
    key = s['key']; n += 1; p = name[cont[key]]
    labels = SG[key]['labels']; de = DEF.get(key, 1 if key == 'mode' else 0)
    panels[p].append(dict(n=n, name={'cal': 'Calibration', 'satOn': 'Saturation', 'alt': 'Alt Tube', 'satF': 'Sat Frequency', 'mode': 'Channel Mode', 'x2': 'Range', 'par': 'Routing'}[key], range='choice: %s (default %s)' % (', '.join(labels), labels[de]), tip=SG[key]['tip'], rect=s['r']))
M = lay['misc']
extra = {'tube': [('LED', 'Turns the Tube module on or off.', M['#ledT'])], 'eq': [('LED', 'Turns the EQ module on or off.', M['#ledE']), ('Band LEDs and names', 'Each band has an LED to switch it and a name to select its node on the curve.', M['led_b1'])],
         'mid': [('Signal order', 'Shows which module comes first. Drag a module to the other side to swap.', M['#ordchip'])]}
for p, items in extra.items():
    for t, tip, r in items:
        n += 1; panels[p].append(dict(n=n, name=t, range='switch', tip=tip, rect=r))
displays = [dict(letter='A', where='tube', name='Transfer and harmonics', rect=M['#tscope'], text='Left: how loud the tube stage sounds for each input level, from quiet at the left to loud at the right. The dashed line is a straight wire; the dot marks the working point at -12 dB. Right: the strength of harmonics 2 to 9 compared with the main note, orange for even (warm) and amber for odd (bite).'),
            dict(letter='B', where='eq', name='EQ curve', rect=M['#escope'], text='The combined response of all six bands, with HP and LP. Dots are the bands: B dots boost through the tube stage, C dots cut cleanly. Drag a dot to move a band, double click to reset it.'),
            dict(letter='C', where='mid', name='In and out meters', rect=M['#mIn'], text='Peak level before and after the plugin, in dB. Blue is safe, purple is hot, pink is over 0 dB. The thin marker holds the recent peak. The line under each meter shows the channel mode.')]
json.dump(dict(panels=panels, displays=displays, presets=[f[0] for f in d['FACT']]), open('docs/tour/controls.json', 'w'), indent=1)
im = Image.open(shot).convert('RGB'); im.save('docs/screenshot.png')
F = ImageFont.truetype('assets/fonts/JetBrainsMono-Bold.ttf', 12)
def badge(dr, x, y, t, col):
    r = 9; dr.ellipse((x - r, y - r, x + r, y + r), fill=col, outline=(0, 0, 0)); dr.text((x, y), t, font=F, fill=(0, 0, 0), anchor='mm')
modr = {'tube': M['#mTube'], 'mid': M['#mid'], 'eq': M['#mEq']}
win = im.copy(); dr = ImageDraw.Draw(win)
for p, items in panels.items():
    for it in items:
        r = it['rect']; badge(dr, r[0] + 2, r[1] + 2, str(it['n']), (255, 95, 162))
for ds in displays: r = ds['rect']; badge(dr, r[0] + 8, r[1] + 8, ds['letter'], (77, 208, 225))
win.save('docs/tour/window.png')
for p, r in modr.items():
    c = win.crop((int(r[0]) - 4, int(r[1]) - 4, int(r[0] + r[2]) + 4, int(r[1] + r[3]) + 4)); c.save('docs/tour/%s.png' % p)
print('tour written', {p: len(v) for p, v in panels.items()})
