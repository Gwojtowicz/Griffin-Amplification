# Builds the Windows release downloads (1.83.0):
#   Griffin-Amplification-<ver>-win64.zip       the app: launcher + bin\ AVX2 and Compatible builds
#   Griffin-Amplification-<ver>-vst3-win64.zip  the VST3 plug-in, AVX2 and Compatible bundles
# into build-win\package\. Needs the Visual Studio 2019 Build Tools (v142).
#
#   powershell -ExecutionPolicy Bypass -File NeuralAmpModeler\scripts\make-windows-package.ps1 [-SkipBuild]
#
# The AVX2 build is the normal one (build-win\app, build-win\vst3). The Compatible build (no AVX2, runs
# on any 64-bit CPU) goes to build-win\compat so the two never share object files. The plug-in
# post-build's copy into Common Files is pointed at a folder that doesn't exist, so packaging never
# installs anything.
param([switch]$SkipBuild)
$ErrorActionPreference = 'Stop'

$proj = Split-Path -Parent $PSScriptRoot              # ...\NeuralAmpModeler (the solution folder)
$root = Split-Path -Parent $proj                      # repo root (LICENSE)
$vsRoot = 'C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools'
$msbuild = Join-Path $vsRoot 'MSBuild\Current\Bin\MSBuild.exe'
$vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'

$cfg = Get-Content (Join-Path $proj 'config.h') -Raw
if ($cfg -notmatch '#define PLUG_VERSION_STR "(\d+)\.(\d+)\.(\d+)"') { throw 'PLUG_VERSION_STR not found in config.h' }
$ver = "$($Matches[1]).$($Matches[2]).$($Matches[3])"
$verMajor = $Matches[1]; $verMinor = $Matches[2]; $verPatch = $Matches[3]
Write-Host "Griffin Amplification $ver"

$build = Join-Path $proj 'build-win'
$compat = Join-Path $build 'compat'
$noInstall = Join-Path $build 'no-install'            # never created: keeps post-build from installing

function Invoke-Build([string]$target, [string[]]$extra) {
  $msArgs = @('NeuralAmpModeler.sln', "/t:$target", '/p:Configuration=Release', '/p:Platform=x64',
            '/p:PlatformToolset=v142', "/p:VST3_64_PATH=$noInstall", '/m', '/v:minimal', '/nologo') + $extra
  Push-Location $proj
  try {
    & $msbuild @msArgs
    if ($LASTEXITCODE -ne 0) { throw "MSBuild $target failed ($LASTEXITCODE)" }
  } finally { Pop-Location }
}

