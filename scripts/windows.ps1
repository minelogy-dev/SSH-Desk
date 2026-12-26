# SPDX-FileCopyrightText: 2026 minelogy-dev
# SPDX-License-Identifier: MIT

# Run from the project root after building the selected MinSizeRel target.
param(
    [Parameter(Mandatory)][string] $Executable,
    [Parameter(Mandatory)][string] $QtRoot,
    [ValidateSet('x64','arm64')][string] $Arch = 'x64'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$Destination = Join-Path $root 'dist'
$version = (Select-String -Path build/CMakeCache.txt -Pattern '^CMAKE_PROJECT_VERSION:STATIC=(.+)$').Matches[0].Groups[1].Value
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw 'Missing version from CMake.' }
function Test-PeArchitecture([string] $Path) {
    $data = [System.IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Path).Path)
    $offset = [BitConverter]::ToInt32($data, 60)
    $machine = [BitConverter]::ToUInt16($data, $offset + 4)
    $expected = if ($Arch -eq 'arm64') { 0xAA64 } else { 0x8664 }
    if ($machine -ne $expected) { throw "Unexpected machine type $machine in $Path" }
}
Test-PeArchitecture $Executable
Test-PeArchitecture "$QtRoot\bin\Qt6Core.dll"
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$tools = if ($Arch -eq 'arm64') { 'ARM64' } else { 'x86.x64' }
$vsRoot = & $vswhere -latest -products '*' -requires "Microsoft.VisualStudio.Component.VC.Tools.$tools" -property installationPath
if (-not $vsRoot) { throw "Visual Studio $Arch C++ tools were not found." }
$runtime = Get-ChildItem "$vsRoot\VC\Redist\MSVC\*\$Arch\Microsoft.VC*.CRT" -Directory |
    Sort-Object { [version]$_.Parent.Parent.Name } -Descending | Select-Object -First 1
if (-not $runtime) { throw "The $Arch Visual C++ runtime was not found." }

New-Item -ItemType Directory -Path $Destination | Out-Null
New-Item -ItemType Directory -Path "$Destination\platforms", "$Destination\translations" | Out-Null
Copy-Item -LiteralPath $Executable -Destination "$Destination\SshDesk.exe"
foreach ($module in 'Core', 'Gui', 'Widgets') {
    Copy-Item -LiteralPath "$QtRoot\bin\Qt6$module.dll" -Destination $Destination
}
Copy-Item -LiteralPath "$QtRoot\plugins\platforms\qwindows.dll" -Destination "$Destination\platforms"
Copy-Item -LiteralPath "$QtRoot\translations\qtbase_zh_CN.qm" -Destination "$Destination\translations"
foreach ($dll in 'msvcp140.dll', 'msvcp140_1.dll', 'msvcp140_2.dll', 'vcruntime140.dll', 'vcruntime140_1.dll') {
    Copy-Item -LiteralPath (Join-Path $runtime.FullName $dll) -Destination $Destination
}
Set-Content -Path "$Destination\qt.conf" -Encoding ascii -Value @('[Paths]', 'Prefix=.', 'Plugins=.', 'Translations=translations')
Copy-Item -LiteralPath "$root\README.md", "$root\README.en.md", "$root\LICENSE" -Destination $Destination
Copy-Item -Recurse -LiteralPath "$root\third_party\qt" -Destination "$Destination\licenses"
if (Test-Path -LiteralPath "$QtRoot\sbom") {
    Compress-Archive -Path "$QtRoot\sbom\qtbase-*.spdx", "$QtRoot\sbom\qttranslations-*.spdx" -DestinationPath "$Destination\licenses\Qt-inventories.zip"
}

$nsis = Join-Path ${env:ProgramFiles(x86)} 'NSIS\makensis.exe'
if (-not (Test-Path -LiteralPath $nsis)) {
    choco install nsis -y --no-progress
    if ($LASTEXITCODE) { throw 'NSIS installation failed.' }
}
# Delete only files from the build manifest when uninstalling.
Get-ChildItem $Destination -Recurse -File | ForEach-Object {
    'Delete "$INSTDIR\' + [IO.Path]::GetRelativePath($Destination, $_.FullName) + '"'
} | Set-Content -Encoding ascii build/remove-files.nsh
New-Item -ItemType Directory -Path packages | Out-Null
$base = "SSH-Desk-$version-windows-$Arch"
Compress-Archive -Path "$Destination\*" -DestinationPath "packages\$base.zip"
& $nsis /V2 "/DARCH=$Arch" "/DVERSION=$version" scripts/windows.nsi
if ($LASTEXITCODE) { throw 'Failed to create installer.' }
& $nsis /V2 "/DARCH=$Arch" "/DVERSION=$version" /DPORTABLE scripts/windows.nsi
if ($LASTEXITCODE) { throw 'Failed to create portable executable.' }

# Only exercise the installer on a disposable GitHub-hosted worker.
if ($env:GITHUB_ACTIONS -eq 'true' -and $env:SSH_DESK_PACKAGE_TEST -eq '1') {
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    $env:QT_PLUGIN_PATH = $null
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = $null
    function Invoke-PackageCheck([string] $Program, [string] $Parameters) {
        $process = Start-Process -FilePath $Program -ArgumentList $Parameters -WindowStyle Hidden -PassThru
        if (-not $process.WaitForExit(60000) -or $process.ExitCode -ne 0) {
            throw "Package verification failed for $Program ($($process.ExitCode))."
        }
    }
    Invoke-PackageCheck "packages\$base-portable.exe" '--version'
    Invoke-PackageCheck "packages\$base-setup.exe" '/S'
    $installed = Join-Path $env:LOCALAPPDATA 'Programs\SSH Desk'
    Test-PeArchitecture "$installed\SshDesk.exe"
    Invoke-PackageCheck "$installed\SshDesk.exe" '--version'
    Invoke-PackageCheck "$installed\Uninstall.exe" "/S _?=$installed"
}
