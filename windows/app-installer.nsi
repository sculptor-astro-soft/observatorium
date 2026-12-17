; windows/app-installer.nsi — el instalador de una app de la suite para Windows 7 en adelante (NSIS 3).
; Lo arma windows/make-installer.sh a partir de la carpeta que deja make-app.sh; no se usa a mano.
;
; Definiciones que pasa make-installer.sh:
;   APP      astrometria            (programa, carpeta de datos)
;   NAME     Astrometria            (lo que ve el usuario)
;   VERSION  0.10
;   ARCH     i686 o x86_64
;   SRCDIR   la carpeta de make-app.sh (bin\, share\, lib\, etc\…)
;   ICON     el .ico de la app
;   OUTFILE  el instalador
;
; Instala en «Archivos de programa\Sculptor Astro Soft\<NAME>», con acceso en el menú Inicio (y en el
; escritorio si se elige) y en «Agregar o quitar programas». Lo que guarda la app (%LOCALAPPDATA%\<APP>) no lo
; toca: ni al instalar ni al desinstalar.

Unicode true
SetCompressor /SOLID lzma
RequestExecutionLevel admin
ManifestSupportedOS all

!include "MUI2.nsh"
!include "x64.nsh"

Name "${NAME} ${VERSION}"
OutFile "${OUTFILE}"
!if "${ARCH}" == "x86_64"
InstallDir "$PROGRAMFILES64\Sculptor Astro Soft\${NAME}"
!else
InstallDir "$PROGRAMFILES\Sculptor Astro Soft\${NAME}"
!endif
InstallDirRegKey HKLM "Software\Sculptor Astro Soft\${NAME}" "InstallDir"
BrandingText "Sculptor Astro Soft"

VIProductVersion "${VERSION}.0.0"
VIAddVersionKey /LANG=0 "ProductName" "${NAME}"
VIAddVersionKey /LANG=0 "CompanyName" "Sculptor Astro Soft"
VIAddVersionKey /LANG=0 "FileDescription" "${NAME} ${VERSION}"
VIAddVersionKey /LANG=0 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "LegalCopyright" "GPL v3 o posterior"

!define UNINST "Software\Microsoft\Windows\CurrentVersion\Uninstall\SculptorAstroSoft-${APP}"

!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_LANGDLL_ALLLANGUAGES
!define MUI_FINISHPAGE_RUN "$INSTDIR\bin\${APP}.exe"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${SRCDIR}\LICENSE.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

; los idiomas de las apps: español, inglés, francés y portugués
!insertmacro MUI_LANGUAGE "Spanish"
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "French"
!insertmacro MUI_LANGUAGE "PortugueseBR"

LangString SecApp  ${LANG_SPANISH}      "${NAME} (obligatorio)"
LangString SecApp  ${LANG_ENGLISH}      "${NAME} (required)"
LangString SecApp  ${LANG_FRENCH}       "${NAME} (obligatoire)"
LangString SecApp  ${LANG_PORTUGUESEBR} "${NAME} (obrigatório)"
LangString SecDesk ${LANG_SPANISH}      "Acceso en el escritorio"
LangString SecDesk ${LANG_ENGLISH}      "Desktop shortcut"
LangString SecDesk ${LANG_FRENCH}       "Raccourci sur le bureau"
LangString SecDesk ${LANG_PORTUGUESEBR} "Atalho na área de trabalho"
LangString Tests   ${LANG_SPANISH}      "Pruebas de ${NAME}"
LangString Tests   ${LANG_ENGLISH}      "${NAME} tests"
LangString Tests   ${LANG_FRENCH}       "Tests de ${NAME}"
LangString Tests   ${LANG_PORTUGUESEBR} "Testes do ${NAME}"
LangString Uninst  ${LANG_SPANISH}      "Desinstalar ${NAME}"
LangString Uninst  ${LANG_ENGLISH}      "Uninstall ${NAME}"
LangString Uninst  ${LANG_FRENCH}       "Désinstaller ${NAME}"
LangString Uninst  ${LANG_PORTUGUESEBR} "Desinstalar ${NAME}"

