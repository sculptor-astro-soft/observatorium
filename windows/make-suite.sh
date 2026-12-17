#!/bin/sh
# windows/make-suite.sh — el instalador de Sculptor Observatorium para Windows 7 en adelante:
#   sh windows/make-suite.sh            → windows/build/$ARCH/SculptorObservatorium-<versión>-win7-$ARCH-setup.exe
#
# Compila cada app de apps.txt (en la ref de apps.txt, de src/: sh install.sh --fetch) con windows/make-app.sh,
# junta todo en una sola carpeta (las DLL, el tema y curl una sola vez; cada app con su .exe, su share\<app>\ y
# sus traducciones) y arma el instalador con NSIS (makensis; Debian/Ubuntu: apt install nsis).  Las apps que
# todavía no compilan para Windows (sin «make windows») se saltean con un aviso.
#
# El instalador (windows/installer.nsi): elegir apps, carpeta «Sculptor Observatorium» en el menú Inicio,
# desinstalador en «Programas y características».  Al desinstalar pregunta, por separado y con «no» por omisión,
# si borrar los archivos que generaron las apps y lo compartido (idioma, perfil del observador), como en Linux.

set -e
HERE=$(cd "$(dirname "$0")" && pwd)
TOP=$(cd "$HERE/.." && pwd)
ARCH=${ARCH:-i686}
WORK=$HERE/build/$ARCH
PREFIX=$WORK/root
VERSION=$(cat "$TOP/VERSION")
SUITE=$WORK/suite
NAME=SculptorObservatorium-$VERSION-win7-$ARCH-setup.exe

command -v makensis >/dev/null || { echo "Falta makensis (Debian/Ubuntu: apt install nsis)"; exit 1; }
[ -f "$PREFIX/lib/pkgconfig/gtk+-2.0.pc" ] || { echo "Primero: sh windows/build-deps.sh"; exit 1; }

APPS=$(awk '!/^#/ && NF >= 3 {print $1}' "$TOP/apps.txt")
rm -rf "$SUITE"; mkdir -p "$SUITE"
DONE=; SKIP=
for a in $APPS; do
    src=$TOP/src/$a
    [ -f "$src/Makefile" ] || { echo "Falta src/$a: sh install.sh --fetch"; exit 1; }
    if ! grep -q '^windows:' "$src/Makefile"; then echo "== $a: todavía no compila para Windows, queda afuera"; SKIP="$SKIP $a"; continue; fi
    echo "== $a"
    sh "$HERE/make-app.sh" "$a" "$src" > "$WORK/suite-$a.log" 2>&1 || { tail -20 "$WORK/suite-$a.log"; echo "falló $a"; exit 1; }
    OUT=$WORK/$a-win7-$ARCH
    # todo menos lo que es solo del zip suelto: las pruebas (los .exe de build-win/tests), LEEME, pruebas.cmd
    TESTS=$(cd "$src/build-win" && ls test_core.exe tests/*.exe 2>/dev/null | sed 's|.*/||')
    (cd "$OUT" && find . -type f ! -path './tests/*' ! -path './pruebas.cmd' ! -path './LEEME.txt' ! -path './README.md.txt' ! -path './LICENSE.txt' -print) | while read -r f; do
        case " $(echo $TESTS) " in *" $(basename "$f") "*) continue ;; esac
        mkdir -p "$SUITE/$(dirname "$f")"; cp "$OUT/$f" "$SUITE/$f"
    done
    mkdir -p "$SUITE/doc/$a"
    for f in README.md LICENSE; do [ -f "$OUT/$f.txt" ] && cp "$OUT/$f.txt" "$SUITE/doc/$a/$f.txt"; done
    DONE="$DONE $a"
done
[ -n "$DONE" ] || { echo "Ninguna app compiló para Windows"; exit 1; }

# el ícono de la suite: la constelación de Sculptor
python3 - "$TOP/data/icons" "$SUITE/sculptor-observatorium.ico" <<'EOF'
import struct, sys, os
d, out = sys.argv[1], sys.argv[2]
blobs = [(s, open(f'{d}/sculptor-astro-soft-{s}.png', 'rb').read()) for s in (16, 24, 32, 48, 64, 256)
         if os.path.exists(f'{d}/sculptor-astro-soft-{s}.png')]
h = struct.pack('<HHH', 0, 1, len(blobs)); off = 6 + 16 * len(blobs)
for s, b in blobs: h += struct.pack('<BBBBHHII', s % 256, s % 256, 0, 0, 1, 32, len(b), off); off += len(b)
open(out, 'wb').write(h + b''.join(b for _, b in blobs))
EOF
cp "$TOP/LICENSE" "$SUITE/LICENSE.txt"; sed -i 's/$/\r/' "$SUITE/LICENSE.txt"

