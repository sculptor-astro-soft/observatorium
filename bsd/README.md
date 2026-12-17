# Sculptor Observatorium en FreeBSD

Las apps de escritorio compilan en **FreeBSD** (y, con lo mismo, en NetBSD, OpenBSD y DragonFly) desde el mismo
código y el mismo Makefile que en Linux, con **GNU make** (`gmake`). FreeBSD es el BSD de referencia: es el que
más se usa en el escritorio. Lo que lo diferencia de NetBSD (los paquetes en `/usr/pkg`, el compilador GCC) se
revisa desde Linux con `check-app.sh`.

## Instalar en FreeBSD

```sh
pkg install gtk2 pkgconf gettext-tools gmake git
git clone https://github.com/sculptor-astro-soft/observatorium && cd observatorium
./install.sh                      # con gmake; instala en /usr/local (pide sudo o doas)
```

GhostBSD (FreeBSD con escritorio) sirve igual. Una app sola: `gmake`, `gmake test`, `gmake install`.

## Instalar en NetBSD

```sh
pkgin install gtk2+ pkg-config gettext-tools gmake git curl
git clone https://github.com/sculptor-astro-soft/observatorium && cd observatorium
./install.sh                      # con gmake; instala en /usr/local (pide sudo o doas, o correrlo como root)
```

GTK y gettext quedan en `/usr/pkg`: `sas-bsd.mk` los busca ahí solo. Con `--prefix=/usr/pkg` las apps quedan junto
a los paquetes.

## Qué cambia respecto de Linux

| Qué | En Linux | En los BSD | Dónde se resuelve |
|---|---|---|---|
| `make` | GNU make | BSD make: los Makefile piden **gmake** | `install.sh` usa gmake solo |
| gettext (`libintl`) | dentro de glibc | en los paquetes: `-I$(LOCALBASE)/include`, `-lintl` | `tools/sas-bsd.mk` |
| Paquetes de terceros | `/usr` | `/usr/local` (FreeBSD), `/usr/pkg` (NetBSD) | `LOCALBASE` en `sas-bsd.mk` |
| Compilador | GCC | **clang** (FreeBSD), GCC (NetBSD) | `check-app.sh` compila con clang |
| `install -D` | crea las carpetas | en FreeBSD **es otra opción** (DESTDIR) | `install -d` antes, `install -m` después |
| `sed -i`, `readlink -f`, `cp -a`, `nproc` | GNU | distintos o no están | no usarlos en Makefile ni scripts |
| Permisos de administrador | sudo | sudo o **doas** | `install.sh`, `uninstall.sh`, `tools/app-uninstall.sh` |
| `/proc` | montado | no viene montado | `/proc/self/exe` → `/proc/curproc/exe` → `DATADIR` (ya está así) |

## Pasar una app (una rama y un PR por app)

1. Copiar `bsd/sas-bsd.mk` a `tools/sas-bsd.mk` de la app, **tal cual**.
2. En el Makefile, después de `CFLAGS`/`LDLIBS`:
   ```make
   # FreeBSD y los otros BSD: gettext está en los paquetes (LOCALBASE), no en el sistema
   include tools/sas-bsd.mk
   CFLAGS  += $(SAS_CPPFLAGS)
   LDLIBS  += $(SAS_LIBS)
   ```
   Si una regla no usa `CFLAGS` o `LDLIBS` (pruebas, `asan`, herramientas), agregarle `$(SAS_CPPFLAGS)` al
   compilar y `$(SAS_LIBS)` al enlazar. Si la app usa otros nombres (`LIBS`, `WARN`…), sumarlo a esos.
3. En los mensajes de error del Makefile (falta GTK, falta msgfmt), agregar
   `FreeBSD: pkg install gtk2 pkgconf gettext-tools gmake`.
4. Cambiar cada `install -D…` por `install -d CARPETA` seguido de `install -m …`.
5. Copiar `tools/app-uninstall.sh` de observatorium como `uninstall.sh` de la app (cambiando solo `APP=` y
   `NAME=`): acepta doas.
6. Correr desde observatorium `sh bsd/check-app.sh ../<app>` hasta que diga «Listo para probar en FreeBSD»:
   arreglar los avisos de clang y lo que marque como solo de GNU o de Linux.
7. En el README de la app, en «Instalar», la tabla por sistema y, en «Compilar», una parte **BSD** con los pasos
   de FreeBSD (`pkg install …`) y de NetBSD (`pkgin install gtk2+ pkg-config …`), los dos con `gmake` (ver el de
   Heliographia).

Lo que es propio de una app (por ejemplo, el gráfico del procesador de Mechanica, que lee `/proc/stat`) va con
`#ifdef __FreeBSD__` / `__NetBSD__` / `__OpenBSD__`, y si no hay cómo, que la app siga andando sin eso.

## Probar

`check-app.sh` no reemplaza un FreeBSD de verdad: al final hay que compilar y abrir la app en una máquina virtual
con FreeBSD o GhostBSD (`gmake`, `gmake test`, abrir una imagen, `gmake install` y verla en el menú).
