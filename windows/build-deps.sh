#!/bin/sh
# windows/build-deps.sh — compila desde Linux la pila de GTK2 para Windows 7 en adelante.
#
#   sh windows/build-deps.sh                 todo, para i686 (32 bits: anda en Windows 7, 8, 10 y 11)
#   ARCH=x86_64 sh windows/build-deps.sh     lo mismo para 64 bits
#   sh windows/build-deps.sh glib pango      solo esos paquetes (en orden)
#
# Necesita MinGW-w64 (gcc-mingw-w64-i686 o -x86-64), autotools, pkg-config, meson y ninja.
# Deja las bibliotecas en windows/build/$ARCH/root (bin/*.dll, include, lib/pkgconfig) para compilar las apps.
#
# Por qué estas versiones: MSYS2 ya no da soporte a Windows 7 (desde 2023) y GLib pide Windows 8 en las
# versiones nuevas. Se usan versiones de 2018–2020 que todavía corren en Windows 7, con _WIN32_WINNT=0x0601 para
# que el compilador rechace cualquier función de Windows 8 o posterior. GTK es la 2.24.33, la última de GTK2.
# Las fuentes se bajan del archivo de Ubuntu (los mismos tarballs de los autores) y win-iconv de GitHub.

set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ARCH=${ARCH:-i686}
HOST=$ARCH-w64-mingw32
SRC=${SRC:-$HERE/sources}
WORK=$HERE/build/$ARCH
PREFIX=$WORK/root
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 2)}
UBUNTU=https://archive.ubuntu.com/ubuntu/pool/main

# nombre      versión    origen (archivo en el pool de Ubuntu o repo de git con su tag)
PACKAGES="
zlib        1.2.11     z/zlib/zlib_1.2.11.dfsg.orig.tar.gz
libpng      1.6.37     libp/libpng1.6/libpng1.6_1.6.37.orig.tar.gz
libffi      3.3        libf/libffi/libffi_3.3.orig.tar.gz
wininconv   0.0.8      git:https://github.com/win-iconv/win-iconv.git:v0.0.8
gettext     0.19.8.1   g/gettext/gettext_0.19.8.1.orig.tar.xz
glib        2.56.4     g/glib2.0/glib2.0_2.56.4.orig.tar.xz
pixman      0.38.4     p/pixman/pixman_0.38.4.orig.tar.gz
cairo       1.16.0     c/cairo/cairo_1.16.0.orig.tar.xz
pango       1.40.14    p/pango1.0/pango1.0_1.40.14.orig.tar.xz
atk         2.36.0     a/atk1.0/atk1.0_2.36.0.orig.tar.xz
gdkpixbuf   2.36.11    g/gdk-pixbuf/gdk-pixbuf_2.36.11.orig.tar.xz
gtk         2.24.33    g/gtk+2.0/gtk+2.0_2.24.33.orig.tar.xz
mbedtls     2.28.8     universe/m/mbedtls/mbedtls_2.28.8.orig.tar.gz
curl        8.5.0      c/curl/curl_8.5.0.orig.tar.gz
"

say() { printf '\n==> %s\n' "$*"; }
die() { echo "build-deps.sh: $*" >&2; exit 1; }

command -v $HOST-gcc >/dev/null || die "falta $HOST-gcc (Debian/Ubuntu: apt install gcc-mingw-w64-${ARCH%_64}...)"
for t in pkg-config meson ninja autoreconf; do command -v $t >/dev/null || die "falta $t"; done
mkdir -p "$SRC" "$WORK/src" "$PREFIX"

