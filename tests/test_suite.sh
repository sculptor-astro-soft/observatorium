#!/bin/sh
# tests/test_suite.sh — pruebas del repo de la suite (no compila las apps: eso es ./install.sh --build).
# Uso: make check

cd "$(dirname "$0")/.." || exit 1
MAKE=${MAKE:-make}
fails=0
ok()   { printf 'ok   %s\n' "$*"; }
fail() { printf 'MAL  %s\n' "$*"; fails=$((fails + 1)); }

# apps.txt: tres columnas, nombres únicos, ref = commit completo o tag
bad=$(awk '!/^[ \t]*#/ && NF > 0 && NF < 3 { print NR }' apps.txt)
[ -z "$bad" ] && ok "apps.txt: tres columnas" || fail "apps.txt: líneas incompletas: $bad"
dup=$(awk '!/^[ \t]*#/ && NF >= 3 { print $1 }' apps.txt | sort | uniq -d)
[ -z "$dup" ] && ok "apps.txt: sin repetidas" || fail "apps.txt: repetidas: $dup"
badref=$(awk '!/^[ \t]*#/ && NF >= 3 && length($3) < 40 && $3 !~ /^v?[0-9]/ && !($1 == "observatorium" && $3 == "app") { print $1 }' apps.txt)
[ -z "$badref" ] && ok "apps.txt: refs" || fail "apps.txt: ref que no es commit completo ni tag: $badref"
av=$(sed -n 's/^#define OB_VERSION *"\(.*\)"/\1/p' app/src/version.h)
[ "$av" = "$(awk '$1 == "observatorium" { print $2 }' apps.txt)" ] && ok "apps.txt: la versión de app/ ($av)" \
    || fail "apps.txt: observatorium no tiene la versión de app/src/version.h ($av)"
n=$(awk '!/^[ \t]*#/ && NF >= 3' apps.txt | wc -l)
[ "$n" -ge 1 ] && ok "apps.txt: $n apps" || fail "apps.txt: sin apps"

# install.sh: sh de POSIX
for sh in sh dash bash; do
    command -v $sh >/dev/null 2>&1 || continue
    $sh -n install.sh && ok "install.sh: sintaxis con $sh" || fail "install.sh: sintaxis con $sh"
    $sh -n uninstall.sh && ok "uninstall.sh: sintaxis con $sh" || fail "uninstall.sh: sintaxis con $sh"
done
for f in tools/menu.sh tools/app-uninstall.sh packaging/debian/build-debs.sh tests/test_suite.sh; do
    sh -n "$f" && ok "$f: sintaxis" || fail "$f: sintaxis"
done
./install.sh --help | grep -q 'Uso:' && ok "install.sh --help" || fail "install.sh --help"
./install.sh --list | grep -q '^uranographia' && ok "install.sh --list" || fail "install.sh --list"
./install.sh noexiste >/dev/null 2>&1 && fail "install.sh acepta una app que no existe" \
    || ok "install.sh rechaza una app que no existe"

# el menú: XML bien formado, con todas las apps
tmp=${TMPDIR:-/tmp}/observatorium-check.$$
rm -rf "$tmp"; mkdir -p "$tmp"
sh tools/menu.sh apps.txt > "$tmp/menu.xml"
if command -v xmllint >/dev/null 2>&1; then
    xmllint --noout --nonet "$tmp/menu.xml" 2>/dev/null && ok "menú: XML" || fail "menú: XML mal formado"
elif command -v python3 >/dev/null 2>&1; then
    python3 -c 'import sys, xml.dom.minidom as m; m.parse(sys.argv[1])' "$tmp/menu.xml" \
        && ok "menú: XML" || fail "menú: XML mal formado"
fi
for a in $(awk '!/^[ \t]*#/ && NF >= 3 { print $1 }' apps.txt); do
    grep -q "<Filename>$a.desktop</Filename>" "$tmp/menu.xml" || fail "menú: falta $a"
