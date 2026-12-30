# Observatorium

<img src="docs/banner.png" alt="Observatorium: la pantalla con la que arranca" width="600">

*The observer's hub: places, seeing forecast and the night ahead*

**Observatorium** es el punto de partida del observador en el escritorio (GNU/Linux, BSD y Windows): tus lugares de
observación, la noche que viene en cada uno (el Sol, la Luna, el seeing por cuatro métodos, las nubes y el brillo de
cielo), tu bitácora de observación y las demás apps de la suite a un clic. Guarda cada pronóstico, para compararlo más
adelante con lo que midas.
El nombre es el del lugar desde donde se observa, en latín.

Es la app que da nombre a la suite [Sculptor Observatorium](https://github.com/sculptor-astro-soft/observatorium) de
Sculptor Astro Soft, que reúne los programas de escritorio, y vive en el mismo repositorio, en `app/`. Tiene versión
para Android: **Observatory**, y su bitácora es la de **Observing Log**. Está pensada para aficionados y para estudiantes de liceo y de los primeros años de
facultad. Está escrita en C con GTK2 y Cairo; aparte de eso usa solo zlib, que ya viene con GTK.

**Página oficial:** [sculptor-astro.net/escritorio/observatorium.html](https://sculptor-astro.net/escritorio/observatorium.html)

![Observatorium 0.2: la noche que viene en El Pinar, con el pronóstico real del 29/12/2026 (formato 2 de seeing-model): los dos totales lado a lado](docs/captura.png)

![La bitácora: una noche en curso, con una pestaña por instrumento y lo pendiente entre lo ya anotado (datos de prueba)](docs/captura-bitacora.png)

![El plan de Ephemerides, con lo ya observado en gris](docs/captura-plan.png)

![El mapa de lugares por clase de Bortle, con el brillo de cielo del VIIRS de 2025 (el pronóstico es de prueba)](docs/captura-mapa.png)

## Qué hace (versión 0.2, en desarrollo)

- **Esta noche**: la noche que viene en el lugar elegido. Arriba, un resumen: la noche cerrada (el Sol a −18°) y cuánto
  dura, la Luna, el seeing total de la noche por los dos métodos de la capa de suelo, lado a lado y cada uno con su
  nombre, ninguno «el» seeing (la atmósfera libre por Vernin-Tatarski más la capa de suelo por Monin-Obukhov, y más la
  de AXP; las dos capas de suelo son del GFS, y de día el AXP no tiene valor y se dice), cuánto cielo taparían las nubes ± la dispersión entre modelos, el agua precipitable
  y el aviso del lifted index (de 0 a −3 K algo inestable, desde −3 K inestable); con el puntero encima, el detalle
  completo, con el desglose (la atmósfera libre por Vernin-Tatarski y por HMNSP99, las capas de suelo solas y la
  dispersión entre modelos). Abajo, el gráfico de la noche, de antes de la puesta a después de la salida del Sol: las dos
  curvas de los totales sobre el color del cielo (la de AXP se corta de día: es un modelo nocturno; la escala es la de la
  noche, y un valor de día que se sale lleva una flecha con su número), la puesta, la salida y los tres crepúsculos
  con su hora escrita en la propia raya, la altura de la Luna con su salida y su puesta, y las nubes capa por capa, de oscuro sin nubes a blanco todo tapado. El Sol y la Luna se calculan sin conexión.
- **El pronóstico de esta noche**, a la derecha en todas las páginas, en una tabla como la de Ephemerides: el cielo, cuánto
  estaría cubierto y por qué capas, temperatura, viento, los cuatro seeings (arriba los totales, abajo la atmósfera
  libre) y riesgo de rocío. Un renglón por dato, uno
  cada tres horas. Al pasar el puntero por el gráfico se marca su renglón, y al revés.
- **Recordatorios y tareas**: con el clic derecho en ese gráfico, a la hora elegida. Se ven en el gráfico y en **Progreso de
  la noche**, a la izquierda, y sobre el gráfico se lee el próximo evento y cuánto falta. [Más abajo](#los-recordatorios-las-tareas-y-el-cierre-de-la-noche).
- **Agregar a la noche** (el botón de la izquierda, o la tecla +): una observación visual, con cámara planetaria, con cámara
  CCD o fotográfica; las condiciones, una nota, fotos, un recordatorio o una tarea.
- **Plan**: lo que **Ephemerides** calculó para esta noche, objeto por objeto y hora por hora. Desde ahí se manda cada uno a
  la bitácora y queda en gris. [Más abajo](#el-plan-de-ephemerides).
- **Pronóstico hora por hora**: todas las noches del pronóstico (de +3 a +72 h), con un resumen de cada una, el gráfico completo (los dos totales
  y la atmósfera libre por los dos métodos, con la dispersión de Vernin-Tatarski como franja), los de nubes, temperatura y punto de
  rocío, viento y jet stream, y la tabla: el seeing total (Monin-Obukhov y AXP)
  y el de la atmósfera libre (Vernin-Tatarski y HMNSP99), cielo cubierto ± la dispersión entre
  modelos (total y nubes bajas, medias y altas), agua precipitable, viento, jet stream, temperatura, humedad, separación con el punto de
  rocío y lluvia. Dice qué modelos entraron en la media y marca con † lo que es del GFS solo. La noche va de la puesta a la salida del Sol, y cada hora de crepúsculo dice cuál es; el
  resumen de la noche toma los pasos con el Sol bajo el horizonte.
- **Mapa** de tus lugares, sin conexión (Natural Earth), con zoom. Un clic en un punto lo marca y **Agregar acá** lo
  suma a tus lugares. La capa **Brillo de cielo** se prende aparte y pinta el
  mapa por clase de Bortle, con una escala doble debajo: la clase y el brillo del cenit en mag/arcsec² de cada límite. El
  triángulo de la escala es el lugar elegido, y un clic en el mapa da el valor de ese punto.
- **Historial**: los pronósticos guardados de cada lugar, con su fecha y hora y lo que decían de la primera noche. Los
  del servicio anterior (hasta el 27/12/2026) quedan, marcados «anterior», con sus datos de entonces.
- **Bitácora**: tus noches de observación, cada una con su línea de tiempo. Observaciones con sus datos según el objeto
  (qué se vio en cada planeta, cómo se separó una doble, un conteo de meteoros con su THZ…), condiciones del cielo
  (seeing medido, Pickering y Antoniadi, transparencia, magnitud límite, SQM), star tests, cambios de equipo, notas, fotos
  y resultados de otras apps. Al terminar se **sella** y después solo se le suman **adendas**.
  [Más abajo](#la-bitácora), los detalles.
- **Listas**: Messier, Caldwell, Lunar 100 y dobles australes y boreales. Se marcan solas con lo que observás; lo demás,
  a mano.
- **Lugares** a la izquierda, con una miniatura que toma el color del cielo de cada uno, y arriba la ficha **Esta
  noche**. De cada lugar se guardan las coordenadas, la altura, el huso horario y, si querés, tu propio Bortle, SQM y
  magnitud límite a ojo.
- **El observador y su equipo** (Q), en el perfil que comparten todas las apps de la suite. Se importa y se exporta en
  el formato de las apps Android.
- **Las apps de la suite**: abre las que están instaladas y dice cómo instalar las que no.
- **La hora**, siempre a la vista junto al menú: la local con su huso (UTC−03:00) y la UTC. Con **Comprobar** (H), el
  desvío del reloj de la PC contra UTC por NTP; si pasa de medio segundo avisa en rojo y dice cómo ponerlo en hora en
  ese sistema.
- **Visión nocturna** (V), también en el mapa; **pantalla completa** (F11); **F1** muestra las teclas.
- Español, inglés, francés y portugués (Preferencias → Idioma, el mismo para todas las apps de la familia).

Próximas versiones: las mediciones de seeing, extinción y brillo de cielo, y su comparación con los pronósticos
guardados (0.3); los PDF (0.4).

### La bitácora

Cada sesión se guarda en el mismo formato que **Observing Log** de Android. El respaldo ZIP va y vuelve entre los dos
(menú Bitácora → Exportar e Importar) y también sirve para pasar las sesiones a otra PC.

- **Una pestaña por instrumento**, con lo suyo y las condiciones del cielo, y otra con toda la noche; «+» suma otro
  instrumento. Lo que se agrega en la pestaña de uno queda a su nombre, con el último equipo que usó. Es una sola sesión:
  en Observing Log se ve como siempre.
- **Observaciones con cámara**: cámara, Barlow, filtros, exposición, tomas, ganancia o ISO, binning y temperatura, según sea
  planetaria, CCD o de fotos. Con el píxel de la cámara en el perfil, calcula la relación focal y la escala en ″ por píxel.
- **La carpeta de las imágenes**: se busca y queda anotada, con un botón para abrirla. La app no toma imágenes, ni las copia
  ni las toca. La ruta viaja en el respaldo ZIP.
- **El equipo sale del perfil**: lo que falte se agrega con el «+» al lado de cada lista, sin salir del formulario.
- **Se anota durante la noche o después.** Cada entrada lleva su hora, que se puede corregir mientras la sesión está
  abierta; se puede empezar una sesión con fecha de una noche anterior.
- **El objeto se reconoce por su nombre**: al escribir «M 42», «Alfa Centauri» o «Copérnico» la app propone qué es, toma
  el tipo de las listas y lo marca como visto. El aumento y el campo salen del equipo del perfil.
- **Star test y seeing de Telescopium**: si tenés estudios guardados en Telescopium, se eligen de una lista y traen el
  Strehl y el error (sin la coma, como allá), o el seeing en el cenit a 500 nm. También se cargan a mano, con el informe adjunto.
- **Sellar** es definitivo: lo escrito no se cambia ni se quita. Las adendas llevan su fecha y una equivocada se puede
  quitar.
- **Al importar** no se pisa nada: una sesión sellada recibe solo sus adendas nuevas, y si una abierta es distinta en el
  ZIP la app pregunta. Observing Log, por ahora, saltea las sesiones que ya tiene: una adenda escrita en la PC después de
  importar esa sesión no llega al teléfono.
- **La hora no se corrige**: si el reloj de la PC se comprobó por NTP en las últimas 12 horas, cada entrada guarda el
  desvío que tenía.
- Las notas de voz de Android se escuchan con el reproductor del sistema; la PC no las graba. Tampoco pide el tiempo a
  Open-Meteo ni tiene la medida de magnitud límite por conteo de estrellas, que son de Android; si una sesión los trae, se ven.

### El plan de Ephemerides

- **Se importan uno o varios planes**, con «Importar planes…»: los guardados en Ephemerides, o archivos `.starplan` y `.json`.
  Tienen que ser **para esta noche**; si uno es de otra fecha, la app lo dice y no lo importa.
- **Se ven juntos o de a uno**: un objeto que está en dos planes sale una sola vez, con toda su ventana.
- **Clic derecho en un objeto → Enviar a la bitácora** (o doble clic): abre la observación con el objeto ya puesto, para completar el
  telescopio y lo demás. En el plan queda gris con una tilde, y se suma a «Progreso de la noche». También se le puede poner un
  recordatorio, o marcarlo como hecho sin anotarlo. Lo que se anota a mano con el mismo nombre también se marca.
- **Acá no se edita**: para cambiar el plan, se cambia en Ephemerides y se importa de nuevo. Lo calcula Ephemerides, así que
  tiene que estar instalada, y ser una versión que tenga `--plan … --json`. No usa la red.
- Después de salir el Sol, y con la bitácora cerrada, «esta noche» pasa a ser la que viene.

### Los recordatorios, las tareas y el cierre de la noche

- **Un recordatorio** es algo de la observación que hay que hacer a una hora, como los flats: lleva cuenta regresiva y a la
  hora sale un aviso para marcarlo o posponerlo diez minutos. **Una tarea** es lo demás, como pedir pizza: tiene su hora,
  sin cronómetro, y no interrumpe.
- **Se guardan en la bitácora solo si lo pedís**, con un casillero al agregarlos: viene marcado en los recordatorios y sin
  marcar en las tareas. Al hacerlos entran como una nota con la hora en que se hicieron.
- **Pueden ser de todos los instrumentos o de algunos**, y se ven en las pestañas que correspondan.
- **Hasta que se hacen**, se ven en la bitácora en curso entre lo ya anotado, por orden de hora y con otro aspecto. Los
  que se hacen antes de empezarla, como los flats del atardecer, entran al crearla.
- La app tiene que estar abierta: no hay ninguna alarma en segundo plano. La hora es la de la PC.
- **Cerrar la noche** muestra lo que se hizo con cada instrumento, pregunta por cada pendiente (se hizo, no se hizo, pasarlo a la
  próxima noche o quitarlo), deja escribir una nota final y sella la bitácora. Lo que no se hizo queda anotado, salvo lo que no iba a la bitácora.
- Cuando sale el Sol y la bitácora sigue abierta, la app ofrece cerrarla. Si estaba cerrada a esa hora, lo ofrece la
  próxima vez que se abre. Nunca la sella sola.

### El reloj de la PC

Una PC puede andar segundos corrida sin que se note. La comprobación es la de Ephem Calc para Android (SNTP, RFC 4330):
tres intercambios con cada servidor (time.google.com, time.cloudflare.com, pool.ntp.org, time.windows.com) hasta tener
dos que contesten bien, y queda el de menor ida y vuelta; el error es la mitad de esa ida y vuelta. El signo también es el
de Ephem Calc: **UTC = reloj + desvío**, positivo si el reloj atrasa.

- La hora que se ve es la de la PC, sin corregir. La app no toca el reloj del sistema.
- Se comprueba con el botón o, si se marca en Preferencias, también al abrir (viene sin marcar). Los servidores ven la
  dirección de Internet de la PC, como con cualquier consulta.
- Una comprobación vale 12 horas, o hasta que alguien cambie la hora de la PC; después la app pide otra.
- Cada una queda en `reloj.csv`, y cada entrada de la bitácora guarda el desvío que tenía el reloj en ese momento, sin
  corregir la hora anotada. Las mediciones (0.3) harán lo mismo.

### El pronóstico y la red

Los datos son de [seeing-model](https://sculptor-astro.net/seeing-model/), el servicio de Sculptor Astro Soft. **Nada
se conecta sin que lo pidas o lo aceptes**: al abrir, la app pregunta (se puede dejar en sí o en no, en Preferencias) y
la capa de brillo pide solo mientras está prendida. Lo que se manda es el nombre del mosaico de 1° (unos 100 km) donde
está cada lugar: no van las coordenadas exactas ni ningún identificador. Todo lo demás anda sin conexión, con lo último
que se guardó.

- Cada vez que se pide se guarda el último pronóstico de cada lugar y se completan los que falten. Se
  piden solo los que el servicio dice que tiene (`ciclos` en `latest.json`, unos tres días), una vez cada uno. No hay ninguna tarea en segundo plano.
- El valor de un lugar es el del punto de la grilla (0,25°) que dice el contrato del servicio: el más cercano con tierra
  y, si el grado no tiene ninguno, el más cercano. Es la misma regla de Observatory y de la consulta por lugar del sitio:
  el mismo lugar da los mismos números en todos lados.
- Es un pronóstico numérico, no una medición, y el seeing no está calibrado. Es en el cenit y a 500 nm. **Ningún método
  es «el» seeing**: se muestran lado a lado, con su nombre, y no se promedian. Los totales juntan la atmósfera libre por
  Vernin-Tatarski con cada capa de suelo, no como suma: (libre^5/3 + suelo^5/3)^3/5.
- Cada valor es la media entre modelos (GFS, IFS, AIFS, ARPEGE, GEM e ICON, en los pronósticos de ahora); los ± y las
  franjas son la dispersión entre ellos, no una barra de error. Lo que es de un solo modelo lleva †: la capa de suelo y
  los totales, el rumbo del viento, la lluvia y el lifted index son del GFS. Lo que no viene queda vacío: no se rellena.
- El agua precipitable va con su nombre: no es la transparencia (el servicio no calcula extinción). El punto de rocío es
  la temperatura menos su diferencia con el rocío, las dos del mosaico.
- El pronóstico tiene un dato cada tres horas (los puntos del gráfico). La curva los une con un interpolador monótono:
  suaviza, pero entre dos datos nunca pasa de sus valores.
- El **cielo cubierto** es qué parte taparían las nubes según los modelos: el total, con su dispersión, y las capas baja,
  media y alta, que se superponen y por eso no se suman. (La probabilidad de nublado era del servicio anterior: la
  muestran solo sus pronósticos guardados.)
- La clase de Bortle sale del brillo del cenit con los cortes de Martínez-Ledesma et al. (2019). El mapa de brillo es
  provisorio: está calibrado solo en Uruguay.

`make test` comprueba la lectura de los mosaicos (con un mosaico real del servicio, formato 2, bajado el 29/12/2026, y
uno sintético del servicio anterior), la elección del punto de grilla, las noches, el archivo y las clases
de Bortle, el Sol y la Luna (la fase, contra el ejemplo 48.a de Meeus), la cuenta de
NTP y la bitácora: las reglas del sellado, el respaldo ZIP de ida y vuelta, el reconocimiento de los objetos y la THZ.

## Instalar

| Sistema | Cómo |
|---|---|
| **Windows** 7, 8, 8.1, 10 y 11 | [**Bajar el instalador**](https://github.com/sculptor-astro-soft/observatorium/releases/download/windows/observatorium-win7-setup.exe) y abrirlo ([más abajo](#windows-7-8-81-10-y-11)) |
| **GNU/Linux**: Slackware, Debian, Ubuntu, Fedora… | [con la suite](#con-la-suite) (`./install.sh observatorium`) o [compilando](#gnulinux) |
| **BSD**: FreeBSD (y GhostBSD), NetBSD | [con la suite](#con-la-suite) o [compilando con `gmake`](#bsd) |

### Windows 7, 8, 8.1, 10 y 11

Para **Windows 7 en adelante** (32 bits; anda también en Windows de 64) hay un instalador y una versión portable,
que se arman solos con cada cambio en `main`. Están en la versión
[«windows»](https://github.com/sculptor-astro-soft/observatorium/releases/tag/windows) del repositorio, junto al de la suite:

- **`observatorium-win7-setup.exe`**, el instalador: pone el programa en *Program Files\Sculptor
  Observatorium\Observatorium*, con el acceso en el grupo *Sculptor Observatorium* del menú Inicio (y, si se elige, en
  el escritorio).
- **`observatorium-win7-i686.zip`**, la versión portable: se descomprime en cualquier carpeta y se abre
  `bin\observatorium.exe`; no instala nada. `pruebas.cmd` corre las pruebas del núcleo.

Trae todo lo que necesita: GTK 2, las traducciones y su propio `curl.exe` para el pronóstico (Windows 7 no lo trae).
Tus archivos van en `%LOCALAPPDATA%\observatorium`, y lo que comparten las apps de la suite, en
`%LOCALAPPDATA%\sculptor-astro-soft`. Se desinstala desde *Agregar o quitar programas*: pregunta si se borran también
tus archivos (por omisión, no) y nunca toca lo compartido.

Se arma desde Linux, con la acción [`windows.yml`](../.github/workflows/windows.yml) del repositorio. A mano, desde la
carpeta del repositorio (qué hace falta, en [`windows/`](../windows/README.md)):

```sh
sh windows/build-deps.sh                          # la pila de GTK 2, una sola vez (unos 10 minutos)
sh windows/make-app.sh observatorium "$PWD/app"         # el zip
sh windows/make-installer.sh observatorium "$PWD/app"   # el instalador
```

Para instalar varias apps de una vez, el instalador de toda la suite (se eligen cuáles):
[**SculptorObservatorium-win7-setup.exe**](https://github.com/sculptor-astro-soft/observatorium/releases/download/windows/SculptorObservatorium-win7-setup.exe).

### Con la suite

Observatorium se puede instalar sola o junto con las demás apps con el instalador de
[Sculptor Observatorium](https://github.com/sculptor-astro-soft/observatorium):

```sh
git clone https://github.com/sculptor-astro-soft/observatorium.git
cd observatorium
./install.sh observatorium        # solo Observatorium; sin nombres, todas las apps
```

### Compilar desde el código

El código está en la carpeta `app/` del repositorio de la suite:

```sh
make            # el programa
make test       # las pruebas del núcleo, sin GTK
make asan       # las mismas con AddressSanitizer y UBSan
make install    # en /usr/local; PREFIX=/usr para /usr, DESTDIR para armar paquetes
```

Hace falta GTK 2.24 (con Cairo y Pango), zlib, gettext (`msgfmt`) y un compilador de C99. `curl` (o `wget`) baja el
pronóstico.

**Si falta algo**, `make` lo avisa antes de compilar y dice qué paquete instalar. Para comprobarlo a mano:

```sh
pkg-config --modversion gtk+-2.0      # tiene que decir 2.24.x
msgfmt --version                      # viene con gettext
```

Las pruebas (`make test`) no necesitan GTK: alcanza con un compilador de C y zlib.

#### GNU/Linux

**Slackware 15.0** (también de 32 bits): en una instalación completa está todo.

**Debian y Ubuntu:** GTK 2 sigue en los repositorios (Debian 12 y 13, Ubuntu 22.04 y 24.04).

```sh
sudo apt install build-essential pkg-config libgtk2.0-dev gettext git curl
git clone https://github.com/sculptor-astro-soft/observatorium.git
cd observatorium/app
make
make test
sudo make install          # o ./observatorium sin instalar
```

**Fedora:** `sudo dnf install gcc make pkgconf-pkg-config gtk2-devel gettext git curl`

#### BSD

**FreeBSD** (y GhostBSD), con GNU make (`curl`, para el pronóstico, es un paquete):

```sh
pkg install gtk2 pkgconf gettext-tools gmake git curl
git clone https://github.com/sculptor-astro-soft/observatorium.git
cd observatorium/app
gmake
gmake test
gmake install              # en /usr/local
```

**NetBSD**, con los paquetes de pkgsrc (`pkgin`) y GNU make. GTK y gettext quedan en `/usr/pkg`, y el
Makefile los busca ahí solo:

```sh
pkgin install gtk2+ pkg-config gettext-tools gmake git curl
git clone https://github.com/sculptor-astro-soft/observatorium.git
cd observatorium/app
gmake
gmake test
gmake install              # en /usr/local, como root (su, sudo o doas)
```

**OpenBSD y DragonFly:** lo mismo, con GTK 2 de sus paquetes (en OpenBSD, `pkg_add gtk+2 gettext-tools gmake git`) y
`gmake`.

### Desinstalar

```sh
./uninstall.sh                                    # desde el código fuente
/usr/local/share/observatorium/uninstall.sh       # sin el código: make install deja una copia
```

Borra **solo Observatorium**: el programa, sus datos, las traducciones, la entrada del menú, el ícono y la
documentación. Después **pregunta si se borran también tus archivos de Observatorium** (`~/.local/share/observatorium`,
con la bitácora y los pronósticos guardados, `~/.config/observatorium` y `~/.cache/observatorium`); por omisión se conservan. Si hace
falta, pide `sudo` (o `doas`) solo; los archivos que borra son los del usuario que lo llamó.

**Nunca toca lo que comparten todas las apps** (`~/.config/sculptor-astro-soft`: el idioma y el perfil del
observador). Eso se ofrece borrar solo al desinstalar la suite entera, con el `uninstall.sh` de la raíz del repositorio.

Busca solo dónde está instalada (si no, en `/usr/local`); para otro lugar, `--prefix`. Sin preguntas: `--purge` borra
también tus archivos y `--keep-data` los conserva; `--dry-run` muestra lo que borraría. `make uninstall` borra solo
lo instalado.

## Uso

```
observatorium                      # la ventana
observatorium --places             # los lugares del perfil compartido
observatorium --forecast           # el último pronóstico guardado del lugar por defecto
observatorium --forecast Rocha     # … de otro lugar
observatorium --update             # pide el pronóstico de todos los lugares y lo guarda
observatorium --log                # las sesiones de la bitácora
observatorium --log-export X.zip   # todas, en el respaldo de Observing Log
observatorium --log-import X.zip   # suma lo nuevo de un respaldo; no reemplaza ninguna sesión
observatorium --clock              # la hora y el desvío del reloj; termina en 2 si pasa de 0,5 s y en 1 si nadie contesta
```

## Datos y archivos

```
~/.config/sculptor-astro-soft/profile.json   el perfil compartido por la familia: observador, equipo y lugares
~/.config/observatorium/desktop.ini          preferencias de esta app
~/.local/share/observatorium/pronosticos/    los pronósticos: <lugar>/<AAAAMM>/<fecha y hora>.json
~/.local/share/observatorium/sessions/       la bitácora: una carpeta por sesión, con session.json y sus archivos
~/.local/share/observatorium/lists_manual.json   lo marcado a mano en las listas
~/.local/share/observatorium/planes/          los planes importados, por noche, y lo marcado como hecho
~/.local/share/observatorium/tareas.json     los recordatorios y las tareas (se olvidan a los 60 días)
~/.local/share/observatorium/reloj.csv       las comprobaciones del reloj: hora_utc, desvio_s, error_s, servidor
~/.cache/observatorium/                      los mosaicos del último pronóstico
```

Cada pronóstico guardado es un JSON con el punto de la grilla que se usó y todas sus horas, tal como lo publicó el
servicio (unos 10 KB). Quitar un lugar no borra los suyos.

El **perfil compartido** es el mismo `sculptor_profile.json` de las apps Android (versión 2). Las claves que esta app no
conoce se conservan. Al importar uno, el anterior queda al lado como `profile.json.anterior`.

Para probar sin el servidor, `tests/mktiles.py` arma un árbol con números inventados y
`OBSERVATORIUM_SEEING_MODEL` dice dónde buscarlo; para el reloj, `tests/fake_ntp.py` y `OBSERVATORIUM_NTP`.

El idioma se elige una vez para todas las apps de la suite y se guarda en `~/.config/sculptor-astro-soft/`.

## Créditos

- Pronóstico: seeing-model, Sculptor Astro Soft, con datos modificados de NOAA/NCEP GFS (dominio público), ECMWF IFS
  (CC BY 4.0) y DWD ICON (CC BY 4.0). Método del seeing: Ye (2011) y Trinquet y Vernin (2006).
- Brillo de cielo: NASA VIIRS Black Marble. Clases de Bortle: Martínez-Ledesma et al. (2019).
- El Sol y la Luna: J. Meeus, *Astronomical Algorithms*, 2.ª ed. (Willmann-Bell, 1998).
- La bitácora, las listas y sus datos: Observing Log, Sculptor Astro Soft. Lluvias de meteoros y THZ: lista de trabajo y
  fórmula de la International Meteor Organization.
- El reloj: SNTP, D. Mills, RFC 4330 (2006), como en Ephem Calc.
- La curva de los gráficos: Fritsch y Butland, *SIAM J. Sci. Stat. Comput.* 5, 300 (1984).
- El mapa: Natural Earth (dominio público).
- Fuentes de la presentación: Marcellus SC y EB Garamond (SIL Open Font License, ver `data/fonts`).
- Módulos comunes de la familia: `src/splash`, `src/i18n`, `src/app_icon`, `src/sculptor_icons`, `src/about`,
  `src/mapview` y `core/{profile,json,sastime,sas_compat}`, de Ephemerides.

## Autor

**MSc. Santiago Roland**, astrónomo, [Sculptor Astro Soft](https://sculptor-astro.net).

Para el desarrollo de esta aplicación se utilizó la asistencia de herramientas de inteligencia artificial.

## Licencia

GNU General Public License, versión 3 o posterior (ver [`LICENSE`](LICENSE)). © 2026 Santiago Roland, Sculptor Astro Soft.

Los datos de terceros conservan su licencia: ECMWF y DWD (CC BY 4.0), NOAA, NASA y Natural Earth (dominio público).
