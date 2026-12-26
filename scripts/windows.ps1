# Package the Qt Widgets runtime used by the x64 MinSizeRel build.
param(
    [Parameter(Mandatory)][string] $Executable,
    [Parameter(Mandatory)][string] $QtRoot,
    [Parameter(Mandatory)][string] $Destination
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsRoot = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsRoot) { throw 'Visual Studio x64 C++ tools were not found.' }
$runtime = Get-ChildItem "$vsRoot\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT" -Directory |
    Sort-Object { [version]$_.Parent.Parent.Name } -Descending | Select-Object -First 1
if (-not $runtime) { throw 'The x64 Visual C++ runtime was not found.' }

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
Copy-Item -LiteralPath "$root\README.md" -Destination $Destination
Copy-Item -Recurse -LiteralPath "$root\third_party\qt" -Destination "$Destination\licenses"
if (Test-Path -LiteralPath "$QtRoot\sbom") {
    Compress-Archive -Path "$QtRoot\sbom\qtbase-*.spdx", "$QtRoot\sbom\qttranslations-*.spdx" -DestinationPath "$Destination\licenses\Qt-inventories.zip"
}
