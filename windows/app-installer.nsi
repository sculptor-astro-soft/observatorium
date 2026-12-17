; windows/app-installer.nsi — el instalador para Windows de una app de Sculptor Observatorium (NSIS 3).
; Lo arma windows/make-installer.sh a partir de la carpeta que deja make-app.sh; no se usa a mano.
; Sigue la convención de los instaladores de las apps (la misma que tools/windows-installer.nsi de Mechanica),
; así el instalador de la suite usa las mismas claves y no duplica entradas:
;
; - Instala en «Archivos de programa\Sculptor Observatorium\<Nombre>»; en el menú Inicio, la carpeta
;   «Sculptor Observatorium» (la de la suite) con el acceso a la app; acceso en el escritorio a elección.
; - Desinstalador en «Agregar o quitar programas» (clave «Sculptor Observatorium <Nombre>», nombre sin prefijo).
;   Borra solo lo instalado y después pregunta si se borran también los archivos de la app
;   (%LOCALAPPDATA%\<app>); por omisión se conservan. Nunca toca lo que comparten todas las apps
;   (%LOCALAPPDATA%\sculptor-astro-soft): eso es para el desinstalador de la suite.
; - Windows 7 en adelante, 32 o 64 bits. Español, inglés, francés y portugués.
;
; Definiciones que pasa make-installer.sh: APP (astrometria), NAME (Astrometria), VERSION (0.10), ARCH (i686 o
; x86_64), SRC (la carpeta de make-app.sh), ICON (el .ico de la app) y OUT (el instalador).
; Copyright (C) 2026 Santiago Roland, Sculptor Astro Soft. GPL v3 o posterior.

Unicode true
SetCompressor /SOLID lzma
ManifestSupportedOS all
!include MUI2.nsh
!include LogicLib.nsh
!include x64.nsh

!ifndef APP | NAME | VERSION | ARCH | SRC | ICON | OUT
  !error "Faltan -DAPP, -DNAME, -DVERSION, -DARCH, -DSRC, -DICON u -DOUT"
!endif
!define SUITE "Sculptor Observatorium"
!define PUBLISHER "Sculptor Astro Soft"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${SUITE} ${NAME}"

Name "${NAME}"
Caption "${NAME} ${VERSION} — ${SUITE}"
OutFile "${OUT}"
!if "${ARCH}" == "x86_64"
InstallDir "$PROGRAMFILES64\${SUITE}\${NAME}"
!else
InstallDir "$PROGRAMFILES\${SUITE}\${NAME}"
!endif
InstallDirRegKey HKLM "${UNINST_KEY}" "InstallLocation"
RequestExecutionLevel admin
BrandingText "${PUBLISHER}"

!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_LANGDLL_ALLLANGUAGES

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${SRC}\LICENSE.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "Spanish"
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "French"
!insertmacro MUI_LANGUAGE "Portuguese"
!insertmacro MUI_RESERVEFILE_LANGDLL

LangString SecApp ${LANG_SPANISH} "${NAME}"
LangString SecApp ${LANG_ENGLISH} "${NAME}"
LangString SecApp ${LANG_FRENCH} "${NAME}"
LangString SecApp ${LANG_PORTUGUESE} "${NAME}"
LangString SecDesktop ${LANG_SPANISH} "Acceso en el escritorio"
LangString SecDesktop ${LANG_ENGLISH} "Desktop shortcut"
LangString SecDesktop ${LANG_FRENCH} "Raccourci sur le bureau"
LangString SecDesktop ${LANG_PORTUGUESE} "Atalho na área de trabalho"
LangString AskData ${LANG_SPANISH} "¿Borrar también tus archivos de ${NAME} (preferencias y datos)?$\r$\n$\r$\n$LOCALAPPDATA\${APP}$\r$\n$\r$\nSi no, quedan para cuando lo vuelvas a instalar."
LangString AskData ${LANG_ENGLISH} "Also delete your ${NAME} files (preferences and data)?$\r$\n$\r$\n$LOCALAPPDATA\${APP}$\r$\n$\r$\nIf not, they stay for when you install it again."
LangString AskData ${LANG_FRENCH} "Supprimer aussi vos fichiers de ${NAME} (préférences et données) ?$\r$\n$\r$\n$LOCALAPPDATA\${APP}$\r$\n$\r$\nSinon, ils restent pour une prochaine installation."
LangString AskData ${LANG_PORTUGUESE} "Apagar também os seus arquivos do ${NAME} (preferências e dados)?$\r$\n$\r$\n$LOCALAPPDATA\${APP}$\r$\n$\r$\nSe não, ficam para quando o instalar de novo."
LangString Need64 ${LANG_SPANISH} "Este instalador es para Windows de 64 bits; usá el de 32 bits (i686)."
LangString Need64 ${LANG_ENGLISH} "This installer is for 64-bit Windows; use the 32-bit one (i686)."
LangString Need64 ${LANG_FRENCH} "Cet installateur est pour Windows 64 bits ; utilisez celui de 32 bits (i686)."
LangString Need64 ${LANG_PORTUGUESE} "Este instalador é para Windows de 64 bits; use o de 32 bits (i686)."

