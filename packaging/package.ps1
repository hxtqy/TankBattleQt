# Run from a Qt 6.10 MinGW 64-bit Release build environment.
param([Parameter(Mandatory)][string]$QtBin,
      [Parameter(Mandatory)][string]$MingwBin,
      [string]$Nsis = "build/nsis-package")
$ErrorActionPreference = "Stop"
Set-Location "$PSScriptRoot/.."
$dir = "dist/TankBattleQt-Windows-x64"
if (Test-Path $dir) { throw "Archive the existing $dir before rebuilding." }
New-Item -ItemType Directory "$dir/platforms","$dir/styles" | Out-Null
Copy-Item build/TankBattleQt.exe,README.md,docs/PLAY.md,packaging/NOTICE.txt $dir
Copy-Item packaging/licenses "$dir/licenses" -Recurse
foreach ($dll in "Qt6Core","Qt6Gui","Qt6Widgets") {
    Copy-Item "$QtBin/$dll.dll" $dir
}
foreach ($dll in "libgcc_s_seh-1","libstdc++-6","libwinpthread-1") {
    Copy-Item "$MingwBin/$dll.dll" $dir
}
Copy-Item "$QtBin/../plugins/platforms/qwindows.dll" "$dir/platforms"
Copy-Item "$QtBin/../plugins/styles/qmodernwindowsstyle.dll" "$dir/styles"
if (!(Test-Path "$Nsis/Bin/makensis.exe")) {
    $url = "https://github.com/electron-userland/electron-builder-binaries/releases/download/nsis-3.0.4.1/nsis-3.0.4.1.7z"
    Invoke-WebRequest $url -OutFile build/nsis.7z
    if ((Get-FileHash build/nsis.7z).Hash -ne "9877DF902530F96357D13A7A31AE2B9DF67F48B11FFC9A1700A7C961574EC5FA") {
        throw "NSIS archive checksum mismatch"
    }
    New-Item -ItemType Directory -Force $Nsis | Out-Null
    # Windows Server 2022 tar lacks the LZMA decoder for 7z archives.
    if (Get-Command 7z.exe -ErrorAction SilentlyContinue) {
        & 7z.exe x -y "-o$Nsis" build/nsis.7z
    } elseif (Test-Path "$env:ProgramFiles/7-Zip/7z.exe") {
        & "$env:ProgramFiles/7-Zip/7z.exe" x -y "-o$Nsis" build/nsis.7z
    } else {
        tar -xf build/nsis.7z -C $Nsis
    }
    if ($LASTEXITCODE) { throw "Could not extract NSIS" }
}
$env:NSISDIR = (Resolve-Path $Nsis).Path
& "$Nsis/Bin/makensis.exe" /V2 packaging/portable.nsi
if ($LASTEXITCODE) { throw "Could not create portable launcher" }
Compress-Archive -Path $dir -DestinationPath "$dir.zip" -Force
Get-FileHash "$dir.exe","$dir.zip" | ForEach-Object {
    "$($_.Hash)  $(Split-Path $_.Path -Leaf)"
} | Set-Content -Encoding ascii dist/SHA256SUMS.txt
Get-Content dist/SHA256SUMS.txt
