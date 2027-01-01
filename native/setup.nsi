Unicode true

!include "LogicLib.nsh"
!include "FileFunc.nsh"
Name "API Bench"
Caption "API Bench Setup"
BrandingText "API Bench   /   Windows x64"
OutFile "..\dist\API Bench Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\API Bench"
RequestExecutionLevel user
SetCompressor /SOLID lzma
Icon "assets\api-bench.ico"
UninstallIcon "assets\api-bench.ico"
ManifestDPIAware true
!define RegistryKey "Software\Microsoft\Windows\CurrentVersion\Uninstall\APIBench"
Var AddShortcut
UninstPage uninstConfirm
UninstPage instfiles

Function .onInit
    ReadRegDWORD $AddShortcut HKCU "${RegistryKey}" "DesktopShortcut"
    IfErrors 0 +2
    StrCpy $AddShortcut 0
    IfSilent silentInstall
    SetSilent silent
    InitPluginsDir
    SetOutPath "$PLUGINSDIR"
    File "..\dist\package\API Bench.exe"
    File "..\dist\package\vcruntime140.dll"
    File "assets\BricolageGrotesque.ttf"
    ClearErrors
    ExecWait '"$PLUGINSDIR\API Bench.exe" --setup "$INSTDIR" $AddShortcut "$EXEPATH"' $0
    IfErrors failed
    ${If} $0 == 22
        Exec '"$INSTDIR\API Bench.exe"'
    ${ElseIf} $0 != 0
        Goto failed
    ${EndIf}
    ; The visible app already ran the silent section, or the user cancelled.
    SetErrorLevel 0
    Quit
failed:
    MessageBox MB_OK|MB_ICONSTOP "Unable to open API Bench setup. Check Direct3D 12 support and try again." /SD IDOK
    Abort
silentInstall:
    ${GetParameters} $0
    ${GetOptions} $0 "/DESKTOP=" $1
    ${If} $1 == "0"
        StrCpy $AddShortcut 0
    ${ElseIf} $1 == "1"
        StrCpy $AddShortcut 1
    ${EndIf}
    ClearErrors
FunctionEnd

Function .onInstFailed
    SetErrorLevel 1
FunctionEnd

Section
    SetOutPath "$INSTDIR"
    File "..\dist\package\API Bench.exe"
    File "..\dist\package\vcruntime140.dll"
    File "assets\BricolageGrotesque.ttf"
    File "assets\api-bench.ico"
    File "assets\OFL.txt"
    File "assets\Blood-LICENSE.txt"
    File "assets\UNICODE-LICENSE.txt"
    File "assets\THIRD-PARTY-NOTICES.md"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    CreateShortcut "$SMPROGRAMS\API Bench.lnk" "$INSTDIR\API Bench.exe" "" "$INSTDIR\api-bench.ico"
    ReadRegDWORD $0 HKCU "${RegistryKey}" "DesktopShortcut"
    ${If} $AddShortcut == 1
        CreateShortcut "$DESKTOP\API Bench.lnk" "$INSTDIR\API Bench.exe" "" "$INSTDIR\api-bench.ico"
    ${ElseIf} $0 == 1
        Delete "$DESKTOP\API Bench.lnk"
    ${EndIf}
    WriteRegDWORD HKCU "${RegistryKey}" "DesktopShortcut" $AddShortcut
    WriteRegStr HKCU "${RegistryKey}" "DisplayName" "API Bench"
    WriteRegStr HKCU "${RegistryKey}" "DisplayVersion" "1.1.0"
    WriteRegStr HKCU "${RegistryKey}" "DisplayIcon" "$INSTDIR\api-bench.ico"
    WriteRegStr HKCU "${RegistryKey}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegDWORD HKCU "${RegistryKey}" "NoModify" 1
    WriteRegDWORD HKCU "${RegistryKey}" "NoRepair" 1
SectionEnd

Section "Uninstall"
    Delete "$SMPROGRAMS\API Bench.lnk"
    ReadRegDWORD $0 HKCU "${RegistryKey}" "DesktopShortcut"
    ${If} $0 == 1
        Delete "$DESKTOP\API Bench.lnk"
    ${EndIf}
    DeleteRegValue HKCU "Software\API Bench" "Light"
    DeleteRegValue HKCU "Software\API Bench" "MonitorV1"
    DeleteRegKey /ifempty HKCU "Software\API Bench"
    Delete "$INSTDIR\API Bench.exe"
    Delete "$INSTDIR\vcruntime140.dll"
    Delete "$INSTDIR\BricolageGrotesque.ttf"
    Delete "$INSTDIR\api-bench.ico"
    Delete "$INSTDIR\OFL.txt"
    Delete "$INSTDIR\Blood-LICENSE.txt"
    Delete "$INSTDIR\UNICODE-LICENSE.txt"
    Delete "$INSTDIR\THIRD-PARTY-NOTICES.md"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
    DeleteRegKey HKCU "${RegistryKey}"
SectionEnd
