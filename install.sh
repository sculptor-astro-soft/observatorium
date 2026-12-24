#!/bin/sh
# install.sh — Sculptor Observatorium: baja, compila, prueba e instala las apps de escritorio de
# Sculptor Astro Soft en un mismo PREFIX.  Ver ./install.sh --help.
#
# Sh de POSIX (corre con el bash de Slackware, el dash de Debian y el sh de los BSD).

HERE=$(cd "$(dirname "$0")" && pwd)
APPS_TXT=$HERE/apps.txt
GIT_BASE=${SCULPTOR_GIT_BASE:-https://github.com/sculptor-astro-soft}

PREFIX=/usr/local
DESTDIR=
MENUDIR=
SRCDIR=$HERE/src
JOBS=
RUN_TESTS=1
INSTALL_DATA=1
MODE=install            # install | check | fetch | list | build
CHOSEN=

say()  { printf '%s\n' "$*"; }
step() { printf '\n==> %s\n' "$*"; }
die()  { printf 'install.sh: %s\n' "$*" >&2; exit 1; }

usage() {
    cat <<'EOF'
Uso: ./install.sh [opciones] [app ...]

Instala las apps de Sculptor Observatorium (todas, o las que se nombren) en un mismo PREFIX:
verifica las dependencias, baja cada app en la versión de apps.txt, la compila, corre sus
pruebas y la instala, y después instala los datos comunes (fuentes, ícono y el grupo
«Sculptor Observatorium» del menú).

  ./install.sh                          todas en /usr/local
  ./install.sh photometria astrometria solo esas dos
  ./install.sh --prefix=$HOME/.local    en tu carpeta, sin root

Opciones:
  --prefix=DIR      dónde instalar (por omisión /usr/local)
  --destdir=DIR     instalar dentro de DIR (para armar paquetes)
  --menudir=DIR     dónde va el menú (por omisión /etc/xdg/menus/applications-merged; en los
                    BSD, PREFIX/etc/xdg/...; con un PREFIX dentro de $HOME, ~/.config/menus/...)
  --src=DIR         dónde quedan las fuentes de las apps (por omisión ./src)
  -j N, --jobs=N    compilar con N trabajos a la vez
  --no-tests        no correr las pruebas de cada app
  --no-data         no instalar los datos comunes
  --check           solo verificar las dependencias
  --fetch           solo bajar las fuentes (lo usa make dist)
  --build           bajar, compilar y probar, sin instalar
  --list            mostrar las apps, su versión y qué hay en ./src
  -h, --help        esta ayuda

Sin red: si ./src ya tiene las fuentes (por ejemplo, del tarball de make dist), se usan esas.
Si el PREFIX no se puede escribir, la instalación usa sudo o doas (o corré el script como root).
EOF
}

# ---------------------------------------------------------------- argumentos
while [ $# -gt 0 ]; do
    case $1 in
        --prefix=*)     PREFIX=${1#*=} ;;
        --prefix)       shift; PREFIX=$1 ;;
        --destdir=*)    DESTDIR=${1#*=} ;;
        --destdir)      shift; DESTDIR=$1 ;;
        --menudir=*)    MENUDIR=${1#*=} ;;
        --menudir)      shift; MENUDIR=$1 ;;
        --src=*)        SRCDIR=${1#*=} ;;
        --src)          shift; SRCDIR=$1 ;;
        --jobs=*)       JOBS=${1#*=} ;;
        -j)             shift; JOBS=$1 ;;
        -j[0-9]*)       JOBS=${1#-j} ;;
        --no-tests)     RUN_TESTS=0 ;;
        --no-data)      INSTALL_DATA=0 ;;
        --check)        MODE=check ;;
        --fetch)        MODE=fetch ;;
        --build)        MODE=build ;;
        --list)         MODE=list ;;
        -h|--help)      usage; exit 0 ;;
        -*)             die "opción desconocida: $1 (ver --help)" ;;
        *)              CHOSEN="$CHOSEN $1" ;;
    esac
    shift
done

