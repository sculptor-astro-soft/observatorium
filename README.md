# Sculptor Observatorium

*The Sculptor Astro Soft desktop suite*

**Sculptor Observatorium** es la suite de escritorio de [Sculptor Astro Soft](https://github.com/sculptor-astro-soft)
para aficionados y estudiantes: los lugares de observación con su pronóstico, mapas estelares, procesamiento y
fotometría, astrometría, el Sol, la Luna, los planetas, óptica, órbitas y efemérides, instalados juntos. C + GTK2, GPL
v3.

*Sculptor Observatorium: the Sculptor Astro Soft desktop suite for amateur astronomers and students. Observing places
and their seeing forecast, star charts, image processing and photometry, astrometry, the Sun, the Moon, planets,
optics, orbits and ephemerides, installed together. C + GTK2, GPL v3.*

**Observatorium es también una app**, una más de las diez: el punto de partida del observador, con sus lugares, la noche
que viene en cada uno, su bitácora de observación y las demás apps a un clic. Se instala sola o con la suite, como cualquiera de las otras. En la
documentación, «la suite» es el conjunto y «Observatorium» a secas, el programa.

El código de Observatorium está en este repo, en [`app/`](app/README.md). Las demás apps están cada una en el suyo y
compilan solas desde ahí. Acá está también lo que las junta: la lista de apps con la versión probada de cada una, un
instalador que baja, compila, prueba e instala todas en el mismo lugar, el tarball para instalar sin red, los datos
comunes y los paquetes.

## Las apps

| App | Qué hace | Versión para Android |
|---|---|---|
| [Observatorium](app/README.md) | el punto de partida: tus lugares, el pronóstico de seeing y de nubes, el brillo de cielo, la bitácora de observación, la hora y las demás apps | `observatory-android` |
| [Uranographia](https://github.com/sculptor-astro-soft/uranographia) | mapas estelares estilo atlas clásico + SkyView | `uranographia-android` |
| [Photometria](https://github.com/sculptor-astro-soft/photometria) | procesamiento: calibración, alineado, apilado, fotometría, extinción | — |
| [Astrometria](https://github.com/sculptor-astro-soft/astrometria) | astrometría, reportes ADES al MPC, órbitas; resuelve placas (WCS) | — |
| [Heliographia](https://github.com/sculptor-astro-soft/heliographia) | manchas solares, número de Wolf, fichas selladas | `wolfcounter-android` |
| [Selenographia](https://github.com/sculptor-astro-soft/selenographia) | la Luna: efeméride, mapa con libración y nombres IAU, observaciones | — |
| [Planetographia](https://github.com/sculptor-astro-soft/planetographia) | videos planetarios: calidad de cuadros, alineado, apilado, wavelets | `planetary-android` |
| [Telescopium](https://github.com/sculptor-astro-soft/telescopium) | simulación de la óptica del telescopio, star test y seeing | `startest-android`, `seeing-android` |
| [Mechanica](https://github.com/sculptor-astro-soft/mechanica) | integración numérica de 2, 3 y N cuerpos | `nbody-android` |
| [Ephemerides](https://github.com/sculptor-astro-soft/ephemerides) | efemérides, eclipses, ocultaciones y planificación de la noche | `ephemcalc-android`, `starplanner-android` |

<img src="app/docs/captura.png" alt="Observatorium: la noche que viene en el lugar elegido (datos de prueba)" width="700">

*Observatorium, la app: la noche del lugar elegido (datos de prueba).*

Son una suite porque comparten el diseño y unos módulos idénticos: la pantalla de inicio con el medallón de cada
una (dorado sobre azul noche, el aro de astrolabio, Marcellus SC y EB Garamond), la barra de íconos de 20 px, la
ventana GTK2 clásica con visión nocturna y F1, el idioma elegido una vez para todas (es, en, fr, pt) y el perfil
del observador compartido en `~/.config/sculptor-astro-soft/`. Y se pasan trabajo: Astrometria escribe el WCS que
usan Photometria y Uranographia; Planetographia apila para Selenographia, Heliographia y Photometria; Uranographia
arma los campos; Ephemerides planifica la noche; Observatorium dice cómo viene y abre las demás.

El nombre de producto lleva «Sculptor» adelante (*Sculptor Photometria*, paquete `sculptor-photometria`); los
comandos, los repos y las carpetas, no (`photometria`, `~/.config/photometria`).

## Instalar

| Sistema | Cómo |
|---|---|
| **Windows** 7, 8, 8.1, 10 y 11 | [**Bajar el instalador**](https://sculptor-astro.net/escritorio/suite.html) y abrirlo ([más abajo](#windows-7-8-81-10-y-11)) |
| **GNU/Linux**: Slackware, Debian, Ubuntu, Fedora… | clonar este repo y `./install.sh` ([más abajo](#gnulinux-y-bsd)) |
| **BSD**: FreeBSD (y GhostBSD), NetBSD | lo mismo, con `gmake` instalado ([más abajo](#gnulinux-y-bsd), y [`bsd/`](bsd/README.md)) |

Cada app se puede instalar también sola: el README de cada una tiene los mismos pasos por sistema. Observatorium sola:
en Windows, con [**su instalador**](https://sculptor-astro.net/escritorio/observatorium.html); en GNU/Linux y BSD, con
`./install.sh observatorium` ([más detalles](app/README.md#instalar)).

### Windows 7, 8, 8.1, 10 y 11

El instalador de la suite para **Windows 7 en adelante** (7, 8, 8.1, 10 y 11, de 32 bits; anda también en los de 64)
se consigue en la [página de Sculptor Observatorium](https://sculptor-astro.net/escritorio/suite.html), junto con el
de cada programa por separado. Instala en `Archivos de programa\Sculptor Observatorium`, con la carpeta «Sculptor
Observatorium» en el menú Inicio, y se desinstala desde **Agregar o quitar programas**. Trae todo lo que hace falta
(GTK 2, las fuentes y las traducciones): no hay que instalar nada más. Como no está firmado, Windows puede avisar al
abrir el instalador: «Más información» → «Ejecutar de todas formas».

El instalador trae las diez apps ya compiladas (se puede elegir cuáles). Al desinstalar pregunta aparte si borrar los
archivos que generaron las apps y lo compartido (idioma, perfil del observador). Lo que guardan las apps va a
`%LOCALAPPDATA%\<app>`.

Se arma desde Linux: `sh windows/build-deps.sh`, `sh install.sh --fetch` y `sh windows/make-suite.sh` (ver
[`windows/`](windows/README.md)). La acción `.github/workflows/windows.yml` lo compila en cada cambio para comprobar
que no se rompe, pero no lo publica.

### GNU/Linux y BSD

```sh
git clone https://github.com/sculptor-astro-soft/observatorium
cd observatorium
./install.sh
```

`install.sh` verifica las dependencias, baja cada app en la versión de `apps.txt` (a `src/`), la compila, corre sus
pruebas y la instala en `/usr/local` (con `sudo` para ese paso si hace falta), y después instala los datos comunes y
el grupo **Sculptor Observatorium** del menú, que reúne todas las apps.

```sh
./install.sh observatorium                 # solo Observatorium, la app
./install.sh photometria astrometria      # solo algunas
./install.sh --prefix=$HOME/.local         # en tu carpeta, sin root
./install.sh -j4                           # compilar con 4 trabajos
./install.sh --list                        # las apps, su versión y qué hay en src/
./install.sh --check                       # solo las dependencias
./install.sh --help
```

### Dependencias

Un compilador de C, GNU make, pkg-config, GTK 2.24 con sus archivos de desarrollo, gettext (`msgfmt`) y git (o curl
o wget) para bajar las apps. `install.sh --check` dice qué falta y cómo instalarlo.

**GNU/Linux**

- **Slackware 15.0** (también 32 bits): en una instalación completa está todo.
- **Debian y Ubuntu:** `sudo apt install build-essential pkg-config libgtk2.0-dev gettext curl git`
- **Fedora:** `sudo dnf install gcc make pkgconf-pkg-config gtk2-devel gettext git curl`

**BSD**: GNU make se llama `gmake` e `install.sh` lo usa solo; para instalar pide `sudo` o `doas` (o correrlo como
root). GTK y gettext se toman de los paquetes, que en NetBSD quedan en `/usr/pkg`.

- **FreeBSD** (y GhostBSD): `pkg install gtk2 pkgconf gettext-tools gmake git curl`
- **NetBSD:** `pkgin install gtk2+ pkg-config gettext-tools gmake git curl`
- OpenBSD y DragonFly, en [`bsd/README.md`](bsd/README.md).

Para comprobar a mano: `pkg-config --modversion gtk+-2.0` tiene que decir 2.24.x, y `msgfmt --version` tiene que
responder.

### Sin red

```sh
make dist        # en una máquina con red: dist/sculptor-observatorium-0.1.tar.gz
```

El tarball lleva la suite y las fuentes de todas las apps en la versión de `apps.txt`. En la otra máquina:

```sh
tar xzf sculptor-observatorium-0.1.tar.gz
cd sculptor-observatorium-0.1
./install.sh
```

## Desinstalar

```sh
cd observatorium
./uninstall.sh
```

`uninstall.sh` muestra todo lo que va a borrar y pregunta antes de hacerlo:

- **Las apps:** de cada una borra el programa, sus datos, traducciones, documentación, ícono y entrada del menú. Usa
  el `uninstall.sh` de la app si lo tiene; si no, borra lo mismo por nombre, así que alcanza con el repo de la suite.
- **Los datos comunes y el menú de la suite:** se borran solo si no queda ninguna app de la suite instalada en ese
  PREFIX. Si desinstalás algunas, las demás siguen andando.

Después hace **dos preguntas**, y por omisión conserva todo (así una instalación nueva los vuelve a usar):

1. **Los archivos de cada app:** observaciones, preferencias, catálogos bajados, integraciones, caché
   (`~/.local/share/‹app›`, `~/.config/‹app›`, `~/.cache/‹app›`).
2. **Lo compartido por todas las apps:** `~/.config/sculptor-astro-soft/`, con el idioma y el perfil del observador
   (sitios y equipo). Solo se pregunta si no queda ninguna app de la suite instalada.

Lo compartido solo lo ofrece borrar este script, el de la suite. El `uninstall.sh` de cada app borra únicamente esa
app y pregunta solo por sus archivos.

Con `--prefix=$HOME/.local`, la carpeta de datos que instala cada app es la misma donde guarda tus observaciones: si
las conservás, se borra solo lo que instaló la app.

```sh
./uninstall.sh photometria                 # solo algunas
./uninstall.sh --prefix=$HOME/.local       # las que instalaste en tu carpeta (el mismo --prefix de install.sh)
./uninstall.sh -n                          # solo muestra qué borraría
./uninstall.sh -y                          # sin preguntar; los archivos de usuario se conservan
./uninstall.sh -y --purge                  # sin preguntar, y borra también tus archivos y lo compartido
./uninstall.sh -y --purge --keep-shared    # borra tus archivos de las apps, pero conserva lo compartido
./uninstall.sh --help
```

`make uninstall PREFIX=...` hace lo mismo. Si el PREFIX no se puede escribir, el borrado usa `sudo`. Los archivos de
usuario son los de quien corre el script; con `sudo`, los de quien lo llamó. Las fuentes que bajó `install.sh`
quedan en `src/`: si no las querés, borrá la carpeta del repo.

## Paquetes

- **Debian y Ubuntu:** `make deb` arma en `dist/deb/` un `sculptor-<app>` por app y el metapaquete
  `sculptor-observatorium` (los datos comunes, y depende de todas las apps en la versión de `apps.txt`). Como ese nombre
  es el de la suite, el paquete de la app Observatorium es `sculptor-observatorium-app`.
  Se instalan con `sudo apt install ./dist/deb/*.deb`. No hace falta root para armarlos.
- **Slackware:** los SlackBuilds se arman más adelante, para todas las apps juntas, cuando estén terminadas
  y con sus dependencias. Mientras tanto, en Slackware 15.0 se instala con `./install.sh`.

Mientras las apps no publiquen versiones con tag, la versión del paquete lleva el commit probado:
`0.1~dev+gc6e1a9e`.

## Qué hay en el repo

| | |
|---|---|
| `app/` | la app Observatorium |
| `apps.txt` | cada app con su versión y la ref (tag o commit; `app` es la de este repo) probada en conjunto |
| `install.sh` | el instalador (sh de POSIX) |
| `uninstall.sh` | el desinstalador: las apps, los datos comunes y, si se quiere, los archivos de usuario y lo compartido |
| `tools/app-uninstall.sh` | la copia de referencia del `uninstall.sh` de cada app (módulo común, idéntico en todas salvo `APP=` y `NAME=`) |
| `Makefile` | `make dist`, `make install-data`, `make uninstall`, `make deb`, `make check` |
| `data/` | lo común: las fuentes (Marcellus SC, EB Garamond, con su OFL), el ícono de la constelación de Sculptor y el `.directory` del menú |
| `tools/menu.sh` | arma el grupo «Sculptor Observatorium» del menú XDG desde `apps.txt` |
| `tools/sculptor_icon.py` | dibuja el ícono de la constelación (`make icon`, necesita `rsvg-convert`) |
| `packaging/` | los paquetes Debian y sus descripciones |
| `windows/` | la pila de GTK2 para Windows 7 y el zip de cada app (ver `windows/README.md`) |
| `bsd/` | FreeBSD y los otros BSD: `sas-bsd.mk` (común a todas las apps), `check-app.sh` y la guía (`bsd/README.md`) |
| `tools/banner/` | el banner de cada app para su README: su pantalla de inicio, dibujada a PNG con su propio `splash.c` |
| `tests/` | `make check` |

Los datos comunes se instalan en `PREFIX/share/sculptor-astro-soft/` (`fonts/`, `icons/`), el ícono en el tema
hicolor como `sculptor-astro-soft`, y el menú en `/etc/xdg/menus/applications-merged/` (en `~/.config/menus/` si el
PREFIX está dentro de tu carpeta; en los BSD, `PREFIX/etc/xdg/`). Las apps aparecen en el submenú y también en sus
categorías de siempre (Educación, Ciencia...).

## El grupo del menú

Las apps se reúnen en el menú del escritorio en un grupo que se llama como la suite: **Sculptor Observatorium**
(decidido el 16-dic-2026), como hacen LibreOffice u Office con sus carpetas. En Windows, la carpeta del
menú Inicio se llama igual. «Sculptor Astro Soft» queda como la firma del autor: la pantalla de inicio,
«Acerca de», los README y la web.

- Cada app va en el grupo con su nombre solo (`Name=Photometria` en su `.desktop`), sin el prefijo «Sculptor».
- El nombre del grupo está en `data/sculptor-astro-soft.directory` (`Name=`) y en `tools/menu.sh` (`<Name>`). Los
  archivos siguen llamándose `sculptor-astro-soft.*`, para que una instalación nueva reemplace a la anterior.
- `make check` falla si el grupo deja de llamarse «Sculptor Observatorium».

## Una versión nueva de la suite

1. Cambiar la ref de las apps en `apps.txt`.
2. `./install.sh --build` (baja, compila y corre todas las pruebas), y probar las apps juntas.
3. `make check`, subir `VERSION`, y una rama con su PR.

## Más adelante

- La copia de referencia de los módulos comunes (`splash`, `i18n`, `app_icon`, `sculptor_icons`, `core/profile`)
  y un script que los sincroniza en cada app.
- Los SlackBuilds de todas las apps (y la cola para sbopkg/slackrepo), cuando estén terminadas.
- pkgsrc para los BSD.

## Licencia

GPL v3 (`LICENSE`). Las fuentes Marcellus SC y EB Garamond tienen la SIL Open Font License (`data/fonts/OFL-*.txt`).
