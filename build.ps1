# Builds Focal with the Qt/MinGW toolchain installed in C:\Qt.
# Usage:  .\build.ps1            (Release build into .\build)
#         .\build.ps1 -Package   (also runs windeployqt and creates Focal.zip)
#         .\build.ps1 -Test      (also runs the unit tests with ctest)
param([switch]$Package, [switch]$Test)
# Failures are detected through each tool's exit code; "Stop" would also abort
# on harmless warnings that tools print to stderr.
$ErrorActionPreference = "Continue"

$Qt    = "C:\Qt\6.8.3\mingw_64"
$env:PATH = "$Qt\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;$env:PATH"

cmake -S $PSScriptRoot -B "$PSScriptRoot\build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$Qt"
if ($LASTEXITCODE -ne 0) { exit 1 }
cmake --build "$PSScriptRoot\build"
if ($LASTEXITCODE -ne 0) { exit 1 }

if ($Test) {
    ctest --test-dir "$PSScriptRoot\build" --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit 1 }
}

if ($Package) {
    $dist = "$PSScriptRoot\dist\Focal"
    if (Test-Path "$PSScriptRoot\dist") { Remove-Item -Recurse -Force "$PSScriptRoot\dist" }
    if (Test-Path "$PSScriptRoot\dist") { Write-Error "Could not clear dist (is Focal running from it?)"; exit 1 }
    New-Item -ItemType Directory -Force $dist | Out-Null
    Copy-Item "$PSScriptRoot\build\Focal.exe" $dist
    windeployqt --release --no-translations --compiler-runtime "$dist\Focal.exe"
    if ($LASTEXITCODE -ne 0) { exit 1 }
    # The public package must never contain character packs.
    if (Test-Path "$dist\companions") { Write-Error "Public build contains companions"; exit 1 }
    if (Test-Path "$PSScriptRoot\Focal.zip") { Remove-Item "$PSScriptRoot\Focal.zip" }
    Compress-Archive -Path $dist -DestinationPath "$PSScriptRoot\Focal.zip"
    Write-Host "Created Focal.zip"

    # Private build: the same app plus the local companion packs, if this PC has
    # them (assets\companions_local is never committed or published).
    $packs = "$PSScriptRoot\assets\companions_local\processed"
    if (Test-Path $packs) {
        $private = "$PSScriptRoot\dist\Focal-Companions"
        Copy-Item $dist $private -Recurse
        foreach ($p in Get-ChildItem $packs -Directory) {
            if (-not (Test-Path "$($p.FullName)\companion.json")) { continue }
            $to = "$private\companions\$($p.Name)"
            New-Item -ItemType Directory -Force $to | Out-Null
            Copy-Item "$($p.FullName)\atlas.png", "$($p.FullName)\frames.json", "$($p.FullName)\companion.json" $to
        }
        if (Test-Path "$PSScriptRoot\Focal-Companions.zip") { Remove-Item "$PSScriptRoot\Focal-Companions.zip" }
        Compress-Archive -Path $private -DestinationPath "$PSScriptRoot\Focal-Companions.zip"
        Write-Host "Created Focal-Companions.zip (private: do not publish)"
    }
}
