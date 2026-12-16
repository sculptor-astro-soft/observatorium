#!/bin/sh
# windows/make-test.sh — compila sas-prueba.exe con la pila de build-deps.sh y arma un zip portable para probar
# en Windows: windows/build/$ARCH/sas-prueba-win7-$ARCH.zip. Se descomprime y se abre bin\sas-prueba.exe.
#
# La estructura es la que van a tener las apps: bin\ (programas y DLL), lib\gtk-2.0\ (motor del tema de Windows),
# etc\gtk-2.0\gtkrc, share\themes\, share\fonts\ (las fuentes de la presentación), share\icons\.

set -e
HERE=$(cd "$(dirname "$0")" && pwd)
TOP=$(cd "$HERE/.." && pwd)
ARCH=${ARCH:-i686}
HOST=$ARCH-w64-mingw32
WORK=$HERE/build/$ARCH
PREFIX=$WORK/root
NAME=sas-prueba-win7-$ARCH
OUT=$WORK/$NAME

[ -f "$PREFIX/lib/pkgconfig/gtk+-2.0.pc" ] || { echo "Primero: sh windows/build-deps.sh"; exit 1; }
export PKG_CONFIG_LIBDIR=$PREFIX/lib/pkgconfig PKG_CONFIG_PATH=

rm -rf "$OUT"; mkdir -p "$OUT/bin" "$OUT/etc/gtk-2.0" "$OUT/lib/gtk-2.0/2.10.0/engines" "$OUT/share/themes" \
    "$OUT/share/fonts" "$OUT/share/icons"

$HOST-gcc -std=gnu99 -O2 -Wall -mms-bitfields -D_WIN32_WINNT=0x0601 -o "$OUT/bin/sas-prueba.exe" \
    "$HERE/test/sas-prueba.c" $(pkg-config --cflags --libs gtk+-2.0) -lm -mwindows -static-libgcc

# las DLL de la pila (todas: GTK carga algunas recién al usarlas) y la de soporte de GCC
cp "$PREFIX"/bin/*.dll "$OUT/bin/"
GCCDLL=$($HOST-gcc -print-file-name=libgcc_s_dw2-1.dll)
[ -f "$GCCDLL" ] && cp "$GCCDLL" "$OUT/bin/"
cp "$PREFIX"/lib/gtk-2.0/2.10.0/engines/*.dll "$OUT/lib/gtk-2.0/2.10.0/engines/"
cp -R "$PREFIX/share/themes/MS-Windows" "$PREFIX/share/themes/Raleigh" "$OUT/share/themes/"
printf 'gtk-theme-name = "MS-Windows"\r\n' > "$OUT/etc/gtk-2.0/gtkrc"
cp "$TOP"/data/fonts/*.ttf "$TOP"/data/fonts/OFL-*.txt "$OUT/share/fonts/"
cp "$TOP/data/icons/sculptor-astro-soft-48.png" "$OUT/share/icons/sculptor-astro-soft.png"
$HOST-strip "$OUT"/bin/*.exe "$OUT"/bin/*.dll "$OUT"/lib/gtk-2.0/2.10.0/engines/*.dll

# ¿alguna DLL que no viene en el zip ni en Windows?
SYSTEM="KERNEL32 USER32 GDI32 ADVAPI32 SHELL32 ole32 OLEAUT32 WS2_32 IMM32 COMCTL32 COMDLG32 WINSPOOL USP10 MSIMG32 \
IPHLPAPI DNSAPI gdiplus msvcrt WINMM SHLWAPI DWMAPI UxTheme"
missing=
for f in "$OUT"/bin/*.exe "$OUT"/bin/*.dll "$OUT"/lib/gtk-2.0/2.10.0/engines/*.dll; do
    for d in $($HOST-objdump -p "$f" | awk '/DLL Name:/{print $3}'); do
        [ -f "$OUT/bin/$d" ] && continue
        echo " $SYSTEM " | grep -qi " ${d%.*} " && continue
        missing="$missing $d($(basename "$f"))"
    done
done
[ -z "$missing" ] || { echo "Faltan DLL:$missing"; exit 1; }

# ¿alguna función de Windows 8+ que entró por la DLL equivocada?  Las de usp10 (Uniscribe) también están
# en la libgdi32.a de MinGW, pero gdi32.dll recién las exporta en Windows 8.
USP=$($HOST-nm "$($HOST-gcc -print-file-name=libusp10.a)" | awk '$2=="T"{sub(/^_/,"",$3); sub(/@.*/,"",$3); print $3}' | sort -u)
bad=
for f in "$OUT"/bin/*.exe "$OUT"/bin/*.dll "$OUT"/lib/gtk-2.0/2.10.0/engines/*.dll; do
    for fn in $($HOST-objdump -p "$f" | awk '/DLL Name:/{d=toupper($3); next} d=="GDI32.DLL" && NF==3 && $1 ~ /^[0-9a-f]+$/ {print $3}'); do
        echo "$USP" | grep -qx "$fn" && bad="$bad $fn($(basename "$f"))"
    done
done
[ -z "$bad" ] || { echo "Funciones de Uniscribe pedidas a GDI32.dll (no andan en Windows 7):$bad"; exit 1; }

cat > "$OUT/LEEME.txt" <<'EOF'
Sculptor Astro Soft - prueba de la pila GTK2 para Windows 7 en adelante

1. Descomprimir la carpeta en cualquier lugar (también un pendrive).
2. Abrir bin\sas-prueba.exe.
3. Mirar el medallón (letras Marcellus SC y EB Garamond itálica) y la lista de comprobaciones.
4. Probar "Abrir una imagen..." con un PNG y un JPG, mejor si el nombre tiene tildes o eñes.
5. Cerrar: el informe queda en sas-prueba-informe.txt, en esta carpeta.

No instala nada ni toca el registro. Para borrarlo, borrar la carpeta. La prueba de archivos con eñe deja una
carpeta "prueba-ñandú" en %APPDATA%\sculptor-astro-soft.
EOF
sed -i 's/$/\r/' "$OUT/LEEME.txt"

(cd "$WORK" && rm -f "$NAME.zip" && zip -qr9 "$NAME.zip" "$NAME")
echo "$WORK/$NAME.zip ($(du -h "$WORK/$NAME.zip" | cut -f1))"
