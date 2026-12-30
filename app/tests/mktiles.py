#!/usr/bin/env python3
"""Un árbol de seeing-model hecho con mosaicos reales, para probar la bajada sin el servidor:

    tests/mktiles.py CARPETA MOSAICO.json [MOSAICO.json ...]
    (cd CARPETA && python3 -m http.server 8099)
    OBSERVATORIUM_SEEING_MODEL=http://127.0.0.1:8099/v1 ./observatorium

Cada MOSAICO es un archivo tal como lo sirve el servicio (formato 2; por ejemplo el de tests/, bajado de
sculptor-astro.net/seeing-model el 29/12/2026). Se copia sin tocar a la ruta que le corresponde según su ciclo y su
esquina sudoeste, y latest.json nombra el ciclo más nuevo. No se inventa ningún número."""
import json, math, os, sys

if len(sys.argv) < 3:
    sys.exit(__doc__)
out = sys.argv[1]
cycles = set()
head = {}
for path in sys.argv[2:]:
    t = json.load(open(path))
    cycle, la, lo = t['ciclo'], int(t['lat']), int(t['lon'])
    a, o = math.floor(la / 10) * 10, math.floor(lo / 10) * 10
    d = f"{out}/v1/{cycle}/{'s' if a < 0 else 'n'}{abs(a):02d}/{'w' if o < 0 else 'e'}{abs(o):03d}"
    os.makedirs(d, exist_ok=True)
    with open(path, 'rb') as src, open(f'{d}/t_{la}_{lo}.json', 'wb') as dst:
        dst.write(src.read())
    cycles.add(cycle)
    if cycle >= max(cycles):
        head = {k: t[k] for k in ('formato', 'modelos', 'corridas', 'creditos') if k in t}
last = max(cycles)
json.dump(dict(ciclo=last, ciclos=sorted(cycles, reverse=True), **head), open(f'{out}/v1/latest.json', 'w'), ensure_ascii=False)
