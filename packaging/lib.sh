# packaging/lib.sh — funciones comunes de los scripts de empaquetado (se lee con «.»).
# Necesita TOP (la raíz del repo de la suite).

APPS_TXT=$TOP/apps.txt
DESC_TXT=$TOP/packaging/descriptions.txt
SUITE_VERSION=$(cat "$TOP/VERSION")

all_apps()  { awk '!/^[ \t]*#/ && NF >= 3 { print $1 }' "$APPS_TXT"; }
app_field() { awk -v a="$1" -v f="$2" '!/^[ \t]*#/ && $1 == a { print $f; exit }' "$APPS_TXT"; }

# resumen y descripción de packaging/descriptions.txt
desc_short() { awk -F' *[|] *' -v a="$1" '!/^#/ && $1 == a { print $2; exit }' "$DESC_TXT"; }
desc_long()  { awk -F' *[|] *' -v a="$1" '!/^#/ && $1 == a { print $3; exit }' "$DESC_TXT"; }

# corta un texto en líneas de hasta $1 caracteres
wrap() {
    awk -v w="$1" '{ n = split($0, t, " "); l = "";
        for (i = 1; i <= n; i++) { if (l != "" && length(l) + 1 + length(t[i]) > w) { print l; l = t[i] }
                                   else l = (l == "" ? t[i] : l " " t[i]) }
        if (l != "") print l }'
}

# La versión de un paquete: la del programa y, si la ref es un commit (todavía sin tag), su
# comienzo, para que dos commits distintos no den el mismo paquete.
#   pkg_version APP deb   0.1-dev + commit  ->  0.1~dev+gd368391
#   pkg_version APP slack 0.1-dev + commit  ->  0.1_dev+gd368391   (sin «-», que separa los campos)
pkg_version() {
    v=$(app_field "$1" 2); r=$(app_field "$1" 3)
    case $2 in deb) v=$(echo "$v" | tr '-' '~') ;; *) v=$(echo "$v" | tr '-' '_') ;; esac
    if echo "$r" | grep -Eq '^[0-9a-f]{40}$'; then v="$v+g$(echo "$r" | cut -c1-7)"; fi
    echo "$v"
}

# Las apps elegidas ($*) en el orden de apps.txt, o todas
chosen_apps() {
    if [ $# -eq 0 ]; then all_apps; return; fi
    for a in "$@"; do all_apps | grep -qx "$a" || { echo "«$a» no está en apps.txt" >&2; return 1; }; done
    for a in $(all_apps); do case " $* " in *" $a "*) echo "$a" ;; esac; done
}

# Un tarball de las fuentes de src/APP con la carpeta de arriba NOMBRE
src_tarball() {   # APP NOMBRE SALIDA.tar.gz
    if [ -d "$TOP/src/$1/.git" ]; then
        git -C "$TOP/src/$1" archive --format=tar --prefix="$2/" "$(app_field "$1" 3)" | gzip -9 > "$3"
    else
        t=$(mktemp -d) && cp -R "$TOP/src/$1" "$t/$2" && (cd "$t" && tar cf - "$2") | gzip -9 > "$3"
        rm -rf "$t"
    fi
}
