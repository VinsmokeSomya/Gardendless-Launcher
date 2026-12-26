# SPDX-License-Identifier: Apache-2.0
# Checks what is easy to forget: names, versions, links, licenses, and that nothing private or of the game is in the repository.
#
#   .\scripts\Check-Repo.ps1
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot
$problems = New-Object Collections.Generic.List[string]
function Problem([string]$Text) { $problems.Add($Text) }
$files = git -C $repo -c core.quotepath=off ls-files --cached --others --exclude-standard | Where-Object { Test-Path -LiteralPath "$repo\$_" }
if (-not $files) { throw 'Git shows no files here.' }
$read = @{}
foreach ($file in $files) { if ($file -notmatch '\.(png|ico)$') { $read[$file] = [IO.File]::ReadAllText("$repo\$file") } }

# Nothing of the game, and nothing private.
$pictures = 'logo/logo.png', 'logo/icon.png'
foreach ($file in $files) {
    if ($file -match '\.(exe|dll|asar|7z|zip|pak|mp3|ogg|webp|jpg|bin|dat)$') { Problem "$file does not belong into the repository" }
    if ($file -match '\.(png|ico)$' -and $pictures -notcontains $file) { Problem "$file is a picture that is not one of the two allowed ones" }
    if ((Get-Item -LiteralPath "$repo\$file").Length -gt 1MB) { Problem "$file is larger than 1 MB" }
}
foreach ($file in $read.Keys) {
    foreach ($m in [regex]::Matches($read[$file], '[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+\.[A-Za-z]{2,}')) {
        if ($m.Value -notlike '*noreply*') { Problem "$file has an email address" }
    }
    if ($read[$file] -match '(?i)[a-z]:\\+Users\\+(?!You\b|<)[A-Za-z0-9]') { Problem "$file has somebody's home folder" }
    if ($read[$file] -match '\bgh[pousr]_[A-Za-z0-9]{20,}|github_pat_[A-Za-z0-9_]{20,}') { Problem "$file has a GitHub token" }
}

# Names (Rulebook, part 2).
foreach ($file in $files) {
    $name = Split-Path $file -Leaf
    if ($name -match '\.(c|cpp|h|js|rc)$' -and $name -cnotmatch '^[A-Z][A-Za-z0-9]*\.\w+$') { Problem "$file is not in PascalCase" }
    if ($name -match '\.(ps1|cmd)$' -and $name -cnotmatch '^[A-Z][A-Za-z0-9]*(-[A-Z][A-Za-z0-9]*)*\.\w+$') { Problem "$file is not in PascalCase with dashes" }
    if ($name -match '\.md$' -and $name -cnotmatch '^([A-Z]+|\d+\.\d+\.\d+|([A-Z][a-z]*)( [A-Za-z0-9]+)*)\.md$') { Problem "$file is not in Title Case with spaces, or in capitals" }
    $folder = (Split-Path $file) -replace '\\', '/'
    if ($folder -and $folder -notmatch '^(docs|\.github)' -and $folder -cnotmatch '^[a-z0-9/.-]+$') { Problem "the folder of $file is not in small letters" }
}

# PowerShell 5.1 misreads other letters than ASCII, and every source file names its license.
foreach ($file in $read.Keys) {
    if ($file -match '\.(ps1|cmd)$' -and $read[$file] -match '[^\x00-\x7F]') { Problem "$file is not plain ASCII" }
    if ($file -match '\.(c|cpp|h|js|rc|ps1|iss)$|^\.github/workflows/' -and -not (($read[$file] -split "`n" | Select-Object -First 3) -match 'SPDX-License-Identifier: Apache-2\.0')) {
        Problem "$file does not begin with its license line"
    }
}

# An #include with the wrong capitals works on Windows and nowhere else.
$headers = $files | Where-Object { $_ -match '\.h$' } | ForEach-Object { Split-Path $_ -Leaf }
foreach ($file in $read.Keys | Where-Object { $_ -match '\.(c|cpp|h|rc)$' }) {
    foreach ($m in [regex]::Matches($read[$file], '#include\s+"([^"]+)"')) {
        $wanted = Split-Path $m.Groups[1].Value -Leaf
        if ($headers -contains $wanted -and $headers -cnotcontains $wanted) { Problem "$file includes $wanted with the wrong capitals" }
    }
}

# Links between the guides.
foreach ($file in $read.Keys | Where-Object { $_ -match '\.md$' }) {
    foreach ($m in [regex]::Matches($read[$file], '\]\((?!https?:|#|mailto:)([^)#]+)(#[^)]*)?\)')) {
        $target = Join-Path (Split-Path "$repo\$file") ([Uri]::UnescapeDataString($m.Groups[1].Value))
        if (-not (Test-Path -LiteralPath $target)) { Problem "$file links to $($m.Groups[1].Value), which is not there" }
    }
}

# Versions.
$version = $read['VERSION'].Trim()
if ($version -notmatch '^\d+\.\d{1,2}\.\d{1,2}$') { Problem "VERSION is '$version'" }
elseif (-not (Test-Path "$repo\docs\History\$version.md")) { Problem "docs/History/$version.md is missing" }
foreach ($file in $files | Where-Object { $_ -match '^game/.*\.json$' }) {
    $game = $read[$file] | ConvertFrom-Json
    if ($file -ne "game/Gardendless-$($game.version).json") { Problem "$file holds version $($game.version)" }
    if ($game.setup_url -notlike "https://github.com/*$($game.version).exe" -or $game.setup_sha256 -notmatch '^[0-9a-f]{64}$' -or $game.setup_size -lt 1e8) { Problem "$file has a wrong link, size or checksum" }
}

if ($problems.Count) { $problems | Sort-Object -Unique | ForEach-Object { "  $_" }; "Check-Repo: $($problems.Count) problem(s)"; exit 1 }
"Check-Repo: all good ($(@($files).Count) files)"