Function .onInit
!if "${ARCH}" == "x86_64"
    ${IfNot} ${RunningX64}
        MessageBox MB_ICONSTOP "Este instalador es para Windows de 64 bits. Usá el de 32 bits (i686)."
        Abort
    ${EndIf}
    SetRegView 64
!endif
    !insertmacro MUI_LANGDLL_DISPLAY
FunctionEnd

Function un.onInit
!if "${ARCH}" == "x86_64"
    SetRegView 64
!endif
    !insertmacro MUI_UNGETLANGUAGE
FunctionEnd

Section "!$(SecApp)" SEC_APP
    SectionIn RO
    SetShellVarContext all
    ; una versión anterior: se reemplaza entera (sin restos de DLL viejas)
    RMDir /r "$INSTDIR\bin"
    RMDir /r "$INSTDIR\lib"
    RMDir /r "$INSTDIR\share"
    RMDir /r "$INSTDIR\etc"
    SetOutPath "$INSTDIR"
    File /r /x "LEEME.txt" "${SRCDIR}\*.*"

    CreateDirectory "$SMPROGRAMS\Sculptor Astro Soft"
    SetOutPath "$INSTDIR\bin"
    CreateShortcut "$SMPROGRAMS\Sculptor Astro Soft\${NAME}.lnk" "$INSTDIR\bin\${APP}.exe" "" "$INSTDIR\bin\${APP}.exe" 0
    CreateShortcut "$SMPROGRAMS\Sculptor Astro Soft\$(Tests).lnk" "$INSTDIR\pruebas.cmd"

    WriteUninstaller "$INSTDIR\uninstall.exe"
    WriteRegStr HKLM "Software\Sculptor Astro Soft\${NAME}" "InstallDir" "$INSTDIR"
    WriteRegStr HKLM "${UNINST}" "DisplayName" "${NAME} ${VERSION}"
    WriteRegStr HKLM "${UNINST}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKLM "${UNINST}" "Publisher" "Sculptor Astro Soft"
    WriteRegStr HKLM "${UNINST}" "URLInfoAbout" "https://sculptor-astro.net"
    WriteRegStr HKLM "${UNINST}" "DisplayIcon" "$INSTDIR\bin\${APP}.exe"
    WriteRegStr HKLM "${UNINST}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKLM "${UNINST}" "UninstallString" '"$INSTDIR\uninstall.exe"'
    WriteRegDWORD HKLM "${UNINST}" "NoModify" 1
    WriteRegDWORD HKLM "${UNINST}" "NoRepair" 1
    SectionGetSize ${SEC_APP} $0
    WriteRegDWORD HKLM "${UNINST}" "EstimatedSize" $0
SectionEnd

Section /o "$(SecDesk)" SEC_DESK
    SetShellVarContext all
    SetOutPath "$INSTDIR\bin"
    CreateShortcut "$DESKTOP\${NAME}.lnk" "$INSTDIR\bin\${APP}.exe" "" "$INSTDIR\bin\${APP}.exe" 0
SectionEnd

Section "Uninstall"
    SetShellVarContext all
    Delete "$SMPROGRAMS\Sculptor Astro Soft\${NAME}.lnk"
    Delete "$SMPROGRAMS\Sculptor Astro Soft\$(Tests).lnk"
    RMDir "$SMPROGRAMS\Sculptor Astro Soft"
    Delete "$DESKTOP\${NAME}.lnk"
    RMDir /r "$INSTDIR\bin"
    RMDir /r "$INSTDIR\lib"
    RMDir /r "$INSTDIR\share"
    RMDir /r "$INSTDIR\etc"
    RMDir /r "$INSTDIR\tests"
    Delete "$INSTDIR\*.txt"
    Delete "$INSTDIR\pruebas.cmd"
    Delete "$INSTDIR\uninstall.exe"
    RMDir "$INSTDIR"
    RMDir "$INSTDIR\.."
    DeleteRegKey HKLM "${UNINST}"
    DeleteRegKey HKLM "Software\Sculptor Astro Soft\${NAME}"
    DeleteRegKey /ifempty HKLM "Software\Sculptor Astro Soft"
SectionEnd
