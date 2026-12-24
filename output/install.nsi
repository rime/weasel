; weasel installation script
!include FileFunc.nsh
!include LogicLib.nsh
!include MUI2.nsh
!include x64.nsh
!include winVer.nsh

Unicode true

Var PreviousRoot
Var InstallBase
Var Deployed
Var WasRunning
Var Switching
Var RestoreFailed
Var SavedRegistration
Var SetupOption

;--------------------------------
; General

!ifndef WEASEL_VERSION
!define WEASEL_VERSION 0.1.0
!endif

!ifndef WEASEL_BUILD
!define WEASEL_BUILD 0
!endif

!define WEASEL_ROOT $INSTDIR\weasel-${WEASEL_VERSION}
!define REG_UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Weasel"

; The name of the installer
Name "小狼毫 ${WEASEL_VERSION}"

; The file to write
OutFile "archives\weasel-${PRODUCT_VERSION}-installer.exe"

VIProductVersion "${WEASEL_VERSION}.${WEASEL_BUILD}"
VIAddVersionKey /LANG=2052 "ProductName" "小狼毫"
VIAddVersionKey /LANG=2052 "Comments" "Powered by RIME | 中州韻輸入法引擎"
VIAddVersionKey /LANG=2052 "CompanyName" "式恕堂"
VIAddVersionKey /LANG=2052 "LegalCopyright" "Copyleft RIME Developers"
VIAddVersionKey /LANG=2052 "FileDescription" "小狼毫輸入法"
VIAddVersionKey /LANG=2052 "FileVersion" "${WEASEL_VERSION}"

!define MUI_ICON ..\resource\weasel.ico
SetCompressor /SOLID lzma


; Request application privileges for Windows Vista
RequestExecutionLevel admin

;--------------------------------

; Pages

!insertmacro MUI_PAGE_LICENSE "LICENSE.txt"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH

;--------------------------------

; Languages

!insertmacro MUI_LANGUAGE "TradChinese"
LangString DISPLAYNAME ${LANG_TRADCHINESE} "小狼毫輸入法"
LangString LNKFORMANUAL ${LANG_TRADCHINESE} "【小狼毫】說明書"
LangString LNKFORSETTING ${LANG_TRADCHINESE} "【小狼毫】輸入法設定"
LangString LNKFORDICT ${LANG_TRADCHINESE} "【小狼毫】用戶詞典管理"
LangString LNKFORSYNC ${LANG_TRADCHINESE} "【小狼毫】用戶資料同步"
LangString LNKFORDEPLOY ${LANG_TRADCHINESE} "【小狼毫】重新部署"
LangString LNKFORSERVER ${LANG_TRADCHINESE} "小狼毫算法服務"
LangString LNKFORUSERFOLDER ${LANG_TRADCHINESE} "【小狼毫】用戶文件夾"
LangString LNKFORAPPFOLDER ${LANG_TRADCHINESE} "【小狼毫】程序文件夾"
LangString LNKFORUPDATER ${LANG_TRADCHINESE} "【小狼毫】檢查新版本"
LangString LNKFORSETUP ${LANG_TRADCHINESE} "【小狼毫】安裝選項"
LangString LNKFORUNINSTALL ${LANG_TRADCHINESE} "卸載小狼毫"
LangString CONFIRMATION ${LANG_TRADCHINESE} "要更新現有的小狼毫安裝嗎？"
LangString RECOVERYFAILED ${LANG_TRADCHINESE} "更新失敗，無法確認舊版已完整還原。請檢查原安裝及服務後重試。"
LangString CLEANUPFAILED ${LANG_TRADCHINESE} "更新已完成，但未能清理舊版啟動檔案。請檢查："
LangString INACTIVEUNINSTALL ${LANG_TRADCHINESE} "此解除安裝程式與目前安裝記錄不符。請從 Windows 設定解除安裝。"
LangString STOPFAILED ${LANG_TRADCHINESE} "舊版小狼毫仍在執行，或執行路徑與安裝記錄不符。請退出小狼毫並檢查啟動項後重試。"
LangString UPGRADEFAILED ${LANG_TRADCHINESE} "無法確認現有安裝目錄或完成更新，請檢查安裝記錄。"
LangString SYSTEMVERSIONNOTOK ${LANG_TRADCHINESE} "您的系统不被支持，最低系統要求:Windows 8.1!"
LangString BACKUPLINK ${LANG_TRADCHINESE} "目前使用者啟動資料夾內的 WeaselServer.lnk 指向舊版小狼毫。是否將捷徑移至 %LOCALAPPDATA%\WeaselServer.lnk.bak，避免下次登入啟動舊版？"
LangString BACKUPFAILED ${LANG_TRADCHINESE} "無法移出捷徑，請開啟 shell:startup 手動檢查。"
LangString DEPLOYFAILED ${LANG_TRADCHINESE} "部署輸入法資料失敗。請檢查部署記錄後重試。"
LangString SETUPFAILED ${LANG_TRADCHINESE} "WeaselSetup.exe 無法啟動或執行失敗。安裝已中止。"
LangString AUTOCHKUPDATE ${LANG_TRADCHINESE} "自動檢查版本更新？"

