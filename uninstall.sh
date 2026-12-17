#!/bin/sh
# uninstall.sh — Sculptor Observatorium: desinstala la suite entera (o las apps que se nombren) y deja el sistema
# como estaba.
#
# Uso: ./uninstall.sh [opciones] [app ...]
#
#   ./uninstall.sh                      todas las apps instaladas y los datos comunes de la suite (o: make uninstall)
#   ./uninstall.sh photometria          solo esa app (los datos comunes quedan mientras haya alguna app)
#   ./uninstall.sh --prefix=$HOME/.local   otro PREFIX: el mismo que se usó con install.sh
#   ./uninstall.sh --dry-run            muestra lo que borraría, sin borrar nada (también -n)
#   ./uninstall.sh --yes                no pide confirmación para lo instalado (también -y)
#
# Después hace DOS preguntas, y por omisión conserva todo:
#   1. si se borran los archivos que generó cada app (observaciones, preferencias, caché: ~/.local/share/‹app›,
#      ~/.config/‹app›, ~/.cache/‹app›);
#   2. solo si no queda ninguna app de la suite instalada, si se borra también lo COMPARTIDO por todas las apps:
#      ~/.config/sculptor-astro-soft (el idioma y el perfil del observador: sitios y equipo).
#   --purge          borra las dos cosas, sin preguntar
#   --keep-data      conserva las dos, sin preguntar (también --keep-user-data, --keep-user-files)
#   --keep-shared    borra los archivos de las apps, pero conserva lo compartido
#
# Lo compartido solo lo ofrece este script, el de la suite: el uninstall.sh de cada app nunca lo toca.
# Para cada app usa su propio uninstall.sh si lo tiene (en src/‹app›); si no (versiones anteriores), borra lo mismo:
# bin/‹app›, share/‹app›/, share/doc/‹app›/, su .desktop, sus íconos y sus traducciones.
# Si el PREFIX no se puede escribir, se vuelve a llamar con sudo; los archivos del usuario que se borran son los
# de quien llamó a sudo, no los de root.

set -u
HERE=$(cd "$(dirname "$0")" && pwd)
APPS_TXT=$HERE/apps.txt
SRCDIR=${SRCDIR:-$HERE/src}
PREFIX=""
MENUDIR=""
YES=0
DRY=0
DATA_MODE=ask        # los archivos de las apps: ask | purge | keep
SHARED_MODE=ask      # lo compartido (~/.config/sculptor-astro-soft): ask | purge | keep
CHOSEN=""
REEXEC=0

usage() { sed -n '2,28p' "$0" | sed 's/^# \{0,1\}//'; }
say()   { printf '%s\n' "$*"; }
die()   { printf 'uninstall.sh: %s\n' "$*" >&2; exit 1; }

while [ $# -gt 0 ]; do
    case $1 in
        --prefix=*)  PREFIX=${1#*=} ;;
        --prefix)    [ $# -ge 2 ] || die "falta el directorio de --prefix"; PREFIX=$2; shift ;;
        --menudir=*) MENUDIR=${1#*=} ;;
        --menudir)   [ $# -ge 2 ] || die "falta el directorio de --menudir"; MENUDIR=$2; shift ;;
        --purge)     DATA_MODE=purge; [ $SHARED_MODE = ask ] && SHARED_MODE=purge ;;
        --keep-data|--keep-user-data|--keep-user-files) DATA_MODE=keep; SHARED_MODE=keep ;;
        --keep-shared) SHARED_MODE=keep ;;
        --shared=*)  SHARED_MODE=${1#*=} ;;          # interno: la vuelta con sudo
        -y|--yes)    YES=1 ;;
        -n|--dry-run) DRY=1 ;;
        --reexec)    REEXEC=1 ;;                     # interno: la vuelta con sudo
        --src=*)     SRCDIR=${1#*=} ;;               # interno: dónde están las fuentes de las apps
        -h|--help)   usage; exit 0 ;;
        -*)          die "opción desconocida: $1 (ver --help)" ;;
        *)           CHOSEN="$CHOSEN $1" ;;
    esac
    shift
done

