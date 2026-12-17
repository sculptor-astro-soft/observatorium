#!/bin/sh
# bsd/check-app.sh CARPETA-DE-LA-APP — revisa desde Linux que una app esté lista para FreeBSD (y los otros BSD).
# No reemplaza probarla en un FreeBSD, pero encuentra casi todo lo que fallaría allá:
#
#   1. tools/sas-bsd.mk está y es igual al de observatorium/bsd/.
#   2. Con SAS_OS=FreeBSD, cada compilación lleva SAS_CPPFLAGS y cada enlace SAS_LIBS (-lintl): se mira lo que
#      haría gmake (gmake -n), sin compilar.
#   3. Compila con clang (el compilador de FreeBSD) y con avisos, y corre las pruebas.
#   4. Busca en el Makefile y los scripts lo que es solo de GNU/Linux (install -D, sed -i, readlink -f, …)
#      y en el código las rutas fijas a /usr/local o /usr/share (en NetBSD los paquetes van a /usr/pkg).
#
# Uso: sh bsd/check-app.sh ../heliographia     (se trabaja sobre una copia; la carpeta no se toca)

set -u
HERE=$(cd "$(dirname "$0")" && pwd)
APPDIR=${1:?Uso: sh bsd/check-app.sh CARPETA-DE-LA-APP}
APPDIR=$(cd "$APPDIR" && pwd)
APP=$(basename "$APPDIR")
WORK=$(mktemp -d "${TMPDIR:-/tmp}/sas-bsd-XXXXXX")
trap 'rm -rf "$WORK"' EXIT
cp -R "$APPDIR/." "$WORK/"
cd "$WORK" && { make -s clean >/dev/null 2>&1 || true; }
MAKE=make; command -v gmake >/dev/null 2>&1 && MAKE=gmake
fails=0
ok()   { echo "  ok     $*"; }
bad()  { echo "  FALLA  $*"; fails=$((fails + 1)); }
note() { echo "  mirar  $*"; }

echo "== $APP"

# 1 ------------------------------------------------------------------ el archivo común
if [ ! -f tools/sas-bsd.mk ]; then bad "falta tools/sas-bsd.mk (copiarlo de observatorium/bsd/)"
elif ! cmp -s tools/sas-bsd.mk "$HERE/sas-bsd.mk"; then bad "tools/sas-bsd.mk no es igual al de observatorium/bsd/"
elif ! grep -q '^include tools/sas-bsd.mk' Makefile; then bad "el Makefile no incluye tools/sas-bsd.mk"
else ok "tools/sas-bsd.mk"; fi

# 2 ------------------------------------------------------------------ las banderas, como en FreeBSD
LB=/sas-localbase
TARGETS="all"
for t in test check; do grep -q "^$t:" Makefile && TARGETS="$TARGETS $t"; done
$MAKE -n -B SAS_OS=FreeBSD LOCALBASE=$LB $TARGETS > dry.txt 2>&1
nc=0; nl=0; miss_c=; miss_l=
# cada orden del compilador: «-c» compila; si no, y saca un programa (-o algo sin .o), enlaza
grep -E '(^|[ /])(cc|gcc|clang|\$\(CC\)) ' dry.txt | grep -v '^#' > cmds.txt || true
while IFS= read -r l; do
    case "$l" in *msgfmt*|*windres*|*mingw*) continue ;; esac
    case " $l " in *" -o "*|*" -c "*) ;; *) continue ;; esac
    out=$(printf '%s\n' "$l" | sed -n 's/.* -o \([^ ]*\).*/\1/p')
    nc=$((nc + 1))
    case "$l" in *"-I$LB/include"*) ;; *) miss_c="$miss_c ${out:-?}" ;; esac
    case " $l " in
        *" -c "*) ;;
        *) nl=$((nl + 1)); case "$l" in *"-L$LB/lib"*-lintl*) ;; *) miss_l="$miss_l ${out:-?}" ;; esac ;;
    esac
done < cmds.txt
[ $((nc + nl)) -gt 0 ] || bad "gmake -n no mostró ninguna orden del compilador (¿falla el Makefile?): $(head -3 dry.txt)"
[ -z "$miss_c" ] && ok "SAS_CPPFLAGS en las $nc órdenes del compilador" || bad "sin SAS_CPPFLAGS:$miss_c"
[ -z "$miss_l" ] && ok "SAS_LIBS (-lintl) en los $nl enlaces" || bad "sin SAS_LIBS:$miss_l"

# 3 ------------------------------------------------------------------ clang
if command -v clang >/dev/null 2>&1; then
    $MAKE -s clean >/dev/null 2>&1
    $MAKE CC=clang -j2 all > clang.txt 2>&1; st=$?
    w=$(grep -c 'warning:' clang.txt)
    if [ $st != 0 ]; then bad "no compila con clang:"; grep -m5 'error' clang.txt | sed 's/^/           /'
    elif [ "$w" != 0 ]; then bad "clang da $w avisos:"; grep -m8 'warning:' clang.txt | sed 's/^/           /'
    else ok "compila con clang sin avisos"; fi
    T=$(echo "$TARGETS" | awk '{print $2}')
    if [ -n "$T" ]; then
        $MAKE CC=clang $T > clangtest.txt 2>&1 && ok "pruebas con clang: $(grep -iE 'fallas|todo bien' clangtest.txt | tail -1)" \
            || { bad "las pruebas fallan con clang:"; tail -5 clangtest.txt | sed 's/^/           /'; }
    fi
else note "no hay clang: no se probó el compilador de FreeBSD"; fi

# 4 ------------------------------------------------------------------ lo que es solo de GNU/Linux
gnu=$(grep -nE 'install -[a-zA-Z]*D|sed -i|readlink -f|cp -a|find [^|]*-printf|stat -c|date -d|grep -P|\bnproc\b|xargs -r|mktemp --|\bsha256sum\b' \
      Makefile *.sh tools/*.sh 2>/dev/null | grep -v '^\S*:[0-9]*:\s*#')
[ -z "$gnu" ] && ok "Makefile y scripts sin cosas solo de GNU" || { bad "cosas solo de GNU (en BSD no andan o hacen otra cosa):"; echo "$gnu" | sed 's/^/           /'; }
fixed=$(grep -rnE '"/usr/(local|share)/' --include=*.c core src ui 2>/dev/null | grep -vE 'define (DATADIR|LOCALEDIR)|^\S*:[0-9]*:\s*(/?\*|//)')
[ -z "$fixed" ] && ok "sin rutas fijas a /usr/local ni /usr/share" || { note "rutas fijas (en NetBSD los paquetes van a /usr/pkg):"; echo "$fixed" | sed 's/^/           /'; }
linux=$(grep -rnE '"/proc/|<linux/|sys/sysinfo|get_nprocs|sched_getaffinity|<endian\.h>|<byteswap\.h>|<malloc\.h>' --include=*.c --include=*.h core src ui 2>/dev/null \
        | grep -vE '/proc/(self|curproc)/exe')
[ -z "$linux" ] && ok "sin funciones ni archivos solo de Linux" || { note "solo de Linux (ver que tenga alternativa para BSD):"; echo "$linux" | sed 's/^/           /'; }

echo
[ $fails = 0 ] && echo "Listo para probar en FreeBSD." || echo "$fails cosas para arreglar."
exit $fails