[ -f "$APPS_TXT" ] || die "no encuentro $APPS_TXT"
case $PREFIX in /*) ;; *) die "--prefix tiene que ser una ruta absoluta" ;; esac
mkdir -p "$SRCDIR" 2>/dev/null || die "no puedo crear $SRCDIR"
SRCDIR=$(cd "$SRCDIR" && pwd)

OS=$(uname -s)
case $OS in
    *BSD|DragonFly) BSD=1 ;;
    *) BSD=0 ;;
esac
if [ -z "$MENUDIR" ]; then
    case $PREFIX in
        "$HOME"/*) MENUDIR=${XDG_CONFIG_HOME:-$HOME/.config}/menus/applications-merged ;;
        *) if [ $BSD = 1 ]; then MENUDIR=$PREFIX/etc/xdg/menus/applications-merged
           else MENUDIR=/etc/xdg/menus/applications-merged; fi ;;
    esac
fi

# GNU make: «make» en Linux, «gmake» en los BSD
if [ -z "$MAKE" ]; then
    if [ $BSD = 1 ] || ! make --version 2>/dev/null | grep -q GNU; then MAKE=gmake; else MAKE=make; fi
fi

# ---------------------------------------------------------------- apps.txt
ALL_APPS=$(awk '!/^[ \t]*#/ && NF >= 3 { print $1 }' "$APPS_TXT")
app_field() { awk -v a="$1" -v f="$2" '!/^[ \t]*#/ && $1 == a { print $f; exit }' "$APPS_TXT"; }

if [ -n "$CHOSEN" ]; then
    for a in $CHOSEN; do
        printf '%s\n' $ALL_APPS | grep -qx "$a" || die "«$a» no está en apps.txt (las apps son: $(echo $ALL_APPS))"
    done
    # en el orden de apps.txt
    APPS=
    for a in $ALL_APPS; do
        case " $CHOSEN " in *" $a "*) APPS="$APPS $a" ;; esac
    done
else
    APPS=$ALL_APPS
fi

# Qué hay en src/<app>: «git <commit>», «tarball <ref>», «copia» o «falta»
src_state() {
    d=$SRCDIR/$1
    if [ "$(app_field "$1" 3)" = app ]; then      # la de este repo
        echo "app"
    elif [ -d "$d/.git" ]; then
        echo "git $(git -C "$d" rev-parse HEAD 2>/dev/null)"
    elif [ -f "$d/.observatorium-ref" ]; then
        echo "tarball $(cat "$d/.observatorium-ref")"
    elif [ -f "$d/Makefile" ]; then
        echo "copia"
    else
        echo "falta"
    fi
}

if [ $MODE = list ]; then
    printf '%-16s %-10s %-12s %s\n' app versión ref "en $SRCDIR"
    for a in $ALL_APPS; do
        ref=$(app_field "$a" 3)
        st=$(src_state "$a")
        case $st in
            "git $ref"*|"tarball $ref") st="la de apps.txt" ;;
            app) st="la de este repo (app/)" ;;
            git*|tarball*) st="OTRA versión (${st#* })" ;;
        esac
        printf '%-16s %-10s %-12.12s %s\n' "$a" "$(app_field "$a" 2)" "$ref" "$st"
    done
    exit 0
fi

# ---------------------------------------------------------------- dependencias
# ¿Hay que bajar algo?  Solo si alguna app falta o no está en la versión de apps.txt.
need_fetch=0
for a in $APPS; do
    ref=$(app_field "$a" 3)
    case $(src_state "$a") in
        "tarball $ref"|copia|app) ;;
        "git $ref"*) ;;
        *) need_fetch=1 ;;
    esac
done
[ $MODE = check ] && need_fetch=1

have() { command -v "$1" >/dev/null 2>&1; }

check_deps() {
    missing=
    have cc || have gcc || missing="$missing cc"
    have "$MAKE" || missing="$missing make"
    if have pkg-config; then
        if ! pkg-config --exists gtk+-2.0; then
            missing="$missing gtk2"
        elif ! pkg-config --atleast-version=2.24 gtk+-2.0; then
            say "Hay GTK $(pkg-config --modversion gtk+-2.0), y hace falta la 2.24."
            missing="$missing gtk2"
        fi
    else
        missing="$missing pkg-config gtk2"
    fi
    have msgfmt || missing="$missing msgfmt"
    if [ $need_fetch = 1 ]; then
        have git || have curl || have wget || missing="$missing git"
    fi
    [ -z "$missing" ] && return 0

    say "Faltan cosas para compilar:$missing"
    say ""
    if [ -f /etc/slackware-version ]; then
        say "En $(cat /etc/slackware-version) completo viene todo. Instalá lo que falte con slackpkg:"
        pk=
        for m in $missing; do case $m in
            cc) pk="$pk gcc" ;; make) pk="$pk make" ;; pkg-config) pk="$pk pkg-config" ;;
            gtk2) pk="$pk gtk+2" ;; msgfmt) pk="$pk gettext-tools" ;; git) pk="$pk git" ;; esac; done
        say "  slackpkg install$pk"
    elif [ $BSD = 1 ]; then
        case $OS in
            FreeBSD|DragonFly) say "  pkg install gmake pkgconf gtk2 gettext-tools git" ;;
            OpenBSD) say "  pkg_add gmake gtk+2 gettext-tools git" ;;
            NetBSD)  say "  pkgin install gmake pkg-config gtk2+ gettext-tools git" ;;
        esac
    else
        id_like=
        if [ -f /etc/os-release ]; then id_like=$(. /etc/os-release; echo "$ID $ID_LIKE"); fi
        case " $id_like " in
            *" debian "*|*" ubuntu "*)
                pk=
                for m in $missing; do case $m in
                    cc|make) case $pk in *build-essential*) ;; *) pk="$pk build-essential" ;; esac ;;
                    pkg-config) pk="$pk pkg-config" ;; gtk2) pk="$pk libgtk2.0-dev" ;;
                    msgfmt) pk="$pk gettext" ;; git) pk="$pk git curl" ;; esac; done
                say "  sudo apt install$pk" ;;
            *" fedora "*|*" rhel "*)
                say "  sudo dnf install gcc make pkgconf-pkg-config gtk2-devel gettext git curl" ;;
            *)
                say "Hacen falta: un compilador de C, GNU make, pkg-config, GTK 2.24 con sus archivos de"
                say "desarrollo, gettext (msgfmt) y git o curl." ;;
        esac
    fi
    return 1
}

step "Dependencias"
if [ $MODE = fetch ]; then
    # solo bajar (make dist, el instalador de Windows): alcanza con git, curl o wget
    have git || have curl || have wget || die "para bajar las apps hace falta git, curl o wget"
    say "Para bajar: $(have git && echo git || { have curl && echo curl || echo wget; })."
elif check_deps; then
    say "Está todo: $(pkg-config --modversion gtk+-2.0 2>/dev/null | sed 's/^/GTK /'), $($MAKE --version 2>/dev/null | head -1)."
else
    exit 1
fi
[ $MODE = check ] && exit 0

# ---------------------------------------------------------------- bajar
fetch_app() {
    a=$1; ref=$2; d=$SRCDIR/$a
    case $(src_state "$a") in
        app)
            # la app Observatorium vive en este repo: un enlace, y lo demás la trata como a las otras
            [ -f "$HERE/app/Makefile" ] || die "$a: falta $HERE/app"
            [ -L "$d" ] && rm -f "$d"
            [ -e "$d" ] || ln -s "$HERE/app" "$d" || die "$a: no pude enlazar $d"
            say "$a: es la de este repo ($HERE/app)"; return 0 ;;
        "git $ref"*)  say "$a: ya está en $SRCDIR/$a"; return 0 ;;
        "tarball $ref") say "$a: fuentes de $ref en $SRCDIR/$a"; return 0 ;;
        copia) say "$a: uso la copia que hay en $SRCDIR/$a (sin verificar la versión)"; return 0 ;;
        git*)
            say "$a: pasando el repo de $SRCDIR/$a a $ref"
            if ! git -C "$d" diff --quiet HEAD 2>/dev/null; then
                die "$a: $d tiene cambios sin guardar; guardalos o borrá la carpeta"
            fi
            # --force: la etiqueta «windows» se mueve con cada publicación, y sin eso git se niega a actualizarla
            git -C "$d" cat-file -e "$ref^{commit}" 2>/dev/null || git -C "$d" fetch -q --tags --force origin \
                || die "$a: no pude actualizar $d"
            git -C "$d" checkout -q "$ref" || die "$a: no encuentro $ref en $d"
            return 0 ;;
        tarball*)
            say "$a: $SRCDIR/$a tiene otra versión; la cambio por $ref"
            rm -rf "$d" ;;
    esac
    url=$GIT_BASE/$a
    if have git; then
        say "$a: git clone $url"
        git clone -q "$url.git" "$d" || die "$a: no pude bajar $url"
        git -C "$d" checkout -q "$ref" || die "$a: no encuentro $ref en $url"
    else
        say "$a: bajando $url/archive/$ref.tar.gz"
        tmp=$SRCDIR/.bajando-$a
        rm -rf "$tmp"; mkdir -p "$tmp"
        if have curl; then curl -fsSL "$url/archive/$ref.tar.gz" -o "$tmp/a.tar.gz"
        else wget -q -O "$tmp/a.tar.gz" "$url/archive/$ref.tar.gz"; fi || die "$a: no pude bajar $url"
        (cd "$tmp" && gzip -dc a.tar.gz | tar xf -) || die "$a: el tarball está roto"
        rm -f "$tmp/a.tar.gz"
        mv "$tmp"/* "$d" && rmdir "$tmp" || die "$a: no pude mover las fuentes a $d"
        echo "$ref" > "$d/.observatorium-ref"
    fi
}

step "Fuentes en $SRCDIR"
for a in $APPS; do fetch_app "$a" "$(app_field "$a" 3)"; done
[ $MODE = fetch ] && exit 0

# ---------------------------------------------------------------- compilar y probar
test_target() {
    if grep -q '^test:' "$1/Makefile"; then echo test
    elif grep -q '^check:' "$1/Makefile"; then echo check; fi
}

for a in $APPS; do
    d=$SRCDIR/$a
    step "$a $(app_field "$a" 2): compilando"
    # las apps guardan PREFIX en el programa (dónde buscar sus datos): con otro PREFIX, de cero
    if [ -f "$d/.observatorium-prefix" ] && [ "$(cat "$d/.observatorium-prefix")" != "$PREFIX" ]; then
        say "$a: antes se compiló para $(cat "$d/.observatorium-prefix"); compilo de nuevo para $PREFIX"
        $MAKE -C "$d" -s clean >/dev/null 2>&1
    fi
    echo "$PREFIX" > "$d/.observatorium-prefix"
    $MAKE -C "$d" ${JOBS:+-j"$JOBS"} PREFIX="$PREFIX" || die "$a: no compiló (ver los mensajes de arriba)"
    if [ $RUN_TESTS = 1 ]; then
        t=$(test_target "$d")
        if [ -n "$t" ]; then
            step "$a: pruebas (make $t)"
            $MAKE -C "$d" PREFIX="$PREFIX" "$t" || die "$a: fallaron las pruebas (para seguir igual: --no-tests)"
        else
            say "$a: no tiene pruebas"
        fi
    fi
done
[ $MODE = build ] && { step "Listo: compiladas y probadas $(echo $APPS)"; exit 0; }

# ---------------------------------------------------------------- instalar
# ¿Se puede escribir donde va todo?  Si no, sudo para la instalación (solo para ese paso).
writable() {
    p=$1
    while [ ! -e "$p" ]; do p=$(dirname "$p"); done
    [ -w "$p" ]
}
SUDO=
targets="$DESTDIR$PREFIX"
[ $INSTALL_DATA = 1 ] && targets="$targets $DESTDIR$MENUDIR"
for t in $targets; do
    if ! writable "$t" && [ "$(id -u)" != 0 ]; then
        if have sudo; then SUDO=sudo; elif have doas; then SUDO=doas      # doas: lo habitual en los BSD
        else die "no puedo escribir en $t: corré el script como root (su -) o usá --prefix=\$HOME/.local"; fi
    fi
done
[ -n "$SUDO" ] && say "" && say "Para instalar en $PREFIX uso $SUDO."

for a in $APPS; do
    step "$a: instalando en $DESTDIR$PREFIX"
    $SUDO $MAKE -C "$SRCDIR/$a" install PREFIX="$PREFIX" ${DESTDIR:+DESTDIR="$DESTDIR"} \
        || die "$a: falló la instalación"
done

# Las apps que cambiaron de nombre (ver apps.txt): al instalar la nueva se saca la versión vieja. Los archivos del
# usuario (~/.config, ~/.local/share y ~/.cache de la vieja) no se tocan: la app nueva los muda la primera vez que se
# abre y deja un enlace en el lugar viejo.
RENAMED="astrometria:astrographia"
if [ -z "$DESTDIR" ]; then
    for r in $RENAMED; do
        new=${r%%:*}; old=${r#*:}
        case " $(echo $APPS) " in *" $new "*) ;; *) continue ;; esac
        S=$PREFIX/share
        [ -e "$PREFIX/bin/$old" ] || [ -e "$S/applications/$old.desktop" ] || continue
        step "$old: es la versión anterior de $new (cambió de nombre); la saco"
        UDATA=${XDG_DATA_HOME:-$HOME/.local/share}/$old
        for f in "$PREFIX/bin/$old" "$S/$old" "$S/doc/$old" "$S/applications/$old.desktop" \
                 "$S"/icons/hicolor/*/apps/"$old".png "$S"/icons/hicolor/*/apps/"$old".svg \
                 "$S"/locale/*/LC_MESSAGES/"$old".mo; do
            [ -e "$f" ] || [ -L "$f" ] || continue
            # con --prefix=$HOME/.local, $S/$old es también la carpeta de los datos del usuario: no se toca
            if [ "$f" = "$S/$old" ] && [ -d "$UDATA" ] && [ "$(cd "$f" && pwd -P)" = "$(cd "$UDATA" && pwd -P)" ]; then
                say "  $f tiene también tus datos: se deja"; continue
            fi
            $SUDO rm -rf -- "$f" && say "  borrado $f"
        done
        say "  tus archivos de $old (configuración, órbitas, caché) no se tocan: $new los muda al abrirse."
    done