!insertmacro MUI_LANGUAGE "SimpChinese"
LangString DISPLAYNAME ${LANG_SIMPCHINESE} "小狼毫输入法"
LangString LNKFORMANUAL ${LANG_SIMPCHINESE} "【小狼毫】说明书"
LangString LNKFORSETTING ${LANG_SIMPCHINESE} "【小狼毫】输入法设定"
LangString LNKFORDICT ${LANG_SIMPCHINESE} "【小狼毫】用户词典管理"
LangString LNKFORSYNC ${LANG_SIMPCHINESE} "【小狼毫】用户资料同步"
LangString LNKFORDEPLOY ${LANG_SIMPCHINESE} "【小狼毫】重新部署"
LangString LNKFORSERVER ${LANG_SIMPCHINESE} "小狼毫算法服务"
LangString LNKFORUSERFOLDER ${LANG_SIMPCHINESE} "【小狼毫】用户文件夹"
LangString LNKFORAPPFOLDER ${LANG_SIMPCHINESE} "【小狼毫】程序文件夹"
LangString LNKFORUPDATER ${LANG_SIMPCHINESE} "【小狼毫】检查新版本"
LangString LNKFORSETUP ${LANG_SIMPCHINESE} "【小狼毫】安装选项"
LangString LNKFORUNINSTALL ${LANG_SIMPCHINESE} "卸载小狼毫"
LangString CONFIRMATION ${LANG_SIMPCHINESE} "要更新现有的小狼毫安装吗？"
LangString RECOVERYFAILED ${LANG_SIMPCHINESE} "升级失败，无法确认旧版已完整恢复。请检查原安装和服务后重试。"
LangString CLEANUPFAILED ${LANG_SIMPCHINESE} "升级已完成，但未能清理旧版启动文件。请检查："
LangString INACTIVEUNINSTALL ${LANG_SIMPCHINESE} "此卸载程序与当前安装记录不符。请从 Windows 设置中卸载。"
LangString STOPFAILED ${LANG_SIMPCHINESE} "旧版小狼毫仍在运行，或运行路径与安装记录不符。请退出小狼毫并检查启动项后重试。"
LangString UPGRADEFAILED ${LANG_SIMPCHINESE} "无法确认现有安装目录或完成更新，请检查安装记录。"
LangString SYSTEMVERSIONNOTOK ${LANG_SIMPCHINESE} "您的系統不被支持，最低系统要求:Windows 8.1!"
LangString BACKUPLINK ${LANG_SIMPCHINESE} "发现当前用户启动文件夹中的 WeaselServer.lnk 指向旧版小狼毫。是否将此快捷方式移至 %LOCALAPPDATA%\WeaselServer.lnk.bak，防止下次登录启动旧版？"
LangString BACKUPFAILED ${LANG_SIMPCHINESE} "未能移出快捷方式。请打开 shell:startup 手动检查。"
LangString DEPLOYFAILED ${LANG_SIMPCHINESE} "部署输入法数据失败。请检查部署日志后重试。"
LangString SETUPFAILED ${LANG_SIMPCHINESE} "WeaselSetup.exe 无法启动或执行失败。安装已中止。"
LangString AUTOCHKUPDATE ${LANG_SIMPCHINESE} "自动检查版本更新？"

