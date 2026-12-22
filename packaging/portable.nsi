Unicode true
Name "TankBattleQt"
RequestExecutionLevel user
SilentInstall silent
AutoCloseWindow true
SetCompressor /SOLID lzma
OutFile "..\dist\TankBattleQt-Windows-x64.exe"
Section
  InitPluginsDir
  SetOutPath "$PLUGINSDIR\game"
  File /r "..\dist\TankBattleQt-Windows-x64\*"
  ExecWait '"$OUTDIR\TankBattleQt.exe"' $0
  IfErrors failed
  SetErrorLevel $0
  Quit
failed:
  MessageBox MB_ICONSTOP "Could not start TankBattleQt. Please try the portable ZIP."
  SetErrorLevel 1
SectionEnd
