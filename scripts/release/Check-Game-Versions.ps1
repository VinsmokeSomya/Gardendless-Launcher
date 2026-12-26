# SPDX-License-Identifier: Apache-2.0
# Is there a newer version of PvZ2 Gardendless than the one we tested? Looks at the makers' releases on GitHub.
#
#   .\scripts\release\Check-Game-Versions.ps1            only says it
#   .\scripts\release\Check-Game-Versions.ps1 -Issues    also opens one issue for each new version, once (for the daily check)
#
# "Stable" needs more than GitHub's own mark: 0.16.24-pre and 0.16.26-pre are not marked as pre-releases there.
param(
    [switch]$Issues,
    [string]$ReleasesFile   # for the tests: a file instead of GitHub's answer
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot)
$source = 'NanGarden31415926/PvZ2-Gardendless-GitHubLevels'

$tested = Get-ChildItem "$repo\game\Gardendless-*.json" | ForEach-Object { Get-Content $_.FullName -Raw | ConvertFrom-Json } |
    Sort-Object { [version]$_.version } | Select-Object -Last 1
if (-not $tested) { throw 'There is no tested version in game\.' }

if ($ReleasesFile) { $releases = Get-Content $ReleasesFile -Raw | ConvertFrom-Json }
else {
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $headers = @{ 'User-Agent' = 'Gardendless-Launcher'; Accept = 'application/vnd.github+json' }
    if ($env:GH_TOKEN) { $headers.Authorization = "Bearer $env:GH_TOKEN" }
    $releases = Invoke-RestMethod "https://api.github.com/repos/$source/releases?per_page=30" -Headers $headers
}

$found = foreach ($release in $releases) {
    if ($release.draft -or $release.tag_name -notmatch '^[vV]?(\d+(?:\.\d+){1,3})(.*)$') { continue }
    $number = $Matches[1]; $rest = $Matches[2]
    $setup = $release.assets | Where-Object { $_.name -like '*Setup*.exe' } | Select-Object -First 1
    [pscustomobject]@{ Version = [version]$number; Stable = -not $release.prerelease -and -not $rest; Page = $release.html_url
        Date = ([datetime]$release.published_at).ToString('yyyy-MM-dd'); Setup = $setup }
}
if (-not $found) { throw "No version was found at $source. Has the page moved?" }
$stable = $found | Where-Object Stable | Sort-Object Version | Select-Object -Last 1
$beta = $found | Where-Object { -not $_.Stable } | Sort-Object Version | Select-Object -Last 1

"tested by us:   $($tested.version)"
"newest stable:  $($stable.Version) ($($stable.Date))"
"newest beta:    $($beta.Version) ($($beta.Date))"

function Open-Issue([string]$Title, [string]$Body, [string]$Label) {
    if (-not $Issues) { "would open: $Title"; return }
    # Closed ones count too: a version is announced once and never again.
    $known = gh issue list --state all --limit 500 --json title | ConvertFrom-Json | ForEach-Object { $_.title }
    if ($LASTEXITCODE) { throw 'The issues could not be read.' }
    if ($known -contains $Title) { "already there: $Title"; return }
    gh label create $Label --color FFA726 --force | Out-Null
    $Body | gh issue create --title $Title --label $Label --body-file -
    if ($LASTEXITCODE) { throw 'The issue could not be opened.' }
}

$new = $false
if ($stable -and $stable.Version -gt [version]$tested.version) {
    $new = $true
    $size = if ($stable.Setup) { '{0:N0} MB' -f ($stable.Setup.size / 1e6) } else { 'no Setup found' }
    Open-Issue "Gardendless $($stable.Version) Is Out" @"
A new **stable** version of PvZ2 Gardendless: [$($stable.Version)]($($stable.Page)), $($stable.Date), Setup $size. We tested $($tested.version).

Players see "New, Not Tested" in the launcher until we have tested it.

- [ ] Compare both versions
- [ ] Test the look: the settings page and the title's buttons
- [ ] Test the cheats: worlds, plants, coins and gems, Undo
- [ ] Put the version into ``game/``
- [ ] Release a new launcher, after the owner's yes

How: ``docs/New Game Version.md``
"@ 'new version'
}
if ($beta -and $beta.Version -gt [version]$tested.newest_beta_seen -and (-not $stable -or $beta.Version -gt $stable.Version)) {
    $new = $true
    Open-Issue "Beta $($beta.Version) Is Out" @"
A new **beta** of PvZ2 Gardendless: [$($beta.Version)]($($beta.Page)), $($beta.Date).

Only to know. We support stable versions, so there is nothing to do. Close this issue when you have read it.
"@ 'beta'
}
if (-not $new) { 'Nothing new.' }