[ -f "$APPS_TXT" ] || die "no encuentro $APPS_TXT"
ALL_APPS=$(awk 'NF >= 3 && substr($1, 1, 1) != "\043" { print $1 }' "$APPS_TXT")
for a in $CHOSEN; do
    printf '%s\n' $ALL_APPS | grep -qx "$a" || die "«$a» no está en apps.txt (las apps son: $(echo $ALL_APPS))"
done

# Dónde está instalado: el PREFIX del primer programa de la suite que esté en el PATH, o /usr/local
if [ -z "$PREFIX" ]; then
    for a in $ALL_APPS; do
        b=$(command -v "$a" 2>/dev/null) || continue
        case $b in */bin/$a) PREFIX=${b%/bin/$a}; break ;; esac
    done
    [ -n "$PREFIX" ] || PREFIX=/usr/local
fi
PREFIX=${PREFIX%/}
[ -n "$PREFIX" ] || PREFIX=/
case $(uname -s) in *BSD|DragonFly) BSD=1 ;; *) BSD=0 ;; esac
if [ -z "$MENUDIR" ]; then       # el mismo criterio que install.sh
    case $PREFIX in
        "$HOME"/*) MENUDIR=${XDG_CONFIG_HOME:-$HOME/.config}/menus/applications-merged ;;
        *) if [ $BSD = 1 ]; then MENUDIR=$PREFIX/etc/xdg/menus/applications-merged
           else MENUDIR=/etc/xdg/menus/applications-merged; fi ;;
    esac
fi
S=$PREFIX/share

installed() { [ -e "$PREFIX/bin/$1" ] || [ -e "$S/$1" ] || [ -e "$S/applications/$1.desktop" ]; }

# ¿Qué se desinstala?
if [ -n "$CHOSEN" ]; then TARGETS=$CHOSEN; else TARGETS=$ALL_APPS; fi
GONE=""
for a in $TARGETS; do installed "$a" && GONE="$GONE $a"; done
# Las apps que cambiaron de nombre (ver apps.txt): si quedó instalada la versión vieja, se va con la nueva
RENAMED="astrometria:astrographia"
for r in $RENAMED; do
    new=${r%%:*}; old=${r#*:}
    case " $(echo $TARGETS) " in *" $new "*) installed "$old" && GONE="$GONE $old" ;; esac
done
# ¿Quedan apps después? Si no, se van también los datos comunes de la suite.
REST=""
for a in $ALL_APPS; do
    case " $GONE " in *" $a "*) ;; *) installed "$a" && REST="$REST $a" ;; esac
done
SUITE_DATA=0
if [ -z "$REST" ] && { [ -d "$S/sculptor-astro-soft" ] || [ -f "$MENUDIR/sculptor-astro-soft.menu" ] || \
                       [ -f "$S/desktop-directories/sculptor-astro-soft.directory" ]; }; then
    SUITE_DATA=1
fi
if [ -z "$GONE" ] && [ $SUITE_DATA = 0 ]; then
    say "No hay nada de Sculptor Observatorium instalado en $PREFIX (probá con --prefix)."
    exit 0
fi

# El usuario dueño de los archivos personales (bajo sudo, el que lo llamó)
CALLER=${SUDO_USER:-${DOAS_USER:-}}             # sudo, o doas (lo habitual en los BSD)
if [ "$(id -u)" = 0 ] && [ -n "$CALLER" ] && [ "$CALLER" != root ]; then
    UHOME=$(getent passwd "$CALLER" 2>/dev/null | cut -d: -f6)
    [ -n "$UHOME" ] || UHOME=$(eval echo "~$CALLER")
else
    UHOME=$HOME
fi

# ---------------------------------------------------------------- confirmar (como usuario, antes de sudo)
if [ $DRY = 1 ]; then
    say "Prueba (--dry-run): se muestra lo que se borraría, sin borrar nada."
else
    say "Se desinstalan de $PREFIX:${GONE:- (ninguna app)}"
    [ $SUITE_DATA = 1 ] && say "y los datos comunes de la suite (fuentes, ícono y el grupo «Sculptor Observatorium» del menú)."
    [ -n "$REST" ] && say "Quedan instaladas:$REST"
fi

ask() {   # pregunta sí/no; $2 es la respuesta con Enter (y sin terminal)
    if [ ! -t 0 ]; then [ "$2" = s ]; return; fi
    if [ "$2" = s ]; then printf '%s [S/n] ' "$1"; else printf '%s [s/N] ' "$1"; fi
    read -r r || r=""
    [ -z "$r" ] && r=$2
    case $r in s|S|si|sí|Si|Sí|SI|y|Y|yes) return 0 ;; *) return 1 ;; esac
}

if [ $DRY = 0 ] && [ $YES = 0 ] && [ $REEXEC = 0 ]; then
    ask "¿Desinstalar?" s || { say "No se borró nada."; exit 1; }
fi

# Los archivos personales que se consideran: los de las apps que se van y, si se desinstala todo (sin nombrar
# apps), los de todas las apps de la suite, aunque se hayan desinstalado antes.
if [ -n "$CHOSEN" ]; then UAPPS=$GONE; else UAPPS=$ALL_APPS; fi
for r in $RENAMED; do   # los archivos del nombre viejo: después de la mudanza son enlaces a los del nuevo
    case " $(echo $UAPPS) " in *" ${r%%:*} "*) UAPPS="$UAPPS ${r#*:}" ;; esac
done

user_dirs() {   # los archivos personales que existen
    for a in $UAPPS; do
        for d in "$UHOME/.local/share/$a" "$UHOME/.config/$a" "$UHOME/.cache/$a"; do [ -e "$d" ] && say "$d"; done
    done
}
SHAREDDIR=$UHOME/.config/sculptor-astro-soft

if [ $DATA_MODE = ask ] && [ $REEXEC = 0 ]; then
    U=$(user_dirs)
    if [ -n "$U" ]; then
        say ""
        say "1. Los archivos que generaron las apps (observaciones, preferencias y caché):"
        say "$U" | sed 's/^/  /'
        if [ $DRY = 1 ]; then DATA_MODE=keep
        elif ask "¿Borrarlos también? Las observaciones no se recuperan." n; then DATA_MODE=purge
        else DATA_MODE=keep; fi
    else
        DATA_MODE=keep
    fi
fi
# Lo compartido: solo si no queda ninguna app de la suite instalada, y con una pregunta aparte
if [ -n "$REST" ] || [ ! -e "$SHAREDDIR" ]; then
    SHARED_MODE=keep
elif [ $SHARED_MODE = ask ] && [ $REEXEC = 0 ]; then
    say ""
    say "2. Lo compartido por todas las apps de la suite (no queda ninguna instalada):"
    say "  $SHAREDDIR  (el idioma y el perfil del observador: sitios y equipo)"
    if [ $DRY = 1 ]; then SHARED_MODE=keep
    elif ask "¿Borrarlo también?" n; then SHARED_MODE=purge
    else SHARED_MODE=keep; fi
fi
[ $SHARED_MODE = ask ] && SHARED_MODE=keep

# ---------------------------------------------------------------- permisos
writable() { p=$1; while [ ! -e "$p" ]; do p=$(dirname "$p"); done; [ -w "$p" ]; }
if [ $DRY = 0 ] && [ "$(id -u)" != 0 ]; then
    need=0
    writable "$PREFIX/bin" || need=1
    writable "$S" || need=1
    [ $SUITE_DATA = 1 ] && [ -e "$MENUDIR" ] && { writable "$MENUDIR" || need=1; }
    if [ $need = 1 ]; then
        ROOT=$(command -v sudo >/dev/null 2>&1 && echo sudo || { command -v doas >/dev/null 2>&1 && echo doas; })
        [ -n "$ROOT" ] || die "no hay permiso para escribir en $PREFIX: correlo como root"
        say "Hace falta permiso de administrador para $PREFIX."
        case $DATA_MODE in purge) M=--purge ;; *) M=--keep-data ;; esac
        exec $ROOT sh "$0" --reexec --src="$SRCDIR" --prefix "$PREFIX" --menudir "$MENUDIR" --yes $M \
            --shared=$SHARED_MODE $CHOSEN
    fi
fi

rm_path() {
    [ -e "$1" ] || [ -L "$1" ] || return 0
    if [ $DRY = 1 ]; then say "  borraría $1"; return 0; fi
    rm -rf -- "$1" && say "  borrado $1"
}

# Con un PREFIX del sistema (/usr/local) nunca se borran PREFIX, bin ni share; con uno dentro de la carpeta personal
# (--prefix=$HOME/.local) sí, si quedaron vacías: las creó la instalación.
case $PREFIX in "$UHOME"/*) HOMEPREFIX=1 ;; *) HOMEPREFIX=0 ;; esac
rmdir_empty() {   # solo carpetas vacías
    for d in "$@"; do
        [ -n "$d" ] || continue
        if [ $HOMEPREFIX = 0 ]; then case $d in "$PREFIX"|"$PREFIX/bin"|"$S") continue ;; esac; fi
        case $d in "$UHOME"|/|/usr|/etc) continue ;; esac
        [ -d "$d" ] || continue
        if [ $DRY = 1 ]; then
            [ -z "$(ls -A "$d" 2>/dev/null)" ] && say "  borraría la carpeta vacía $d"
        else
            rmdir "$d" 2>/dev/null && say "  borrada la carpeta vacía $d"
        fi
    done
}

# Con un PREFIX en la carpeta personal (--prefix=$HOME/.local), la carpeta de datos instalada, $S/‹app›, es la
# misma donde la app guarda las observaciones del usuario. Si se conservan, se borran solo los archivos que
# instaló la app: la lista sale de instalarla en una carpeta aparte con su Makefile.
same_dir() {
    [ -d "$S/$1" ] && [ -d "$2" ] && [ "$(cd "$S/$1" && pwd -P)" = "$(cd "$2" && pwd -P)" ]
}

remove_installed_only() {   # app carpeta: borra en la carpeta solo lo que instala la app
    a=$1; d=$2
    if [ ! -f "$SRCDIR/$a/Makefile" ]; then
        say "  $d tiene también tus observaciones y no tengo las fuentes de $a para separar lo instalado:"
        say "  se deja como está (podés borrar a mano lo que no sea tuyo)."
        return
    fi
    st=$(mktemp -d "${TMPDIR:-/tmp}/observatorium.XXXXXX") || return
    if ! make -s -C "$SRCDIR/$a" install PREFIX="$PREFIX" DESTDIR="$st" >/dev/null 2>&1; then
        say "  no pude armar la lista de lo instalado de $a: $d se deja como está."
        rm -rf "$st"; return
    fi
    (cd "$st$S/$a" 2>/dev/null && find . ! -type d) | while read -r f; do rm_path "$d/${f#./}"; done
    # las carpetas que quedaron vacías, de abajo hacia arriba (las de tus observaciones no están vacías)
    if [ $DRY = 0 ]; then
        (cd "$st$S/$a" 2>/dev/null && find . -mindepth 1 -type d | sort -r) | while read -r sub; do
            rmdir "$d/${sub#./}" 2>/dev/null
        done
        rmdir "$d" 2>/dev/null && say "  borrada la carpeta vacía $d"
    fi
    rm -rf "$st"
    [ -d "$d" ] && say "  quedan en $d tus archivos"
}

# ---------------------------------------------------------------- las apps
for a in $GONE; do
    say ""
    say "==> $a"
    UDATA=${XDG_DATA_HOME:-$UHOME/.local/share}/$a
    SHARED=0
    if [ $DATA_MODE != purge ] && same_dir "$a" "$UDATA"; then SHARED=1; fi
    u=$SRCDIR/$a/uninstall.sh
    if [ $SHARED = 1 ]; then
        say "  $S/$a es también la carpeta de tus observaciones: se borra solo lo instalado."
        remove_installed_only "$a" "$S/$a"
    elif [ -f "$u" ]; then
        flags="--prefix $PREFIX --yes"
        [ $DRY = 1 ] && flags="$flags --dry-run"
        case $DATA_MODE in purge) flags="$flags --purge" ;; *) flags="$flags --keep-data" ;; esac
        sh "$u" $flags || say "  (el uninstall.sh de $a terminó con error; se sigue con lo que quede)"
    fi
    # lo mismo a mano: alcanza para las versiones sin uninstall.sh y limpia lo que haya quedado de otras
    rm_path "$PREFIX/bin/$a"
    [ $SHARED = 1 ] || rm_path "$S/$a"
    rm_path "$S/doc/$a"
    rm_path "$S/applications/$a.desktop"
    for f in "$S"/icons/hicolor/*/apps/"$a".png "$S"/icons/hicolor/*/apps/"$a".svg \
             "$S"/locale/*/LC_MESSAGES/"$a".mo; do
        rm_path "$f"
    done
    if [ $DATA_MODE = purge ]; then
        rm_path "$UHOME/.local/share/$a"
        rm_path "$UHOME/.config/$a"
        rm_path "$UHOME/.cache/$a"
    fi