# Windows 7 como mínimo: los encabezados de MinGW esconden lo de Windows 8 en adelante
WINVER="-D_WIN32_WINNT=0x0601 -DWINVER=0x0601"
export CC=$HOST-gcc CXX=$HOST-g++ AR=$HOST-ar RANLIB=$HOST-ranlib WINDRES=$HOST-windres STRIP=$HOST-strip
export CPPFLAGS="-I$PREFIX/include $WINVER"
export CFLAGS="-O2 -g0 -mms-bitfields -fcommon $([ $ARCH = i686 ] && echo -march=i686 -msse2 -mfpmath=sse)"
export LDFLAGS="-L$PREFIX/lib -static-libgcc"
export PKG_CONFIG_LIBDIR=$PREFIX/lib/pkgconfig PKG_CONFIG_PATH= PKG_CONFIG_SYSROOT_DIR=
export PATH="$PREFIX/bin-native:$PATH"

CROSS=$WORK/meson-cross.txt
cat > "$CROSS" <<EOF
[binaries]
c = '$HOST-gcc'
cpp = '$HOST-g++'
ar = '$HOST-ar'
strip = '$HOST-strip'
windres = '$HOST-windres'
pkg-config = 'pkg-config'

[host_machine]
system = 'windows'
cpu_family = '$([ $ARCH = i686 ] && echo x86 || echo x86_64)'
cpu = '$ARCH'
endian = 'little'

[built-in options]
c_args = ['-I$PREFIX/include', '-D_WIN32_WINNT=0x0601', '-DWINVER=0x0601', '-mms-bitfields']
c_link_args = ['-L$PREFIX/lib', '-static-libgcc']

[properties]
pkg_config_libdir = '$PREFIX/lib/pkgconfig'
EOF