!insertmacro MUI_LANGUAGE "English"
LangString DISPLAYNAME ${LANG_ENGLISH} "Weasel"
LangString LNKFORMANUAL ${LANG_ENGLISH} "Weasel Manual"
LangString LNKFORSETTING ${LANG_ENGLISH} "Weasel Settings"
LangString LNKFORDICT ${LANG_ENGLISH} "Weasel Dictionary Manager"
LangString LNKFORSYNC ${LANG_ENGLISH} "Weasel Sync User Profile"
LangString LNKFORDEPLOY ${LANG_ENGLISH} "Weasel Deploy"
LangString LNKFORSERVER ${LANG_ENGLISH} "Weasel Server"
LangString LNKFORUSERFOLDER ${LANG_ENGLISH} "Weasel User Folder"
LangString LNKFORAPPFOLDER ${LANG_ENGLISH} "Weasel App Folder"
LangString LNKFORUPDATER ${LANG_ENGLISH} "Weasel Check for Updates"
LangString LNKFORSETUP ${LANG_ENGLISH} "Weasel Installation Preference"
LangString LNKFORUNINSTALL ${LANG_ENGLISH} "Uninstall Weasel"
LangString CONFIRMATION ${LANG_ENGLISH} "Update the existing Weasel installation?"
LangString RECOVERYFAILED ${LANG_ENGLISH} "Upgrade failed and recovery could not be verified. Check the previous installation before retrying."
LangString CLEANUPFAILED ${LANG_ENGLISH} "Upgrade completed but old startup files could not be removed. Check:"
LangString INACTIVEUNINSTALL ${LANG_ENGLISH} "This uninstaller does not belong to the active installation. Use Windows Settings."
LangString STOPFAILED ${LANG_ENGLISH} "The running Weasel server did not exit or its path differs from the registered installation. Exit Weasel and check startup entries before retrying."
LangString UPGRADEFAILED ${LANG_ENGLISH} "Cannot verify the installation directory or complete the upgrade. Check the installation log."
LangString SYSTEMVERSIONNOTOK ${LANG_ENGLISH} "Your system not supported, minimium system required: Windows 8.1!"
LangString BACKUPLINK ${LANG_ENGLISH} "WeaselServer.lnk in your Startup folder points to an older version. Move it to %LOCALAPPDATA%\WeaselServer.lnk.bak to prevent the old server from starting at sign-in?"
LangString BACKUPFAILED ${LANG_ENGLISH} "Could not move the shortcut. Please check shell:startup manually."
LangString DEPLOYFAILED ${LANG_ENGLISH} "Failed to deploy input method data. Check the deployment log and retry."
LangString SETUPFAILED ${LANG_ENGLISH} "WeaselSetup.exe could not start or failed. Installation aborted."
LangString AUTOCHKUPDATE ${LANG_ENGLISH} "Automatically check for updates?"

;--------------------------------

Function .onInit
  ; if not version >= 8.1, quit and MessageBox(if not silent)
  ${IfNot} ${AtLeastWin8.1}
    IfSilent toquit
    MessageBox MB_OK '$(SYSTEMVERSIONNOTOK)'
toquit:
    Quit
  ${EndIf}

  ReadRegStr $R0 HKLM "Software\Rime\Weasel" "InstallDir"
  StrCmp $R0 "" 0 skip
  ; The default installation directory
  ; install x64 build for NativeARM64_WINDOWS11 and NativeAMD64_WINDOWS11
  ${If} ${AtLeastWin11} ; Windows 11 and above
    ${If} ${IsNativeARM64}
      StrCpy $INSTDIR "$PROGRAMFILES64\Rime"
    ${ElseIf} ${IsNativeAMD64}
      StrCpy $INSTDIR "$PROGRAMFILES64\Rime"
    ${Else}
      StrCpy $INSTDIR "$PROGRAMFILES\Rime"
    ${Endif}
  ; install x64 build for NativeAMD64_BELLOW_WINDOWS11
  ${Else} ; Windows 10 or bellow
    ${If} ${IsNativeAMD64}
      StrCpy $INSTDIR "$PROGRAMFILES64\Rime"
    ${Else}
      StrCpy $INSTDIR "$PROGRAMFILES\Rime"
    ${Endif}
  ${Endif}
skip:
  ReadRegStr $R0 HKLM \
  "Software\Microsoft\Windows\CurrentVersion\Uninstall\Weasel" \
  "UninstallString"
  ReadRegStr $PreviousRoot HKLM SOFTWARE\Rime\Weasel "WeaselRoot"
  ; An incomplete registration must not be treated as a fresh install.
  StrCmp $R0 "" 0 confirm_upgrade
  StrCmp $PreviousRoot "" done validate
confirm_upgrade:

  IfSilent validate
  MessageBox MB_OKCANCEL|MB_ICONINFORMATION "$(CONFIRMATION)" IDOK validate
  Abort

validate:
  ReadRegStr $R2 HKLM SOFTWARE\Rime\Weasel "InstallDir"
  Call ValidatePreviousRoot
  Return

done:
FunctionEnd

