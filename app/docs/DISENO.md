# Observatorium — diseño

Lo común a la familia de escritorio está en el documento de la familia; acá va lo propio de la app.

## Qué es

El hub del observador, hermano de Observatory de Android, **sin el modo RPG**. Vive en `app/` del repo de la suite.
Plan: 0.1 lugares, pronóstico y lanzador (hecho); 0.2 bitácora (el formato de Observing Log) y listas (hecho); 0.3 mediciones,
histórico y calibración; 0.4 los PDF y la línea de comandos completa.

## Decidido (dic-2026)

- **Primero el pronóstico.** La app guarda el de sus lugares cada vez que se pide, y completa los ciclos que nombra `latest.json` (unos tres días), sin probar otros. **Sin
  tarea programada.**
- **Nada se conecta sin pedirlo o aceptarlo**, y solo se pide el mosaico de 1°. Tres opciones al abrir: preguntar (por
  omisión), sin preguntar, no pedirlo.
- **El perfil compartido es el de Android, versión 2** (`places`, `elev`, `tz` con nombre). Es un solo archivo para
  todas las apps: antes de cada cambio se vuelve a leer, por si otra app lo cambió.
- **La ventana**: a la izquierda «Esta noche», los lugares y las apps; en el centro Esta noche, Pronóstico, Mapa, Historial, Bitácora y Listas;
  a la derecha el lugar, su cielo y el observador. No se muestran pestañas de lo que todavía no está.
- **La noche va de la puesta a la salida del Sol**, crepúsculos incluidos: ahí se toman los flats. Los gráficos llevan de
  fondo el color del cielo según la altura del Sol (celeste de día, casi negro de noche, un tono por cada
  crepúsculo, sin degradé: cada cambio cae en su raya), y la tabla lo dice hora por hora. Los promedios (seeing, nubes)
  siguen siendo con el Sol a menos de −12°, el criterio del servicio (`dia` = 0).
- **El pronóstico es el formato 2 de seeing-model** (decidido el 29-dic-2026; contrato en `docs/MOSAICOS.md` de seeing-model):
  - **ningún método es «el» seeing**. **De un vistazo, los dos totales** (decidido por el usuario el 29-dic-2026), lado a lado y cada uno con
    su nombre: la libre por Vernin-Tatarski más la capa de suelo por Monin-Obukhov, y más la de AXP. Así en el resumen de «Esta noche», su
    gráfico, la lista de lugares y la ficha de la izquierda. De día el AXP no tiene valor: queda el de Monin-Obukhov y se dice por qué. El
    escritorio desglosa más: el globo de ayuda, la página Pronóstico (gráfico con las cuatro curvas y tabla) y el recuadro de la derecha
    llevan también la atmósfera libre por los dos métodos. No se promedian ni se mezclan, ni se colorean como «bueno» o «malo»;
  - los `_sigma` son la **dispersión entre modelos**, no una barra de error: la franja del gráfico es la de VT y lo dice; las nubes van «± dispersión»;
  - lo que nombra `del_gfs` lleva **†**; se dice qué modelos entraron en la media; los créditos salen del mosaico;
  - el **agua precipitable** va con su nombre y su unidad, sin nada que la haga pasar por la transparencia;
  - el **punto de rocío** es `temp2m` − `rocio_dif` (lo autoriza el contrato);
  - el **lifted index** (GFS) como la página del servicio: de 0 a −3 K algo inestable, desde −3 K inestable. Sin ícono de tormenta;
  - el **nodo** es el del contrato (el más cercano con tierra ≥ 0,5; si no hay, el más cercano), igual que Observatory y la página: ya no
    cuenta la altura;
  - los pronósticos del **servicio anterior** ya guardados se siguen leyendo y se muestran marcados «servicio anterior»: borrarlos sería perder datos.
- **Nubes**: «cielo cubierto» = `nubes_total`, con las capas al lado y su dispersión. La «probabilidad de nublado» (1 − `despejado_prob`) era del
  servicio anterior y solo la muestran sus pronósticos guardados. No se dice «despejado» ni «nubes» a secas.
- **La bitácora es la de Observing Log**: mismo `session.json`, mismos códigos y mismas reglas. Lo del escritorio va dentro
  de `data` (Android lo conserva): `seeing_arcsec`, `mag_limite_ccd`, `strehl`, `rms_waves`, `pv_waves`, `lambda_nm`, `study`,
  `desvio_reloj_s`, `desvio_reloj_error_s`. Lo que Android no sabe mostrar se escribe además como primer renglón de `text`, y
  `text_auto` guarda ese renglón para separarlo de las notas al corregir. Un star test es un `res` con `source` =
  `startest`; un seeing medido es una entrada `cond`. No se inventan tipos de entrada.
