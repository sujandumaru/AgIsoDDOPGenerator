; Run at the start of the uninstaller (CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS).
; Undoes file_association_install.nsh. .ddop keeps its default program if another one
; has taken it over since.
  Push $0
  ReadRegStr $0 SHCTX "Software\Classes\.ddop" ""
  StrCmp $0 "AgIsoDDOPGenerator.ddop" 0 +2
    DeleteRegValue SHCTX "Software\Classes\.ddop" ""
  Pop $0
  DeleteRegValue SHCTX "Software\Classes\.ddop\OpenWithProgids" "AgIsoDDOPGenerator.ddop"
  DeleteRegKey /ifempty SHCTX "Software\Classes\.ddop\OpenWithProgids"
  DeleteRegKey /ifempty SHCTX "Software\Classes\.ddop"
  DeleteRegKey SHCTX "Software\Classes\AgIsoDDOPGenerator.ddop"
  DeleteRegKey SHCTX "Software\Classes\Applications\AgIsoDDOPGenerator.exe"
  System::Call "shell32::SHChangeNotify(i 0x08000000, i 0x1000, p 0, p 0)"