; Never use an empty, unrelated or stale registry path for upgrade cleanup.
Function ValidatePreviousRoot
  StrCmp $PreviousRoot "" invalid
  StrCmp $R2 "" invalid
  GetFullPathName $R3 "$PreviousRoot"
  StrCmp $R3 $PreviousRoot 0 invalid
  StrCmp $R0 '"$PreviousRoot\uninstall.exe"' 0 invalid
  IfFileExists "$PreviousRoot\uninstall.exe" 0 invalid
  IfFileExists "$PreviousRoot\WeaselSetup.exe" 0 invalid
  IfFileExists "$PreviousRoot\WeaselServer.exe" 0 invalid
  IfFileExists "$PreviousRoot\WeaselDeployer.exe" 0 invalid
  ; The old root must be a direct child of the registered installation base.
  ${GetParent} "$PreviousRoot" $R3
  StrCmp $R3 $R2 0 invalid
  ${GetFileName} "$PreviousRoot" $R3
  StrCpy $R4 $R3 7
  StrCmp $R4 "weasel-" 0 invalid
  StrCmp $R3 $R4 invalid
  ClearErrors
  GetDLLVersion "$PreviousRoot\WeaselServer.exe" $R3 $R4
  IfErrors invalid
  Return
invalid:
  MessageBox MB_OK|MB_ICONSTOP "$(UPGRADEFAILED)" /SD IDOK
  SetErrorLevel 2
  Abort
FunctionEnd

Function DeployWorkspace
  StrCpy $R2 "/install"
  IfSilent 0 +2
  StrCpy $R2 "/deploy"
  ClearErrors
  ExecWait '"$INSTDIR\WeaselDeployer.exe" $R2' $R3
  ${If} ${Errors}
  ${OrIf} $R3 != 0
    DetailPrint "$(DEPLOYFAILED)"
    MessageBox MB_OK|MB_ICONSTOP "$(DEPLOYFAILED)" /SD IDOK
    SetErrorLevel 2
    Abort
  ${EndIf}
  StrCpy $Deployed 1
FunctionEnd

; Both old releases handle WM_CLOSE on this window. Hold a process handle
; across the request so a slow shutdown cannot be mistaken for success.
Function StopPreviousServer
  ClearErrors
  FindWindow $0 "WeaselIPCWindow_1.0"
  StrCmp $0 0 stopped
  System::Call 'user32::GetWindowThreadProcessId(p r0, *i .r1) i.r2'
  StrCmp $2 0 failed
  ; SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION
  System::Call 'kernel32::OpenProcess(i 0x101000, i 0, i r1) p.r2'
  StrCmp $2 0 failed
  System::Call 'kernel32::QueryFullProcessImageNameW(p r2, i 0, w .r3, *i ${NSIS_MAX_STRLEN}) i.r4'
  StrCmp $4 0 close_failed
  StrCmp $3 "$PreviousRoot\WeaselServer.exe" 0 close_failed
  System::Call 'user32::PostMessageW(p r0, i 0x10, p 0, p 0) i.r4'
  StrCmp $4 0 close_failed
  System::Call 'kernel32::WaitForSingleObject(p r2, i 15000) i.r4'
  StrCmp $4 0 0 close_failed
  System::Call 'kernel32::CloseHandle(p r2)'
  StrCpy $WasRunning 1
  FindWindow $0 "WeaselIPCWindow_1.0"
  StrCmp $0 0 stopped failed
close_failed:
  System::Call 'kernel32::CloseHandle(p r2)'
failed:
  DetailPrint "$(STOPFAILED)"
  MessageBox MB_OK|MB_ICONSTOP "$(STOPFAILED)" /SD IDOK
  SetErrorLevel 2
  ${If} $Switching == 1
    SetErrorLevel 3
  ${EndIf}
  Abort
stopped:
  ClearErrors
FunctionEnd

; Only touch the individual values the installer owns. An empty string is
; different from a missing value. Never import or delete a registry subtree.
!macro RegistrationValues op
  !insertmacro ${op} Str HKLM "SOFTWARE\Rime\Weasel" InstallDir
  !insertmacro ${op} Str HKLM "SOFTWARE\Rime\Weasel" WeaselRoot
  !insertmacro ${op} Str HKLM "SOFTWARE\Rime\Weasel" ServerExecutable
  !insertmacro ${op} Str HKCU "SOFTWARE\Rime\Weasel" Profile
  !insertmacro ${op} DWORD HKCU "SOFTWARE\Rime\Weasel" Hant
  !insertmacro ${op} Str HKLM "${REG_UNINST_KEY}" DisplayName
  !insertmacro ${op} Str HKLM "${REG_UNINST_KEY}" DisplayIcon
  !insertmacro ${op} Str HKLM "${REG_UNINST_KEY}" DisplayVersion
  !insertmacro ${op} Str HKLM "${REG_UNINST_KEY}" UninstallString
  !insertmacro ${op} Str HKLM "${REG_UNINST_KEY}" Publisher
  !insertmacro ${op} Str HKLM "${REG_UNINST_KEY}" URLInfoAbout
  !insertmacro ${op} Str HKLM "${REG_UNINST_KEY}" HelpLink
  !insertmacro ${op} DWORD HKLM "${REG_UNINST_KEY}" NoModify
  !insertmacro ${op} DWORD HKLM "${REG_UNINST_KEY}" NoRepair
  ${If} ${RunningX64}
    SetRegView 64
  ${EndIf}
  !insertmacro ${op} Str HKLM "Software\Microsoft\Windows\CurrentVersion\Run" WeaselServer
  SetRegView 32