fetch() {   # nombre origen -> deja las fuentes en $WORK/src/nombre
    name=$1; from=$2; d=$WORK/src/$name
    rm -rf "$d"; mkdir -p "$d"
    case $from in
        git:*)
            url=${from#git:}; tag=${url##*:}; url=${url%:*}
            [ -d "$SRC/$name.git" ] || git clone -q --depth 1 --branch "$tag" "$url" "$SRC/$name.git"
            cp -R "$SRC/$name.git/." "$d/" ;;
        *)
            f=$SRC/$(basename "$from")
            case $from in universe/*) url=${UBUNTU%/main}/$from ;; *) url=$UBUNTU/$from ;; esac
            [ -f "$f" ] || curl -fsSL --retry 2 -o "$f" "$url" || die "no pude bajar $from"
            tar xf "$f" -C "$d" --strip-components=1 ;;
    esac
    if grep -q " $(basename "$from")$" "$HERE/SHA256SUMS" 2>/dev/null; then
        (cd "$SRC" && grep " $(basename "$from")$" "$HERE/SHA256SUMS" | sha256sum -c --quiet) || die "suma de control de $from"
    fi
}

configure_host() {   # opciones de configure comunes
    ./configure --host=$HOST --prefix="$PREFIX" --enable-shared --disable-static "$@"
}

meson_host() {
    meson setup _build --cross-file "$CROSS" --prefix "$PREFIX" --libdir lib --buildtype release \
        --default-library shared "$@"
    ninja -C _build -j "$JOBS"
    ninja -C _build install
}

build_zlib() {
    # el tarball de Debian no trae win32/Makefile.gcc: la DLL se arma directamente (son 15 archivos)
    for f in adler32 compress crc32 deflate gzclose gzlib gzread gzwrite infback inffast inflate inftrees trees \
             uncompr zutil; do $CC $CPPFLAGS $CFLAGS -DZLIB_DLL -c $f.c -o $f.o; done
    $CC -shared -o zlib1.dll *.o $LDFLAGS -Wl,--out-implib,libz.dll.a
    mkdir -p "$PREFIX/bin" "$PREFIX/lib/pkgconfig" "$PREFIX/include"
    cp zlib1.dll "$PREFIX/bin/"; cp libz.dll.a "$PREFIX/lib/"; cp zlib.h zconf.h "$PREFIX/include/"
    cat > "$PREFIX/lib/pkgconfig/zlib.pc" <<EOF2
prefix=$PREFIX
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: zlib
Description: zlib compression library
Version: 1.2.11
Libs: -L\${libdir} -lz
Cflags: -I\${includedir}
EOF2
}

build_libpng()   { configure_host; make -j"$JOBS"; make install; }
build_libffi()   { configure_host --disable-docs; make -j"$JOBS"; make install; }

build_wininconv() {
    # De a uno: las dos metas compilan el mismo win_iconv.o (una con -DMAKE_DLL), y en paralelo el .o de
    # libiconv.a salía mezclado (la tabla de símbolos de una compilación y el código de la otra: iconv()
    # apuntaba 16 bytes antes de la función, y las apps se caían al traducir el primer texto).
    for t in iconv.dll libiconv.a; do
        rm -f win_iconv.o
        make CC=$CC AR=$AR RANLIB=$RANLIB DLLWRAP="$HOST-dllwrap" CFLAGS="$CFLAGS $CPPFLAGS" $t
    done
    mkdir -p "$PREFIX/bin" "$PREFIX/lib" "$PREFIX/include"
    cp iconv.dll "$PREFIX/bin/"; cp libiconv.a "$PREFIX/lib/libiconv.dll.a"; cp iconv.h "$PREFIX/include/"
}

build_gettext() {
    # solo la biblioteca libintl (las traducciones de las apps); sin las herramientas
    cd gettext-runtime
    configure_host --disable-java --disable-csharp --disable-libasprintf --disable-openmp \
        --enable-threads=windows --with-libiconv-prefix="$PREFIX"
    make -C intl -j"$JOBS"; make -C intl install
    # libtool la deja estática (por la libiconv de win-iconv): se arma la DLL con todo lo de la estática
    $CC -shared -o "$PREFIX/bin/libintl-8.dll" -Wl,--whole-archive "$PREFIX/lib/libintl.a" -Wl,--no-whole-archive -Wl,--export-all-symbols \
        $LDFLAGS -liconv -Wl,--out-implib,"$PREFIX/lib/libintl.dll.a"
    rm -f "$PREFIX/lib/libintl.a" "$PREFIX/lib/libintl.la"
}

build_glib() {
    # Con meson, GLib 2.56 ejecuta pruebas de Windows al configurar (pide Wine); con autotools alcanza con
    # dar las respuestas de antemano.
    cat > win.cache <<EOF2
glib_cv_long_long_format=I64
glib_cv_stack_grows=no
glib_cv_uscore=no
ac_cv_func_posix_getpwuid_r=no
ac_cv_func_posix_getgrgid_r=no
EOF2
    # GCC 13 ve un falso «%s nulo» en gdbusauth.c que GLib 2.56 convierte en error con -Werror=format=2
    sed -i 's/-Werror=format=2//' configure
    configure_host --cache-file=win.cache --with-pcre=internal --with-threads=win32 --disable-libmount \
        --disable-selinux --disable-xattr --disable-man --disable-gtk-doc --disable-dtrace --disable-systemtap \
        --with-libiconv=gnu
    # PYTHON=true: no byte-compila gdbus-codegen (usa el módulo imp, que Python 3.12 ya no trae; en Windows no se usa)
    make -j"$JOBS"; make install PYTHON=true
}

build_pixman()   { configure_host --disable-gtk --disable-libpng --disable-openmp; make -j"$JOBS"; make install; }

build_cairo() {
    configure_host --enable-win32 --enable-win32-font --enable-png --disable-xlib --disable-xcb \
        --disable-ft --disable-fc --disable-quartz --disable-gobject --disable-trace --disable-interpreter \
        --disable-script --disable-ps --enable-pdf --enable-svg --disable-full-testing --disable-symbol-lookup
    # solo la biblioteca: las pruebas de cairo piden FreeType
    make -j"$JOBS" SUBDIRS=src; make install SUBDIRS=src
}

build_pango() {
    # Uniscribe (Script*) tiene que salir de usp10.dll: la libgdi32.a de MinGW también las trae, porque
    # en Windows 8+ gdi32.dll las reexporta, y con -lgdi32 primero la DLL no arranca en Windows 7
    # («ScriptIsComplex no se encuentra en GDI32.dll»).
    sed -i 's/-lgdi32 -lusp10/-lusp10 -lgdi32/' pango/Makefile.in
    configure_host --with-cairo --disable-introspection --disable-gtk-doc --disable-doc-cross-references
    make -j"$JOBS"; make install
}

build_atk()      { meson_host -Dintrospection=false -Ddocs=false; }

build_gdkpixbuf() {
    # PNG compilado adentro; JPEG, TIFF, GIF, BMP e ICO con GDI+ de Windows, también compilados adentro
    configure_host --with-included-loaders=yes --with-gdiplus --without-libjpeg --without-libtiff \
        --disable-introspection --disable-gtk-doc --disable-man --disable-installed-tests \
        --disable-relocations
    # solo la biblioteca (el miniaturizador pide ejecutar el programa de Windows) y su .pc
    make -j"$JOBS" -C gdk-pixbuf; make -C gdk-pixbuf install; make install-pkgconfigDATA
}

build_gtk() {
    configure_host --with-gdktarget=win32 --disable-cups --disable-papi --disable-introspection \
        --disable-gtk-doc --disable-man --disable-glibtest --enable-explicit-deps=no
    make -j"$JOBS" SRC_SUBDIRS="gdk gtk modules"; make install SRC_SUBDIRS="gdk gtk modules"
}

build_mbedtls() {
    # el TLS de curl.exe, estático: no depende del de Windows 7 (que trae TLS 1.2 apagado)
    make -j"$JOBS" CC=$CC AR=$AR WINDOWS=1 CFLAGS="$CFLAGS $CPPFLAGS -I../include" lib
    mkdir -p "$WORK/static/lib" "$WORK/static/include"
    cp library/libmbedtls.a library/libmbedx509.a library/libmbedcrypto.a "$WORK/static/lib/"
    cp -R include/mbedtls include/psa "$WORK/static/include/"
}

build_curl() {
    # curl.exe para las descargas de catálogos y órbitas (Windows 7 no trae curl): estático, con mbedTLS.
    # Las apps lo buscan junto a ellas (bin\curl.exe), con los certificados en bin\curl-ca-bundle.crt.
    ./configure --host=$HOST --prefix="$WORK/static" --disable-shared --enable-static \
        --with-mbedtls="$WORK/static" --without-zlib --without-brotli --without-zstd --without-libpsl \
        --without-libidn2 --without-nghttp2 --without-librtmp --without-libssh2 --disable-ldap --disable-ldaps \
        --disable-rtsp --disable-dict --disable-telnet --disable-tftp --disable-pop3 --disable-imap --disable-smtp \
        --disable-gopher --disable-mqtt --disable-smb --disable-manual --disable-docs \
        --disable-pthreads LDFLAGS="$LDFLAGS -static" LIBS="-lbcrypt -lcrypt32 -lws2_32"
    make -j"$JOBS" -C lib; make -j"$JOBS" -C src
    mkdir -p "$PREFIX/bin"
    cp src/curl.exe "$PREFIX/bin/"
    $HOST-strip "$PREFIX/bin/curl.exe"
}

ONLY=" $* "
echo "$PACKAGES" | while read name ver from; do
    [ -n "$name" ] || continue
    case "$ONLY" in "  ") ;; *" $name "*) ;; *) continue ;; esac
    say "$name $ver ($ARCH)"
    fetch "$name" "$from"
    # el subshell no va en un «||»: así su «set -e» corta en el primer error
    set +e
    ( set -e; cd "$WORK/src/$name"; build_$name ) > "$WORK/$name.log" 2>&1
    st=$?
    set -e
    [ $st -eq 0 ] || { tail -40 "$WORK/$name.log"; die "falló $name (todo en $WORK/$name.log)"; }
    echo "    listo"
done

say "Pila en $PREFIX"
ls "$PREFIX/bin"/*.dll 2>/dev/null | sed 's|.*/|    |'
