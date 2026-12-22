;NSIS Modern User Interface
;Header Bitmap Example Script
;Written by Joost Verburg

;--------------------------------
;Include Modern UI

  !include "MUI2.nsh"
  !include "LogicLib.nsh"

;--------------------------------
;General
  !define KEY "Software\YLoader"
  !define YLOADER_INSTALLER_NAME_BASE y6_

  !if ${Platform} == win32
	!define TYPE 32
	!define INSTALLDIR $PROGRAMFILES32\YLoader
	!define VCREDIST_ARCH x86
  !else
	!define TYPE 64
	!define INSTALLDIR $PROGRAMFILES64\YLoader
	!define VCREDIST_ARCH x64
  !endif

  ;Version of the Visual C++ redistributable carried by the installer,
  ;as VCREDIST_1 (major) to VCREDIST_4
  !getdllversion "${VCRedistExe}" VCREDIST_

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
  !define MUI_FINISHPAGE_RUN "$INSTDIR\yloader.exe"
  !insertmacro MUI_PAGE_FINISH

  !insertmacro MUI_UNPAGE_CONFIRM
  !insertmacro MUI_UNPAGE_INSTFILES
  !insertmacro MUI_UNPAGE_FINISH


;--------------------------------
;Languages

  !insertmacro MUI_LANGUAGE "English"

;--------------------------------
;Visual C++ runtime

  !define VCREDIST_KEY "SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\${VCREDIST_ARCH}"
  !define VCREDIST_URL "https://aka.ms/vc14/vc_redist.${VCREDIST_ARCH}.exe"

;Sets $0 to 1 if the installed runtime is at least as recent as the carried one.
;The installer is a 32 bit program, so on 64 bit Windows this reads the
;WOW6432Node copy of the key, which exists for both the x86 and x64 runtimes.
Function IsVCRuntimeInstalled

  StrCpy $0 0

  ReadRegDWORD $1 HKLM "${VCREDIST_KEY}" "Installed"
  ${If} $1 != 1
    Return
  ${EndIf}

  ReadRegDWORD $1 HKLM "${VCREDIST_KEY}" "Major"
  ReadRegDWORD $2 HKLM "${VCREDIST_KEY}" "Minor"
  ReadRegDWORD $3 HKLM "${VCREDIST_KEY}" "Bld"

  ${If} $1 > ${VCREDIST_1}
    StrCpy $0 1
  ${ElseIf} $1 = ${VCREDIST_1}
    ${If} $2 > ${VCREDIST_2}
      StrCpy $0 1
    ${ElseIf} $2 = ${VCREDIST_2}
    ${AndIf} $3 >= ${VCREDIST_3}
      StrCpy $0 1
    ${EndIf}
  ${EndIf}

FunctionEnd

Function InstallVCRuntime

  Call IsVCRuntimeInstalled
  ${If} $0 = 1
    DetailPrint "The Microsoft Visual C++ runtime is already installed"
    Return
  ${EndIf}

  InitPluginsDir
  SetOutPath $PLUGINSDIR
  File "/oname=vc_redist.exe" "${VCRedistExe}"

  DetailPrint "Installing the Microsoft Visual C++ runtime, this may take a minute..."
  ClearErrors
  ExecWait '"$PLUGINSDIR\vc_redist.exe" /install /quiet /norestart' $0
  ${If} ${Errors}
    StrCpy $0 "could not be started"
  ${EndIf}
  DetailPrint "Microsoft Visual C++ runtime installer result: $0"

  ;Don't keep the folder in use, it is deleted when the installer exits
  SetOutPath $INSTDIR
  Delete "$PLUGINSDIR\vc_redist.exe"

  ${Switch} $0
    ${Case} 0
    ${Case} 1638 ;a more recent version is already installed
      ${Break}
    ${Case} 1641
    ${Case} 3010 ;installed, but Windows has to be restarted
      SetRebootFlag true
      ${Break}
    ${Default}
      MessageBox MB_OK|MB_ICONEXCLAMATION "The Microsoft Visual C++ runtime could not be installed (result: $0).$\r$\n$\r$\nYLoader needs it and may not start without it. You can install it yourself from:$\r$\n${VCREDIST_URL}" /SD IDOK
  ${EndSwitch}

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

  ;Store installation folder
  WriteRegStr HKCU ${KEY} "" $INSTDIR

  ;Create uninstaller
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  Call InstallVCRuntime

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
  Delete $INSTDIR\libcurl.dll
  Delete $INSTDIR\license.txt


  Delete "$INSTDIR\Uninstall.exe"

  RMDir "$INSTDIR"

  DeleteRegKey /ifempty HKCU ${KEY}

SectionEnd