!macroend

!macro SaveValue type hive key name
  Var /GLOBAL Old${name}
  Var /GLOBAL Had${name}
  ClearErrors
  ReadReg${type} $Old${name} ${hive} "${key}" "${name}"
  ${IfNot} ${Errors}
    StrCpy $Had${name} 1
  ${EndIf}
!macroend

!macro RestoreValue type hive key name
  ClearErrors
  ${If} $Had${name} == 1
    WriteReg${type} ${hive} "${key}" "${name}" $Old${name}
  ${Else}
    ReadReg${type} $R8 ${hive} "${key}" "${name}"
    ${IfNot} ${Errors}
      DeleteRegValue ${hive} "${key}" "${name}"
    ${Else}
      ClearErrors
    ${EndIf}
  ${EndIf}
  ${If} ${Errors}
    StrCpy $RestoreFailed 1
  ${EndIf}
!macroend

Function SaveRegistration
  !insertmacro RegistrationValues SaveValue
FunctionEnd

Function WriteInstallation
  ClearErrors
  WriteRegStr HKLM SOFTWARE\Rime\Weasel "InstallDir" "$InstallBase"
  IfErrors registration_failed
  ; Write the uninstall keys for Windows
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayName" "$(DISPLAYNAME)"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayIcon" '"$INSTDIR\WeaselServer.exe"'
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayVersion" "${WEASEL_VERSION}.${WEASEL_BUILD}"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKLM "${REG_UNINST_KEY}" "Publisher" "式恕堂"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "URLInfoAbout" "https://rime.im/"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "HelpLink" "https://rime.im/docs/"
  WriteRegDWORD HKLM "${REG_UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${REG_UNINST_KEY}" "NoRepair" 1
  IfErrors registration_failed
  Return
registration_failed:
  SetErrors
FunctionEnd

Function WriteAutoRun
  ; don't redirect on 64 bit system for auto run setting
  ${If} ${IsNativeARM64}
    SetRegView 64
  ${ElseIf} ${IsNativeAMD64}
    SetRegView 64
  ${Endif}
  ; Write autorun key
  ClearErrors
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Run" "WeaselServer" "$INSTDIR\WeaselServer.exe"
  IfErrors publish_failed
  SetRegView 32
  ClearErrors
  Return
publish_failed:
  SetRegView 32
  SetErrors
FunctionEnd

Function RecoverUpgrade
  ${If} $SavedRegistration == 1
    !insertmacro RegistrationValues RestoreValue
  ${EndIf}
  ; Only close a process from the staged directory. Never evict an unrelated
  ; process and never launch the previous version if it wasn't running.
  Push $PreviousRoot
  Push $WasRunning
  StrCpy $PreviousRoot $INSTDIR
  Call StopPreviousServer
  Pop $WasRunning
  Pop $PreviousRoot
  StrCmp $WasRunning 1 0 done
  FindWindow $0 "WeaselIPCWindow_1.0"
  StrCmp $0 0 0 failed
  ClearErrors
  SetOutPath "$PreviousRoot"
  Exec '"$PreviousRoot\WeaselServer.exe"'
  IfErrors failed
  ExecWait '"$INSTDIR\WeaselServer.exe" /check-previous:$PreviousRoot\WeaselServer.exe' $R3
  IfErrors failed
  StrCmp $R3 0 done
failed:
  StrCpy $RestoreFailed 1
done:
FunctionEnd

InstallDirRegKey HKLM "Software\Rime\Weasel" "InstallDir"

