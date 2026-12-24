#!/usr/bin/env python3
"""The Observatorium splash medallion: a golden dome with its slit open under the star trails around the celestial pole,
inside the gold astrolabe ring of the Sculptor Astro Soft family.  tools/medallion.py art/splash/observatorium.svg

The slit is a real one: two parallel planes cutting the sphere, from the base to beyond the zenith."""
import math, random, sys
C = 168.0
G = '#d9b054'                                       # the gold of the family
CREAM, NAVY, LINE = '#f1e6c8', '#0b1220', '#5b3d10'
X, Y, R = 168, 206, 80                              # the dome: centre of its base and radius
TURN, HALF, TOP = math.radians(-30), 12, math.radians(108)      # the slit: azimuth, half width, how far it reaches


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


def path(d, fill='none', stroke=G, w=1.6, extra=''):
    return f'<path d="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{w}" stroke-linejoin="round" stroke-linecap="round" {extra}/>'


def line(pts, close):
    return 'M' + ' L'.join(f'{x:.1f},{y:.1f}' for x, y in pts) + (' Z' if close else '')


def trails():
    # no star at the pole itself: only the arcs around it
    random.seed(4); s = []; px, py = 168, 88
    for i in range(34):
        r = 14 + i * 5.6; a = random.uniform(0, 360); long = random.uniform(35, 80)
        for half in (0, 170):
            q0, q1 = math.radians(a + half), math.radians(a + half + long)
            s.append(f'<path d="M{px+r*math.cos(q0):.1f},{py+r*math.sin(q0):.1f} A{r:.1f},{r:.1f} 0 0 1 {px+r*math.cos(q1):.1f},{py+r*math.sin(q1):.1f}" '
                     f'fill="none" stroke="{random.choice([CREAM, CREAM, "#a9c0ea", "#e8c98a"])}" stroke-width="{random.choice([0.8, 1.1, 1.6])}" '
                     'stroke-opacity="0.8" stroke-linecap="round"/>')
    return s


def slit(w):
    rho = math.sqrt(R * R - w * w); edges = []
    for u in (-w, w):
        e = []
        for k in range(101):
            t = TOP * k / 100; v, z = rho * math.cos(t), rho * math.sin(t)
            if -u * math.sin(TURN) + v * math.cos(TURN) >= -1e-6:       # the side we see
                e.append((X + u * math.cos(TURN) + v * math.sin(TURN), Y - z))
        edges.append(e)
    # the top end follows the outline of the dome
    (ax, ay), (bx, by) = edges[0][-1], edges[1][-1]
    a0, a1, r0, r1 = math.atan2(Y - ay, ax - X), math.atan2(Y - by, bx - X), math.hypot(ax - X, Y - ay), math.hypot(bx - X, Y - by)
    top = [(X + (r0 + (r1 - r0) * k / 20) * math.cos(a0 + (a1 - a0) * k / 20), Y - (r0 + (r1 - r0) * k / 20) * math.sin(a0 + (a1 - a0) * k / 20)) for k in range(1, 20)]
    return line(edges[0] + top + edges[1][::-1], True)


def observatory():
    s = [path(f'M{X-R},{Y} A{R},{R} 0 0 1 {X+R},{Y} Z', 'url(#dome)', LINE)]
    for d in range(-90, 91, 30):                    # the ribs
        q = math.radians(d) + TURN
        if abs(math.sin(q)) > 0.97 or d == 0: continue
        s.append(path(line([(X + R * math.sin(q) * math.cos(math.radians(t)), Y - R * math.sin(math.radians(t))) for t in range(0, 88, 4)], False),
                      stroke=LINE, w=1, extra='stroke-opacity="0.45"'))
    s += [path(slit(HALF + 5), '#f7e3a4', LINE, 1.2), path(slit(HALF), NAVY, LINE, 1.2)]        # its frame and the opening
    s.append(f'<rect x="{X-R+3}" y="{Y+9}" width="{2*R-6}" height="52" fill="url(#wall)" stroke="{LINE}" stroke-width="1.4"/>')
    s.append(f'<rect x="{X-R-6}" y="{Y}" width="{2*R+12}" height="10" rx="1" fill="#c5963b" stroke="{LINE}" stroke-width="1.4"/>')
    s.append(path(f'M{X-10},{Y+61} V{Y+34} A10,10 0 0 1 {X+10},{Y+34} V{Y+61} Z', NAVY, LINE, 1.4))
    y = Y + 58
    return s + [path(f'M20,{y} Q100,{y-14} 168,{y-3} T316,{y-6} V320 H20 Z', NAVY, w=1.4)]


out = ['''<svg xmlns="http://www.w3.org/2000/svg" width="336" height="336" viewBox="0 0 336 336">
<defs>
 <radialGradient id="sky" cx="50%" cy="45%" r="60%"><stop offset="0" stop-color="#16233b"/><stop offset="1" stop-color="#0b1220"/></radialGradient>
 <linearGradient id="dome" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#fbe7a6"/><stop offset="0.5" stop-color="#e3bd63"/><stop offset="1" stop-color="#b5862f"/></linearGradient>
 <linearGradient id="wall" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#f7edd2"/><stop offset="1" stop-color="#d8c79c"/></linearGradient>
 <clipPath id="inside"><circle cx="168" cy="168" r="132"/></clipPath>
</defs>
<circle cx="168" cy="168" r="150" fill="url(#sky)"/>''', '<g clip-path="url(#inside)">'] + trails() + observatory() + ['</g>'] + ring() + ['</svg>']
open(sys.argv[1] if len(sys.argv) > 1 else 'observatorium.svg', 'w').write('\n'.join(out) + '\n')
