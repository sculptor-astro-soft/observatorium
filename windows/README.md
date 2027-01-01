# Sculptor Observatorium para Windows

Las apps de escritorio de Sculptor Astro Soft en **Windows 7 en adelante** (7, 8, 8.1, 10 y 11). Se compila todo
desde Linux, con MinGW-w64: no hace falta una PC con Windows para compilar, solo para probar.

**Estado:** las nueve apps compilan para Windows (`core/sas_compat` y `make windows` en cada una) y se probaron en
Windows 7; hay un instalador de toda la suite.

## Por qué una pila propia

MSYS2, que es lo habitual para GTK en Windows, dejó de dar soporte a Windows 7 en 2023, y las versiones actuales
de GLib piden Windows 8. Por eso `build-deps.sh` compila GTK 2.24.33 (la última de GTK2) con bibliotecas de
2018–2020 que todavía corren en Windows 7. Todo se compila con `_WIN32_WINNT=0x0601`, así el compilador rechaza
cualquier función de Windows 8 o posterior. El resultado no depende de la UCRT: solo de `msvcrt.dll` y de las DLL
clásicas de Windows.

| Biblioteca | Versión |
|---|---|
| GTK | 2.24.33 |
| GLib | 2.56.4 |
| Pango | 1.40.14 |
| Cairo / pixman | 1.16.0 / 0.38.4 |
| gdk-pixbuf | 2.36.11 (PNG con libpng; JPEG, TIFF, GIF y BMP con GDI+ de Windows) |
| ATK | 2.36.0 |
| libpng, zlib, libffi | 1.6.37, 1.2.11, 3.3 |
| gettext (libintl), win-iconv | 0.19.8.1, 0.0.8 |

Las fuentes se bajan del archivo de Ubuntu (son los tarballs de los autores) y se verifican con `SHA256SUMS`;
win-iconv, de GitHub.

## Compilar

En Debian o Ubuntu:

```sh
sudo apt install gcc-mingw-w64-i686 g++-mingw-w64-i686 mingw-w64-tools autoconf automake libtool \
                 gettext autopoint pkg-config zip libglib2.0-dev-bin libgdk-pixbuf2.0-bin bison
pip install meson ninja
sh windows/build-deps.sh          # la pila, en windows/build/i686/root (unos 6 minutos)
sh windows/make-test.sh           # el programa de prueba: windows/build/i686/sas-prueba-win7-i686.zip
sh windows/make-app.sh heliographia   # una app: windows/build/i686/heliographia-win7-i686.zip
sh install.sh --fetch && sh windows/make-suite.sh   # el instalador de la suite (necesita nsis)
```

`make-suite.sh` compila cada app de `apps.txt` (en su ref, de `src/`) con `make-app.sh`, junta todo en una sola
carpeta (las DLL, el tema y curl una sola vez) y arma con NSIS (`installer.nsi`)
`SculptorObservatorium-<versión>-win7-i686-setup.exe`: elegir apps, menú Inicio «Sculptor Observatorium», idiomas
español, inglés, francés y portugués, desinstalador que pregunta aparte por los archivos de las apps y por lo
compartido. La acción `.github/workflows/windows.yml` lo arma con cada cambio solo para comprobar que no se rompe:
no lo publica ni lo guarda. Los instaladores que se distribuyen se venden en el [sitio](https://sculptor-astro.net/).

`make-app.sh` compila la app de `src/<app>` (o de la carpeta que se le pase) con su `make windows` y arma el zip:
`bin\` (la app, `test_core.exe` y las DLL), el tema de Windows, `share\<app>\` (su carpeta `data`), y en
`share\locale\` sus traducciones y las de GTK en los mismos idiomas. `pruebas.cmd` corre las pruebas del
núcleo en Windows. `check-dlls.sh` revisa que nada pida una DLL o una función que Windows 7 no tenga.

`ARCH=x86_64` arma la versión de 64 bits (necesita `gcc-mingw-w64-x86-64`). La de 32 bits anda en todas las
versiones de Windows, también en las de 64.

## Instalador

`make-installer.sh` arma, a partir de la carpeta de `make-app.sh`, un instalador común de Windows (NSIS):

```sh
sudo apt install nsis
sh windows/make-app.sh astrometria ../astrometria
sh windows/make-installer.sh astrometria ../astrometria
# → windows/build/i686/astrometria-0.10-setup-win7-i686.exe
```

- **Dónde instala**: en «Archivos de programa\Sculptor Observatorium\<Nombre>».
- **Accesos**: en la carpeta «Sculptor Observatorium» del menú Inicio, la de la suite; en el escritorio, si se elige.
- **Desinstalar**: la app aparece en «Agregar o quitar programas», con la clave «Sculptor Observatorium <Nombre>».
  Al desinstalar pregunta si borra lo que guarda la app en `%LOCALAPPDATA%\<app>` (por omisión no), y nunca toca
  lo compartido (`%LOCALAPPDATA%\sculptor-astro-soft`). Las carpetas «Sculptor Observatorium» se borran solo si
  quedan vacías.
- **Idiomas del instalador**: español, inglés, francés y portugués. Sirve para 32 y 64 bits (`ARCH=x86_64`).
- **Versión anterior**: si ya estaba instalada, se reemplaza entera, sin dejar DLL viejas.
- **De dónde salen los datos**: el nombre, de la línea `NAME=` del `uninstall.sh` de la app; la versión, de
  `src/version.h`; el ícono, de `art/icon/<app>.ico`. El script es `windows/app-installer.nsi`, el mismo para
  todas las apps. Sigue la convención de los instaladores que ya tienen algunas apps (como
  `tools/windows-installer.nsi` de Mechanica), así el instalador de la suite puede usar las mismas claves sin
  duplicar entradas.

Cada app puede armarlo sola en GitHub Actions con cada cambio en `main` y publicarlo en la release `windows`, con
los nombres fijos `<app>-win7-setup.exe` y `<app>-win7-i686.zip`. Astrometria lo hace así
(`.github/workflows/windows.yml`): baja observatorium, guarda la pila de GTK en caché y corre `make-app.sh` y
`make-installer.sh`.

## El programa de prueba

`sas-prueba.exe` prueba lo que más puede fallar en Windows: la ventana GTK con el tema de Windows, Cairo y Pango
con las fuentes de la familia (Marcellus SC, EB Garamond) cargadas desde la carpeta del programa, textos y nombres
de archivo con tildes y eñes, la carpeta de configuración del usuario, abrir imágenes y un hilo de cálculo. Al
cerrar deja `sas-prueba-informe.txt` con los resultados.

El zip tiene la estructura que van a tener las apps: `bin\` (programas y DLL), `lib\gtk-2.0\` (el motor del tema
de Windows), `etc\gtk-2.0\gtkrc`, `share\themes\`, `share\fonts\` y `share\icons\`. Se descomprime en cualquier
lugar y anda; no instala nada.

## Windows XP

No es un objetivo. El código de las apps sigue siendo compatible con la API de GLib 2.28 (de 2011), así que una
compilación aparte para XP, de 32 bits y sin descargas, sería posible más adelante.
