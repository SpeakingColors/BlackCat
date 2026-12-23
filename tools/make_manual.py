#!/usr/bin/env python3
"""Builds the PDF manual (text plus a visual tour) from docs/manual.txt and docs/tour/*. Usage: python3 tools/make_manual.py docs/manual.txt out.pdf
Re-shoot the tour with tools/make_tour.py when controls or displays change. Needs: pip install reportlab"""
import json, sys, os
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.platypus import SimpleDocTemplate, Paragraph, Spacer, Table, TableStyle, Image, PageBreak, KeepTogether
txt_path, out = sys.argv[1:3]
T = json.load(open('docs/tour/controls.json'))
sec = {}; cur = None
for line in open(txt_path, encoding='utf-8').read().splitlines():
    if line.startswith('# '): cur = line[2:].strip(); sec[cur] = []
    elif cur is not None: sec[cur].append(line)
para = lambda k: [p.strip() for p in '\n'.join(sec.get(k, [])).split('\n\n') if p.strip()]
bullets = lambda k: [l[2:].strip() for l in sec.get(k, []) if l.startswith('- ')]
AMBER, TEAL, INK, DIM, PINK = colors.HexColor('#b36b00'), colors.HexColor('#007c8a'), colors.HexColor('#1b1b1f'), colors.HexColor('#5a5a63'), colors.HexColor('#c2185b')
st = lambda n, **k: ParagraphStyle(n, fontName=k.pop('font', 'Helvetica'), **k)
H1 = st('h1', fontSize=26, leading=30, textColor=AMBER, font='Helvetica-Bold'); H2 = st('h2', fontSize=14, leading=18, textColor=TEAL, font='Helvetica-Bold', spaceBefore=10, spaceAfter=4)
B = st('b', fontSize=10, leading=14, textColor=INK); SM = st('s', fontSize=8.5, leading=11.5, textColor=DIM)
CELL = st('c', fontSize=8.6, leading=11, textColor=INK); CELLB = st('cb', fontSize=8.6, leading=11, textColor=PINK, font='Helvetica-Bold')
esc = lambda t: t.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')
def img(path, w, maxh=None):
    from PIL import Image as PI
    iw, ih = PI.open(path).size; h = w * ih / iw
    if maxh and h > maxh: w, h = w * maxh / h, maxh
    return Image(path, width=w, height=h)
story = [Paragraph('Black Cat', H1), Paragraph('Manual . free and open source (AGPL-3.0-or-later) . github.com/SpeakingColors/BlackCat . Studio 87', SM), Spacer(1, 8)]
for p in para('Intro'): story += [Paragraph(esc(p), B), Spacer(1, 4)]
story.append(Paragraph('Quick start', H2)); story += [Paragraph('&bull; ' + esc(t), B) for t in bullets('Quick start')]
story.append(Paragraph('Recommendations', H2)); story += [Paragraph('&bull; ' + esc(t), B) for t in bullets('Recommendations')]
story.append(PageBreak())
story += [Paragraph('Interface tour', H1), Paragraph('Pink numbers mark controls, teal letters mark displays. The pictures come from the real plugin window (rendered offscreen), not from a mockup.', SM), Spacer(1, 6), img('docs/tour/window.png', 174 * mm)]
story += [Spacer(1, 6), Paragraph('Signal flow', H2), Paragraph('Input &rarr; Tube (input gain, pentode, triode, parallel 12AX7, density, air, mix, output) &rarr; EQ (three tube boosts, three clean cuts, high-pass, low-pass, E-SAT) &rarr; Mid/Side trims and Bass Mono (M/S mode) &rarr; Stereo Turbo &rarr; output. The Tube and EQ modules can swap places.', B)]
titles = {'tube': 'Tube module', 'mid': 'Centre strip', 'eq': 'EQ module'}
for p in ['tube', 'mid', 'eq']:
    story.append(PageBreak()); story += [Paragraph(titles[p], H1), Spacer(1, 4)]
    if p != 'mid': story += [img('docs/tour/%s.png' % p, 174 * mm), Spacer(1, 6)]
    for d in T['displays']:
        if d['where'] == p: story += [Paragraph('Display %s: %s' % (d['letter'], esc(d['name'])), H2), Paragraph(esc(d['text']), B)]
    rows = [[Paragraph(str(i['n']), CELLB), Paragraph(esc(i['name']), CELLB), Paragraph(esc(i['range']), CELL), Paragraph(esc(i['tip']), CELL)] for i in T['panels'][p]]
    cw = [8 * mm, 26 * mm, 36 * mm, 66 * mm] if p == 'mid' else [8 * mm, 28 * mm, 50 * mm, 88 * mm]
    t = Table(rows, colWidths=cw, repeatRows=0)
    t.setStyle(TableStyle([('VALIGN', (0, 0), (-1, -1), 'TOP'), ('LINEBELOW', (0, 0), (-1, -1), 0.3, colors.HexColor('#cccccc')), ('TOPPADDING', (0, 0), (-1, -1), 2), ('BOTTOMPADDING', (0, 0), (-1, -1), 2)]))
    if p == 'mid':
        story.append(Table([[img('docs/tour/mid.png', 40 * mm, 200 * mm), t]], colWidths=[44 * mm, 140 * mm], style=[('VALIGN', (0, 0), (-1, -1), 'TOP')]))
    else: story += [Spacer(1, 6), t]
story.append(PageBreak())
story.append(Paragraph('Presets', H2)); story.append(Paragraph('Factory presets: ' + ', '.join(T['presets']) + '. Save your own with SAVE or the preset name. Keys: [ and ] change preset. Presets can be copied as text and imported again.', B))
story.append(Paragraph('About and updates', H2)); story += [Paragraph('&bull; ' + esc(t), B) for t in bullets('About and updates')]
story.append(Paragraph('Under the hood', H2)); story += [Paragraph('&bull; ' + esc(t), B) for t in bullets('Under the hood')]
story.append(Paragraph('Install', H2)); story += [Paragraph(esc(p), B) for p in para('Install')]
doc = SimpleDocTemplate(out, pagesize=A4, leftMargin=18 * mm, rightMargin=18 * mm, topMargin=16 * mm, bottomMargin=16 * mm, title='Black Cat manual', author='Studio 87')
doc.build(story); print('wrote', out)