done
# el grupo del menú se llama como la suite (decidido el 16-dic-2026; ver «El grupo del menú» en el README)
grep -q '^    <Name>Sculptor Observatorium</Name>$' "$tmp/menu.xml" && grep -q '^Name=Sculptor Observatorium$' \
    data/sculptor-astro-soft.directory && ok "menú: el grupo se llama «Sculptor Observatorium»" \
    || fail "menú: el grupo tiene que llamarse «Sculptor Observatorium» (no «Sculptor Astro Soft»)"
command -v desktop-file-validate >/dev/null 2>&1 && \
    { desktop-file-validate data/sculptor-astro-soft.directory && ok ".directory válido" \
      || fail ".directory inválido"; }

# make install-data en un DESTDIR
$MAKE -s install-data DESTDIR="$tmp/root" PREFIX=/usr MENUDIR=/etc/xdg/menus/applications-merged >/dev/null \
    || fail "make install-data"
for f in /usr/share/sculptor-astro-soft/fonts/MarcellusSC-Regular.ttf \
         /usr/share/sculptor-astro-soft/fonts/EBGaramond-Italic.ttf \
         /usr/share/sculptor-astro-soft/fonts/OFL-MarcellusSC.txt \
         /usr/share/icons/hicolor/48x48/apps/sculptor-astro-soft.png \
         /usr/share/icons/hicolor/scalable/apps/sculptor-astro-soft.svg \
         /usr/share/desktop-directories/sculptor-astro-soft.directory \
         /etc/xdg/menus/applications-merged/sculptor-astro-soft.menu; do
    [ -f "$tmp/root$f" ] || fail "install-data: falta $f"
done
ok "make install-data"
$MAKE -s uninstall-data DESTDIR="$tmp/root" PREFIX=/usr MENUDIR=/etc/xdg/menus/applications-merged
left=$(find "$tmp/root" -type f | wc -l)
[ "$left" -eq 0 ] && ok "make uninstall-data" || fail "uninstall-data deja $left archivos"

# uninstall.sh: dos apps instaladas a mano y los datos comunes en un PREFIX de prueba, con un HOME de prueba
./uninstall.sh --help | grep -q 'Uso:' && ok "uninstall.sh --help" || fail "uninstall.sh --help"
P=$tmp/prefix; H=$tmp/home
for a in photometria mechanica; do
    mkdir -p $P/bin $P/share/$a/fonts $P/share/applications $P/share/doc/$a $P/share/locale/fr/LC_MESSAGES \
             $P/share/icons/hicolor/48x48/apps $P/share/icons/hicolor/scalable/apps $H/.config/$a $H/.local/share/$a/logs
    touch $P/bin/$a $P/share/$a/fonts/f.ttf $P/share/applications/$a.desktop $P/share/doc/$a/README.md \
          $P/share/locale/fr/LC_MESSAGES/$a.mo $P/share/icons/hicolor/48x48/apps/$a.png \
          $P/share/icons/hicolor/scalable/apps/$a.svg $H/.config/$a/$a.conf $H/.local/share/$a/logs/x.log
done
touch $P/share/applications/otro-programa.desktop
mkdir -p $H/.config/sculptor-astro-soft && echo es > $H/.config/sculptor-astro-soft/idioma
$MAKE -s install-data PREFIX=$P MENUDIR=$tmp/menus >/dev/null
XDG_CONFIG_HOME= XDG_DATA_HOME= XDG_CACHE_HOME= HOME=$H \
    ./uninstall.sh --prefix=$P --menudir=$tmp/menus -n >/dev/null && [ -f $P/bin/photometria ] \
    && ok "uninstall.sh -n no borra" || fail "uninstall.sh -n borró algo"
XDG_CONFIG_HOME= XDG_DATA_HOME= XDG_CACHE_HOME= HOME=$H \
    ./uninstall.sh --prefix=$P --menudir=$tmp/menus -y photometria >/dev/null
