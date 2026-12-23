# Observatorium — diseño

Lo común a la familia de escritorio está en el documento de la familia; acá va lo propio de la app.

## Qué es

El hub del observador, hermano de Observatory de Android, **sin el modo RPG**. Vive en `app/` del repo de la suite.
Plan: 0.1 lugares, pronóstico y lanzador; 0.2 bitácora (el formato de Observing Log) y listas; 0.3 mediciones,
histórico y calibración; 0.4 los PDF y la línea de comandos completa.

## Decidido (dic-2026)

- **Primero el pronóstico.** La app guarda el de sus lugares cada vez que se pide, y completa la última semana. **Sin
  tarea programada.**
- **Nada se conecta sin pedirlo o aceptarlo**, y solo se pide el mosaico de 1°. Tres opciones al abrir: preguntar (por
  omisión), sin preguntar, no pedirlo.
- **El perfil compartido es el de Android, versión 2** (`places`, `elev`, `tz` con nombre). Es un solo archivo para
  todas las apps: antes de cada cambio se vuelve a leer, por si otra app lo cambió.
- **La ventana**: a la izquierda «Esta noche», los lugares y las apps; en el centro Portada, Pronóstico, Mapa y Archivo;
  a la derecha el lugar, su cielo y el observador. No se muestran pestañas de lo que todavía no está.
- **La noche lleva la fecha del atardecer**, aunque su primera hora de pronóstico caiga después de medianoche.
- **El punto de grilla** se elige como en Observatory y con la altura (`eleccion_de_nodo` del mosaico).
- **Lo que no está calibrado se dice**: la barra provisoria, el asterisco de la probabilidad, el mapa provisorio, un
  solo modelo.
- **7Timer! y Meteoblue no están en la app**: son referencias de control del servicio.
- **Medallón**: la cúpula abierta con el refractor y el libro de observación, en el aro de astrolabio.
  `tools/medallion.py` lo dibuja.

## Módulos

| | |
|---|---|
| `core/forecast` | direcciones, mosaico, punto de grilla, noches, archivo, brillo de cielo y Bortle |
| `core/skynight` | el Sol y la Luna de una noche |
| `core/{profile,json,sastime,sas_compat}` | los de Ephemerides |
| `src/net` | curl o wget, de a uno; el pedido del pronóstico |
| `src/{app,views,skymap,launcher,dialogs}` | la ventana, las páginas, el mapa, las apps y los diálogos |
| `src/mapview` | el de Ephemerides, más `mapview_set_night` y un arreglo del zoom antes de mostrarse (llevar allá) |

`core/forecast` no toca la red ni GTK y tiene las pruebas. En la visión nocturna el mapa se invierte y se pasa a rojo.