Section "Weasel"
  SectionIn RO
  StrCpy $InstallBase $INSTDIR
  StrCpy $INSTDIR "${WEASEL_ROOT}"
  StrCpy $WasRunning 0
  ; A same-version repair cannot replace a running executable in place.
  ${If} $PreviousRoot != ""
  ${AndIf} $PreviousRoot == $INSTDIR
    Call StopPreviousServer
  ${EndIf}

  SetOverwrite on
  SetOutPath $INSTDIR
  ; Stage alongside the running version. Avoid a shared, stale TEMP backup.
  ${If} $PreviousRoot != ""
  ${AndIf} $PreviousRoot != $INSTDIR
  ${AndIf} ${FileExists} "$PreviousRoot\data\*.*"
    ClearErrors
    CreateDirectory "$INSTDIR\data"
    CopyFiles /SILENT "$PreviousRoot\data\*.*" "$INSTDIR\data"
    IfErrors upgrade_failed
  ${EndIf}

  File "LICENSE.txt"
  File "README.txt"
  File "7-zip-license.txt"
  File "7z.dll"
  File "7z.exe"
  File "COPYING-curl.txt"
  File "curl.exe"
  File "curl-ca-bundle.crt"
  File "rime-install.bat"
  File "rime-install-config.bat"
  File "start_service.bat"
  File "stop_service.bat"
  ; A locked program file must not silently leave a mixed installation.
  SetOverwrite on
  File "weasel.dll"
  ${If} ${RunningX64}
    File "weaselx64.dll"
  ${EndIf}
  ${If} ${IsNativeARM64}
    File /nonfatal "weaselARM.dll"
    File /nonfatal "weaselARM64.dll"
    File /nonfatal "weaselARM64X.dll"
  ${EndIf}
  ; install x64 build for NativeARM64_WINDOWS11 and NativeAMD64_WINDOWS11
  ${If} ${AtLeastWin11} ; Windows 11 and above
    ${If} ${IsNativeARM64}
      File "WeaselDeployer.exe"
      File "WeaselServer.exe"
      File "rime.dll"
      File "WinSparkle.dll"
    ${ElseIf} ${IsNativeAMD64}
      File "WeaselDeployer.exe"
      File "WeaselServer.exe"
      File "rime.dll"
      File "WinSparkle.dll"
    ${Else}
      File "Win32\WeaselDeployer.exe"
      File "Win32\WeaselServer.exe"
      File "Win32\rime.dll"
      File "Win32\WinSparkle.dll"
    ${Endif}
  ; install x64 build for NativeAMD64_BELLOW_WINDOWS11
  ${Else} ; Windows 10 or bellow
    ${If} ${IsNativeAMD64}
      File "WeaselDeployer.exe"
      File "WeaselServer.exe"
      File "rime.dll"
      File "WinSparkle.dll"
    ${Else}
      File "Win32\WeaselDeployer.exe"
      File "Win32\WeaselServer.exe"
      File "Win32\rime.dll"
      File "Win32\WinSparkle.dll"
    ${Endif}
  ${Endif}

  File "WeaselSetup.exe"
  File "WeaselLanguageProfile.ps1"
  SetOverwrite try
  ; shared data files
  SetOutPath $INSTDIR\data
  File "data\*.yaml"
  File /nonfatal "data\*.txt"
  File /nonfatal "data\*.gram"
  ; opencc data files
  SetOutPath $INSTDIR\data\opencc
  File "data\opencc\*.json"
  File "data\opencc\*.ocd*"

  SetOutPath $INSTDIR

  ; A side-by-side upgrade reuses the current profile and data directory.
  ; The deployer takes the running server into maintenance and resumes it.
  ${If} $PreviousRoot != ""
    ReadRegStr $R4 HKCU SOFTWARE\Rime\Weasel "Profile"
    ${If} $R4 != ""
    ${OrIf} ${Silent}
    ${OrIf} $PreviousRoot != $INSTDIR
      Call DeployWorkspace
    ${EndIf}
    ${If} $PreviousRoot != $INSTDIR
      ; Finish staging before stopping the known running version.
      ClearErrors
      WriteUninstaller "$INSTDIR\uninstall.exe"
      IfErrors upgrade_failed
      Call StopPreviousServer
      StrCpy $Switching 1
      ClearErrors
      Exec '"$INSTDIR\WeaselServer.exe" /upgrade-start'
      IfErrors upgrade_failed
      ClearErrors
      ExecWait '"$INSTDIR\WeaselServer.exe" /check-ready' $R3
      IfErrors upgrade_failed
      StrCmp $R3 0 0 upgrade_failed
    ${EndIf}
  ${EndIf}

  ; An explicit /T wins. Otherwise preserve the profile during upgrade.
  StrCpy $R2 "/i"
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/S" $R1
  IfErrors +2 0
  StrCpy $R2 "/s"
  ${If} $Switching == 1
    StrCpy $R2 "/s"
  ${EndIf}
  ${If} $R2 == "/s"
  ${AndIf} $PreviousRoot != ""
    ReadRegStr $R4 HKCU SOFTWARE\Rime\Weasel "Profile"
    ${If} $R4 == "hant"
      StrCpy $R2 "/t"
    ${ElseIf} $R4 == "hongkong"
      StrCpy $R2 "/hk"
    ${ElseIf} $R4 == "macau"
      StrCpy $R2 "/mc"
    ${ElseIf} $R4 == "singapore"
      StrCpy $R2 "/sg"
    ${ElseIf} $R4 == ""
      ReadRegDWORD $R4 HKCU SOFTWARE\Rime\Weasel "Hant"
      ${If} $R4 == 1
        StrCpy $R2 "/t"
      ${EndIf}
    ${EndIf}
  ${EndIf}
  ClearErrors
  ${GetOptions} $R0 "/T" $R1
  IfErrors +2 0
  StrCpy $R2 "/t"

  StrCpy $SetupOption $R2
  ${If} $Switching == 1
    Call SaveRegistration
    StrCpy $SavedRegistration 1
    ; Do all fallible installer writes before committing the system DLLs.
    Call WriteInstallation
    IfErrors upgrade_failed
    Call WriteAutoRun
    IfErrors upgrade_failed
  ${EndIf}
  StrCpy $R2 $SetupOption
  ClearErrors
  ExecWait '"$INSTDIR\WeaselSetup.exe" $R2' $R3
  ${If} ${Errors}
  ${OrIf} $R3 != 0
    DetailPrint "$(SETUPFAILED)"
    Goto upgrade_failed
  ${EndIf}

  ReadRegStr $R4 HKLM SOFTWARE\Rime\Weasel "WeaselRoot"
  StrCmp $R4 $INSTDIR 0 upgrade_failed
  ${If} $Switching != 1
    ClearErrors
    WriteUninstaller "$INSTDIR\uninstall.exe"

    IfErrors upgrade_failed
    ; Keep repair and uninstall available if first deployment fails.
    Call WriteInstallation
    IfErrors upgrade_failed
    ${If} $Deployed != 1
      Call DeployWorkspace
    ${EndIf}

    ; Start WeaselServer
    ClearErrors
    Exec '"$INSTDIR\WeaselServer.exe"'
    IfErrors upgrade_failed

    ; Process creation alone does not prove the new server owns the IPC endpoint.
    ClearErrors
    ExecWait '"$INSTDIR\WeaselServer.exe" /check-ready' $R3
    IfErrors upgrade_failed
    StrCmp $R3 0 0 upgrade_failed

    Call WriteAutoRun
    IfErrors upgrade_failed
  ${EndIf}
  ; Commit point: cleanup must never undo a working installation.
  StrCpy $Switching 0
  ; option CheckForUpdates
  IfSilent DisableAutoCheckUpdate
  MessageBox MB_YESNO|MB_ICONINFORMATION "$(AUTOCHKUPDATE)" IDYES EnableAutoCheckUpdate
  DisableAutoCheckUpdate:
  WriteRegStr HKCU "Software\Rime\Weasel\Updates" "CheckForUpdates" "0"
  GoTo end
  EnableAutoCheckUpdate:
  WriteRegStr HKCU "Software\Rime\Weasel\Updates" "CheckForUpdates" "1"
  end:

  ${If} $PreviousRoot != ""
    SetRebootFlag true
    ${If} $PreviousRoot != $INSTDIR
      ; Do not delete user files or use wildcards in an old installation.
      ClearErrors
      Delete "$PreviousRoot\WeaselServer.exe"
      Delete "$PreviousRoot\uninstall.exe"
      IfErrors cleanup_failed
    ${EndIf}
  ${EndIf}
  Goto check_remaining_link
