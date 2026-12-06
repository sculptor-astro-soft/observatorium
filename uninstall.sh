#!/bin/sh
# uninstall.sh — Sculptor Observatorium: desinstala las apps de escritorio de Sculptor Astro Soft
# que instaló install.sh (todas, o las que se nombren) y, si se quiere, los archivos del usuario.
# Ver ./uninstall.sh --help.
#
# No necesita las fuentes: borra por nombre lo que instala cada app y lo que instala la suite.
# Sh de POSIX (corre con el bash de Slackware, el dash de Debian y el sh de los BSD).

HERE=$(cd "$(dirname "$0")" && pwd)
APPS_TXT=$HERE/apps.txt

PREFIX=/usr/local
MENUDIR=
ASK=1                   # preguntar antes de desinstalar
USERDATA=ask            # ask | yes | no
DRYRUN=0
CHOSEN=

say()  { printf '%s\n' "$*"; }
step() { printf '\n==> %s\n' "$*"; }
die()  { printf 'uninstall.sh: %s\n' "$*" >&2; exit 1; }

usage() {
    cat <<'EOF'
Uso: ./uninstall.sh [opciones] [app ...]

Desinstala las apps de Sculptor Observatorium (todas, o las que se nombren) del PREFIX donde
las instaló install.sh: el programa, sus datos, traducciones, documentación, el ícono y la
entrada del menú. Si no queda ninguna app de la suite, borra también los datos comunes
(fuentes, ícono y el menú de la suite). Primero muestra qué va a borrar y pregunta.

Después pregunta si se borran también tus archivos de usuario: la configuración, los
registros y lo que guardaron las apps (catálogos bajados, integraciones, observaciones…)
en ~/.config, ~/.local/share y ~/.cache. Por omisión se conservan.

  ./uninstall.sh                          todas, de /usr/local
  ./uninstall.sh photometria              solo Photometria
  ./uninstall.sh --prefix=$HOME/.local    las que instalaste en tu carpeta

Opciones:
  --prefix=DIR       de dónde desinstalar (por omisión /usr/local; el mismo de install.sh)
  --menudir=DIR      dónde está el menú (lo mismo que en install.sh)
  -y, --yes          no preguntar antes de desinstalar (los archivos de usuario se conservan,
                     salvo con --purge)
  --purge            borrar también los archivos de usuario, sin preguntar
  --keep-user-data   conservar los archivos de usuario, sin preguntar
  -n, --dry-run      solo mostrar qué se borraría
  -h, --help         esta ayuda

Si el PREFIX no se puede escribir, el borrado usa sudo (o corré el script como root). Los
archivos de usuario son los de quien corre el script (con sudo, los de quien lo llamó).
Las fuentes que bajó install.sh quedan en ./src: para borrarlas, borrá la carpeta.
EOF
}

# ---------------------------------------------------------------- argumentos
while [ $# -gt 0 ]; do
    case $1 in
        --prefix=*)        PREFIX=${1#*=} ;;
        --prefix)          shift; PREFIX=$1 ;;
        --menudir=*)       MENUDIR=${1#*=} ;;
        --menudir)         shift; MENUDIR=$1 ;;
        -y|--yes)          ASK=0 ;;
        --purge)           USERDATA=yes ;;
        --keep-user-data)  USERDATA=no ;;
        -n|--dry-run)      DRYRUN=1 ;;
        -h|--help)         usage; exit 0 ;;
        -*)                die "opción desconocida: $1 (ver --help)" ;;
        *)                 CHOSEN="$CHOSEN $1" ;;
    esac
    shift
done

