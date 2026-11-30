[CmdletBinding()]
param(
    [switch]$SkipBuild,
    [switch]$Installer
)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$buildDir = Join-Path $root "build"

function Find-CMake {
    $command = Get-Command cmake -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }

    $vsCMake = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\2022\*\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -ErrorAction SilentlyContinue

    if (-not $vsCMake) {
        $vsCMake = Get-ChildItem "C:\Program Files (x86)\Microsoft Visual Studio\2022\*\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -ErrorAction SilentlyContinue
    }

    $vsCMake = $vsCMake | Select-Object -First 1
    if ($vsCMake) { return $vsCMake.FullName }

    throw "CMake was not found."
}

$cmake = Find-CMake

$versionMatch = Select-String -Path (Join-Path $root "CMakeLists.txt") -Pattern 'project\(ACNA_DISFIGURE VERSION ([0-9.]+)' | Select-Object -First 1
$version = if ($versionMatch) { $versionMatch.Matches[0].Groups[1].Value } else { "0.0.0" }

if (-not $SkipBuild) {
    Write-Host "Building ACNA DISFIGURE $version..."
    & $cmake --build $buildDir --config Release --target ACNA_DISFIGURE_VST3 ACNA_DISFIGURE_Standalone -- /m
    if ($LASTEXITCODE -ne 0) { throw "Build failed." }
}

$vst3 = Join-Path $buildDir "ACNA_DISFIGURE_artefacts\Release\VST3\ACNA DISFIGURE.vst3"
$standalone = Join-Path $buildDir "ACNA_DISFIGURE_artefacts\Release\Standalone\ACNA DISFIGURE.exe"

if (-not (Test-Path $vst3)) { throw "VST3 not found: $vst3" }
if (-not (Test-Path $standalone)) { throw "Standalone not found: $standalone" }

$packageName = "ACNA_DISFIGURE_${version}_Windows_x64"
$distDir = Join-Path $root "dist\$packageName"

if (Test-Path $distDir) { Remove-Item -Recurse -Force $distDir }
New-Item -ItemType Directory -Force -Path $distDir | Out-Null

Write-Host "Assembling $packageName..."
Copy-Item $vst3 (Join-Path $distDir "ACNA DISFIGURE.vst3") -Recurse
Copy-Item $standalone (Join-Path $distDir "ACNA DISFIGURE.exe")
Copy-Item (Join-Path $root "README.md") (Join-Path $distDir "README.md")

New-Item -ItemType Directory -Force -Path (Join-Path $distDir "docs") | Out-Null
Copy-Item (Join-Path $root "docs\MANUAL.md") (Join-Path $distDir "docs\MANUAL.md")

foreach ($image in @("acna_play.png", "acna_grain.png", "acna_spectral_engine.png",
                     "acna_matrix.png", "acna_matrix_mod.png", "acna_source_wave.png",
                     "acna_source_stretch.png", "acna_spectral.png", "acna_split.png", "acna_layers.png", "acna_routing.png",
                     "acna_rendered.png")) {
    $source = Join-Path $root "docs\$image"
    if (Test-Path $source) { Copy-Item $source (Join-Path $distDir "docs\$image") }
}

$zipPath = Join-Path $root "dist\$packageName.zip"
if (Test-Path $zipPath) { Remove-Item -Force $zipPath }
Compress-Archive -Path (Join-Path $distDir "*") -DestinationPath $zipPath -CompressionLevel Optimal

Write-Host "Package: $zipPath"

if ($Installer) {
    $iscc = Get-Command iscc -ErrorAction SilentlyContinue

    if (-not $iscc) {
        $candidates = @(
            "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
            "$env:ProgramFiles\Inno Setup 6\ISCC.exe"
        )

        foreach ($candidate in $candidates) {
            if (Test-Path $candidate) { $iscc = Get-Item $candidate; break }
        }
    }

    if ($iscc) {
        Write-Host "Compiling installer..."
        & $iscc.Source (Join-Path $root "installer\ACNA_DISFIGURE.iss")
        if ($LASTEXITCODE -ne 0) { throw "Installer compilation failed." }
        Write-Host "Installer written to dist."
    }
    else {
        Write-Warning "Inno Setup (ISCC.exe) not found. Install Inno Setup 6 to build ACNA_DISFIGURE_Setup.exe."
    }
}

Write-Host ""
Write-Host "Done."
Write-Host "  Folder: $distDir"
Write-Host "  Zip:    $zipPath"
