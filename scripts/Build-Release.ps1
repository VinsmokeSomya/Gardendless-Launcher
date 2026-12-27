# SPDX-License-Identifier: Apache-2.0
# Builds the program, the Setup and the portable ZIP into build\release.
#
#   .\scripts\Build-Release.ps1
#
# It needs the compiler in the PATH, Git and Node.js (CONTRIBUTING.md), and Inno Setup: in build\toolchain\innosetup, in its usual folder, or named by $env:ISCC.
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot
$version = (Get-Content "$repo\VERSION" -Raw).Trim()
$out = "$repo\build\release"
$name = "Gardendless-Launcher-$version"
$setup = @($env:ISCC, "$repo\build\toolchain\innosetup\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe") | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if (-not $setup) { throw 'Inno Setup was not found. Set $env:ISCC to its ISCC.exe.' }

function Invoke-Tool([string]$Tool, [string[]]$Values) {
    & $Tool @Values | Out-Host
    if ($LASTEXITCODE) { throw "$Tool ended with $LASTEXITCODE" }
}
Push-Location $repo
try {
    & "$repo\scripts\build\Build-Toolbox.ps1" | Out-Host
    Invoke-Tool cmake @('--preset', 'x64')
    Invoke-Tool cmake @('--build', '--preset', 'x64')
    Invoke-Tool ctest @('--test-dir', 'build\x64', '--output-on-failure')
} finally { Pop-Location }
$program = "$repo\build\x64\Gardendless Launcher.exe"
if ((Get-Item $program).VersionInfo.FileVersion -ne $version) { throw 'The program has another version than VERSION.' }

New-Item -ItemType Directory -Force $out | Out-Null
$folder = "$out\$name-Portable"
Remove-Item -Recurse -Force $folder, "$folder.zip" -ErrorAction SilentlyContinue
New-Item -ItemType Directory $folder | Out-Null
Copy-Item $program $folder
Copy-Item "$repo\LICENSE" "$folder\LICENSE.txt"
Copy-Item "$repo\NOTICE" "$folder\NOTICE.txt"
Set-Content "$folder\portable" 'This file makes the launcher keep its own things in the folder Data beside it.' -Encoding ASCII
@"
Gardendless Launcher $version (Portable)

Start "Gardendless Launcher.exe". It finds PvZ2 Gardendless on this PC, or gets it from its makers.

The launcher keeps its settings and the old copies of your save in the folder "Data" here. The save that you play with is the game's own and stays
where the game keeps it.

A portable launcher does not update itself. Download the new ZIP and unpack it over this folder.

When Windows says "Windows protected your PC", click More Info, then Run Anyway: the program is not signed.

Unofficial: it is not made or approved by the makers of PvZ2 Gardendless, by Electronic Arts or by PopCap.
https://github.com/VinsmokeSomya/Gardendless-Launcher
"@ -replace "`r?`n", "`r`n" | Set-Content "$folder\README.txt" -Encoding ASCII
Compress-Archive "$folder\*" "$folder.zip" -CompressionLevel Optimal
Remove-Item -Recurse -Force $folder

Invoke-Tool $setup @('/Qp', "/DAppVersion=$version", "/DProgram=$program", "/DOutput=$out", "/DIcon=$repo\build\x64\made\Launcher.ico", "$repo\scripts\installer\Launcher.iss")
$files = Get-ChildItem "$out\$name-*" -File
$sums = $files | ForEach-Object { '{0}  {1}' -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(), $_.Name }
[IO.File]::WriteAllText("$out\Versions.txt", ($sums -join "`n") + "`n")   # these line ends, so that sha256sum -c can read it
$files | ForEach-Object { '{0,10:N0} KB  {1}' -f ($_.Length / 1KB), $_.Name }
