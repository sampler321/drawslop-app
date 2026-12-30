; The installer of Drawslop for Windows. native/win/release.sh calls it with
;   NAME (Drawslop, or Drawslop-test for trying it beside the real one), VERSION, FILES (the folder with the program), OUT (the file to write), ICON, EXT (.slop)
; For one user, without administrator. Drawings and brushes in Documents\NAME are never touched, by nothing in here.
Unicode true
SetCompressor /SOLID lzma
!include MUI2.nsh
!include LogicLib.nsh
!include WinVer.nsh
!include x64.nsh
!include FileFunc.nsh
!include Sections.nsh
Name "${NAME}"
OutFile "${OUT}"
InstallDir "$LOCALAPPDATA\Programs\${NAME}"
RequestExecutionLevel user
ManifestDPIAware true
BrandingText "${NAME} ${VERSION}"
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${NAME}"
!define KIND "${NAME}.Drawing"
!define TYPES "Software\Classes"
!define KEEP "Your drawings and brushes are in Documents\${NAME}. They stay where they are."
VIProductVersion "${VERSION}.0"
VIFileVersion "${VERSION}.0"
VIAddVersionKey ProductName "${NAME}"
VIAddVersionKey FileDescription "${NAME} Setup"
VIAddVersionKey FileVersion "${VERSION}"
VIAddVersionKey ProductVersion "${VERSION}"
VIAddVersionKey LegalCopyright "${NAME}"
!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_COMPONENTSPAGE_NODESC
!define MUI_COMPONENTSPAGE_TEXT_TOP "${NAME} is installed for you alone. ${KEEP}"
!define MUI_FINISHPAGE_RUN "$INSTDIR\${NAME}.exe"
!define MUI_UNCONFIRMPAGE_TEXT_TOP "${NAME} will be removed. ${KEEP}"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE English

; Asks to close a program that is running, and waits for it. It is never ended from here: there may be work in it that is not saved.
!macro CLOSED un
Function ${un}Closed
 StrCpy $3 0
 again:
 ${IfNot} ${FileExists} "$INSTDIR\${NAME}.exe"
  Return
 ${EndIf}
 ClearErrors
 FileOpen $0 "$INSTDIR\${NAME}.exe" a
 ${IfNot} ${Errors}
  FileClose $0
  Return
 ${EndIf}
 ; Started by the program itself, see native/win/update.h: that closes in a moment, after it has saved.
 ${GetParameters} $1
 ClearErrors
 ${GetOptions} $1 "/UPDATE" $2
 ${IfNot} ${Errors}
 ${AndIf} $3 < 240
  IntOp $3 $3 + 1
  Sleep 250
  Goto again
 ${EndIf}
 MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "${NAME} is still open.$\r$\n$\r$\nSave your drawing and close ${NAME}, then choose Retry." /SD IDCANCEL IDRETRY again
 SetErrorLevel 2
 Quit
FunctionEnd
!macroend
!insertmacro CLOSED ""
!insertmacro CLOSED "un."

Section "${NAME}" Program
 SectionIn RO
 Call Closed
 SetOutPath "$INSTDIR"
 SetOverwrite on
 ClearErrors
 File "/oname=${NAME}.exe" "${FILES}\${NAME}.exe"
 ${If} ${Errors}
  MessageBox MB_ICONSTOP "The program could not be written to $INSTDIR." /SD IDOK
  SetErrorLevel 3
  Quit
 ${EndIf}
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 CreateShortcut "$SMPROGRAMS\${NAME}.lnk" "$INSTDIR\${NAME}.exe"
 WriteRegStr HKCU "${KEY}" DisplayName "${NAME}"
 WriteRegStr HKCU "${KEY}" DisplayVersion "${VERSION}"
 WriteRegStr HKCU "${KEY}" Publisher "${NAME}"
 WriteRegStr HKCU "${KEY}" DisplayIcon "$INSTDIR\${NAME}.exe"
 WriteRegStr HKCU "${KEY}" InstallLocation "$INSTDIR"
 WriteRegStr HKCU "${KEY}" UninstallString '"$INSTDIR\Uninstall.exe"'
 WriteRegStr HKCU "${KEY}" QuietUninstallString '"$INSTDIR\Uninstall.exe" /S'
 WriteRegDWORD HKCU "${KEY}" NoModify 1
 WriteRegDWORD HKCU "${KEY}" NoRepair 1
 ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
 WriteRegDWORD HKCU "${KEY}" EstimatedSize $0
 ; Drawings open with it. What they opened with before is remembered, for the uninstaller.
 ReadRegStr $0 HKCU "${TYPES}\${EXT}" ""
 ${If} $0 != "${KIND}"
  WriteRegStr HKCU "${KEY}" Before "$0"
  WriteRegStr HKCU "${TYPES}\${EXT}" "" "${KIND}"
 ${EndIf}
 WriteRegStr HKCU "${TYPES}\${KIND}" "" "${NAME} drawing"
 WriteRegStr HKCU "${TYPES}\${KIND}\DefaultIcon" "" '"$INSTDIR\${NAME}.exe",0'
 WriteRegStr HKCU "${TYPES}\${KIND}\shell\open\command" "" '"$INSTDIR\${NAME}.exe" "%1"'
 System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd
