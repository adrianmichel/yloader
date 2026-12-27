;NSIS Modern User Interface
;Header Bitmap Example Script
;Written by Joost Verburg

;--------------------------------
;Include Modern UI

  !include "MUI2.nsh"
  !include "WinVer.nsh"

;--------------------------------
;General
  !define KEY "Software\YLoader"

  ;YLoader in Windows' list of installed apps. The 32 bit and the 64 bit setup use
  ;the same key, and both in the 32 bit registry view, which is the default for
  ;NSIS, so that YLoader is only once in the list if one replaces the other.
  !define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\YLoader"
  !define SHORTCUT "$SMPROGRAMS\YLoader.lnk"

  ;Where YLoader keeps its settings and its log, for each user
  !define DATA_DIR "$LOCALAPPDATA\yloader"

  !define YLOADER_INSTALLER_NAME_BASE y6_

  !if ${Platform} == win32
	!define TYPE 32
	!define INSTALLDIR $PROGRAMFILES32\YLoader
  !else
	!define TYPE 64
	!define INSTALLDIR $PROGRAMFILES64\YLoader
  !endif

  BrandingText "YLoader"
  OutFile "${InstallerFile}"

  ;Default installation folder
  InstallDir ${INSTALLDIR}

  ;The version is the one of yloader.exe
  !getdllversion "${INDIR}\yloader.exe" YLOADER_VERSION_
  !define YLOADER_VERSION "${YLOADER_VERSION_1}.${YLOADER_VERSION_2}.${YLOADER_VERSION_3}.${YLOADER_VERSION_4}"

  ;The version as shown to users, such as "6.1 Beta 1", also from yloader.exe
  !tempfile VERSION_FILE
  !system `powershell -NoProfile -Command "'!define YLOADER_VERSION_NAME ' + [char]34 + (Get-Item -LiteralPath '${INDIR}\yloader.exe').VersionInfo.ProductVersion + [char]34 | Out-File -Encoding ascii -LiteralPath '${VERSION_FILE}'"` = 0
  !include "${VERSION_FILE}"
  !delfile "${VERSION_FILE}"
  !if "${YLOADER_VERSION_NAME}" == ""
	!error "yloader.exe has no version name"
  !endif

  ;The name in the title and in the texts of the setup and the uninstaller
  Name "YLoader ${YLOADER_VERSION_NAME} (${TYPE} bit)"
  ;OutFile "YLoader.exe"

  ;Get installation folder from registry if available
  InstallDirRegKey HKCU ${KEY} ""

  ;Request application privileges for Windows Vista
  RequestExecutionLevel admin

;--------------------------------
;Interface Configuration

  !define MUI_HEADERIMAGE
  !define MUI_HEADERIMAGE_BITMAP "${NSISDIR}\Contrib\Graphics\Header\nsis.bmp" ; optional
  !define MUI_ABORTWARNING

;--------------------------------
;Pages

  !insertmacro MUI_PAGE_LICENSE "license.txt"
  !insertmacro MUI_PAGE_DIRECTORY
  !insertmacro MUI_PAGE_INSTFILES
  !define MUI_FINISHPAGE_RUN
  !define MUI_FINISHPAGE_RUN_FUNCTION RunYLoader
  !insertmacro MUI_PAGE_FINISH

  !insertmacro MUI_UNPAGE_CONFIRM
  !insertmacro MUI_UNPAGE_INSTFILES
  !insertmacro MUI_UNPAGE_FINISH


;--------------------------------
;Languages

  !insertmacro MUI_LANGUAGE "English"

;--------------------------------
;Details shown in the properties of the installer file

  VIProductVersion "${YLOADER_VERSION}"
  VIAddVersionKey /LANG=${LANG_ENGLISH} "CompanyName" "Adrian Michel"
  VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductName" "YLoader"
  VIAddVersionKey /LANG=${LANG_ENGLISH} "FileDescription" "YLoader ${TYPE} bit setup"
  VIAddVersionKey /LANG=${LANG_ENGLISH} "LegalCopyright" "Copyright (c) YLoader.com"
  VIAddVersionKey /LANG=${LANG_ENGLISH} "FileVersion" "${YLOADER_VERSION}"
  VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductVersion" "${YLOADER_VERSION}"

;--------------------------------
;Before anything else