[ -f "$APPS_TXT" ] || die "no encuentro $APPS_TXT"
case $PREFIX in /*) ;; *) die "--prefix tiene que ser una ruta absoluta" ;; esac
PREFIX=${PREFIX%/}
[ -n "$PREFIX" ] || die "--prefix=/ no: elegí la carpeta donde instalaste (por ejemplo /usr/local)"

# El usuario dueño de los archivos de usuario: con sudo, el que lo llamó.
UHOME=$HOME
if [ "$(id -u)" = 0 ] && [ -n "$SUDO_USER" ] && [ "$SUDO_USER" != root ]; then
    UHOME=$(eval echo "~$SUDO_USER")
    XDG_CONFIG_HOME= XDG_DATA_HOME= XDG_CACHE_HOME=
fi
CONF=${XDG_CONFIG_HOME:-$UHOME/.config}
DATA=${XDG_DATA_HOME:-$UHOME/.local/share}
CACHE=${XDG_CACHE_HOME:-$UHOME/.cache}

OS=$(uname -s)
case $OS in *BSD|DragonFly) BSD=1 ;; *) BSD=0 ;; esac
if [ -z "$MENUDIR" ]; then
    case $PREFIX in
        "$UHOME"/*) MENUDIR=$CONF/menus/applications-merged ;;
        *) if [ $BSD = 1 ]; then MENUDIR=$PREFIX/etc/xdg/menus/applications-merged
           else MENUDIR=/etc/xdg/menus/applications-merged; fi ;;
    esac
fi

ALL_APPS=$(echo $(awk '!/^[ \t]*#/ && NF >= 3 { print $1 }' "$APPS_TXT"))
if [ -n "$CHOSEN" ]; then
    for a in $CHOSEN; do
        printf '%s\n' $ALL_APPS | grep -qx "$a" || die "«$a» no está en apps.txt (las apps son: $(echo $ALL_APPS))"
    done
    APPS=
    for a in $ALL_APPS; do case " $CHOSEN " in *" $a "*) APPS="$APPS $a" ;; esac; done
else
    APPS=$(echo $ALL_APPS)
fi

have() { command -v "$1" >/dev/null 2>&1; }

# ¿Responde que sí?  Sin terminal (por ejemplo, desde un pipe), «no».
ask() {
    printf '%s [s/N] ' "$1"
    if [ -t 0 ]; then read ans; else ans=; say "(sin terminal: no)"; fi
    case $ans in s|S|si|sí|Si|Sí|SI|y|Y|yes) return 0 ;; *) return 1 ;; esac
}

SHARE=$PREFIX/share
HICOLOR=$SHARE/icons/hicolor

# Lo que instala cada app (make install de cada una), por nombre: no hace falta la fuente.
app_paths() {
    a=$1
    for p in "$PREFIX/bin/$a" "$SHARE/$a" "$SHARE/applications/$a.desktop" "$SHARE/doc/$a" \
             "$SHARE"/locale/*/LC_MESSAGES/"$a.mo" "$HICOLOR"/*/apps/"$a.png" "$HICOLOR/scalable/apps/$a.svg"; do
        [ -e "$p" ] && printf '%s\n' "$p"
    done
}

# Lo que instala la suite (make install-data)
suite_paths() {
    for p in "$SHARE/sculptor-astro-soft" "$SHARE/desktop-directories/sculptor-astro-soft.directory" \
             "$MENUDIR/sculptor-astro-soft.menu" "$HICOLOR"/*/apps/sculptor-astro-soft.png \
             "$HICOLOR/scalable/apps/sculptor-astro-soft.svg"; do
        [ -e "$p" ] && printf '%s\n' "$p"
    done
}

# Archivos de usuario de una app: configuración, datos (registros, catálogos, resultados) y caché.
user_paths() {
    for p in "$CONF/$1" "$DATA/$1" "$CACHE/$1"; do [ -e "$p" ] && printf '%s\n' "$p"; done
}

# ---------------------------------------------------------------- qué se borra
LIST=$(mktemp "${TMPDIR:-/tmp}/observatorium-uninstall.XXXXXX") || die "no puedo crear un temporal"
ULIST=$LIST.user
trap 'rm -f "$LIST" "$ULIST"' 0 1 2 15
: > "$LIST"; : > "$ULIST"

found=
for a in $APPS; do
    n=$(app_paths "$a" | tee -a "$LIST" | wc -l)
    [ "$n" -gt 0 ] && found="$found $a"
done

# ¿Queda alguna app de la suite instalada después de esto?  Si no, se van los datos comunes y,
# entre los archivos de usuario, la carpeta compartida (idioma y perfil del observador).
others=
for a in $ALL_APPS; do
    case " $APPS " in *" $a "*) continue ;; esac
    [ -e "$PREFIX/bin/$a" ] && others="$others $a"
done
if [ -z "$others" ]; then
    suite_paths >> "$LIST"
fi