done

# Los archivos personales de las apps que ya no estaban instaladas (solo al desinstalar todo)
if [ $DATA_MODE = purge ]; then
    for a in $UAPPS; do
        case " $GONE " in *" $a "*) continue ;; esac
        for d in "$UHOME/.local/share/$a" "$UHOME/.config/$a" "$UHOME/.cache/$a"; do
            [ -e "$d" ] && { say ""; say "==> archivos personales de $a"; break; }
        done
        rm_path "$UHOME/.local/share/$a"
        rm_path "$UHOME/.config/$a"
        rm_path "$UHOME/.cache/$a"
    done
fi

# ---------------------------------------------------------------- lo común de la suite
if [ $SUITE_DATA = 1 ]; then
    say ""
    say "==> datos comunes de la suite"
    rm_path "$S/sculptor-astro-soft"
    rm_path "$S/desktop-directories/sculptor-astro-soft.directory"
    for f in "$S"/icons/hicolor/*/apps/sculptor-astro-soft.png "$S"/icons/hicolor/*/apps/sculptor-astro-soft.svg; do
        rm_path "$f"
    done
    rm_path "$MENUDIR/sculptor-astro-soft.menu"
    rmdir_empty "$MENUDIR" "$(dirname "$MENUDIR")"
fi
if [ $SHARED_MODE = purge ]; then
    say ""
    say "==> lo compartido por las apps"
    rm_path "$SHAREDDIR"