;YLoader doesn't start on a Windows older than 10, so stop before an older YLoader
;that still works there is replaced
Function .onInit
  ${IfNot} ${AtLeastWin10}
    MessageBox MB_OK|MB_ICONSTOP "YLoader needs Windows 10 or later, so it can't be installed here. Nothing was changed. If you already have an older version of YLoader, it still works." /SD IDOK
    Abort
  ${EndIf}
FunctionEnd

;Started by the setup itself, YLoader would get its administrator rights, and
;Windows blocks drag and drop from Explorer to a program that has them. So ask the
;Explorer that is already running, which has normal rights, to start it.
Function RunYLoader
  ;Windows only lets the program in front, which is still the setup, bring another
  ;one to the front or allow it to come there (-1 is any program)
  System::Call 'user32::AllowSetForegroundWindow(i -1)'
  Exec '"$WINDIR\explorer.exe" "$INSTDIR\yloader.exe"'
  Call ShowYLoader
FunctionEnd

;Waits until YLoader has a window, but not more than about 10 seconds, and brings it
;to the front. Otherwise it's behind the window that Windows activates when the
;setup closes. The window is found by the program that it belongs to, since other
;programs can have the same title.
Function ShowYLoader
  System::Call 'kernel32::GetTickCount() i .r9'
  ${Do}
    Sleep 100
    StrCpy $0 0
    ${Do}
      System::Call 'user32::FindWindowExW(p 0, p r0, p 0, p 0) p .r0'
      ${If} $0 = 0
        ${ExitDo}
      ${EndIf}
      ;Only visible windows without an owner (4 is GW_OWNER). Windows itself can add
      ;some without a title to any program.
      System::Call 'user32::IsWindowVisible(p r0) i .r1'
      System::Call 'user32::GetWindow(p r0, i 4) p .r2'
      System::Call 'user32::GetWindowTextLengthW(p r0) i .r3'
      ${If} $1 <> 0
      ${AndIf} $2 = 0
      ${AndIf} $3 <> 0
        System::Call 'user32::GetWindowThreadProcessId(p r0, *i .r3)'
        ;0x1000 is PROCESS_QUERY_LIMITED_INFORMATION
        System::Call 'kernel32::OpenProcess(i 0x1000, i 0, i r3) p .r4'
        ${If} $4 <> 0
          StrCpy $5 ""
          StrCpy $6 ${NSIS_MAX_STRLEN}
          System::Call 'kernel32::QueryFullProcessImageNameW(p r4, i 0, w .r5, *i r6r6)'
          System::Call 'kernel32::CloseHandle(p r4)'
          ${If} $5 == "$INSTDIR\yloader.exe"
            ;The window with an update or a message, if there is one, or this one
            System::Call 'user32::GetLastActivePopup(p r0) p .r0'
            System::Call 'user32::SetForegroundWindow(p r0)'
            Return
          ${EndIf}
        ${EndIf}
      ${EndIf}
    ${Loop}
    System::Call 'kernel32::GetTickCount() i .r8'
    IntOp $8 $8 - $9
  ${LoopUntil} $8 > 10000
FunctionEnd

;--------------------------------
;Installer Sections

Section "Dummy Section" SecDummy

  SetOutPath "$INSTDIR"

  File ${INDIR}\yloader.exe
  File ${INDIR}\yloadercl.exe
  File ${INDIR}\symbols.exe
  File ${INDIR}\misc.dll
  File ${INDIR}\miscwin.dll
  File ${INDIR}\yahooplugin.ypi
  File ${INDIR}\libz.dll
  File ${INDIR}\libcurl.dll
  File license.txt

  ;Visual C++ runtime, kept in YLoader's own folder
  File "${VCMfcDir}\mfc140u.dll"
  File "${VCRuntimeDir}\msvcp140.dll"
  File "${VCRuntimeDir}\vcruntime140.dll"
  !if ${TYPE} == 64
	File "${VCRuntimeDir}\vcruntime140_1.dll"
  !endif

  ;YLoader 6.0.0.12 installed this one, which is libz.dll now
  Delete "$INSTDIR\zlib1.dll"

  ;Store installation folder
  WriteRegStr HKCU ${KEY} "" $INSTDIR

  ;Create uninstaller
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  ;In the Start menu of all users, which is also where Windows Search finds it.
  ;The shortcut starts YLoader in the folder set by SetOutPath.
  SetShellVarContext all
  CreateShortcut "${SHORTCUT}" "$INSTDIR\yloader.exe"

  ;In the list of installed apps
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayName" "YLoader"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayVersion" "${YLOADER_VERSION_NAME}"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "Publisher" "Adrian Michel"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\yloader.exe"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  SectionGetSize ${SecDummy} $0
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "EstimatedSize" $0
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoRepair" 1

