# SPDX-License-Identifier: Apache-2.0
# Writes build\release\Update.txt, which tells installed launchers that there is a new version, signed with our key (Make-Update-Key.ps1).
# It is one of the files of a release: launchers read the one of the newest release.
#
#   .\scripts\release\Make-Update-File.ps1 -Notes "Two Small Fixes."
#
# The notes are one line, in Title Case. The launcher shows them under What's New.
param(
    [Parameter(Mandatory)][ValidateLength(1, 250)][string]$Notes,
    [string]$Setup,
    [string]$Out,
    [string]$KeyFile = "$env:USERPROFILE\Gardendless-Update-Key\update-key.txt"
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot)
$version = (Get-Content "$repo\VERSION" -Raw).Trim()
if (-not $Setup) { $Setup = "$repo\build\release\Gardendless-Launcher-$version-Setup.exe" }
if (-not $Out) { $Out = "$repo\build\release\Update.txt" }
if ($Notes -match '[\r\n]') { throw 'The notes are one line.' }
$file = Get-Item $Setup
$version = $file.VersionInfo.FileVersion.Trim()
if ($file.Name -ne "Gardendless-Launcher-$version-Setup.exe") { throw "$($file.Name) holds version $version" }

$text = @(
    "version=$version"
    "setup=https://github.com/VinsmokeSomya/Gardendless-Launcher/releases/download/v$version/$($file.Name)"
    "size=$($file.Length)"
    "sha256=$((Get-FileHash $Setup -Algorithm SHA256).Hash.ToLower())"
    "notes=$Notes"
    ''
) -join "`n"
$key = [Security.Cryptography.CngKey]::Import([Convert]::FromBase64String([IO.File]::ReadAllText($KeyFile)), [Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
$signer = New-Object Security.Cryptography.ECDsaCng $key
$signature = $signer.SignData([Text.Encoding]::UTF8.GetBytes($text))
[IO.File]::WriteAllText($Out, $text + 'signature=' + (($signature | ForEach-Object { $_.ToString('x2') }) -join '') + "`n")
"made $Out for version $version"
