# SPDX-FileCopyrightText: 2026 minelogy-dev
# SPDX-License-Identifier: MIT

Unicode true
!include "FileFunc.nsh"

Name "SSH Desk"
Icon "..\assets\desk.ico"
RequestExecutionLevel user
SetCompressor /SOLID lzma
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "SSH Desk"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "FileDescription" "SSH Desk (${ARCH})"
VIAddVersionKey "LegalCopyright" "SSH Desk contributors"

!ifdef PORTABLE
OutFile "..\packages\SSH-Desk-${VERSION}-windows-${ARCH}-portable.exe"
SilentInstall silent
AutoCloseWindow true
Section
    InitPluginsDir
    SetOutPath "$PLUGINSDIR"
    File /r "..\dist\*"
    ${GetParameters} $0
    ClearErrors
    StrCmp $0 "--version" 0 launch
    ExecWait '"$PLUGINSDIR\SshDesk.exe" --version' $1
    Goto done
  launch:
    ExecWait '"$PLUGINSDIR\SshDesk.exe"' $1
  done:
    IfErrors 0 +2
    StrCpy $1 1
    SetOutPath "$TEMP"
    SetErrorLevel $1
SectionEnd
!else
!include "MUI2.nsh"
!define ARP "Software\Microsoft\Windows\CurrentVersion\Uninstall\SSHDesk"
OutFile "..\packages\SSH-Desk-${VERSION}-windows-${ARCH}-setup.exe"
InstallDir "$LOCALAPPDATA\Programs\SSH Desk"
InstallDirRegKey HKCU "${ARP}" "InstallLocation"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "SimpChinese"

Section
    SetShellVarContext current
    SetOutPath "$INSTDIR"
    File /r "..\dist\*"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    CreateShortcut "$SMPROGRAMS\SSH Desk.lnk" "$INSTDIR\SshDesk.exe"
    WriteRegStr HKCU "${ARP}" "DisplayName" "SSH Desk (${ARCH})"
    WriteRegStr HKCU "${ARP}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "${ARP}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${ARP}" "DisplayIcon" "$INSTDIR\SshDesk.exe"
    WriteRegStr HKCU "${ARP}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegDWORD HKCU "${ARP}" "NoModify" 1
    WriteRegDWORD HKCU "${ARP}" "NoRepair" 1
SectionEnd

Section "Uninstall"
    SetShellVarContext current
    Delete "$SMPROGRAMS\SSH Desk.lnk"
    DeleteRegKey HKCU "${ARP}"
    !include "..\build\remove-files.nsh"
    RMDir "$INSTDIR\platforms"
    RMDir "$INSTDIR\translations"
    RMDir "$INSTDIR\licenses"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
SectionEnd
!endif