for a in $APPS; do user_paths "$a" >> "$ULIST"; done
if [ -z "$others" ] && [ -e "$CONF/sculptor-astro-soft" ]; then
    # solo si no queda ninguna app de la suite en otro lado del sistema que la use
    left=
    for a in $ALL_APPS; do
        case " $APPS " in *" $a "*) continue ;; esac
        have "$a" && left="$left $a"
    done
    [ -z "$left" ] && printf '%s\n' "$CONF/sculptor-astro-soft" >> "$ULIST"
fi

if [ ! -s "$LIST" ] && [ ! -s "$ULIST" ]; then
    say "No hay nada de la suite en $PREFIX ($(echo $APPS)), ni archivos de usuario."
    [ "$PREFIX" = /usr/local ] && say "¿Instalaste en otro lado? Probá con --prefix=\$HOME/.local o el que usaste."
    exit 0
fi

# ---------------------------------------------------------------- desinstalar
removed=0
if [ -s "$LIST" ]; then
    step "Se borra de $PREFIX:"
    for a in $CHOSEN; do
        case " $found " in *" $a "*) ;; *) say "  $a: no está instalada acá" ;; esac
    done
    sed 's/^/  /' "$LIST"
    [ -z "$others" ] || say "  (quedan instaladas:$others; los datos comunes y el menú de la suite se conservan)"

    go=1
    if [ $DRYRUN = 1 ]; then go=0
    elif [ $ASK = 1 ] && ! ask "¿Desinstalo?"; then go=0; say "No se desinstaló nada."
    fi

    if [ $go = 1 ]; then
        # ¿Se puede escribir?  Si no, sudo solo para borrar.
        SUDO=
        while read -r p; do
            if [ ! -w "$(dirname "$p")" ] && [ "$(id -u)" != 0 ]; then
                have sudo || die "no puedo borrar en $(dirname "$p"): corré el script como root (su -)"
                SUDO=sudo
                break
            fi
        done < "$LIST"
        [ -n "$SUDO" ] && say "" && say "Para borrar en $PREFIX uso sudo."
        while read -r p; do
            $SUDO rm -rf "$p" || die "no pude borrar $p"
        done < "$LIST"
        removed=1
        # carpetas que quedaron vacías (sin tocar las que tienen cosas de otros programas)
        for d in "$SHARE/doc" "$SHARE/desktop-directories" "$MENUDIR"; do
            [ -d "$d" ] && $SUDO rmdir "$d" 2>/dev/null
        done
        have update-desktop-database && [ -d "$SHARE/applications" ] && \
            $SUDO update-desktop-database -q "$SHARE/applications" 2>/dev/null
        if have gtk-update-icon-cache && { [ -f "$HICOLOR/index.theme" ] || [ -f "$HICOLOR/icon-theme.cache" ]; }; then
            $SUDO gtk-update-icon-cache -q -f -t "$HICOLOR" 2>/dev/null
        fi
        step "Desinstaladas:${found:- (solo los datos comunes)}"
    fi
fi

# ---------------------------------------------------------------- archivos de usuario
if [ -s "$ULIST" ]; then
    step "Tus archivos de usuario (en $UHOME):"
    while read -r p; do
        sz=$(du -sh "$p" 2>/dev/null | cut -f1)
        say "  ${sz:-?}	$p"
    done < "$ULIST"
    say "Son la configuración, los registros y lo que guardaron las apps: catálogos bajados,"
    say "integraciones, observaciones, estudios. Si los conservás, una instalación nueva los usa."

    del=0
    case $USERDATA in
        yes) del=1 ;;
        no)  ;;
        ask) if [ $DRYRUN = 1 ] || [ $ASK = 0 ]; then :
             elif ask "¿Borro también tus archivos de usuario? (no se pueden recuperar)"; then del=1; fi ;;
    esac
    [ $DRYRUN = 1 ] && del=0
    if [ $del = 1 ]; then
        while read -r p; do rm -rf "$p" || say "No pude borrar $p"; done < "$ULIST"
        say "Borrados."
    else
        say "Se conservan."
    fi
fi

[ $DRYRUN = 1 ] && say "" && say "(--dry-run: no se borró nada)"
[ $removed = 1 ] && [ -d "$HERE/src" ] && say "" && say "Las fuentes siguen en $HERE/src; si no las querés, borrá esa carpeta."
exit 0