[ ! -e $P/bin/photometria ] && [ -f $P/bin/mechanica ] && [ -d $P/share/sculptor-astro-soft ] \
    && ok "uninstall.sh de una app: deja la otra y los datos comunes" || fail "uninstall.sh de una app"
[ -f $H/.config/photometria/photometria.conf ] && ok "uninstall.sh -y conserva los archivos de usuario" \
    || fail "uninstall.sh -y borró archivos de usuario"
XDG_CONFIG_HOME= XDG_DATA_HOME= XDG_CACHE_HOME= HOME=$H \
    ./uninstall.sh --prefix=$P --menudir=$tmp/menus -y --purge >/dev/null
left=$(find $P -type f ! -name otro-programa.desktop | wc -l)
[ "$left" -eq 0 ] && [ ! -e $tmp/menus/sculptor-astro-soft.menu ] && [ -f $P/share/applications/otro-programa.desktop ] \
    && ok "uninstall.sh: todo borrado, lo ajeno no" || fail "uninstall.sh deja $left archivos o borró lo ajeno"
uleft=$(find $H -type f | wc -l)
[ "$uleft" -eq 0 ] && ok "uninstall.sh --purge: archivos de usuario borrados" || fail "uninstall.sh --purge deja $uleft"
echo n | XDG_CONFIG_HOME= HOME=$H ./uninstall.sh --prefix=$P --menudir=$tmp/menus >/dev/null \
    && ok "uninstall.sh sin nada instalado" || fail "uninstall.sh sin nada instalado"

# Lo compartido (~/.config/sculptor-astro-soft): solo lo borra la suite entera, y no con --keep-shared
inst() {   # app: una app «instalada» a mano y sus archivos de usuario
    mkdir -p $P/bin $P/share/$1 $H/.config/$1 $H/.config/sculptor-astro-soft
    touch $P/bin/$1 $P/share/$1/f $H/.config/$1/c; echo es > $H/.config/sculptor-astro-soft/idioma
}
U="env XDG_CONFIG_HOME= XDG_DATA_HOME= XDG_CACHE_HOME= HOME=$H ./uninstall.sh --prefix=$P --menudir=$tmp/menus -y"
inst photometria; inst mechanica
$U --purge photometria >/dev/null
[ ! -e $H/.config/photometria ] && [ -f $H/.config/sculptor-astro-soft/idioma ] \
    && ok "uninstall.sh de una app con --purge: borra sus archivos, no lo compartido" \
    || fail "uninstall.sh de una app con --purge tocó lo compartido"
$U --purge --keep-shared >/dev/null
[ ! -e $H/.config/mechanica ] && [ -f $H/.config/sculptor-astro-soft/idioma ] \
    && ok "uninstall.sh --keep-shared: conserva lo compartido" || fail "uninstall.sh --keep-shared"

# El uninstall.sh común de las apps (tools/app-uninstall.sh): nunca toca lo compartido, ni con --purge
inst photometria
sed 's/^APP=app$/APP=photometria/; s/^NAME=App$/NAME=Photometria/' tools/app-uninstall.sh > $tmp/app-uninstall.sh
env XDG_CONFIG_HOME= XDG_DATA_HOME= XDG_CACHE_HOME= HOME=$H sh $tmp/app-uninstall.sh --prefix $P -y --purge >/dev/null
[ ! -e $P/bin/photometria ] && [ ! -e $H/.config/photometria ] && [ -f $H/.config/sculptor-astro-soft/idioma ] \
    && ok "uninstall.sh de la app: borra la app y sus archivos, no lo compartido" \
    || fail "uninstall.sh de la app"
rm -rf "$tmp"

[ $fails -eq 0 ] && { echo "Todo bien."; exit 0; }
echo "$fails pruebas mal."; exit 1