cleanup_failed:
  DetailPrint "$(CLEANUPFAILED) $PreviousRoot"
  MessageBox MB_OK|MB_ICONEXCLAMATION "$(CLEANUPFAILED) $PreviousRoot" /SD IDOK
  SetErrorLevel 4
check_remaining_link:
  ; Only a still-live older sibling can race the installed server. Keep
  ; dangling links intact. Silent backup never overwrites a prior backup.
  ClearErrors
  ExecWait '"$INSTDIR\WeaselServer.exe" /check-startup-link' $R3
  ${IfNot} ${Errors}
  ${AndIf} $R3 == 1
    DetailPrint "$(BACKUPLINK)"
    IfSilent backup_link
    MessageBox MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION "$(BACKUPLINK)" IDNO startup_done
  backup_link:
    ClearErrors
    ExecWait '"$INSTDIR\WeaselServer.exe" /backup-startup-link' $R3
    ${If} ${Errors}
    ${OrIf} $R3 != 0
      MessageBox MB_OK|MB_ICONEXCLAMATION "$(BACKUPFAILED)" /SD IDOK
      SetErrorLevel 4
    ${EndIf}
  ${EndIf}
  startup_done:
  Goto installed
upgrade_failed:
  ${If} $Switching == 1
    Call RecoverUpgrade
  ${EndIf}
  ${If} $RestoreFailed == 1
    MessageBox MB_OK|MB_ICONSTOP "$(RECOVERYFAILED)" /SD IDOK
    SetErrorLevel 3
  ${Else}
    MessageBox MB_OK|MB_ICONSTOP "$(UPGRADEFAILED)" /SD IDOK
    SetErrorLevel 2
  ${EndIf}
  Abort
