#!/bin/sh
# packaging/slackware/build-queue.sh [-i] [app ...] — la cola de SlackBuilds de la suite.
#
# Arma, en el orden de apps.txt, un paquete sculptor-<app> por app y, cuando se arman todas, el
# paquete sculptor-observatorium con los datos comunes.  Deja en dist/slackware/ los .txz y la
# cola sculptor-observatorium.sqf (los nombres en orden, para sbopkg).  Con -i instala cada
# paquete con upgradepkg --install-new apenas está hecho.
#
# Como root, en Slackware 15.0 (x86_64 o 32 bits):
#   make slackware                    o   sh packaging/slackware/build-queue.sh -i
# Sin red, desde el tarball de make dist: las fuentes ya están en src/.

TOP=$(cd "$(dirname "$0")/../.." && pwd)
. "$TOP/packaging/lib.sh"
HERE=$TOP/packaging/slackware
WORK=$TOP/build/slackware
OUT=${OUTPUT:-$TOP/dist/slackware}

die() { echo "build-queue.sh: $*" >&2; exit 1; }

INSTALL=0
[ "$1" = -i ] && { INSTALL=1; shift; }
APPS=$(chosen_apps "$@") || exit 1
ALL=0; [ $# -eq 0 ] && ALL=1

[ "$(id -u)" = 0 ] || die "hay que correrlo como root (los paquetes de Slackware llevan dueño root)"
[ -x /sbin/makepkg ] || die "no encuentro /sbin/makepkg (esto es para Slackware)"

"$TOP/install.sh" --fetch $APPS || exit 1

rm -rf "$WORK"; mkdir -p "$WORK" "$OUT"

slack_desc() {   # nombre paquete
    p=$2
    {
        echo "# HOW TO EDIT THIS FILE:"
        echo "# The \"handy ruler\" below makes it easier to edit a package description."
        echo "# Line up the first '|' above the ':' following the base package name, and"
        echo "# the '|' on the right side marks the last column you can put a character in."
        echo
        printf '%*s|-----handy-ruler------------------------------------------------------|\n' ${#p} ''
        {
            echo "$p ($(desc_short "$1"))"
            echo
            desc_long "$1" | wrap 70
            echo
            echo "https://github.com/sculptor-astro-soft/$1"
            i=0; while [ $i -lt 11 ]; do echo; i=$((i + 1)); done
        } | head -11 | sed "s|^|$p: |; s| *$||"
    }
}

build_one() {   # carpeta SlackBuild paquete
    (cd "$1" && TMP=$WORK/tmp OUTPUT=$OUT sh "./$2") > "$1/build.log" 2>&1 \
        || { tail -20 "$1/build.log"; die "falló $3 (todo en $1/build.log)"; }
    f=$(ls -t "$OUT/$3"-*.txz 2>/dev/null | head -1)
    echo "    $f"
    if [ $INSTALL = 1 ]; then upgradepkg --install-new "$f" || die "no pude instalar $f"; fi
}

QUEUE=
for a in $APPS; do
    p=sculptor-$a
    v=$(pkg_version "$a" slack)
    d=$WORK/$p
    echo "==> $p $v"
    mkdir -p "$d"
    cp "$HERE/sculptor-app.SlackBuild" "$d/"
    slack_desc "$a" "$p" > "$d/slack-desc"
    src_tarball "$a" "$a-$v" "$d/$a-$v.tar.gz" || die "$a: no pude armar el tarball"
    export SRCNAM=$a VERSION=$v
    build_one "$d" sculptor-app.SlackBuild "$p"
    QUEUE="$QUEUE $p"
done
unset SRCNAM

if [ $ALL = 1 ]; then
    p=sculptor-observatorium
    v=$SUITE_VERSION
    d=$WORK/$p
    echo "==> $p $v"
    mkdir -p "$d/$p-$v"
    cp "$HERE/$p.SlackBuild" "$d/"
    slack_desc observatorium "$p" > "$d/slack-desc"
    (cd "$TOP" && tar cf - README.md LICENSE VERSION apps.txt Makefile data tools) | (cd "$d/$p-$v" && tar xf -)
    (cd "$d" && tar cf - "$p-$v" | gzip -9 > "$p-$v.tar.gz" && rm -rf "$p-$v")
    export VERSION=$v
    build_one "$d" "$p.SlackBuild" "$p"
    QUEUE="$QUEUE $p"
fi

printf '%s\n' $QUEUE > "$OUT/sculptor-observatorium.sqf"
echo
echo "Paquetes en $OUT (la cola, en orden: sculptor-observatorium.sqf)."
[ $INSTALL = 1 ] || echo "Para instalarlos: upgradepkg --install-new $OUT/*.txz"
