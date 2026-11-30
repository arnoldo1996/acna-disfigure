[CmdletBinding()]
param(
    [switch]$Clean,
    [switch]$SkipTests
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

    throw "CMake was not found. Install CMake or the Visual Studio 2022 C++ workload."
}

$cmake = Find-CMake

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "Removing $buildDir"
    Remove-Item -Recurse -Force $buildDir
}

Write-Host "Configuring ACNA DISFIGURE..."
& $cmake -S $root -B $buildDir -G "Visual Studio 17 2022" -A x64 -DACNA_BUILD_TESTS=ON
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

# Force the VST3 wrapper to recompile whenever the project version changes.
$versionStamp = Join-Path $buildDir "acna-version.txt"
$versionMatch = Select-String -Path (Join-Path $root "CMakeLists.txt") -Pattern 'project\(ACNA_DISFIGURE VERSION ([0-9.]+)' | Select-Object -First 1
$projectVersion = if ($versionMatch) { $versionMatch.Matches[0].Groups[1].Value } else { "" }
$previousVersion = if (Test-Path $versionStamp) { (Get-Content $versionStamp -Raw).Trim() } else { "" }

if ($projectVersion -ne "" -and $projectVersion -ne $previousVersion) {
    Write-Host "Project version is $projectVersion (was '$previousVersion'): forcing VST3 wrapper rebuild."
    Get-ChildItem (Join-Path $buildDir "ACNA_DISFIGURE_VST3.dir") -Recurse -Filter "juce_audio_plugin_client_VST3.obj" -ErrorAction SilentlyContinue |
        Remove-Item -Force
    Remove-Item (Join-Path $buildDir "ACNA_DISFIGURE_artefacts\Release\VST3\ACNA DISFIGURE.vst3\Contents\Resources\moduleinfo.json") -Force -ErrorAction SilentlyContinue
}

Write-Host "Building VST3 and Standalone..."
& $cmake --build $buildDir --config Release --target ACNA_DISFIGURE_VST3 ACNA_DISFIGURE_Standalone -- /m
if ($LASTEXITCODE -ne 0) { throw "Plugin build failed." }

if ($projectVersion -ne "") {
    Set-Content -Path $versionStamp -Value $projectVersion -NoNewline
}

if (-not $SkipTests) {
    Write-Host "Building test and preview targets..."
    & $cmake --build $buildDir --config Release --target ACNA_CORE_TESTS ACNA_DSP_TESTS ACNA_PROCESSOR_TEST ACNA_UI_PREVIEW ACNA_VST3_HOST_TEST -- /m
    if ($LASTEXITCODE -ne 0) { throw "Test build failed." }

    Write-Host "Running core tests..."
    & (Join-Path $buildDir "ACNA_CORE_TESTS_artefacts\Release\ACNA_CORE_TESTS.exe")
    if ($LASTEXITCODE -ne 0) { throw "Core tests failed." }

    Write-Host "Running DSP tests..."
    & (Join-Path $buildDir "ACNA_DSP_TESTS_artefacts\Release\ACNA_DSP_TESTS.exe")
    if ($LASTEXITCODE -ne 0) { throw "DSP tests failed." }

    Write-Host "Running processor integration tests..."
    & (Join-Path $buildDir "ACNA_PROCESSOR_TEST_artefacts\Release\ACNA_PROCESSOR_TEST.exe")
    if ($LASTEXITCODE -ne 0) { throw "Processor integration tests failed." }

    Write-Host "Rendering UI previews..."
    $uiDirectory = Join-Path $buildDir "ui"
    New-Item -ItemType Directory -Force -Path $uiDirectory | Out-Null
    & (Join-Path $buildDir "ACNA_UI_PREVIEW_artefacts\Release\ACNA_UI_PREVIEW.exe") $uiDirectory
    if ($LASTEXITCODE -ne 0) { throw "UI preview failed." }

    Write-Host "Running VST3 host validation..."
    $vst3Path = Join-Path $buildDir "ACNA_DISFIGURE_artefacts\Release\VST3\ACNA DISFIGURE.vst3"
    & (Join-Path $buildDir "ACNA_VST3_HOST_TEST_artefacts\Release\ACNA_VST3_HOST_TEST.exe") $vst3Path

    if ($LASTEXITCODE -ne 0) {
        # Scanning a freshly built bundle can race the post-build copy; retry once.
        Write-Host "Retrying VST3 host validation..."
        Start-Sleep -Seconds 2
        & (Join-Path $buildDir "ACNA_VST3_HOST_TEST_artefacts\Release\ACNA_VST3_HOST_TEST.exe") $vst3Path
    }

    if ($LASTEXITCODE -ne 0) { throw "VST3 host validation failed." }
}

Write-Host ""
Write-Host "Build complete."
Write-Host "  VST3:       $(Join-Path $buildDir 'ACNA_DISFIGURE_artefacts\Release\VST3\ACNA DISFIGURE.vst3')"
Write-Host "  Installed:  C:\Program Files\Common Files\VST3\ACNA DISFIGURE.vst3"
Write-Host "  Standalone: $(Join-Path $buildDir 'ACNA_DISFIGURE_artefacts\Release\Standalone\ACNA DISFIGURE.exe')"
Write-Host "  UI:         $(Join-Path $buildDir 'ui')"
