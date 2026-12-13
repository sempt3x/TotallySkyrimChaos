# Builds TotallySkyrimChaos.dll and the config tool TotallySkyrimChaos-Konfig.exe.
#   .\build.ps1                                   -> build/mod + dist/TotallySkyrimChaos-<version>.zip
#   .\build.ps1 -DeployDir "C:\MO2\mods\Totally Skyrim Chaos"   -> additionally copy into that MO2 mod folder
param(
	[string]$DeployDir = "",
	[switch]$Fresh
)

# 'Continue': CMake prints status messages to stderr, which Windows PowerShell 5.1 would
# otherwise treat as fatal errors. Failures are detected through $LASTEXITCODE instead.
$ErrorActionPreference = 'Continue'
Set-Location $PSScriptRoot

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsPath = $null
if (Test-Path $vswhere) {
	$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
}

if (-not $env:VCPKG_ROOT) {
	if (-not $vsPath) { throw 'VCPKG_ROOT is not set and no Visual Studio installation with C++ tools was found.' }
	$env:VCPKG_ROOT = Join-Path $vsPath 'VC\vcpkg'
}

$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake -and $vsPath) {
	$cmake = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
}
if (-not $cmake -or -not (Test-Path $cmake)) { throw 'cmake.exe not found.' }

# Config tool (C#, WPF on .NET 10) published as a single .exe into build/tool; CMake packs it into the mod folder and the zip.
$dotnet = (Get-Command dotnet -ErrorAction SilentlyContinue).Source
if ($dotnet) {
	& $dotnet publish "$PSScriptRoot\tools\ConfigTool\ConfigTool.csproj" -c Release -o "$PSScriptRoot\build\tool" --nologo -v:minimal
	if ($LASTEXITCODE -ne 0) { throw "Config tool build failed ($LASTEXITCODE)" }
} else {
	Write-Warning '.NET 10 SDK not found: the config tool is skipped, the plugin is still built.'
}

$configureArgs = @('--preset', 'release')
if ($Fresh) { $configureArgs += '--fresh' }
if ($DeployDir) { $configureArgs += "-DTSC_DEPLOY_DIR=$DeployDir" }

& $cmake @configureArgs
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)" }

& $cmake --build --preset release
if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)" }

Write-Host ''
Write-Host 'Fertig:' -ForegroundColor Green
Write-Host "  Mod-Ordner : $PSScriptRoot\build\mod"
Get-ChildItem "$PSScriptRoot\dist\*.zip" | ForEach-Object { Write-Host "  Zip (MO2)  : $($_.FullName)" }