- **Los estudios de Telescopium se leen, no se tocan** (`~/.local/share/telescopium/estudios`).
- **El gráfico** (24-dic-2026): nubes en tres filas (altas, medias, bajas), blanco = nubes y oscuro = cielo limpio, un bloque
  por dato y seis tonos, con su escala; el Sol en el horizonte y los tres crepúsculos en verticales, rotulados en su raya; altura de la Luna con su eje a la derecha; el seeing con
  curvas monótonas (`core/curve`), nunca un spline que se pase de los datos, y con los datos marcados: en «Esta noche» las dos curvas de los totales
  (azul —rojo apagado en visión nocturna—, MO llena y AXP a trazos); en Pronóstico, además la atmósfera libre en el color de la curva (VT llena con
  su franja, HMNSP99 a trazos). Las referencias, un renglón por grupo.
- **«Esta noche» es el gráfico** (24-dic-2026): arriba, dos renglones con lo que él no dice; las horas del Sol y la Luna están en sus rayas y el
  brillo de cielo, a la derecha. El detalle completo queda en el globo de ayuda del resumen.
- **La escala del seeing es la de la noche** (decidido el 29-dic-2026): de día el total de Monin-Obukhov puede ser diez veces mayor y la
  aplastaba. Lo que se sale lleva una flecha **con su valor escrito**: de día también se observa, y el dato no se pierde.
- **Nubes, temperatura y rocío, viento y jet stream** van en Pronóstico, un panel cada uno, con el eje de tiempo del gráfico del seeing.
- **El brillo se lee de `brillo_centesimas`** si viene; en décimas, el redondeo corre los límites de Bortle.
- **Medidas de seeing** (29-dic-2026, `core/measures`; todavía sin pantallas): el archivo es `sculptor-medidas-seeing` versión 1, el mismo de
  Observatory. Cada medida guarda los seis valores pronosticados para esa hora. «Corregir con mis medidas» va por lugar, por equipo y por
  cada total, cuenta noches y no medidas, y elige entre una capa local (en la potencia 5/3) y un factor. Las constantes están en
  `measures.h` con los mismos nombres que en Android. El corregido va al lado del original, nunca en su lugar, y **nada sale de la computadora**.
- **La capa de brillo** va por clase de Bortle (Martínez-Ledesma et al. 2019), con los colores de monitoreo-sqm-cure y la escala doble
  debajo del mapa: clases de igual ancho y, adentro de cada una, lineal en mag/arcsec². En visión nocturna, del negro al rojo pleno.
- **Los rótulos del Sol y de la Luna van verticales**, en su propia raya (pedido del usuario, 24-dic-2026): en horizontal tapaban el gráfico. La
  salida y la puesta de la Luna no tienen raya; si caen cerca de otra, se corren al costado.
- **Las nubes, abajo, en tres franjas altas** con el símbolo de una nube y el nombre de la capa. Se probaron como barras detrás del seeing
  (por altura, lado a lado y apiladas) y el usuario prefirió las franjas.
- **El recuadro de la derecha** es la tabla de Ephemerides con los datos del servicio propio: un renglón por dato (cada tres horas), sin
  interpolar. La columna es el cielo cubierto, no la probabilidad de nublado. El seeing va en dos renglones chicos por celda (arriba los totales MO y
  AXP, abajo la atmósfera libre VT y HMNSP99), sin colores de calidad.
- **El título de la ventana es «Observatorium»**, sin «Sculptor» (pedido del usuario): con el prefijo se confunde con la suite.
- **Una sesión, varios instrumentos** (24-dic-2026): no hay una bitácora por telescopio. Cada entrada lleva el suyo en `telescope` o
  `instrument` (las claves de Observing Log; en fotos y notas Android las conserva) y las pestañas filtran. Las condiciones y el
  tiempo son de todos.
- **Las pestañas están siempre**, aun con un solo instrumento, y «+» suma otro (pedido del usuario, 24-dic-2026).
- **Dos clases de eventos** (24-dic-2026): *recordatorio*, de la observación, con cuenta regresiva y aviso; *tarea*, aparte de ella
  (pedir pizza), sin cronómetro. El clic derecho no trae opciones armadas: el usuario escribe la suya.
- **Son de la PC** (`tareas.json`: `kind`, `log`, `instruments`), no de la bitácora, que registra lo que pasó y no lo planeado. Al hacerse,
  los que tienen `log` entran como nota con `tarea` = `hecha`, `tarea_tipo`, `tarea_prevista` y su instrumento, `instrumentos` (varios) o
  ninguno (transversal). Los pendientes se muestran intercalados, sin ser entradas. Lo que no se hizo entra al cerrar la noche, en
  una sola nota (`tarea` = `pendiente`).
