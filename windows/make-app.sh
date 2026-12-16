#!/bin/sh
# windows/make-app.sh — una app de la suite para Windows 7 en adelante, en un zip portable:
#   sh windows/make-app.sh heliographia [carpeta-de-la-app]
# → windows/build/$ARCH/heliographia-win7-$ARCH.zip.  Se descomprime y se abre bin\heliographia.exe.
#
# La app se compila con su `make windows WINROOT=…` (necesita core/sas_compat en la app); por omisión, la de
# src/<app> (la que baja install.sh --fetch).  El zip tiene la estructura del programa de prueba:
#   bin\         la app, sus pruebas (test_core.exe) y las DLL de la pila
#   lib\gtk-2.0\ el motor del tema de Windows;  etc\gtk-2.0\gtkrc  el tema
#   share\<app>\ los datos de la app (su carpeta data\);  share\locale\  las traducciones de la app y de GTK
#   share\themes\
# No instala nada: se borra la carpeta y listo.  Los datos del usuario van a %LOCALAPPDATA%\<app>.

set -e
HERE=$(cd "$(dirname "$0")" && pwd)
TOP=$(cd "$HERE/.." && pwd)
ARCH=${ARCH:-i686}
HOST=$ARCH-w64-mingw32
WORK=$HERE/build/$ARCH
PREFIX=$WORK/root

APP=$1
[ -n "$APP" ] || { echo "Uso: sh windows/make-app.sh <app> [carpeta-de-la-app]"; exit 1; }
SRC=${2:-$TOP/src/$APP}
[ -f "$SRC/Makefile" ] || { echo "No está la app en $SRC (sh install.sh --fetch, o pasá la carpeta)"; exit 1; }
SRC=$(cd "$SRC" && pwd)
grep -q '^windows:' "$SRC/Makefile" || { echo "$APP todavía no compila para Windows (le falta make windows)"; exit 1; }
[ -f "$PREFIX/lib/pkgconfig/gtk+-2.0.pc" ] || { echo "Primero: sh windows/build-deps.sh"; exit 1; }

NAME=$APP-win7-$ARCH
OUT=$WORK/$NAME
LANGS="es en fr pt"

make -C "$SRC" windows WINROOT="$PREFIX" WINHOST=$HOST
B=$SRC/build-win

rm -rf "$OUT"; mkdir -p "$OUT/bin" "$OUT/etc/gtk-2.0" "$OUT/lib/gtk-2.0/2.10.0/engines" "$OUT/share/themes" \
    "$OUT/share/$APP" "$OUT/share/locale"

cp "$B/$APP.exe" "$OUT/bin/"
[ -f "$B/test_core.exe" ] && cp "$B/test_core.exe" "$OUT/bin/"

# las DLL de la pila (todas: GTK carga algunas recién al usarlas) y la de soporte de GCC
cp "$PREFIX"/bin/*.dll "$OUT/bin/"
GCCDLL=$($HOST-gcc -print-file-name=libgcc_s_dw2-1.dll)
[ -f "$GCCDLL" ] && cp "$GCCDLL" "$OUT/bin/"
cp "$PREFIX"/lib/gtk-2.0/2.10.0/engines/*.dll "$OUT/lib/gtk-2.0/2.10.0/engines/"
cp -R "$PREFIX/share/themes/MS-Windows" "$PREFIX/share/themes/Raleigh" "$OUT/share/themes/"
printf 'gtk-theme-name = "MS-Windows"\r\n' > "$OUT/etc/gtk-2.0/gtkrc"

# los datos de la app y sus traducciones; de GTK, GLib y ATK, las de los mismos idiomas (los botones
# «Guardar», «Cancelar» y el diálogo de abrir archivos)
[ -d "$SRC/data" ] && cp -R "$SRC/data/." "$OUT/share/$APP/"
for l in $LANGS; do
    d=$OUT/share/locale/$l/LC_MESSAGES
    mkdir -p "$d"
    [ -f "$B/locale/$l/LC_MESSAGES/$APP.mo" ] && cp "$B/locale/$l/LC_MESSAGES/$APP.mo" "$d/"
    for mo in gtk20 gtk20-properties glib20 atk10; do
        [ -f "$PREFIX/share/locale/$l/LC_MESSAGES/$mo.mo" ] && cp "$PREFIX/share/locale/$l/LC_MESSAGES/$mo.mo" "$d/"
    done
    rmdir "$d" "${d%/LC_MESSAGES}" 2>/dev/null || true
done

for f in README.md LICENSE; do [ -f "$SRC/$f" ] && cp "$SRC/$f" "$OUT/$f.txt"; done
sed -i 's/$/\r/' "$OUT"/*.txt

$HOST-strip "$OUT"/bin/*.exe "$OUT"/bin/*.dll "$OUT"/lib/gtk-2.0/2.10.0/engines/*.dll
sh "$HERE/check-dlls.sh" "$OUT"

printf '@echo off\r\n"%%~dp0bin\\test_core.exe"\r\npause\r\n' > "$OUT/pruebas.cmd"

cat > "$OUT/LEEME.txt" <<EOF
$APP para Windows 7 en adelante (prueba)

1. Descomprimir la carpeta en cualquier lugar (también un pendrive).
2. Abrir bin\\$APP.exe.
3. pruebas.cmd corre las pruebas del núcleo (bin\\test_core.exe) en una ventana de comandos:
   tiene que terminar con «0 fallas».

No instala nada ni toca el registro. Para borrarlo, borrar la carpeta. Lo que guarda la app (observaciones,
registros) queda en %LOCALAPPDATA%\\$APP; el idioma, en %LOCALAPPDATA%\\sculptor-astro-soft.
EOF
sed -i 's/$/\r/' "$OUT/LEEME.txt"
# con la marca de UTF-8 al principio, el Bloc de notas de Windows 7 muestra bien las tildes
for f in "$OUT"/*.txt; do printf '\357\273\277' | cat - "$f" > "$f.bom" && mv "$f.bom" "$f"; done

(cd "$WORK" && rm -f "$NAME.zip" && zip -qr9 "$NAME.zip" "$NAME")
echo "$WORK/$NAME.zip ($(du -h "$WORK/$NAME.zip" | cut -f1))"
