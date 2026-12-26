# SPDX-License-Identifier: Apache-2.0
# Makes the key that signs our updates, once in the life of this project. The private half goes into the owner's user folder and never
# anywhere else; the public half becomes src\launcher\UpdateKey.h, which every launcher carries.
#
#   .\scripts\release\Make-Update-Key.ps1
#
# It never prints the key, and never replaces one: installed copies accept only updates that are signed with the key they know.
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot)
$folder = "$env:USERPROFILE\Gardendless-Update-Key"
$file = "$folder\update-key.txt"
$header = "$repo\src\launcher\UpdateKey.h"
if ((Test-Path $file) -or (Test-Path $header)) { throw "There is a key already. A second one would lock out every installed copy.`n$file`n$header" }

# [NullString] and not $null, which PowerShell turns into an empty name: Windows would then keep a second copy of the key.
$settings = New-Object Security.Cryptography.CngKeyCreationParameters
$settings.ExportPolicy = [Security.Cryptography.CngExportPolicies]::AllowPlaintextExport
$key = [Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256, [NullString]::Value, $settings)
$private = $key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
$public = $key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob)

# Only the owner's Windows account may open the folder.
New-Item -ItemType Directory $folder | Out-Null
$rules = New-Object Security.AccessControl.DirectorySecurity
$rules.SetAccessRuleProtection($true, $false)
$me = [Security.Principal.WindowsIdentity]::GetCurrent().User
$rules.AddAccessRule((New-Object Security.AccessControl.FileSystemAccessRule($me, 'FullControl', 'ContainerInherit,ObjectInherit', 'None', 'Allow')))
Set-Acl $folder $rules
[IO.File]::WriteAllText($file, [Convert]::ToBase64String($private))

$rows = for ($i = 0; $i -lt $public.Length; $i += 12) {
    '    ' + (($public[$i..([Math]::Min($i + 11, $public.Length - 1))] | ForEach-Object { '0x{0:x2},' -f $_ }) -join ' ')
}
$text = @"
/* SPDX-License-Identifier: Apache-2.0 */
/* The public half of the key that signs our updates (scripts/release/Make-Update-Key.ps1): ECDSA P-256, as Windows' BCRYPT_ECCPUBLIC_BLOB.
 * Installed copies accept only what its private half has signed, so this file must never change. */
#pragma once

static const unsigned char update_key[$($public.Length)] = {
$($rows -join "`n")
};
"@
[IO.File]::WriteAllText($header, ($text -replace "`r", '') + "`n")
"made $file (private: back it up, never share it)"
"made $header (public)"
