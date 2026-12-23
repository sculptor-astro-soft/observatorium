#!/usr/bin/env python3
"""The Observatorium splash medallion: an open dome with its telescope under the stars and the observing book in front,
inside the gold astrolabe ring of the Sculptor Astro Soft family.  tools/medallion.py art/splash/observatorium.svg"""
import math, random, sys
C = 168.0
G = '#d9b054'


def ring():
    s = []
    for i in range(72):
        a = math.radians(i * 5); big = i % 6 == 0
        r1 = 144 - (7 if big else (4.5 if i % 2 == 0 else 2.5)); r2 = 144
        x1, y1 = C + r1 * math.sin(a), C - r1 * math.cos(a); x2, y2 = C + r2 * math.sin(a), C - r2 * math.cos(a)
        s.append(f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" stroke="{G}" stroke-width="{1.1 if big else 0.7}"/>')
    for r, w in ((150, 3), (144, 0.8), (133, 1.4)):
        s.append(f'<circle cx="168" cy="168" r="{r}" fill="none" stroke="{G}" stroke-width="{w}"/>')
    for (x, y) in [(168, 21), (315, 168), (168, 315), (21, 168)]:
        p = [(x, y - 4.2), (x + 1.13, y - 1.13), (x + 4.2, y), (x + 1.13, y + 1.13), (x, y + 4.2), (x - 1.13, y + 1.13), (x - 4.2, y), (x - 1.13, y - 1.13)]
        s.append('<polygon points="' + ' '.join(f'{a:.2f},{b:.2f}' for a, b in p) + f'" fill="{G}"/>')
    return s


def stars():
    random.seed(11); s = []
    while len(s) < 60:
        r = 132 * math.sqrt(random.random()); a = random.random() * 2 * math.pi
        x, y = C + r * math.cos(a), C + r * math.sin(a)
        if y > 205 or (x - 168) ** 2 + (y - 205) ** 2 < 84 ** 2: continue
        s.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{random.choice([0.6, 0.6, 0.8, 1.1, 1.4])}" fill="#f1e6c8"/>')
    return s


def dome():
    cx, cy, r = 168, 196, 72
    s = [f'<path d="M{cx-r},{cy} A{r},{r} 0 0 1 {cx+r},{cy} Z" fill="url(#dome)" stroke="{G}" stroke-width="2.2"/>']
    for k in (-0.72, -0.4, 0.62, 0.86):                      # the ribs of the dome
        s.append(f'<path d="M{cx},{cy-r} Q{cx+k*r*1.28:.1f},{cy-r*0.72:.1f} {cx+k*r:.1f},{cy}" fill="none" stroke="{G}" stroke-width="0.8" stroke-opacity="0.55"/>')
    # the slit, open to the sky, up and to the right
    s.append(f'<path d="M{cx+2},{cy-r-2} Q{cx+34},{cy-r+6} {cx+42},{cy-8} L{cx+14},{cy-8} Q{cx+12},{cy-r+22} {cx-14},{cy-r+1} Z" fill="#0b1220" stroke="{G}" stroke-width="1.6"/>')
    # the refractor looking out through the slit
    s.append(f'<g transform="translate({cx+10},{cy-22}) rotate(-58)"><rect x="-16" y="-5" width="74" height="10" rx="1.5" fill="#f1e6c8" stroke="{G}" stroke-width="1"/>'
             f'<rect x="56" y="-7" width="15" height="14" rx="1.5" fill="{G}"/><rect x="-25" y="-3" width="10" height="6" fill="{G}"/></g>')
    # the building
    s.append(f'<rect x="{cx-r-5}" y="{cy}" width="{2*r+10}" height="9" fill="#0b1220" stroke="{G}" stroke-width="1.8"/>')
    s.append(f'<rect x="{cx-r+3}" y="{cy+9}" width="{2*r-6}" height="46" fill="#16233b" stroke="{G}" stroke-width="1.6"/>')
    return s


def book():
    # the observing book, open, in front
    s = ['<path d="M168,246 C150,233 118,232 96,239 L96,276 C118,269 150,270 168,283 C186,270 218,269 240,276 L240,239 C218,232 186,233 168,246 Z" '
         f'fill="#f4ead0" stroke="{G}" stroke-width="2"/>', '<path d="M168,246 L168,283" stroke="#9b7a30" stroke-width="1.4"/>']
    for i in range(4):
        y = 247 + i * 6.5
        s.append(f'<path d="M106,{y:.1f} C124,{y-4:.1f} 144,{y-2:.1f} 158,{y+5:.1f}" fill="none" stroke="#6b5a34" stroke-width="1.1" stroke-opacity="0.75"/>')
    # on the other page, a field drawn at the eyepiece
    s.append('<circle cx="205" cy="256" r="14" fill="#0b1220" stroke="#9b7a30" stroke-width="1"/>')
    for x, y, r in ((201, 252, 1.7), (209, 258, 1.2), (204, 262, 0.9), (211, 250, 0.8)):
        s.append(f'<circle cx="{x}" cy="{y}" r="{r}" fill="#f1e6c8"/>')
    return s


out = ['''<svg xmlns="http://www.w3.org/2000/svg" width="336" height="336" viewBox="0 0 336 336">
<defs>
 <radialGradient id="sky" cx="50%" cy="45%" r="60%"><stop offset="0" stop-color="#16233b"/><stop offset="1" stop-color="#0b1220"/></radialGradient>
 <linearGradient id="dome" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#40557d"/><stop offset="1" stop-color="#1c2a44"/></linearGradient>
 <clipPath id="inside"><circle cx="168" cy="168" r="132"/></clipPath>
</defs>
<circle cx="168" cy="168" r="150" fill="url(#sky)"/>''', '<g clip-path="url(#inside)">'] + stars() + dome() + book() + ['</g>'] + ring() + ['</svg>']
open(sys.argv[1] if len(sys.argv) > 1 else 'observatorium.svg', 'w').write('\n'.join(out))
