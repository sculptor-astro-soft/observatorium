# Sculptor Observatorium

*The Sculptor Astro Soft desktop suite*

**Sculptor Observatorium** es la suite de escritorio de [Sculptor Astro Soft](https://github.com/sculptor-astro-soft)
para aficionados y estudiantes: mapas estelares, procesamiento y fotometría, astrometría, el Sol, la Luna, los
planetas, óptica, órbitas y efemérides, instalados juntos. C + GTK2, GPL v3.

*Sculptor Observatorium: the Sculptor Astro Soft desktop suite for amateur astronomers and students. Star charts,
image processing and photometry, astrometry, the Sun, the Moon, planets, optics, orbits and ephemerides, installed
together. C + GTK2, GPL v3.*

Este repo no tiene el código de las apps: cada una está en su propio repo y compila sola desde ahí. Acá está lo que
las junta: la lista de apps con la versión probada de cada una, un instalador que baja, compila, prueba e instala
todas en el mismo lugar, el tarball para instalar sin red, los datos comunes y los paquetes.

## Las apps

| App | Qué hace | Versión para Android |
|---|---|---|
| [Uranographia](https://github.com/sculptor-astro-soft/uranographia) | mapas estelares estilo atlas clásico + SkyView | `uranographia-android` |
| [Photometria](https://github.com/sculptor-astro-soft/photometria) | procesamiento: calibración, alineado, apilado, fotometría, extinción | — |
| [Astrographia](https://github.com/sculptor-astro-soft/astrographia) | astrometría, reportes ADES al MPC, órbitas; resuelve placas (WCS) | — |
| [Heliographia](https://github.com/sculptor-astro-soft/heliographia) | manchas solares, número de Wolf, fichas selladas | `wolfcounter-android` |
| [Selenographia](https://github.com/sculptor-astro-soft/selenographia) | la Luna: efeméride, mapa con libración y nombres IAU, observaciones | — |
| [Planetographia](https://github.com/sculptor-astro-soft/planetographia) | videos planetarios: calidad de cuadros, alineado, apilado, wavelets | `planetary-android` |
| [Telescopium](https://github.com/sculptor-astro-soft/telescopium) | simulación de la óptica del telescopio, star test y seeing | `startest-android`, `seeing-android` |
| [Mechanica](https://github.com/sculptor-astro-soft/mechanica) | integración numérica de 2, 3 y N cuerpos | `nbody-android` |
| [Ephemerides](https://github.com/sculptor-astro-soft/ephemerides) | efemérides, eclipses, ocultaciones y planificación de la noche | `ephemcalc-android`, `starplanner-android` |

Son una suite porque comparten el diseño y unos módulos idénticos: la pantalla de inicio con el medallón de cada
una (dorado sobre azul noche, el aro de astrolabio, Marcellus SC y EB Garamond), la barra de íconos de 20 px, la
ventana GTK2 clásica con visión nocturna y F1, el idioma elegido una vez para todas (es, en, fr, pt) y el perfil
del observador compartido en `~/.config/sculptor-astro-soft/`. Y se pasan trabajo: Astrographia escribe el WCS que
usan Photometria y Uranographia; Planetographia apila para Selenographia, Heliographia y Photometria; Uranographia
arma los campos; Ephemerides planifica la noche.

El nombre de producto lleva «Sculptor» adelante (*Sculptor Photometria*, paquete `sculptor-photometria`); los
comandos, los repos y las carpetas, no (`photometria`, `~/.config/photometria`).

## Instalar

```sh
git clone https://github.com/sculptor-astro-soft/observatorium
cd observatorium
./install.sh
```

`install.sh` verifica las dependencias, baja cada app en la versión de `apps.txt` (a `src/`), la compila, corre sus
pruebas y la instala en `/usr/local` (con `sudo` para ese paso si hace falta), y después instala los datos comunes y
el grupo **Sculptor Observatorium** del menú, que reúne todas las apps.

```sh
./install.sh photometria astrographia      # solo algunas
./install.sh --prefix=$HOME/.local         # en tu carpeta, sin root
./install.sh -j4                           # compilar con 4 trabajos
./install.sh --list                        # las apps, su versión y qué hay en src/
./install.sh --check                       # solo las dependencias
./install.sh --help
```

### Desinstalar

```sh
./uninstall.sh                     # todas las apps y lo común de la suite (o: make uninstall)
./uninstall.sh photometria         # solo esa app
./uninstall.sh --prefix=$HOME/.local
./uninstall.sh --dry-run           # muestra lo que borraría, sin borrar nada
```

Borra todo lo que instaló `install.sh` y deja el sistema como estaba: los programas, sus datos, las traducciones,
la documentación, los íconos, el grupo «Sculptor Observatorium» del menú y las carpetas que quedaron vacías. Busca
solo dónde está instalado (si no, `/usr/local`) y usa `sudo` si hace falta. Para cada app usa su propio
`uninstall.sh` cuando lo tiene.

Después **pregunta una vez** si se borran también tus archivos: las observaciones (`~/.local/share/‹app›`), las
preferencias (`~/.config/‹app›`) y la caché. Por omisión se conservan. `--purge` los borra sin preguntar (y, si no
queda ninguna app, también `~/.config/sculptor-astro-soft`, con el idioma y el perfil del observador), y
`--keep-data` los conserva sin preguntar. Con `--prefix=$HOME/.local`, la carpeta de datos instalada es la misma
de las observaciones: ahí se borra solo lo que instaló la app.

### Dependencias

Un compilador de C, GNU make, pkg-config, GTK 2.24 con sus archivos de desarrollo, gettext (`msgfmt`) y git (o curl
o wget) para bajar las apps. `install.sh --check` dice qué falta y cómo instalarlo.

- **Slackware 15.0** (también 32 bits): en una instalación completa está todo.
- **Debian y Ubuntu:** `sudo apt install build-essential pkg-config libgtk2.0-dev gettext curl git`
- **Fedora:** `sudo dnf install gcc make pkgconf-pkg-config gtk2-devel gettext git curl`
- **Los BSD** (a futuro): GNU make se llama `gmake`; `install.sh` lo usa solo.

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

## Paquetes

- **Debian y Ubuntu:** `make deb` arma en `dist/deb/` un `sculptor-<app>` por app y el metapaquete
  `sculptor-observatorium` (los datos comunes, y depende de todas las apps en la versión de `apps.txt`).
  Se instalan con `sudo apt install ./dist/deb/*.deb`. No hace falta root para armarlos.
- **Slackware:** los SlackBuilds se arman más adelante, para todas las apps juntas, cuando estén terminadas
  y con sus dependencias. Mientras tanto, en Slackware 15.0 se instala con `./install.sh`.

Mientras las apps no publiquen versiones con tag, la versión del paquete lleva el commit probado:
`0.1~dev+gc6e1a9e`.

## Qué hay en el repo

| | |
|---|---|
| `apps.txt` | cada app con su versión y la ref (tag o commit) probada en conjunto |
| `install.sh` | el instalador (sh de POSIX) |
| `Makefile` | `make dist`, `make install-data`, `make deb`, `make check` |
| `data/` | lo común: las fuentes (Marcellus SC, EB Garamond, con su OFL), el ícono de la constelación de Sculptor y el `.directory` del menú |
| `tools/menu.sh` | arma el grupo «Sculptor Observatorium» del menú XDG desde `apps.txt` |
| `tools/sculptor_icon.py` | dibuja el ícono de la constelación (`make icon`, necesita `rsvg-convert`) |
| `packaging/` | los paquetes Debian y sus descripciones |
| `tests/` | `make check` |

Los datos comunes se instalan en `PREFIX/share/sculptor-astro-soft/` (`fonts/`, `icons/`), el ícono en el tema
hicolor como `sculptor-astro-soft`, y el menú en `/etc/xdg/menus/applications-merged/` (en `~/.config/menus/` si el
PREFIX está dentro de tu carpeta; en los BSD, `PREFIX/etc/xdg/`). Las apps aparecen en el submenú y también en sus
categorías de siempre (Educación, Ciencia...).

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
