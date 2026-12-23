# packaging/lib.sh — funciones comunes de los scripts de empaquetado (se lee con «.»).
# Necesita TOP (la raíz del repo de la suite).

APPS_TXT=$TOP/apps.txt
DESC_TXT=$TOP/packaging/descriptions.txt
SUITE_VERSION=$(cat "$TOP/VERSION")

all_apps()  { awk '!/^[ \t]*#/ && NF >= 3 { print $1 }' "$APPS_TXT"; }
# El nombre anterior de una app que cambió de nombre (vacío si no cambió); ver apps.txt
former_name() { case $1 in astrometria) echo astrographia ;; esac; }
# El paquete de una app: sculptor-<app>, salvo la app Observatorium, porque sculptor-observatorium es el metapaquete
pkg_name() { case $1 in observatorium) echo sculptor-observatorium-app ;; *) echo "sculptor-$1" ;; esac; }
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
#   pkg_version APP   0.1-dev + commit  ->  0.1~dev+gd368391
pkg_version() {
    v=$(app_field "$1" 2 | tr '-' '~'); r=$(app_field "$1" 3)
    if echo "$r" | grep -Eq '^[0-9a-f]{40}$'; then v="$v+g$(echo "$r" | cut -c1-7)"; fi
    echo "$v"
}

# Las apps elegidas ($*) en el orden de apps.txt, o todas
chosen_apps() {
    if [ $# -eq 0 ]; then all_apps; return; fi
    for a in "$@"; do all_apps | grep -qx "$a" || { echo "«$a» no está en apps.txt" >&2; return 1; }; done
    for a in $(all_apps); do case " $* " in *" $a "*) echo "$a" ;; esac; done
}
