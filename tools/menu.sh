#!/bin/sh
# tools/menu.sh APPS.TXT — escribe en la salida el menú XDG que agrupa las apps de apps.txt en el
# submenú «Sculptor Observatorium» (va en .../xdg/menus/applications-merged/sculptor-astro-soft.menu).
#
# Las apps se nombran por su .desktop, así que no hace falta que tengan una categoría propia.
# Siguen apareciendo también en sus categorías (Educación, Ciencia...): un <Exclude> acá no alcanza,
# porque los menús de las distribuciones aplican su <Include> después de lo que se agrega.

apps=$(awk '!/^[ \t]*#/ && NF >= 3 { print $1 }' "${1:-apps.txt}")

files() {
    for a in $apps; do printf '%s<Filename>%s.desktop</Filename>\n' "$1" "$a"; done
}

cat <<'EOF'
<!DOCTYPE Menu PUBLIC "-//freedesktop//DTD Menu 1.0//EN"
 "http://www.freedesktop.org/standards/menu-spec/1.0/menu.dtd">
<!-- Sculptor Observatorium: generado por tools/menu.sh desde apps.txt -->
<Menu>
  <Name>Applications</Name>
  <Menu>
    <Name>Sculptor Observatorium</Name>
    <Directory>sculptor-astro-soft.directory</Directory>
    <Include>
EOF
files '      '
cat <<'EOF'
    </Include>
  </Menu>
EOF
printf '</Menu>\n'
