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
badref=$(awk '!/^[ \t]*#/ && NF >= 3 && length($3) < 40 && $3 !~ /^v?[0-9]/ { print $1 }' apps.txt)
[ -z "$badref" ] && ok "apps.txt: refs" || fail "apps.txt: ref que no es commit completo ni tag: $badref"
n=$(awk '!/^[ \t]*#/ && NF >= 3' apps.txt | wc -l)
[ "$n" -ge 1 ] && ok "apps.txt: $n apps" || fail "apps.txt: sin apps"

# install.sh: sh de POSIX
for sh in sh dash bash; do
    command -v $sh >/dev/null 2>&1 || continue
    $sh -n install.sh && ok "install.sh: sintaxis con $sh" || fail "install.sh: sintaxis con $sh"
done
for f in uninstall.sh tools/menu.sh packaging/debian/build-debs.sh tests/test_suite.sh; do
    sh -n "$f" && ok "$f: sintaxis" || fail "$f: sintaxis"
done
./install.sh --help | grep -q 'Uso:' && ok "install.sh --help" || fail "install.sh --help"
./uninstall.sh --help | grep -q 'uninstall.sh' && ok "uninstall.sh --help" || fail "uninstall.sh --help"
./uninstall.sh noexiste >/dev/null 2>&1 && fail "uninstall.sh acepta una app que no existe" \
    || ok "uninstall.sh rechaza una app que no existe"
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
rm -rf "$tmp"

[ $fails -eq 0 ] && { echo "Todo bien."; exit 0; }
echo "$fails pruebas mal."; exit 1