fi

if [ $INSTALL_DATA = 1 ]; then
    step "Datos comunes en $DESTDIR$PREFIX/share/sculptor-astro-soft y el grupo «Sculptor Observatorium» del menú"
    $SUDO $MAKE -C "$HERE" -s install-data PREFIX="$PREFIX" MENUDIR="$MENUDIR" \
        ${DESTDIR:+DESTDIR="$DESTDIR"} || die "fallaron los datos comunes"
fi

if [ -z "$DESTDIR" ]; then
    have update-desktop-database && $SUDO update-desktop-database -q "$PREFIX/share/applications" 2>/dev/null
    # si hay una caché de íconos (o index.theme) en el PREFIX, se rehace: con una caché vieja el menú no ve los íconos
    # de las apps nuevas. Sin caché, GTK busca en la carpeta y no hace falta crearla.
    H=$PREFIX/share/icons/hicolor
    if have gtk-update-icon-cache && { [ -f "$H/index.theme" ] || [ -f "$H/icon-theme.cache" ]; }; then
        $SUDO gtk-update-icon-cache -q -f -t "$H" 2>/dev/null
    fi
fi

step "Listo"
say "Instaladas en $DESTDIR$PREFIX: $(echo $APPS)"
case ":$PATH:" in *":$PREFIX/bin:"*) ;; *) say "Ojo: $PREFIX/bin no está en el PATH." ;; esac
[ -z "$DESTDIR" ] && say "Para desinstalar: ./uninstall.sh$([ "$PREFIX" != /usr/local ] && printf ' --prefix=%s' "$PREFIX")"
exit 0
