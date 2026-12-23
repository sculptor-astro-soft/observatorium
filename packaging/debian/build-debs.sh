#!/bin/sh
# packaging/debian/build-debs.sh [app ...] — paquetes Debian/Ubuntu de la suite, en dist/deb/:
#   sculptor-<app>_<versión>-1_<arq>.deb   cada app, instalada en /usr (la app Observatorium, de app/, es
#       sculptor-observatorium-app)
#   sculptor-observatorium_<suite>-1_all.deb   el metapaquete: los datos comunes (fuentes, ícono,
#       grupo «Sculptor Observatorium» del menú) y Depends de todas las apps, en la versión de apps.txt
#
# Paquetes binarios armados con dpkg-deb, sin debian/ de fuentes: compila, prueba e instala cada
# app en un DESTDIR.  No hace falta root.  Uso: make deb (o make deb APPS_ONLY="photometria").
#   sudo apt install ./dist/deb/*.deb

TOP=$(cd "$(dirname "$0")/../.." && pwd)
. "$TOP/packaging/lib.sh"
MAKE=${MAKE:-make}
MAINTAINER=${DEB_MAINTAINER:-"Sculptor Astro Soft <sculptor-astro-soft@users.noreply.github.com>"}
HOMEPAGE=https://github.com/sculptor-astro-soft
OUT=$TOP/dist/deb
WORK=$TOP/build/deb

die() { echo "build-debs.sh: $*" >&2; exit 1; }
command -v dpkg-deb >/dev/null 2>&1 || die "hace falta dpkg-deb (esto es para Debian y Ubuntu)"
ARCH=$(dpkg --print-architecture)
APPS=$(chosen_apps "$@") || exit 1
ALL=0; [ $# -eq 0 ] && ALL=1

# las fuentes, compiladas y probadas con PREFIX=/usr
"$TOP/install.sh" --build --prefix=/usr $APPS || exit 1

rm -rf "$WORK"; mkdir -p "$WORK" "$OUT"

deb_build() {   # carpeta
    if dpkg-deb --help 2>/dev/null | grep -q -- --root-owner-group; then
        dpkg-deb --root-owner-group -Zxz --build "$1" "$OUT" >/dev/null
    else
        fakeroot dpkg-deb -Zxz --build "$1" "$OUT" >/dev/null
    fi || die "dpkg-deb falló con $1"
}

control_desc() {   # nombre
    echo "Description: $(desc_short "$1")"
    desc_long "$1" | wrap 72 | sed 's/^/ /'
}

for a in $APPS; do
    pkg=$(pkg_name "$a")
    ver=$(pkg_version "$a")-1
    root=$WORK/$pkg
    echo "==> $pkg $ver"
    $MAKE -s -C "$TOP/src/$a" install PREFIX=/usr DESTDIR="$root" >/dev/null || die "$a: make install"
    mkdir -p "$root/usr/share/doc/$pkg"
    cp "$TOP/src/$a/LICENSE" "$root/usr/share/doc/$pkg/copyright"

    # las bibliotecas de las que depende, como las calcula Debian
    deps="libgtk2.0-0 (>= 2.24), libc6"
    if command -v dpkg-shlibdeps >/dev/null 2>&1; then
        mkdir -p "$WORK/shlibs/debian"
        printf 'Source: %s\n\nPackage: %s\nArchitecture: any\n' "$pkg" "$pkg" > "$WORK/shlibs/debian/control"
        d=$(cd "$WORK/shlibs" && dpkg-shlibdeps -O "$root/usr/bin/$a" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')
        [ -n "$d" ] && deps=$d
    fi

    mkdir -p "$root/DEBIAN"
    {
        echo "Package: $pkg"
        echo "Version: $ver"
        echo "Architecture: $ARCH"
        echo "Maintainer: $MAINTAINER"
        echo "Installed-Size: $(du -sk "$root/usr" | cut -f1)"
        echo "Depends: $deps"
        echo "Recommends: curl"
        old=$(former_name "$a")
        if [ -n "$old" ]; then   # cambió de nombre: este paquete reemplaza al del nombre viejo
            echo "Replaces: sculptor-$old"
            echo "Breaks: sculptor-$old"
            echo "Provides: sculptor-$old"
        fi
        echo "Section: science"
        echo "Priority: optional"
        echo "Homepage: $HOMEPAGE/$a"
        control_desc "${pkg#sculptor-}"
    } > "$root/DEBIAN/control"
    deb_build "$root"
done

# el metapaquete, solo cuando se arman todas las apps (depende de todas)
if [ $ALL = 1 ]; then
    pkg=sculptor-observatorium
    ver=$SUITE_VERSION-1
    root=$WORK/$pkg
    echo "==> $pkg $ver"
    $MAKE -s -C "$TOP" install-data PREFIX=/usr MENUDIR=/etc/xdg/menus/applications-merged \
        DESTDIR="$root" >/dev/null || die "make install-data"
    mkdir -p "$root/usr/share/doc/$pkg" "$root/DEBIAN"
    cp "$TOP/LICENSE" "$root/usr/share/doc/$pkg/copyright"
    cp "$TOP/apps.txt" "$root/usr/share/doc/$pkg/"
    echo /etc/xdg/menus/applications-merged/sculptor-astro-soft.menu > "$root/DEBIAN/conffiles"
    deps=
    for a in $(all_apps); do deps="$deps${deps:+, }$(pkg_name "$a") (= $(pkg_version "$a")-1)"; done
    {
        echo "Package: $pkg"
        echo "Version: $ver"
        echo "Architecture: all"
        echo "Maintainer: $MAINTAINER"
        echo "Installed-Size: $(du -sk "$root/usr" | cut -f1)"
        echo "Depends: $deps"
        echo "Section: science"
        echo "Priority: optional"
        echo "Homepage: $HOMEPAGE/observatorium"
        control_desc observatorium
    } > "$root/DEBIAN/control"
    deb_build "$root"
fi

echo
echo "Paquetes en $OUT:"
ls -1 "$OUT"
echo "Para instalarlos: sudo apt install $OUT/*.deb"
