<#
.SYNOPSIS
  Package the BurnDot Jisu Windows GUI and its SHA256SUMS.txt.

.DESCRIPTION
  Run from a Developer PowerShell for VS 2022 (cmake and cl on PATH). The zip holds
  burndot-jisu.exe, the READMEs, the changelog, LICENSE and THIRD_PARTY_NOTICES.md.
  Output goes to dist\ in the repository root. Nothing is pushed or uploaded.

.PARAMETER BuildDir
  Reuse this already-built directory (it must contain burndot-jisu.exe, directly or under Release\).
  If omitted, build the GUI in a temporary directory.
#>
param([string]$BuildDir = "")

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$cmake = Get-Content (Join-Path $root "CMakeLists.txt") -Raw
if ($cmake -notmatch 'project\(burndot VERSION ([0-9]+\.[0-9]+\.[0-9]+)') { throw "Could not read the version from CMakeLists.txt" }
$version = $Matches[1]
$header = Get-Content (Join-Path $root "include\burndot\version.hpp") -Raw
if ($header -notmatch 'kVersion = "([0-9]+\.[0-9]+\.[0-9]+)"') { throw "Could not read kVersion" }
if ($Matches[1] -ne $version) { throw "Version mismatch: CMakeLists.txt $version, kVersion $($Matches[1])" }

$temp = $false
if (-not $BuildDir) {
    $BuildDir = Join-Path ([IO.Path]::GetTempPath()) ("burndot-pkg-" + [guid]::NewGuid().ToString("N"))
    $temp = $true
    cmake -S $root -B $BuildDir -G "Visual Studio 17 2022" -A x64 -DCMAKE_RC_FLAGS=/c65001
    if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }
    cmake --build $BuildDir --config Release --target burndot-jisu
    if ($LASTEXITCODE -ne 0) { throw "cmake build failed" }
}
$release = Join-Path $BuildDir "Release"
if (-not (Test-Path (Join-Path $release "burndot-jisu.exe"))) { $release = $BuildDir }  # single-config generators such as Ninja
$gui = Join-Path $release "burndot-jisu.exe"
if (-not (Test-Path -LiteralPath $gui -PathType Leaf)) { throw "Missing $gui" }

$name = "BurnDot-Jisu-$version-jisu1-windows-x64"
$files = @($gui)
foreach ($f in "README.md", "README_CN.md", "CHANGELOG.md", "LICENSE", "THIRD_PARTY_NOTICES.md") {
    $files += Join-Path $root $f
}

$dist = Join-Path $root "dist"
New-Item -ItemType Directory -Force -Path $dist | Out-Null
$zip = Join-Path $dist "$name.zip"
Compress-Archive -LiteralPath $files -DestinationPath $zip -Force
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
Set-Content -Path (Join-Path $dist "SHA256SUMS.txt") -Value "$hash  $name.zip" -Encoding ascii
if ($temp) {
    $created = (Get-Item -LiteralPath $BuildDir).FullName
    $tempRoot = (Get-Item -LiteralPath ([IO.Path]::GetTempPath())).FullName.TrimEnd('\')
    if ((Split-Path -Parent $created) -ne $tempRoot -or (Split-Path -Leaf $created) -notmatch '^burndot-pkg-[a-f0-9]{32}$') {
        throw "Unexpected temporary build directory: $created"
    }
    Remove-Item -LiteralPath $created -Recurse -Force
}
Write-Host "wrote $zip"
Write-Host "sha256 $hash"