fi

# Las carpetas que quedaron vacías (las creó la instalación)
for d in "$S"/icons/hicolor/*/apps; do rmdir_empty "$d" "$(dirname "$d")"; done
rmdir_empty "$S/icons/hicolor" "$S/icons"
for d in "$S"/locale/*/LC_MESSAGES; do rmdir_empty "$d" "$(dirname "$d")"; done
# mimeinfo.cache lo crea update-desktop-database: si es lo único que queda, también se va
if [ -f "$S/applications/mimeinfo.cache" ] && [ "$(ls -A "$S/applications")" = mimeinfo.cache ]; then
    rm_path "$S/applications/mimeinfo.cache"
fi
rmdir_empty "$S/locale" "$S/applications" "$S/desktop-directories" "$S/doc"
rmdir_empty "$PREFIX/bin" "$S" "$PREFIX"
[ $DATA_MODE = purge ] && [ -z "$REST" ] && rmdir_empty "$UHOME/.cache" "$UHOME/.local/share" "$UHOME/.local"

# El menú y los íconos al día
if [ $DRY = 0 ]; then
    # la base de los .desktop se rehace solo si ya existía (si no, se crearía un archivo que antes no estaba)
    if command -v update-desktop-database >/dev/null 2>&1 && [ -f "$S/applications/mimeinfo.cache" ]; then
        update-desktop-database -q "$S/applications" 2>/dev/null
    fi
    H=$S/icons/hicolor
    if command -v gtk-update-icon-cache >/dev/null 2>&1 && { [ -f "$H/index.theme" ] || [ -f "$H/icon-theme.cache" ]; }; then
        gtk-update-icon-cache -q -f -t "$H" 2>/dev/null
    fi
fi

say ""
if [ $DRY = 1 ]; then
    say "Prueba terminada: no se borró nada."
else
    say "Listo."
    if [ $DATA_MODE != purge ]; then
        U=$(user_dirs)
        [ -n "$U" ] && { say "Quedan tus archivos (para borrarlos: ./uninstall.sh --purge, o a mano):"; say "$U" | sed 's/^/  /'; }
    fi
    if [ -e "$SHAREDDIR" ]; then
        if [ -n "$REST" ]; then say "Lo compartido ($SHAREDDIR) queda: lo usan las apps que siguen instaladas."
        else say "Queda lo compartido: $SHAREDDIR (idioma y perfil del observador)."; fi
    fi
    say "Las fuentes en $SRCDIR siguen ahí; se pueden borrar con la carpeta del repo."
fi
exit 0