VIProductVersion "0.0.0.0"
VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductName" "${NAME}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "CompanyName" "${PUBLISHER}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileDescription" "${NAME} ${VERSION} (${SUITE})"
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "LegalCopyright" "© 2026 Santiago Roland, ${PUBLISHER}. GPL v3"

Function .onInit
  !insertmacro MUI_LANGDLL_DISPLAY
!if "${ARCH}" == "x86_64"
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "$(Need64)"
    Abort
  ${EndIf}
  SetRegView 64
!endif
FunctionEnd

Function un.onInit
!if "${ARCH}" == "x86_64"
  SetRegView 64
!endif
  !insertmacro MUI_UNGETLANGUAGE
FunctionEnd

Section "!$(SecApp)" SEC_APP
  SectionIn RO
  ; una versión anterior: se borra lo que instaló (solo estas carpetas, nunca la carpeta entera, por si se eligió
  ; una carpeta con otras cosas)
  RMDir /r "$INSTDIR\bin"
  RMDir /r "$INSTDIR\lib"
  RMDir /r "$INSTDIR\etc"
  RMDir /r "$INSTDIR\share"
  SetOutPath "$INSTDIR"
  ; LEEME.txt es el del zip portable («no instala nada»): no va
  File /r /x "LEEME.txt" "${SRC}\*.*"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  ; menú Inicio, para todos los usuarios, en la carpeta de la suite
  SetShellVarContext all
  CreateDirectory "$SMPROGRAMS\${SUITE}"
  SetOutPath "$INSTDIR\bin"
  CreateShortcut "$SMPROGRAMS\${SUITE}\${NAME}.lnk" "$INSTDIR\bin\${APP}.exe" "" "$INSTDIR\bin\${APP}.exe" 0
  ; «Agregar o quitar programas»
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "${NAME}"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKLM "${UNINST_KEY}" "URLInfoAbout" "https://sculptor-astro.net/escritorio/${APP}.html"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\bin\${APP}.exe"
  WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
SectionEnd

Section "$(SecDesktop)" SEC_DESKTOP
  SetShellVarContext all
  SetOutPath "$INSTDIR\bin"
  CreateShortcut "$DESKTOP\${NAME}.lnk" "$INSTDIR\bin\${APP}.exe" "" "$INSTDIR\bin\${APP}.exe" 0
SectionEnd

Section "Uninstall"
  SetShellVarContext all
  Delete "$SMPROGRAMS\${SUITE}\${NAME}.lnk"
  RMDir "$SMPROGRAMS\${SUITE}"          ; solo si quedó vacía: las otras apps de la suite siguen ahí
  Delete "$DESKTOP\${NAME}.lnk"
  RMDir /r "$INSTDIR\bin"
  RMDir /r "$INSTDIR\lib"
  RMDir /r "$INSTDIR\etc"
  RMDir /r "$INSTDIR\share"
  RMDir /r "$INSTDIR\tests"
  Delete "$INSTDIR\pruebas.cmd"
  Delete "$INSTDIR\LICENSE.txt"
  Delete "$INSTDIR\README.md.txt"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  RMDir "$INSTDIR\.."                  ; «Sculptor Observatorium», si no queda ninguna app
  DeleteRegKey HKLM "${UNINST_KEY}"
  ; los archivos del usuario que lo desinstala (no los de la suite)
  SetShellVarContext current
  ${If} ${FileExists} "$LOCALAPPDATA\${APP}\*.*"
    MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "$(AskData)" /SD IDNO IDNO keep
    RMDir /r "$LOCALAPPDATA\${APP}"
    keep:
  ${EndIf}
SectionEnd
