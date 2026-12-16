#!/bin/sh
# windows/check-dlls.sh CARPETA — revisa los .exe y .dll de un zip para Windows 7:
#  - que cada DLL que piden esté en bin\ o venga con Windows 7;
#  - que ninguna le pida a GDI32.dll una función de Uniscribe (usp10): la libgdi32.a de MinGW las trae porque
#    desde Windows 8 gdi32.dll las reexporta, pero en Windows 7 el programa no arranca.
set -e
OUT=$1
ARCH=${ARCH:-i686}
HOST=$ARCH-w64-mingw32
FILES=$(ls "$OUT"/bin/*.exe "$OUT"/bin/*.dll "$OUT"/lib/gtk-2.0/2.10.0/engines/*.dll 2>/dev/null || true)

SYSTEM="KERNEL32 USER32 GDI32 ADVAPI32 SHELL32 ole32 OLEAUT32 WS2_32 IMM32 COMCTL32 COMDLG32 WINSPOOL USP10 MSIMG32 bcrypt CRYPT32 \
IPHLPAPI DNSAPI gdiplus msvcrt WINMM SHLWAPI DWMAPI UxTheme"
missing=
for f in $FILES; do
    for d in $($HOST-objdump -p "$f" | awk '/DLL Name:/{print $3}'); do
        [ -f "$OUT/bin/$d" ] && continue
        echo " $SYSTEM " | grep -qi " ${d%.*} " && continue
        missing="$missing $d($(basename "$f"))"
    done
done
[ -z "$missing" ] || { echo "Faltan DLL:$missing"; exit 1; }

USP=$($HOST-nm "$($HOST-gcc -print-file-name=libusp10.a)" | awk '$2=="T"{sub(/^_/,"",$3); sub(/@.*/,"",$3); print $3}' | sort -u)
bad=
for f in $FILES; do
    for fn in $($HOST-objdump -p "$f" | awk '/DLL Name:/{d=toupper($3); next} d=="GDI32.DLL" && NF==3 && $1 ~ /^[0-9a-f]+$/ {print $3}'); do
        echo "$USP" | grep -qx "$fn" && bad="$bad $fn($(basename "$f"))"
    done
done
[ -z "$bad" ] || { echo "Funciones de Uniscribe pedidas a GDI32.dll (no andan en Windows 7):$bad"; exit 1; }
exit 0
