#!/bin/sh
# banner.sh — the banner of a desktop app for the top of its README: its start-up window, drawn to a PNG.
#
#   sh tools/banner/banner.sh ../heliographia            # writes ../heliographia/docs/banner.png
#   sh tools/banner/banner.sh ../heliographia otro.png
#
# It compiles the app's own splash.c with banner.c, with the medallion, title, description and version the app
# passes to splash_show, and the fonts in its data/fonts: it is the same window the app shows while it loads,
# at twice the size (1200 × 512), with the medallion redrawn at 336 px from its SVG in art/splash. Needs what the
# app needs to compile (gcc, pkg-config, GTK 2), python3 and rsvg-convert (librsvg).
set -e
here=$(cd "$(dirname "$0")" && pwd)
app=$(cd "${1:?uso: banner.sh CARPETA-DE-LA-APP [SALIDA.png]}" && pwd)
out=${2:-$app/docs/banner.png}
case $out in /*) ;; *) out=$(pwd)/$out ;; esac

splash=$(ls "$app"/src/splash.c "$app"/ui/splash.c 2>/dev/null | head -1)
[ -n "$splash" ] || { echo "banner: $app no tiene src/splash.c" >&2; exit 1; }
dir=$(dirname "$splash")
img=$dir/splash_img.h
[ -f "$img" ] || { echo "banner: falta $img" >&2; exit 1; }

# The texts and version the app passes to splash_show, and its medallion's SVG.
eval "$(python3 - "$app" "$dir" "$img" <<'EOF'
import re, sys, glob, os, shlex
app, d, img = sys.argv[1:4]
src = ''.join(open(f, encoding='utf-8').read() for f in sorted(glob.glob(d + '/*.c')) if not f.endswith('splash.c'))
m = re.search(r'SplashText\s+\w+\s*=\s*\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*,\s*(\w+|"[^"]*")\s*\}', src)
if not m:
    sys.exit('banner: no encuentro el SplashText de splash_show')
title, tag, ver = m.groups()
if not ver.startswith('"'):
    allsrc = ''
    for f in glob.glob(app + '/**/*.[ch]', recursive=True) + [app + '/Makefile']:
        try: allsrc += open(f, encoding='utf-8', errors='replace').read() + '\n'
        except OSError: pass
    v = re.search(r'#define\s+' + ver + r'\s+"([^"]*)"', allsrc) or re.search(r'-D' + ver + r'=\\?"([^"\\]*)', allsrc)
    if not v:
        sys.exit('banner: no encuentro la versión ' + ver)
    ver = v.group(1)
else:
    ver = ver.strip('"')
name = re.search(r'/\*\s*([\w-]+)-168\.png', open(img).readline())
svg = os.path.join(app, 'art', 'splash', name.group(1) + '.svg') if name else ''
print('title=' + shlex.quote(title)); print('tag=' + shlex.quote(tag)); print('ver=' + shlex.quote(ver))
print('svg=' + shlex.quote(svg if svg and os.path.exists(svg) else ''))
EOF
)"

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
med=
if [ -n "$svg" ] && command -v rsvg-convert >/dev/null; then
    rsvg-convert -w 336 -h 336 "$svg" -o "$tmp/med.png" && med=$tmp/med.png
else
    echo "banner: sin rsvg-convert o sin el SVG, el medallión queda en 168 px" >&2
fi
gcc -O1 -w -DGETTEXT_PACKAGE='"banner"' -iquote "$dir" -iquote "$app/core" $(pkg-config --cflags gtk+-2.0 fontconfig) \
    "$here/banner.c" "$app/core/sas_compat.c" -o "$tmp/banner" $(pkg-config --libs gtk+-2.0 fontconfig) -lm
mkdir -p "$(dirname "$out")"
(cd "$app" && LANGUAGE= LC_ALL=C "$tmp/banner" "$out" "$title" "$tag" "$ver" "$med")
echo "$out: $title $ver"