installed:
SectionEnd

; Optional section (can be disabled by the user)
Section "Start Menu Shortcuts"
  SetShellVarContext all
  CreateDirectory "$SMPROGRAMS\$(DISPLAYNAME)"
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORMANUAL).lnk" "$INSTDIR\README.txt"
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSETTING).lnk" "$INSTDIR\WeaselDeployer.exe" "" "$SYSDIR\shell32.dll" 21
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORDICT).lnk" "$INSTDIR\WeaselDeployer.exe" "/dict" "$SYSDIR\shell32.dll" 6
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSYNC).lnk" "$INSTDIR\WeaselDeployer.exe" "/sync" "$SYSDIR\shell32.dll" 26
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORDEPLOY).lnk" "$INSTDIR\WeaselDeployer.exe" "/deploy" "$SYSDIR\shell32.dll" 144
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSERVER).lnk" "$INSTDIR\WeaselServer.exe" "" "$INSTDIR\WeaselServer.exe" 0
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORUSERFOLDER).lnk" "$INSTDIR\WeaselServer.exe" "/userdir" "$SYSDIR\shell32.dll" 126
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORAPPFOLDER).lnk" "$INSTDIR\WeaselServer.exe" "/weaseldir" "$SYSDIR\shell32.dll" 19
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORUPDATER).lnk" "$INSTDIR\WeaselServer.exe" "/update" "$SYSDIR\shell32.dll" 13
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSETUP).lnk" "$INSTDIR\WeaselSetup.exe" "" "$SYSDIR\shell32.dll" 162
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORUNINSTALL).lnk" "$INSTDIR\uninstall.exe" "" "$INSTDIR\uninstall.exe" 0

SectionEnd

;--------------------------------

; Uninstaller

Section "Uninstall"
  ; Never let a staged or retired uninstaller remove the active version.
  ReadRegStr $R0 HKLM SOFTWARE\Rime\Weasel "WeaselRoot"
  ReadRegStr $R1 HKLM "${REG_UNINST_KEY}" "UninstallString"
  ${If} $R0 != $INSTDIR
  ${OrIf} $R1 != '"$INSTDIR\uninstall.exe"'
    MessageBox MB_OK|MB_ICONSTOP "$(INACTIVEUNINSTALL)" /SD IDOK
    SetErrorLevel 2
    Abort
  ${EndIf}

  ExecWait '"$INSTDIR\WeaselServer.exe" /quit'

  ExecWait '"$INSTDIR\WeaselSetup.exe" /u'

  ; Remove registry keys
  DeleteRegKey HKLM SOFTWARE\Rime\Weasel
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Weasel"
  ; don't redirect on 64 bit system for auto run setting
  ${If} ${IsNativeARM64}
    SetRegView 64
  ${ElseIf} ${IsNativeAMD64}
    SetRegView 64
  ${Endif}
  DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Run" "WeaselServer"

  ; Remove files and uninstaller
  SetOutPath $TEMP
  Delete  "$INSTDIR\data\opencc\*.*"
  Delete  "$INSTDIR\data\*.*"
  Delete  "$INSTDIR\*.*"
  RMDir  "$INSTDIR\data\opencc"
  RMDir  "$INSTDIR\data"
  RMDir  "$INSTDIR"
  SetShellVarContext all
  Delete  "$SMPROGRAMS\$(DISPLAYNAME)\*.*"
  RMDir  "$SMPROGRAMS\$(DISPLAYNAME)"

  ; Prompt reboot
  SetRebootFlag true

SectionEnd
