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

  ;Name and file
  Name "YLoader Quotes Downloader ${TYPE} bit"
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
  Exec '"$WINDIR\explorer.exe" "$INSTDIR\yloader.exe"'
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
