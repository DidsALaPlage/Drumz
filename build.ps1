[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Configuration = 'Release',
    [switch]$TestsOnly,
    [switch]$RunTests,
    [string]$JucePath = ''
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildDir = Join-Path $root 'build'

function Find-CMake {
    $command = Get-Command cmake.exe -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $installation = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($installation) {
            $candidate = Join-Path $installation 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
            if (Test-Path $candidate) { return $candidate }
        }
    }

    throw 'CMake was not found. Install CMake or the Visual Studio C++ build tools.'
}

function Find-Juce {
    param([string]$Requested)

    $candidates = @()
    if ($Requested) { $candidates += $Requested }
    if ($env:JUCE_DIR) { $candidates += $env:JUCE_DIR }
    $candidates += @(
        (Join-Path $root 'JUCE'),
        'C:\JUCE',
        (Join-Path $env:USERPROFILE 'JUCE'),
        '/usr/share/juce',
        '/opt/JUCE'
    )

    foreach ($candidate in $candidates) {
        if ($candidate -and (Test-Path (Join-Path $candidate 'CMakeLists.txt'))) {
            return (Resolve-Path $candidate).Path
        }
    }

    throw 'JUCE was not found. Pass -JucePath <folder>, set JUCE_DIR, or place a JUCE checkout in .\JUCE.'
}

$cmake = Find-CMake
$juce = Find-Juce -Requested $JucePath

if ($env:OS -eq 'Windows_NT') {
    $generator = 'Visual Studio 17 2022'
    $generatorArgs = @('-A', 'x64')
} else {
    $generator = 'Ninja'
    $generatorArgs = @()
}

Write-Host "Drumz build"
Write-Host "  CMake : $cmake"
Write-Host "  JUCE  : $juce"
Write-Host "  Build : $buildDir ($Configuration)"
Write-Host ''

$configureArgs = @('-S', $root, '-B', $buildDir, '-G', $generator) + $generatorArgs + @("-DDRUMZ_JUCE_PATH=$($juce -replace '\\', '/')")
& $cmake @configureArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $cmake --build $buildDir --config $Configuration --target DrumzTests --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (-not $TestsOnly) {
    & $cmake --build $buildDir --config $Configuration --target Drumz --parallel
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $builtApp = Join-Path $buildDir "Drumz_artefacts/$Configuration/Drumz.exe"
    if (Test-Path $builtApp) {
        $dist = Join-Path $root 'dist'
        New-Item -ItemType Directory -Force -Path $dist | Out-Null
        try {
            Copy-Item -Path $builtApp -Destination (Join-Path $dist 'Drumz.exe') -Force -ErrorAction Stop
            Write-Host ''
            Write-Host "App copied to $(Join-Path $dist 'Drumz.exe')"
        }
        catch {
            Write-Warning "Could not replace dist\Drumz.exe (it may be running). The fresh build is at $builtApp"
        }
    }
}

if ($RunTests -or $TestsOnly) {
    $testExecutable = Join-Path $buildDir "$Configuration/DrumzTests.exe"
    if (-not (Test-Path $testExecutable)) {
        $testExecutable = Join-Path $buildDir 'DrumzTests.exe'
    }

    Write-Host ''
    Write-Host "Running $testExecutable"
    & $testExecutable
    exit $LASTEXITCODE
}
