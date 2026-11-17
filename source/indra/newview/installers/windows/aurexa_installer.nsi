; Aelo Viewer per-user installer. SPDX-License-Identifier: LGPL-2.1-only
Unicode true
RequestExecutionLevel user
SetCompressor /SOLID lzma
CRCCheck force
Name "Aelo Viewer"
OutFile "%%INSTALLER%%"
InstallDir "$LOCALAPPDATA\Programs\Aelo Viewer"
InstallDirRegKey HKCU "Software\AurexaViewer" "InstallDir"
Icon "aurexa.ico"
UninstallIcon "aurexa.ico"
VIProductVersion "%%NUMERIC_VERSION%%"
VIAddVersionKey /LANG=1033 "ProductName" "Aelo Viewer"
VIAddVersionKey /LANG=1033 "FileDescription" "Aelo Viewer Setup"
VIAddVersionKey /LANG=1033 "FileVersion" "%%VERSION%%"
VIAddVersionKey /LANG=1033 "LegalCopyright" "Aelo contributors; upstream licenses included"
!include "MUI2.nsh"
!include "x64.nsh"
!define MUI_ICON "aurexa.ico"
!define MUI_UNICON "aurexa.ico"
!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_WELCOME
!define MUI_LICENSEPAGE_TEXT_TOP "Read the alpha release information before installing."
!define MUI_LICENSEPAGE_BUTTON "Next >"
!insertmacro MUI_PAGE_LICENSE "Aurexa-release.txt"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function .onInit
  SetShellVarContext current
  ${IfNot} ${RunningX64}
    MessageBox MB_OK|MB_ICONSTOP "Aelo Viewer requires 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
FunctionEnd

Section "Aelo Viewer" SEC_MAIN
  SetShellVarContext current
  SetRegView 64
  SetOverwrite on
  ClearErrors
  ; Exact payload produced by viewer_manifest.py; no build caches or profiles.
%%INSTALL_FILES%%
  IfErrors install_failed
  DetailPrint "Checking installed Aelo files..."
%%VERIFY_FILES%%
  ClearErrors
  SetOutPath "$INSTDIR"
  WriteUninstaller "$INSTDIR\Uninstall-Aurexa.exe"
  Delete "$DESKTOP\Aurexa Viewer.lnk"
  Delete "$SMPROGRAMS\Aurexa Viewer\Aurexa Viewer.lnk"
  RMDir "$SMPROGRAMS\Aurexa Viewer"
  CreateDirectory "$SMPROGRAMS\Aelo Viewer"
  CreateShortcut "$SMPROGRAMS\Aelo Viewer\Aelo Viewer.lnk" "$INSTDIR\AeloViewer.exe" '--channel "Aelo Viewer" --settings settings_aurexa_alpha.xml' "$INSTDIR\aurexa.ico"
  CreateShortcut "$DESKTOP\Aelo Viewer.lnk" "$INSTDIR\AeloViewer.exe" '--channel "Aelo Viewer" --settings settings_aurexa_alpha.xml' "$INSTDIR\aurexa.ico"
  WriteRegStr HKCU "Software\AurexaViewer" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\AurexaViewer" "DisplayName" "Aelo Viewer"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\AurexaViewer" "DisplayVersion" "%%VERSION%%"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\AurexaViewer" "DisplayIcon" "$INSTDIR\aurexa.ico"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\AurexaViewer" "UninstallString" '"$INSTDIR\Uninstall-Aurexa.exe"'
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\AurexaViewer" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\AurexaViewer" "NoRepair" 1
  IfErrors install_failed
  Goto install_done
install_failed:
  MessageBox MB_OK|MB_ICONSTOP "Some Aelo files are missing, incomplete or could not be installed. Close Aelo Viewer, check folder permissions, and run this Setup again. Installation has not completed."
  Abort
install_done:
SectionEnd

Section "Uninstall"
  SetShellVarContext current
  SetRegView 64
  ClearErrors
%%DELETE_FILES%%
  Delete "$DESKTOP\Aelo Viewer.lnk"
  Delete "$SMPROGRAMS\Aelo Viewer\Aelo Viewer.lnk"
  RMDir "$SMPROGRAMS\Aelo Viewer"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\AurexaViewer"
  DeleteRegKey HKCU "Software\AurexaViewer"
  Delete "$INSTDIR\Uninstall-Aurexa.exe"
  ; Non-recursive: never erase user-created files, settings, or another viewer.
  RMDir "$INSTDIR"
  Goto uninstall_done
uninstall_failed:
  MessageBox MB_OK|MB_ICONSTOP "Some Aelo files could not be removed. Close Aelo Viewer and run Uninstall again."
  Abort
uninstall_done:
SectionEnd