SectionEnd

;--------------------------------
;Descriptions

  ;Language strings
  LangString DESC_SecDummy ${LANG_ENGLISH} "A test section."


;--------------------------------
;Uninstaller Section

;Asks whether to also delete the settings and the log. A silent uninstall keeps
;them. If it was confirmed with the password of another account, this looks in the
;folder of that account, so there is normally nothing to ask, and the files of the
;user stay. Don't look for them in the folders of other users.
Function un.DeleteSettings
  ;Another YLoader in a different folder uses the same settings. It's found if it's
  ;the last one installed, or if it's in one of the default folders.
  ReadRegStr $0 HKLM "${UNINSTALL_KEY}" "InstallLocation"
  ${If} $0 != $INSTDIR
  ${AndIf} ${FileExists} "$0\yloader.exe"
    Return
  ${EndIf}
  ${If} "$PROGRAMFILES32\YLoader" != $INSTDIR
  ${AndIf} ${FileExists} "$PROGRAMFILES32\YLoader\yloader.exe"
    Return
  ${EndIf}
  ${If} "$PROGRAMFILES64\YLoader" != $INSTDIR
  ${AndIf} ${FileExists} "$PROGRAMFILES64\YLoader\yloader.exe"
    Return
  ${EndIf}

  ;"all" would be the folder shared by all users
  SetShellVarContext current
  ${IfNot} ${FileExists} "${DATA_DIR}\settings\settings.ini"
  ${AndIfNot} ${FileExists} "${DATA_DIR}\log\yloader.log"
    Return
  ${EndIf}

  MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "Also delete your YLoader settings and log? They are in this folder:$\r$\n$\r$\n${DATA_DIR}$\r$\n$\r$\nYour downloaded data is not deleted." /SD IDNO IDYES delete
  Return

delete:
  ;Only these files, and only empty folders: older versions could keep downloaded
  ;data in this folder, and the user can have other files in it
  Delete "${DATA_DIR}\settings\settings.ini"
  Delete "${DATA_DIR}\log\yloader.log"
  RMDir "${DATA_DIR}\settings"
  RMDir "${DATA_DIR}\log"
  RMDir "${DATA_DIR}"

  ;The layout of the window, and the remembered installation folder
  DeleteRegKey HKCU "${KEY}\yloader"
  DeleteRegValue HKCU ${KEY} ""
FunctionEnd

Section "Uninstall"

  Delete $INSTDIR\yloader.exe
  Delete $INSTDIR\yloadercl.exe
  Delete $INSTDIR\symbols.exe
  Delete $INSTDIR\misc.dll
  Delete $INSTDIR\miscwin.dll
  Delete $INSTDIR\yahooplugin.ypi
  Delete $INSTDIR\libz.dll
  Delete $INSTDIR\zlib1.dll
  Delete $INSTDIR\libcurl.dll
  Delete $INSTDIR\license.txt
  Delete $INSTDIR\mfc140u.dll
  Delete $INSTDIR\msvcp140.dll
  Delete $INSTDIR\vcruntime140.dll
  Delete $INSTDIR\vcruntime140_1.dll


  Delete "$INSTDIR\Uninstall.exe"

  RMDir "$INSTDIR"

  Call un.DeleteSettings

  ;With a 32 bit and a 64 bit YLoader in different folders, these are for the last
  ;one installed, so leave them if that's the other one
  SetShellVarContext all
  ReadRegStr $0 HKLM "${UNINSTALL_KEY}" "InstallLocation"
  ${If} $0 == $INSTDIR
    Delete "${SHORTCUT}"
    DeleteRegKey HKLM "${UNINSTALL_KEY}"
  ${EndIf}

  DeleteRegKey /ifempty HKCU ${KEY}

SectionEnd
