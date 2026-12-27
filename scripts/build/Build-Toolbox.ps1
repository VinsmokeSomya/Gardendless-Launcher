# SPDX-License-Identifier: Apache-2.0
# Builds the page of the Toolbox into build\toolbox\page, and gets the WebView2 files into build\toolbox\webview2. Run it before CMake, once and after a change
# in src\toolbox. It needs Git and Node.js 22.13 or later.
#
#   .\scripts\build\Build-Toolbox.ps1
#
# The makers' tools come from their website's repository, at the commit below. Our repository has no copy of them, because lists of the game are among them.
$ErrorActionPreference = 'Stop'
$site = 'https://github.com/Gzh0821/pvzg_site'
$commit = '6fa7d6db9f0edcbf36b807f7858c919e54da6031'
$webview = '1.0.4443.33'
$webviewSum = 'a570cb0767db31c525040c4f889aa32cedbd71ff92d5fc2e0e98b85f9530d44b'

$repo = Split-Path (Split-Path $PSScriptRoot)
$work = "$repo\build\toolbox"
New-Item -ItemType Directory -Force $work | Out-Null
function Invoke-Tool([string]$Tool, [string[]]$Values) {
    & $Tool @Values | Out-Host
    if ($LASTEXITCODE) { throw "$Tool ended with $LASTEXITCODE" }
}

# Their code: only the folders with the tools, without its history.
if (-not (Test-Path "$work\site\.git")) { Invoke-Tool git @('init', '-q', "$work\site") }
$git = @('-C', "$work\site")
if ((git @git rev-parse -q --verify HEAD) -ne $commit -or -not (Test-Path "$work\site\src\.vuepress\lib")) {
    Invoke-Tool git ($git + @('sparse-checkout', 'set', 'src/components', 'src/.vuepress/lib', 'src/.vuepress/public/assets/almanac-animation/vendor'))
    Invoke-Tool git ($git + @('fetch', '-q', '--depth', '1', '--filter=blob:none', $site, $commit))
    Invoke-Tool git ($git + @('checkout', '-q', '--detach', $commit))
}

# Our frame, and the packages that both need, in the versions of package-lock.json.
Copy-Item "$repo\src\toolbox\*" $work -Force
$lock = (Get-FileHash "$work\package-lock.json").Hash
Push-Location $work
try {
    if (-not (Test-Path node_modules\.lock) -or (Get-Content node_modules\.lock) -ne $lock) {
        Invoke-Tool npm.cmd @('ci', '--ignore-scripts', '--no-audit', '--no-fund')
        Set-Content node_modules\.lock $lock
    }
    Invoke-Tool node @('node_modules\vite\bin\vite.js', 'build', '--logLevel', 'warn')
} finally { Pop-Location }

# What a program needs to show a page with the WebView2 of Windows.
if (-not (Test-Path "$work\webview2\WebView2Loader.dll")) {
    [Net.ServicePointManager]::SecurityProtocol = 'Tls12'
    $package = "$work\webview2.zip"
    (New-Object Net.WebClient).DownloadFile("https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$webview/microsoft.web.webview2.$webview.nupkg", $package)
    if ((Get-FileHash $package).Hash -ne $webviewSum) { throw 'The WebView2 package has another checksum.' }
    Expand-Archive $package "$work\webview2.all" -Force
    New-Item -ItemType Directory -Force "$work\webview2" | Out-Null
    Copy-Item "$work\webview2.all\build\native\include\*.h", "$work\webview2.all\LICENSE.txt", "$work\webview2.all\build\native\x64\WebView2Loader.dll" "$work\webview2"
    Remove-Item -Recurse -Force "$work\webview2.all", $package
}
[IO.File]::AppendAllText("$work\page\Licenses.txt", "`n`nWebView2Loader.dll $webview (Microsoft)`n`n" + [IO.File]::ReadAllText("$work\webview2\LICENSE.txt"))
"Toolbox: $((Get-ChildItem "$work\page" -File | Measure-Object Length -Sum | ForEach-Object { [math]::Round($_.Sum / 1MB, 1) })) MB in $((Get-ChildItem "$work\page" -File).Count) files"
