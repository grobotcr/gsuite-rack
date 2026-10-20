#requires -Version 7.0
[CmdletBinding()]
param([switch]$WithoutAsio)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Set-Location -LiteralPath $PSScriptRoot
if (-not $IsWindows) { throw 'Este comando requiere Windows y PowerShell 7.' }
foreach ($toolName in @('cmake', 'git')) {
    if (-not (Get-Command $toolName -ErrorAction SilentlyContinue)) {
        throw "Falta $toolName. Instala CMake, Git y Visual Studio Build Tools con C++."
    }
}
$asioFlag = if ($WithoutAsio) { 'OFF' } else { 'ON' }
& cmake -S . -B build-windows -A x64 "-DGSUITE_WITH_ASIO=$asioFlag" -DBUILD_TESTING=ON -DGSUITE_TEST_VST3=ON
if ($LASTEXITCODE -ne 0) { throw 'Fallo al configurar el proyecto.' }
& cmake --build build-windows --config Release --parallel 2
if ($LASTEXITCODE -ne 0) { throw 'Fallo al compilar GSUITE RACK.' }
& ctest --test-dir build-windows -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Fallaron las pruebas de ruteo.' }
$exePath = Join-Path $PSScriptRoot 'build-windows/GSuiteRack_artefacts/Release/GSUITE RACK.exe'
if (-not (Test-Path -LiteralPath $exePath -PathType Leaf)) { throw 'No se encontro el ejecutable.' }
# Test startup in scanner mode with a nonexistent request: expected exit code 3.
$missingRequest = Join-Path ([IO.Path]::GetTempPath()) ([Guid]::NewGuid().ToString('N') + '.missing')
$scanOutput = $missingRequest + '.result'
$processInfo = [Diagnostics.ProcessStartInfo]::new()
$processInfo.FileName = $exePath
$processInfo.UseShellExecute = $false
$processInfo.CreateNoWindow = $true
foreach ($argument in @('--gsuite-scan', $missingRequest, $scanOutput)) {
    $processInfo.ArgumentList.Add($argument)
}
$smokeProcess = [Diagnostics.Process]::Start($processInfo)
if (-not $smokeProcess.WaitForExit(15000)) {
    $smokeProcess.Kill()
    throw 'El arranque del proceso de escaneo excedio el tiempo limite.'
}
$smokeProcess.Refresh()
if ($smokeProcess.ExitCode -ne 3) {
    throw "El test de arranque devolvio $($smokeProcess.ExitCode); se esperaba 3."
}
$fixture = Join-Path $PSScriptRoot 'build-windows/GSuiteTestEffect_artefacts/Release/VST3/GSUITE Test Effect.vst3'
$snapshot = Join-Path $PSScriptRoot 'build-windows/GSUITE-RACK-0.4-Overview.png'
$uiInfo = [Diagnostics.ProcessStartInfo]::new()
$uiInfo.FileName = $exePath
$uiInfo.UseShellExecute = $false
foreach ($argument in @('--gsuite-ui-test', $fixture, $snapshot)) { $uiInfo.ArgumentList.Add($argument) }
$uiProcess = [Diagnostics.Process]::Start($uiInfo)
if (-not $uiProcess.WaitForExit(120000)) { $uiProcess.Kill(); throw 'El test VST3/editor excedio el tiempo limite.' }
$uiProcess.Refresh()
if ($uiProcess.ExitCode -ne 0) { throw "El test VST3/editor fallo con codigo $($uiProcess.ExitCode)." }
if (-not (Test-Path -LiteralPath $snapshot)) { throw 'Falta la captura de la interfaz.' }
Write-Host 'VST3 UI regression passed: scan/load/native+generic editors/process/session/snapshot.'
$packageDir = Join-Path $PSScriptRoot 'dist/GSUITE-RACK-Windows-0.4-Prueba'
New-Item -ItemType Directory -Path $packageDir -Force | Out-Null
Copy-Item -LiteralPath $exePath -Destination (Join-Path $packageDir 'GSUITE RACK.exe') -Force
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'LEEME-WINDOWS.md') -Destination $packageDir -Force
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'LICENSE') -Destination $packageDir -Force
$zipPath = Join-Path $PSScriptRoot 'dist/GSUITE-RACK-Windows-0.4-Prueba.zip'
Compress-Archive -Path (Join-Path $packageDir '*') -DestinationPath $zipPath -Force
Get-FileHash -LiteralPath $zipPath -Algorithm SHA256
Write-Host "Paquete creado: $zipPath"
