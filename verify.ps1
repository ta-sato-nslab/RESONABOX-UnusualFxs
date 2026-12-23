param([switch]$Preview)

$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$lab = Join-Path $root 'ResonaLab/resona-lab.exe'
$hostBin = Join-Path $root 'ResonaLab/host-toolchain/bin'
$clang = Join-Path $hostBin 'clang++.exe'
$algorithm = Join-Path $PSScriptRoot 'algorithms/unusual-fxs-dsp'
$out = Join-Path $PSScriptRoot 'build/verify'
$pin = Get-Content (Join-Path $PSScriptRoot 'resona.sdk.lock') -Raw | ConvertFrom-Json
$sdkKey = Join-Path $pin.version $pin.sha256

function Invoke-Checked([string]$Command, [string[]]$Arguments) {
    & $Command @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Command $($Arguments -join ' ') failed ($LASTEXITCODE)" }
}

New-Item -Path $out -ItemType Directory -Force | Out-Null
$oldCache = $env:RESONA_LAB_SDK_CACHE
$oldPath = $env:PATH
$oldAppData = $env:APPDATA
$oldLocalAppData = $env:LOCALAPPDATA
try {
    $cache = @(
        $oldCache
        (Join-Path $root 'projects/liteamp-box/build/deploy-sdk-cache')
        (Join-Path $oldAppData 'Resona Lab/sdks')
    ) | Where-Object {
        $_ -and (Test-Path (Join-Path (Join-Path $_ $sdkKey) 'include/resona/platform.h'))
    } | Select-Object -First 1
    if (!$cache) { throw "The pinned SDK is required. Install it in Resona Lab or set RESONA_LAB_SDK_CACHE." }
    $env:RESONA_LAB_SDK_CACHE = $cache
    $env:APPDATA = Join-Path $out 'profile'
    $env:LOCALAPPDATA = $env:APPDATA
    New-Item -Path $env:APPDATA -ItemType Directory -Force | Out-Null
    $env:PATH = "$hostBin;$oldPath"
    $include = Join-Path (Join-Path $cache $sdkKey) 'include'

    foreach ($test in @('app', 'feedbacker', 'pitch', 'freq-shifter', 'glitch', 'slicer', 'retrorizer', 'tape-stop', 'midi-clock', 'strobe', 'tuner')) {
        $exe = Join-Path $out "$test-test.exe"
        $sources = @((Join-Path $PSScriptRoot "tests/$test-test.cpp"))
        if ($test -eq 'app') { $sources += Join-Path $PSScriptRoot 'src/app.cpp' }
        if ($test -eq 'tuner') { $sources += Join-Path $algorithm 'src/main.cpp' }
        Invoke-Checked $clang (@('-std=c++17', '-O2', '-I', $include) + $sources + @('-o', $exe))
        Invoke-Checked $exe @()
        Write-Host "$test tests passed"
    }

    # Trust only the two projects from this checkout in the verification profile.
    Invoke-Checked $lab @('trust', 'allow', $algorithm, '--acknowledge-native-code')
    Invoke-Checked $lab @('trust', 'allow', $PSScriptRoot, '--acknowledge-native-code')
    Invoke-Checked $lab @('check', $algorithm)
    Invoke-Checked $lab @('pack', 'build', $algorithm)
    Invoke-Checked $lab @('app', 'build', $PSScriptRoot)
    if ($Preview) {
        Invoke-Checked $lab @('app', 'preview', $PSScriptRoot, '--out', (Join-Path $out 'feedbacker.png'))
        Invoke-Checked $lab @('app', 'preview', $PSScriptRoot, '--out', (Join-Path $out 'menu.png'),
                              '--event', 'selector:double')
        Invoke-Checked $lab @('app', 'preview', $PSScriptRoot, '--out', (Join-Path $out 'pitch.png'),
                              '--event', 'selector:double', '--event', 'selector:turn:1',
                              '--event', 'selector:click')
        Invoke-Checked $lab @('app', 'preview', $PSScriptRoot, '--out', (Join-Path $out 'slicer.png'),
                              '--event', 'selector:double', '--event', 'selector:turn:4',
                              '--event', 'selector:click')
    }
} finally {
    $env:RESONA_LAB_SDK_CACHE = $oldCache
    $env:PATH = $oldPath
    $env:APPDATA = $oldAppData
    $env:LOCALAPPDATA = $oldLocalAppData
}
