; Sculptor Observatorium — instalador para Windows 7 en adelante (NSIS 3, Unicode).
; Lo arma windows/make-suite.sh, que le pasa VERSION, OUTFILE, SIZE_KB, ARCH, SUITEDIR (la carpeta con todo) y los
; tres .nsh generados: los archivos de cada app (FILES_NSH), sus secciones (SECTIONS_NSH) y su borrado
; (UNSECTIONS_NSH).
;
; Instala en «Archivos de programa (x86)\Sculptor Observatorium» (los programas son de 32 bits): bin\ con los .exe
; y las DLL comunes, share\<app>\ con los datos de cada app, share\locale\ con las traducciones.  Carpeta
; «Sculptor Observatorium» en el menú Inicio y el desinstalador en «Programas y características».
;
; Al desinstalar, como en Linux (observatorium/uninstall.sh): pregunta por separado, con «no» por omisión, si borrar
; los archivos que generaron las apps (%LOCALAPPDATA%\<app>: observaciones, registros, configuración) y lo
; compartido por todas (%LOCALAPPDATA%\sculptor-astro-soft: idioma y perfil del observador).  Con /S no borra nada.

Unicode true
SetCompressor /SOLID lzma
RequestExecutionLevel admin
ManifestSupportedOS all

!include "MUI2.nsh"
!include "WinVer.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"

!define SUITE       "Sculptor Observatorium"
!define SUITE_MENU  "Sculptor Observatorium"
!define PUBLISHER   "Sculptor Astro Soft"
!define WEB         "https://sculptor-astro.net/"
!define REGKEY      "Software\Microsoft\Windows\CurrentVersion\Uninstall\SculptorObservatorium"

!include "${FILES_NSH}"

Name "${SUITE} ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES\${SUITE}"
InstallDirRegKey HKLM "${REGKEY}" "InstallLocation"
BrandingText "${PUBLISHER} — ${WEB}"
VIProductVersion "0.0.0.0"
VIAddVersionKey /LANG=0 "ProductName" "${SUITE}"
VIAddVersionKey /LANG=0 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "CompanyName" "${PUBLISHER}"
VIAddVersionKey /LANG=0 "FileDescription" "${SUITE} ${VERSION} — instalador"
VIAddVersionKey /LANG=0 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "LegalCopyright" "GPL v3 o posterior"

!define MUI_ICON   "${SUITEDIR}/sculptor-observatorium.ico"
!define MUI_UNICON "${SUITEDIR}/sculptor-observatorium.ico"
!define MUI_ABORTWARNING
!define MUI_COMPONENTSPAGE_SMALLDESC
!define MUI_FINISHPAGE_LINK "sculptor-astro.net"
!define MUI_FINISHPAGE_LINK_LOCATION "${WEB}"
!define MUI_LANGDLL_ALLLANGUAGES
!define MUI_LANGDLL_REGISTRY_ROOT "HKLM"
!define MUI_LANGDLL_REGISTRY_KEY "${REGKEY}"
!define MUI_LANGDLL_REGISTRY_VALUENAME "InstallerLanguage"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${SUITEDIR}/LICENSE.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "Spanish"
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "French"
!insertmacro MUI_LANGUAGE "PortugueseBR"

LangString MSG_WIN7    ${LANG_SPANISH} "${SUITE} necesita Windows 7 o posterior."
LangString MSG_WIN7    ${LANG_ENGLISH} "${SUITE} needs Windows 7 or later."
LangString MSG_WIN7    ${LANG_FRENCH}  "${SUITE} nécessite Windows 7 ou ultérieur."
LangString MSG_WIN7    ${LANG_PORTUGUESEBR} "${SUITE} precisa do Windows 7 ou posterior."
LangString MSG_DATA    ${LANG_SPANISH} "¿Borrar también los archivos que generaron las apps (observaciones, registros, configuración)?$\r$\n$\r$\nEstán en $LOCALAPPDATA, en una carpeta por app. No se pueden recuperar."
LangString MSG_DATA    ${LANG_ENGLISH} "Also delete the files the apps created (observations, logs, settings)?$\r$\n$\r$\nThey are in $LOCALAPPDATA, one folder per app. They cannot be recovered."
LangString MSG_DATA    ${LANG_FRENCH}  "Supprimer aussi les fichiers créés par les applications (observations, journaux, réglages) ?$\r$\n$\r$\nIls sont dans $LOCALAPPDATA, un dossier par application. Ils ne pourront pas être récupérés."
LangString MSG_DATA    ${LANG_PORTUGUESEBR} "Apagar também os arquivos criados pelos aplicativos (observações, registros, configurações)?$\r$\n$\r$\nEstão em $LOCALAPPDATA, uma pasta por aplicativo. Não podem ser recuperados."
LangString MSG_SHARED  ${LANG_SPANISH} "¿Borrar también lo compartido por todas las apps (el idioma elegido y el perfil del observador)?$\r$\n$\r$\nEstá en $LOCALAPPDATA\sculptor-astro-soft."
LangString MSG_SHARED  ${LANG_ENGLISH} "Also delete what all the apps share (the chosen language and the observer profile)?$\r$\n$\r$\nIt is in $LOCALAPPDATA\sculptor-astro-soft."
LangString MSG_SHARED  ${LANG_FRENCH}  "Supprimer aussi ce que partagent toutes les applications (la langue choisie et le profil de l'observateur) ?$\r$\n$\r$\nC'est dans $LOCALAPPDATA\sculptor-astro-soft."
LangString MSG_SHARED  ${LANG_PORTUGUESEBR} "Apagar também o que todos os aplicativos compartilham (o idioma escolhido e o perfil do observador)?$\r$\n$\r$\nEstá em $LOCALAPPDATA\sculptor-astro-soft."
LangString SEC_COMMON  ${LANG_SPANISH} "Lo común (GTK, temas, fuentes)"
LangString SEC_COMMON  ${LANG_ENGLISH} "Common files (GTK, themes, fonts)"
LangString SEC_COMMON  ${LANG_FRENCH}  "Fichiers communs (GTK, thèmes, polices)"
LangString SEC_COMMON  ${LANG_PORTUGUESEBR} "Arquivos comuns (GTK, temas, fontes)"
LangString LNK_UNINST  ${LANG_SPANISH} "Desinstalar ${SUITE}"
LangString LNK_UNINST  ${LANG_ENGLISH} "Uninstall ${SUITE}"
LangString LNK_UNINST  ${LANG_FRENCH}  "Désinstaller ${SUITE}"
LangString LNK_UNINST  ${LANG_PORTUGUESEBR} "Desinstalar ${SUITE}"