- **Cómo se observó** va en `tecnica` (`visual`, `planetary`, `ccd`, `photo`). Los datos de la toma (`camera`, `filtros`, `exposicion_ms` o
  `exposicion_s`, `tomas`, `ganancia`, `iso`, `binning`, `temp_sensor_c`, `carpeta`, `escala_arcsec_px`) no los conoce Observing Log: van además escritos en
  `text_auto`, y `with` = `photo` y `filter` quedan en sus claves.
- **La cámara del perfil** suma `camera_type` (los mismos códigos) y `pixel_um`. Android y las otras apps de escritorio las conservan.
- **La app no toma imágenes**: de los datos solo anota la carpeta.
- **Ephemerides es el antes; Observatorium, el durante y el después** (24-dic-2026). La pestaña «Plan» muestra planes de Ephemerides y no los
  edita ni los calcula: `plan.json` guarda solo lo elegido, y la lista de objetos la da `ephemerides --plan … --json` (su `src/planjson.h`).
- **Solo planes de esta noche** (pedido del usuario): se compara la fecha de la tarde. Varios a la vez se unen por `id`, que no depende del idioma.
- **Lo hecho sale de la bitácora** (`plan_objeto`, o el mismo nombre), no de una marca aparte; lo marcado sin anotar va en `hechos.txt`. Un
  fenómeno solo queda hecho si se envió desde el plan.
- **Cerrar la noche es sellar**, con un repaso antes. La app lo ofrece a la salida del Sol; nunca sella sola.
- **«Esta noche» muestra una sola noche**; las demás, en Pronóstico.
- **No se dice «corrida»**: es la jerga de los modelos. Se dice «pronóstico», con su fecha y hora.
- **La noche lleva la fecha del atardecer**, aunque su primera hora de pronóstico caiga después de medianoche.
- **El punto de grilla** se elige como en Observatory y con la altura (`eleccion_de_nodo` del mosaico).
- **La hora** va a la derecha del menú, para que se vea en todas las páginas y también en visión nocturna: la local con su
  huso y la UTC, sin corregir, como en Observatory. El desvío por NTP se pide con un botón o, si se habilita, al abrir.
  Desde 0,5 s avisa en rojo, con un ⚠ para que no dependa solo del color, y ofrece las instrucciones de ese sistema.
- **El desvío se guarda, no se aplica**: hora verdadera = reloj + desvío, el signo y las 12 horas de vigencia de Ephem
  Calc. Se compara también con un reloj que nadie ajusta: si cambian la hora de la PC, la comprobación deja de valer.
  Lo que se registre lo toma de `clock_current` (ahora) o de `sntp_log_near` (una hora pasada, de `reloj.csv`).
- **Lo que no está calibrado se dice**: la barra provisoria, el asterisco de la probabilidad, el mapa provisorio, un
  solo modelo.
- **7Timer! y Meteoblue no están en la app**: son referencias de control del servicio.
- **Medallón** (elegido el 24-dic-2026): la cúpula dorada con el edificio crema, bajo los trazos de las estrellas alrededor
  del polo, sin estrella en el centro. La abertura es una franja de bordes paralelos y no asoma ningún telescopio: en una
  cúpula de verdad queda adentro. `tools/medallion.py` lo dibuja.

## Módulos

| | |
|---|---|
| `core/forecast` | direcciones, mosaico, punto de grilla, noches, archivo, brillo de cielo y Bortle |
| `core/skynight` | el Sol y la Luna de una noche |
| `core/sntp` | el reloj de la PC contra UTC y su registro |
| `core/{profile,json,sastime,sas_compat}` | los de Ephemerides; `json` además tiene un tope de anidado y lee los caracteres en dos mitades (falta llevarlo allá) |
| `core/logbook`, `core/zip` | las sesiones, el sellado y el respaldo ZIP |
| `core/lists`, `core/obs` | las listas y el reconocimiento (Lists.kt); los datos de cada tipo de objeto y la THZ (ObsDetails.kt) |
| `src/logpage`, `src/logdlg` | la página de la bitácora y las listas; los diálogos de lo que se agrega |
| `core/nightplan`, `src/planpage` | los planes de Ephemerides para esta noche |
| `core/tasks`, `src/tasks` | los recordatorios y las tareas, sus avisos y el cierre |
| `core/curve` | la curva suave de los gráficos |
| `src/net` | curl o wget, de a uno; el pedido del pronóstico |
| `src/{app,views,skymap,launcher,dialogs}` | la ventana, las páginas, el mapa, las apps y los diálogos |
| `src/clock` | la hora junto al menú y cómo poner en hora la PC |
| `src/mapview` | el de Ephemerides, más `mapview_set_night`. La tierra se rellena con la misma costa que se dibuja: `tools/land_rings.py` cierra las costas de 1:10m en polígonos |

`core/forecast` no toca la red ni GTK y tiene las pruebas. En la visión nocturna el mapa se invierte y se pasa a rojo.