# para NSIS: qué archivos son de cada app y cuáles de todas (el resto)
NSH=$WORK/suite-files.nsh
: > "$NSH"
APPFILES=$WORK/suite-appfiles.txt
: > "$APPFILES"
cap() { printf '%s' "$1" | awk '{print toupper(substr($0,1,1)) substr($0,2)}'; }
for a in $DONE; do
    U=$(printf '%s' "$a" | tr a-z A-Z)
    (cd "$SUITE" && { echo "bin/$a.exe"; find "share/$a" "doc/$a" -type f 2>/dev/null; \
        find share/locale -name "$a.mo" 2>/dev/null; }) | sort > "$WORK/files-$a.txt"
    cat "$WORK/files-$a.txt" >> "$APPFILES"
    { echo "!macro FILES_$U"
      awk '{d=$0; sub("/[^/]*$","",d); gsub("/","\\",d);
            if (d != last) { print "  SetOutPath \"$INSTDIR\\" d "\""; last = d } print "  File \"${SUITEDIR}/" $0 "\"" }' \
          "$WORK/files-$a.txt"
      echo "!macroend"
      echo "!macro UNFILES_$U"
      awk '{f=$0; gsub("/","\\",f); print "  Delete \"$INSTDIR\\" f "\""}' "$WORK/files-$a.txt"
      echo "  RMDir /r \"\$INSTDIR\\share\\$a\""
      echo "  RMDir /r \"\$INSTDIR\\doc\\$a\""
      echo "!macroend"
      echo "!define NAME_$U \"$(cap "$a")\""
    } >> "$NSH"
done
(cd "$SUITE" && find . -type f | sed 's|^\./||' | sort) > "$WORK/files-all.txt"
sort "$APPFILES" > "$WORK/files-apps.txt"
comm -23 "$WORK/files-all.txt" "$WORK/files-apps.txt" > "$WORK/files-common.txt"
{ echo "!macro FILES_COMMON"
  awk '{d=$0; if (d ~ /\//) { sub("/[^/]*$","",d); gsub("/","\\",d) } else d = "";
        if (d != last || NR == 1) { print "  SetOutPath \"$INSTDIR" (d == "" ? "" : "\\" d) "\""; last = d }
        print "  File \"${SUITEDIR}/" $0 "\"" }' "$WORK/files-common.txt"
  echo "!macroend"
  printf '!define APPS "%s"\n' "$(echo $DONE)"
} >> "$NSH"

# una sección por app, en el orden de apps.txt
SECT=$WORK/suite-sections.nsh
: > "$SECT"
for a in $DONE; do
    U=$(printf '%s' "$a" | tr a-z A-Z)
    cat >> "$SECT" <<EOF
Section "\${NAME_$U}" SEC_$U
  !insertmacro FILES_$U
  CreateShortCut "\$SMPROGRAMS\\\${SUITE_MENU}\\\${NAME_$U}.lnk" "\$INSTDIR\\bin\\$a.exe" "" "\$INSTDIR\\bin\\$a.exe" 0 SW_SHOWNORMAL "" "\${NAME_$U}"
  WriteRegStr HKLM "\${REGKEY}\\Apps" "$a" "1"
SectionEnd
EOF
done
UNSECT=$WORK/suite-unsections.nsh
: > "$UNSECT"
for a in $DONE; do
    U=$(printf '%s' "$a" | tr a-z A-Z)
    cat >> "$UNSECT" <<EOF
  !insertmacro UNFILES_$U
  Delete "\$SMPROGRAMS\\\${SUITE_MENU}\\\${NAME_$U}.lnk"
EOF
done

SIZE=$(du -sk "$SUITE" | cut -f1)
makensis -V2 -DVERSION="$VERSION" -DOUTFILE="$WORK/$NAME" -DSIZE_KB="$SIZE" -DARCH="$ARCH" -DSUITEDIR="$SUITE" \
    -DFILES_NSH="$NSH" -DSECTIONS_NSH="$SECT" -DUNSECTIONS_NSH="$UNSECT" "$HERE/installer.nsi"
echo
echo "$WORK/$NAME ($(du -h "$WORK/$NAME" | cut -f1)): $(echo $DONE)"
[ -z "$SKIP" ] || echo "Afuera (todavía sin Windows):$SKIP"
