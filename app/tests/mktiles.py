#!/usr/bin/env python3
"""Un árbol de seeing-model inventado, para probar la bajada sin el servidor:

    tests/mktiles.py CARPETA [ciclos] [lat,lon ...]
    (cd CARPETA && python3 -m http.server 8099)
    OBSERVATORIUM_SEEING_MODEL=http://127.0.0.1:8099/v1 ./observatorium

Las claves son las de publicar.py (el mosaico v1); los números son inventados."""
import datetime, json, math, os, random, sys
out = sys.argv[1]; n = int(sys.argv[2]) if len(sys.argv) > 2 else 4
places = [tuple(map(float, p.split(','))) for p in sys.argv[3:]] or [(-34.8, -55.9), (-34.48, -54.33)]
now = datetime.datetime.now(datetime.timezone.utc) - datetime.timedelta(hours=5)
last = now.replace(hour=now.hour // 6 * 6, minute=0, second=0, microsecond=0)
fl = math.floor


def node(la, lo, cycle, steps):
    random.seed(f'{la}{lo}{cycle}')
    v = {k: [] for k in ('dia seeing seeing_barra_baja seeing_barra_alta seeing_barra_calibrada transp transp_cat despejado_prob calibrada '
                         'nubes_baja nubes_media nubes_alta nubes_total temp2m hr2m rocio_dif viento10 viento10_dir jet lluvia lftx4 cape acuerdo').split()}
    v['tierra'] = 0.95; v['orografia'] = 24
    base = 1.1 + random.random() * 0.5
    for h in steps:
        t = cycle + datetime.timedelta(hours=h); lt = (t.hour + lo / 15) % 24
        night = lt > 20.6 or lt < 5.4
        see = base + 0.45 * math.sin(h / 7) + (0 if night else 0.35) + random.gauss(0, 0.08)
        # cada capa por su lado; el total es la mayor, como en el servicio
        lo_c, mi_c, hi_c = (max(0, min(100, 30 + a * math.sin(h / b + d))) for a, b, d in ((60, 5, 4.2), (75, 8, 0.5), (90, 6, 2)))
        c = max(lo_c, mi_c, hi_c)
        rows = dict(dia=0 if night else 1, seeing=round(see, 2), seeing_barra_baja=round(see * 0.82, 2), seeing_barra_alta=round(see * 1.22, 2),
                    seeing_barra_calibrada='false', transp=round(0.25 + c / 400, 2), transp_cat=min(8, 2 + int(c // 20)), despejado_prob=round(0.93 - c / 115, 2),
                    calibrada='true', nubes_baja=round(lo_c), nubes_media=round(mi_c), nubes_alta=round(hi_c), nubes_total=round(c),
                    temp2m=round(294 + 6 * math.sin((lt - 9) / 24 * 2 * math.pi), 1), hr2m=round(70 - 15 * math.sin((lt - 9) / 24 * 2 * math.pi)),
                    rocio_dif=round(4 + 3 * math.sin((lt - 9) / 24 * 2 * math.pi), 1), viento10=round(3 + 2 * random.random(), 1), viento10_dir=random.randrange(360),
                    jet=round(35 + 10 * math.sin(h / 20), 1), lluvia=0.0, lftx4=round(1.5 - 4 * math.sin(h / 30), 1), cape=round(max(0, 900 * math.sin(h / 25))),
                    acuerdo='alto')
        for k, x in rows.items(): v[k].append(x)
    return v


def sky(la, lo):
    # una ciudad en −34.9, −56.16 que se apaga con la distancia
    b = []
    for i in range(120):
        for j in range(120):
            d = math.hypot((la + 1 - (i + .5) / 120 + 34.88) * 111, (lo + (j + .5) / 120 + 56.17) * 91)
            b.append(round(10 * (21.9 - 4.6 / (1 + (d / 14) ** 1.6))))
    return dict(lat=la, lon=lo, grados=1, filas=120, columnas=120, brillo=b, filas_tendencia=1, columnas_tendencia=1, escala_tendencia=100, tendencia=[-6], anio=2025)


cells = {(fl(a) + i, fl(o) + j) for a, o in places for i in (-1, 0, 1) for j in (-1, 0, 1)}
for k in range(n):
    cy = last - datetime.timedelta(hours=6 * k); name = cy.strftime('%Y%m%d%H'); steps = list(range(0, 121, 3))
    for la, lo in cells:
        a, o = fl(la / 10) * 10, fl(lo / 10) * 10
        d = f"{out}/v1/{name}/{'s' if a < 0 else 'n'}{abs(a):02d}/{'w' if o < 0 else 'e'}{abs(o):03d}"
        os.makedirs(d, exist_ok=True)
        t = dict(ciclo=name, horas=steps, version_metodo='0.1', lambda_nm=500, cenit=True, eleccion_de_nodo=dict(metros_por_km=10.0, umbral_tierra=0.5),
                 brillo_de_cielo=dict(provisional=True), puntos={f'{la + i / 4:g},{lo + j / 4:g}': node(la + i / 4, lo + j / 4, cy, steps) for i in range(4) for j in range(4)},
                 cielo=sky(la, lo))
        json.dump(t, open(f'{d}/t_{la}_{lo}.json', 'w'), separators=(',', ':'))
json.dump(dict(ciclo=last.strftime('%Y%m%d%H'), ciclos=[], version_metodo='0.1'), open(f'{out}/v1/latest.json', 'w'))