if (-not $SkipBuild) {
  Invoke-Build 'NeuralAmpModeler-app' @()
  Invoke-Build 'NeuralAmpModeler-vst3' @()
  foreach ($kind in 'app', 'vst3') {
    Invoke-Build "NeuralAmpModeler-$kind" @('/p:GA_CPU=Compat', "/p:BUILD_DIR=$compat",
      "/p:OutDir=$compat\$kind\x64\Release\", "/p:IntDir=$compat\$kind\x64\Release\int\")
  }
}

# Launcher: built without /arch (plain x64), so it runs anywhere and can check for AVX2 itself.
$launchDir = Join-Path $build 'launcher'
New-Item -ItemType Directory -Force $launchDir | Out-Null
$src = Join-Path $proj 'launcher'
Set-Content -Encoding ASCII (Join-Path $launchDir 'LauncherVersion.h') @(
  "#define GA_VER_MAJOR $verMajor", "#define GA_VER_MINOR $verMinor", "#define GA_VER_PATCH $verPatch",
  "#define GA_VER_STR `"$ver`"")
$cmd = "call `"$vcvars`" >nul && cd /d `"$launchDir`" && " +
       "rc /nologo /i `"$launchDir`" /fo Launcher.res `"$src\Launcher.rc`" && " +
       "cl /nologo /O2 /MT /EHsc /W3 /Fe:Launcher.exe `"$src\Launcher.cpp`" Launcher.res " +
       "/link /SUBSYSTEM:WINDOWS user32.lib"
cmd /c $cmd
if ($LASTEXITCODE -ne 0) { throw "launcher build failed ($LASTEXITCODE)" }

$appAvx2 = Join-Path $build 'app\x64\Release\NeuralAmpModeler.exe'
$appCompat = Join-Path $compat 'app\x64\Release\NeuralAmpModeler.exe'
$vstAvx2 = Join-Path $build 'vst3\x64\Release\NeuralAmpModeler.vst3'
$vstCompat = Join-Path $compat 'vst3\x64\Release\NeuralAmpModeler.vst3'
foreach ($f in $appAvx2, $appCompat, $vstAvx2, $vstCompat) { if (-not (Test-Path $f)) { throw "missing $f" } }

$notices = Join-Path $proj 'installer\ThirdPartyNotices.txt'
$license = Join-Path $root 'LICENSE'
$pkg = Join-Path $build 'package'
if (Test-Path $pkg) { Remove-Item -Recurse -Force $pkg }
New-Item -ItemType Directory -Force $pkg | Out-Null

function Write-Crlf([string]$path, [string]$text) {
  [IO.File]::WriteAllText($path, ($text -replace "`r?`n", "`r`n"), (New-Object Text.UTF8Encoding($false)))
}

# --- the app ---
$appName = "Griffin Amplification $ver"
$appDir = Join-Path $pkg $appName
New-Item -ItemType Directory -Force (Join-Path $appDir 'bin') | Out-Null
Copy-Item (Join-Path $launchDir 'Launcher.exe') (Join-Path $appDir 'Griffin Amplification.exe')
Copy-Item $appAvx2 (Join-Path $appDir 'bin\Griffin Amplification AVX2.exe')
Copy-Item $appCompat (Join-Path $appDir 'bin\Griffin Amplification Compatible.exe')
Copy-Item $license (Join-Path $appDir 'LICENSE.txt')
Copy-Item $notices (Join-Path $appDir 'ThirdPartyNotices.txt')
Write-Crlf (Join-Path $appDir 'README.txt') @"
Griffin Amplification $ver (Windows x64, standalone app)
https://github.com/Gwojtowicz/Griffin-Amplification

Run "Griffin Amplification.exe". No installer is needed.
Runs on Windows 10 or 11, 64-bit, on any 64-bit CPU.

The "bin" folder holds two builds of the app, and Griffin Amplification.exe starts the right one:
- AVX2: faster, for CPUs with AVX2 (most from 2013 on).
- Compatible: for CPUs without AVX2 (for example many Pentium, Celeron and Atom chips up to about 2021).
Keep the "bin" folder next to Griffin Amplification.exe. Settings > About shows which one is running.
To force the Compatible build, run: "Griffin Amplification.exe" --compatible

First run:
- Click the gear (Settings) to pick your audio interface (ASIO recommended), sample rate and buffer size.
- Load amp captures (.nam files) with AMPS in the AMP NEST panel, and cab IRs (.wav) with CAB IRs.
  The app looks for library folders in "Desktop\Griffin Amplification\".
- Your settings, presets and autosave are kept in %LOCALAPPDATA%\GriffinAmplification\.

Windows may show a SmartScreen warning because the exe isn't code-signed:
click "More info", then "Run anyway".

The full manual: https://github.com/Gwojtowicz/Griffin-Amplification/blob/main/docs/MANUAL.md
License: MIT (LICENSE.txt). Third-party licenses: ThirdPartyNotices.txt.
"@

# --- the VST3 plug-in ---
$vstName = "Griffin Amplification $ver VST3"
$vstDir = Join-Path $pkg $vstName
foreach ($pair in @(@('AVX2', $vstAvx2), @('Compatible', $vstCompat))) {
  $bundle = Join-Path $vstDir "$($pair[0])\Griffin Amplification.vst3"
  New-Item -ItemType Directory -Force (Join-Path $bundle 'Contents\x86_64-win') | Out-Null
  New-Item -ItemType Directory -Force (Join-Path $bundle 'Contents\Resources') | Out-Null
  Copy-Item $pair[1] (Join-Path $bundle 'Contents\x86_64-win\Griffin Amplification.vst3')
  Copy-Item $notices (Join-Path $bundle 'Contents\Resources\ThirdPartyNotices.txt')
}
Copy-Item $license (Join-Path $vstDir 'LICENSE.txt')
Copy-Item $notices (Join-Path $vstDir 'ThirdPartyNotices.txt')
Write-Crlf (Join-Path $vstDir 'README.txt') @"
Griffin Amplification $ver (Windows x64, VST3 plug-in)
https://github.com/Gwojtowicz/Griffin-Amplification

There are two builds. Install ONE of them:
- AVX2\Griffin Amplification.vst3: faster, for CPUs with AVX2 (most from 2013 on).
- Compatible\Griffin Amplification.vst3: for any 64-bit CPU, including those without AVX2 (for
  example many Pentium, Celeron and Atom chips up to about 2021).
Not sure? Run the standalone app once: Settings > About says "AVX2" or "Compatible", and that's the
one to install. If a DAW crashes or skips the plug-in when it scans, use the Compatible one.

To install, copy that "Griffin Amplification.vst3" folder into:

    C:\Program Files\Common Files\VST3\

(Windows asks for admin permission to copy there.) Then rescan plug-ins in your DAW. It appears as
"Griffin Amplification" by Griffin Wojtowicz. Both builds are the same plug-in to a DAW, so saved
projects open with either.

It shares its settings, presets and MIDI map with the standalone app, in
%LOCALAPPDATA%\GriffinAmplification\.

License: MIT (LICENSE.txt). Third-party licenses: ThirdPartyNotices.txt.
"@

# --- zips (top folder inside, forward-slash entry names) ---
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
function New-Zip([string]$folder, [string]$zipPath) {
  if (Test-Path $zipPath) { Remove-Item -Force $zipPath }
  $base = Split-Path -Parent $folder
  $zip = [IO.Compression.ZipFile]::Open($zipPath, 'Create')
  try {
    Get-ChildItem -Recurse -File $folder | ForEach-Object {
      $entry = $_.FullName.Substring($base.Length + 1).Replace('\', '/')
      [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $_.FullName, $entry, 'Optimal') | Out-Null
    }
  } finally { $zip.Dispose() }
}
New-Zip $appDir (Join-Path $pkg "Griffin-Amplification-$ver-win64.zip")
New-Zip $vstDir (Join-Path $pkg "Griffin-Amplification-$ver-vst3-win64.zip")
Get-ChildItem $pkg -Filter *.zip | ForEach-Object { '{0}  {1:N1} MB' -f $_.Name, ($_.Length / 1MB) }
