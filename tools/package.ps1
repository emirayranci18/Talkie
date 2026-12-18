<#
.SYNOPSIS
    Talkie'nin Windows dağıtım paketini (Release derleme + Qt DLL'leri + ZIP) üretir.

.DESCRIPTION
    Çıktı: dist\Talkie-<sürüm>-win64.zip ve yanında .sha256 dosyası.
    Sürüm numarası CMakeLists.txt'deki project(Talkie VERSION x.y.z ...) satırından okunur.
    Çalıştırma (proje klasöründe, PowerShell):
        powershell -ExecutionPolicy Bypass -File tools\package.ps1
#>
param(
    [string]$QtDir = "C:\Qt\6.9.3\msvc2022_64",   # MSVC kiti ile aynı sürüm
    [string]$QtTools = "C:\Qt\Tools",             # Qt ile gelen CMake ve Ninja
    [switch]$SkipBuild                            # derlemeyi atla, mevcut build-pkg'dan paketle
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

# --- Sürüm -------------------------------------------------------------------------------
$cmake = Get-Content "$root\CMakeLists.txt" -Raw
if ($cmake -notmatch 'project\(Talkie VERSION ([0-9]+\.[0-9]+\.[0-9]+)') {
    throw "CMakeLists.txt içinde 'project(Talkie VERSION x.y.z' bulunamadı."
}
$version = $Matches[1]
Write-Host "Talkie $version paketleniyor..." -ForegroundColor Cyan

# --- Araçlar -----------------------------------------------------------------------------
if (-not (Test-Path "$QtDir\bin\windeployqt.exe")) { throw "windeployqt bulunamadı: $QtDir\bin" }

function Find-Tool([string]$name, [string[]]$extraDirs) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    foreach ($d in $extraDirs) {
        $p = Join-Path $d $name
        if (Test-Path $p) { return $p }
    }
    throw "$name bulunamadı (PATH'te ya da $($extraDirs -join ', ') içinde yok)."
}
$cmakeExe = Find-Tool "cmake.exe" @("$QtTools\CMake_64\bin")
$ninjaExe = Find-Tool "ninja.exe" @("$QtTools\Ninja")

# MSVC ortamı (vcvars64.bat): VS 2022 varsa onu tercih et
$vcvars = $null
$candidates = @()
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vswhere) {
    $candidates += & $vswhere -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath |
        ForEach-Object { Join-Path $_ "VC\Auxiliary\Build\vcvars64.bat" }
}
$candidates += Get-ChildItem "${env:ProgramFiles(x86)}\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat",
                             "${env:ProgramFiles}\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat" `
                             -ErrorAction SilentlyContinue | ForEach-Object FullName
$candidates = $candidates | Where-Object { $_ -and (Test-Path $_) } | Select-Object -Unique
$vcvars = ($candidates | Where-Object { $_ -match '\\2022\\' } | Select-Object -First 1)
if (-not $vcvars) { $vcvars = $candidates | Select-Object -First 1 }
if (-not $vcvars) { throw "Visual Studio C++ araçları (vcvars64.bat) bulunamadı." }
Write-Host "MSVC: $vcvars"

# --- Derleme -----------------------------------------------------------------------------
$buildDir = "$root\build-pkg"
if (-not $SkipBuild) {
    $bat = Join-Path $env:TEMP "talkie-build.cmd"
    @"
@echo off
call "$vcvars" >nul || exit /b 1
set "PATH=$(Split-Path $cmakeExe);$(Split-Path $ninjaExe);%PATH%"
"$cmakeExe" -S "$root" -B "$buildDir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$($QtDir -replace '\\','/')" -DTALKIE_BUILD_TESTS=OFF || exit /b 1
"$cmakeExe" --build "$buildDir" --target Talkie || exit /b 1
"@ | Set-Content -Encoding ASCII $bat
    & cmd.exe /c $bat
    if ($LASTEXITCODE -ne 0) { throw "Derleme başarısız (kod $LASTEXITCODE)." }
}
$exe = "$buildDir\Talkie.exe"
if (-not (Test-Path $exe)) { throw "Talkie.exe bulunamadı: $exe" }

# --- Paket klasörü -----------------------------------------------------------------------
$name = "Talkie-$version-win64"
$dist = "$root\dist"
$stage = "$dist\$name"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item $exe "$stage\Talkie.exe"

# Qt DLL'leri, eklentileri ve VC çalışma zamanı. windeployqt, VC çalışma zamanı DLL'lerini
# bulabilmek için Visual Studio ortamı (vcvars) yüklüyken çalıştırılır.
$deployBat = Join-Path $env:TEMP "talkie-deploy.cmd"
@"
@echo off
call "$vcvars" >nul || exit /b 1
set "PATH=$QtDir\bin;%PATH%"
"$QtDir\bin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime --no-system-dxc-compiler "$stage\Talkie.exe" || exit /b 1
rem windeployqt, VC++ çalışma zamanını her kurulumda bulamıyor: Visual Studio'nun yeniden dağıtılabilir klasöründen kopyala
for /d %%d in ("%VCToolsRedistDir%x64\Microsoft.VC*.CRT") do copy /y "%%d\*.dll" "$stage\" >nul
"@ | Set-Content -Encoding ASCII $deployBat
& cmd.exe /c $deployBat | Out-Null
if ($LASTEXITCODE -ne 0) { throw "windeployqt başarısız." }

# Kritik: çalışma zamanı DLL'leri yoksa, Visual C++ kurulu olmayan bilgisayarlarda uygulama açılmaz.
foreach ($dll in @("vcruntime140.dll", "msvcp140.dll")) {
    if (-not (Test-Path "$stage\$dll")) { throw "Pakette $dll yok. Visual C++ çalışma zamanı kopyalanamadı." }
}

# Belgeler ve lisanslar
Copy-Item "$root\README.md" "$stage\README.md"
Copy-Item "$root\THIRD_PARTY.md" "$stage\THIRD_PARTY.md"
New-Item -ItemType Directory -Force "$stage\licenses" | Out-Null
Copy-Item "$root\src\resources\fonts\*-OFL.txt" "$stage\licenses\"
Copy-Item "$root\src\resources\fonts\*-LICENSE.txt" "$stage\licenses\"

# --- ZIP ---------------------------------------------------------------------------------
$zip = "$dist\$name.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($stage, $zip, [System.IO.Compression.CompressionLevel]::Optimal, $true)

$hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
"$hash  $name.zip" | Set-Content -Encoding ASCII "$zip.sha256"

$folderMb = [math]::Round(((Get-ChildItem $stage -Recurse -File | Measure-Object Length -Sum).Sum) / 1MB, 1)
$zipMb = [math]::Round((Get-Item $zip).Length / 1MB, 1)
Write-Host ""
Write-Host "Hazır:" -ForegroundColor Green
Write-Host "  $zip  ($zipMb MB, açılmış $folderMb MB)"
Write-Host "  SHA-256: $hash"
