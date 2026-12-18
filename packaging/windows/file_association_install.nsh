; Run at the end of the installer's core section (CPACK_NSIS_EXTRA_INSTALL_COMMANDS).
; Registers AgIsoDDOPGenerator as the program that opens .ddop files, under the same
; registry root as the rest of the install (SHCTX, HKLM for the usual all-users install).
; Older .iop DDOPs are left alone, as AgIsoVirtualTerminal pools use that extension too.
  WriteRegStr SHCTX "Software\Classes\.ddop" "" "AgIsoDDOPGenerator.ddop"
  WriteRegStr SHCTX "Software\Classes\.ddop\OpenWithProgids" "AgIsoDDOPGenerator.ddop" ""
  WriteRegStr SHCTX "Software\Classes\AgIsoDDOPGenerator.ddop" "" "ISO 11783 device descriptor object pool"
  WriteRegStr SHCTX "Software\Classes\AgIsoDDOPGenerator.ddop\DefaultIcon" "" "$INSTDIR\bin\AgIsoDDOPGenerator.exe,0"
  WriteRegStr SHCTX "Software\Classes\AgIsoDDOPGenerator.ddop\shell\open\command" "" '"$INSTDIR\bin\AgIsoDDOPGenerator.exe" "%1"'
  WriteRegStr SHCTX "Software\Classes\Applications\AgIsoDDOPGenerator.exe\SupportedTypes" ".ddop" ""
  ; SHCNE_ASSOCCHANGED, so Explorer shows the new icon without a sign-out
  System::Call "shell32::SHChangeNotify(i 0x08000000, i 0x1000, p 0, p 0)"
