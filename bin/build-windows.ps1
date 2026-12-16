param(
    [Parameter(Mandatory=$true)][string]$QtRoot,
    [Parameter(Mandatory=$true)][string]$FFmpegBin,
    [switch]$Test,
    [switch]$Deploy
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'build\win'
$destination = Join-Path $root 'build\Windows-App'
$QtRoot = (Resolve-Path -LiteralPath $QtRoot).Path
$FFmpegBin = (Resolve-Path -LiteralPath $FFmpegBin).Path
foreach ($item in 'ffmpeg.exe','ffprobe.exe') {
    if (!(Test-Path -LiteralPath (Join-Path $FFmpegBin $item) -PathType Leaf)) {
        throw "Missing $item in $FFmpegBin"
    }
}
if (!(Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    throw 'Run this script from an x64 Visual Studio Developer PowerShell.'
}

function Assert-Exit([string]$Step) {
    if ($LASTEXITCODE -ne 0) { throw "$Step failed (exit $LASTEXITCODE)" }
}

$oldPath = $env:Path
$env:Path = (Join-Path $QtRoot 'bin') + ';' + $FFmpegBin + ';' + $oldPath
try {
    & cmake -S $root -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$QtRoot"
    Assert-Exit 'Configure'
    & cmake --build $build --parallel 6
    Assert-Exit 'Build'
    if ($Test) {
        & ctest --test-dir $build --output-on-failure
        Assert-Exit 'Tests'
    }
    if ($Deploy) {
        $buildParent = (Resolve-Path -LiteralPath (Join-Path $root 'build')).Path
        if ($buildParent -ne [IO.Path]::GetFullPath((Join-Path $root 'build'))) {
            throw 'The deployment directory must stay inside this checkout.'
        }
        $nonce = [guid]::NewGuid().ToString('N')
        $stage = Join-Path $buildParent "Windows-App.staging-$nonce"
        New-Item -ItemType Directory -Path $stage | Out-Null
        Copy-Item -LiteralPath (Join-Path $build 'quickcut.exe') -Destination $stage -Force
        $app = Join-Path $stage 'quickcut.exe'
        & (Join-Path $QtRoot 'bin\windeployqt.exe') --release --qmldir (Join-Path $root 'src') --no-translations $app
        Assert-Exit 'Qt deployment'
        $tools = Join-Path $stage 'tools'
        New-Item -ItemType Directory -Force -Path $tools | Out-Null
        foreach ($item in 'ffmpeg.exe','ffprobe.exe') {
            Copy-Item -LiteralPath (Join-Path $FFmpegBin $item) -Destination $tools -Force
        }
        # Check the deployed CLI pair without falling back to the build PATH.
        # A dynamically linked FFmpeg kit without its runtime DLLs isn't enough.
        $buildPath = $env:Path
        try {
            $env:Path = "$env:SystemRoot\System32;$env:SystemRoot"
            & (Join-Path $tools 'ffprobe.exe') -version | Out-Null
            Assert-Exit 'Packaged ffprobe (use a self-contained FFmpeg build)'
            $encoders = & (Join-Path $tools 'ffmpeg.exe') -hide_banner -encoders
            Assert-Exit 'Packaged ffmpeg (use a self-contained FFmpeg build)'
            if (!($encoders -match '\s+libx264\s') -or !($encoders -match '\s+aac\s')) {
                throw 'The deployed FFmpeg must include the libx264 and AAC encoders.'
            }
            $graph = Join-Path $build 'deployment-filter-check.txt'
            [IO.File]::WriteAllText($graph, '[0:v]null[out]', [Text.UTF8Encoding]::new($false))
            & (Join-Path $tools 'ffmpeg.exe') -hide_banner -loglevel error -f lavfi -i 'color=s=16x16:d=1' -/filter_complex $graph -map '[out]' -frames:v 1 -f null -
            Assert-Exit 'Packaged FFmpeg filter-file smoke test (FFmpeg 9.1 tested)'
        } finally {
            $env:Path = $buildPath
        }
        $backupName = "Windows-App.previous-$nonce"
        $backup = Join-Path $buildParent $backupName
        if (Test-Path -LiteralPath $destination) {
            $previous = Get-Item -LiteralPath $destination
            if (!$previous.PSIsContainer -or ($previous.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
                throw 'The existing deployment is not an ordinary local directory.'
            }
            Rename-Item -LiteralPath $previous.FullName -NewName $backupName
        }
        try {
            Rename-Item -LiteralPath $stage -NewName 'Windows-App'
        } catch {
            if ((Test-Path -LiteralPath $backup) -and !(Test-Path -LiteralPath $destination)) {
                Rename-Item -LiteralPath $backup -NewName 'Windows-App'
            }
            throw
        }
        Write-Host "Launch $(Join-Path $destination 'quickcut.exe') (keep the surrounding files with it)"
    }
} finally {
    $env:Path = $oldPath
}