Function .onInit
  ${IfNot} ${AtLeastWin7}
    MessageBox MB_OK|MB_ICONSTOP "$(MSG_WIN7)"
    Abort
  ${EndIf}
  !insertmacro MUI_LANGDLL_DISPLAY
FunctionEnd

Function un.onInit
  !insertmacro MUI_UNGETLANGUAGE
FunctionEnd

Section "-$(SEC_COMMON)" SEC_COMMON
  SectionIn RO
  SetShellVarContext all
  !insertmacro FILES_COMMON
  CreateDirectory "$SMPROGRAMS\${SUITE_MENU}"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  CreateShortCut "$SMPROGRAMS\${SUITE_MENU}\$(LNK_UNINST).lnk" "$INSTDIR\uninstall.exe"
  WriteRegStr   HKLM "${REGKEY}" "DisplayName"     "${SUITE}"
  WriteRegStr   HKLM "${REGKEY}" "DisplayVersion"  "${VERSION}"
  WriteRegStr   HKLM "${REGKEY}" "Publisher"       "${PUBLISHER}"
  WriteRegStr   HKLM "${REGKEY}" "URLInfoAbout"    "${WEB}"
  WriteRegStr   HKLM "${REGKEY}" "DisplayIcon"     "$INSTDIR\sculptor-observatorium.ico"
  WriteRegStr   HKLM "${REGKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr   HKLM "${REGKEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr   HKLM "${REGKEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  WriteRegDWORD HKLM "${REGKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${REGKEY}" "NoRepair" 1
  WriteRegDWORD HKLM "${REGKEY}" "EstimatedSize" ${SIZE_KB}
SectionEnd

!include "${SECTIONS_NSH}"

Section "Uninstall"
  SetShellVarContext all
  !include "${UNSECTIONS_NSH}"
  Delete "$SMPROGRAMS\${SUITE_MENU}\$(LNK_UNINST).lnk"
  RMDir "$SMPROGRAMS\${SUITE_MENU}"
  ; lo común y lo que quede del programa (no hay archivos del usuario en esta carpeta)
  RMDir /r "$INSTDIR\bin"
  RMDir /r "$INSTDIR\lib"
  RMDir /r "$INSTDIR\etc"
  RMDir /r "$INSTDIR\share"
  RMDir /r "$INSTDIR\doc"
  Delete "$INSTDIR\sculptor-observatorium.ico"
  Delete "$INSTDIR\LICENSE.txt"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"

  ; los archivos del usuario: los de quien desinstala, y solo si dice que sí
  SetShellVarContext current
  ${IfNot} ${Silent}
    MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "$(MSG_DATA)" IDNO keep_data
      StrCpy $0 "${APPS}"
      loop:
        ${If} $0 == ""
          Goto data_done
        ${EndIf}
        ; la primera palabra de $0
        StrCpy $1 ""
        StrCpy $2 0
        next_char:
          StrCpy $3 $0 1 $2
          ${If} $3 == " "
          ${OrIf} $3 == ""
            StrCpy $1 $0 $2
            IntOp $2 $2 + 1
            StrCpy $0 $0 "" $2
            Goto have_word
          ${EndIf}
          IntOp $2 $2 + 1
          Goto next_char
        have_word:
        ${If} $1 != ""
          RMDir /r "$LOCALAPPDATA\$1"
        ${EndIf}
        Goto loop
      data_done:
    keep_data:
    MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "$(MSG_SHARED)" IDNO keep_shared
      RMDir /r "$LOCALAPPDATA\sculptor-astro-soft"
    keep_shared:
  ${EndIf}

  DeleteRegKey HKLM "${REGKEY}"
SectionEnd
