#!/bin/sh
# windows/make-installer.sh — el instalador de una app de la suite para Windows 7 en adelante (NSIS):
#   sh windows/make-app.sh <app> [carpeta-de-la-app]      # primero, la carpeta portable
#   sh windows/make-installer.sh <app> [carpeta-de-la-app]
# → windows/build/$ARCH/<app>-<versión>-setup-win7-$ARCH.exe
#
# Instala en «Archivos de programa\Sculptor Astro Soft\<Nombre>», con acceso en el menú Inicio, en el escritorio
# (opcional) y en «Agregar o quitar programas»; el desinstalador no toca lo que guarda la app en %LOCALAPPDATA%.
# Necesita makensis (Debian/Ubuntu: apt install nsis). El script está en windows/app-installer.nsi.
#
# El nombre que ve el usuario sale de la línea NAME= del uninstall.sh de la app (el común de la familia) y la
# versión, del #define …_VERSION de src/version.h (o de VERSION=…; o se pasa en VERSION).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
TOP=$(cd "$HERE/.." && pwd)
ARCH=${ARCH:-i686}
WORK=$HERE/build/$ARCH

APP=$1
[ -n "$APP" ] || { echo "Uso: sh windows/make-installer.sh <app> [carpeta-de-la-app]"; exit 1; }
SRC=${2:-$TOP/src/$APP}
[ -f "$SRC/Makefile" ] || { echo "No está la app en $SRC (sh install.sh --fetch, o pasá la carpeta)"; exit 1; }
SRC=$(cd "$SRC" && pwd)
DIR=$WORK/$APP-win7-$ARCH
[ -f "$DIR/bin/$APP.exe" ] || { echo "Primero: sh windows/make-app.sh $APP $SRC"; exit 1; }
command -v makensis >/dev/null || { echo "Falta makensis (Debian/Ubuntu: apt install nsis)"; exit 1; }

NAME=$(sed -n 's/^NAME=//p' "$SRC/uninstall.sh" 2>/dev/null | head -1)
[ -n "$NAME" ] || NAME=$APP
if [ -z "$VERSION" ]; then
    VERSION=$(sed -n 's/^#define [A-Z_]*VERSION "\([0-9.]*\)".*/\1/p' "$SRC"/src/version.h "$SRC"/ui/version.h 2>/dev/null | head -1)
fi
[ -n "$VERSION" ] || { echo "No encuentro la versión de $APP (src/version.h); pasala en VERSION=…"; exit 1; }
# NSIS pide cuatro números (0.10 → 0.10.0.0); más de dos, se recortan
VER2=$(echo "$VERSION" | cut -d. -f1-2)

ICON=$(ls "$SRC"/art/icon/"$APP".ico 2>/dev/null | head -1)
[ -n "$ICON" ] || { echo "Falta art/icon/$APP.ico en $SRC"; exit 1; }

OUT=$WORK/$APP-$VERSION-setup-win7-$ARCH.exe
makensis -V2 -INPUTCHARSET UTF8 \
    -DAPP="$APP" -DNAME="$NAME" -DVERSION="$VER2" -DARCH="$ARCH" \
    -DSRCDIR="$DIR" -DICON="$ICON" -DOUTFILE="$OUT" \
    "$HERE/app-installer.nsi"
echo "$OUT ($(du -h "$OUT" | cut -f1))"