Section "Shortcut on the desktop" Desktop
 CreateShortcut "$DESKTOP\${NAME}.lnk" "$INSTDIR\${NAME}.exe"
SectionEnd
; Runs in place of the one above when that was switched off.
Section "-No shortcut"
 ${IfNot} ${SectionIsSelected} ${Desktop}
  Delete "$DESKTOP\${NAME}.lnk"
 ${EndIf}
SectionEnd

Function .onInit
 ${IfNot} ${RunningX64}
 ${OrIfNot} ${AtLeastWin10}
  MessageBox MB_ICONSTOP "${NAME} needs Windows 10 or 11, 64-bit." /SD IDOK
  SetErrorLevel 4
  Quit
 ${EndIf}
 ; An update keeps the choice that was made. /NODESKTOP makes it for a silent one.
 ReadRegStr $0 HKCU "${KEY}" InstallLocation
 ${If} $0 != ""
 ${AndIfNot} ${FileExists} "$DESKTOP\${NAME}.lnk"
  !insertmacro UnselectSection ${Desktop}
 ${EndIf}
 ${GetParameters} $1
 ClearErrors
 ${GetOptions} $1 "/NODESKTOP" $2
 ${IfNot} ${Errors}
  !insertmacro UnselectSection ${Desktop}
 ${EndIf}
FunctionEnd

; After an update the program is there again, by itself.
Function .onInstSuccess
 ${GetParameters} $1
 ClearErrors
 ${GetOptions} $1 "/UPDATE" $2
 ${IfNot} ${Errors}
  Exec '"$INSTDIR\${NAME}.exe"'
 ${EndIf}
FunctionEnd

; Only what the installer and the program put beside the program goes, by name. Never a folder with everything in it.
Section "Uninstall"
 Call un.Closed
 Delete "$INSTDIR\${NAME}.exe"
 Delete "$INSTDIR\${NAME}.exe.log"
 Delete "$INSTDIR\Uninstall.exe"
 RMDir "$INSTDIR"
 ; What it keeps to see that it was closed unexpectedly (win/crash.h). The notes themselves stay with the drawings.
 Delete "$LOCALAPPDATA\${NAME}\blackbox*"
 Delete "$LOCALAPPDATA\${NAME}\window.txt"
 RMDir "$LOCALAPPDATA\${NAME}"
 Delete "$SMPROGRAMS\${NAME}.lnk"
 Delete "$DESKTOP\${NAME}.lnk"
 ReadRegStr $0 HKCU "${TYPES}\${EXT}" ""
 ${If} $0 == "${KIND}"
  ReadRegStr $1 HKCU "${KEY}" Before
  ${If} $1 == ""
   DeleteRegValue HKCU "${TYPES}\${EXT}" ""
   DeleteRegKey /ifempty HKCU "${TYPES}\${EXT}"
  ${Else}
   WriteRegStr HKCU "${TYPES}\${EXT}" "" "$1"
  ${EndIf}
 ${EndIf}
 DeleteRegKey HKCU "${TYPES}\${KIND}"
 DeleteRegKey HKCU "${KEY}"
 System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd
