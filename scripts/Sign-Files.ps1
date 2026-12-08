#Requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string] $Directory,
    [switch] $Installer,
    [AllowEmptyString()]
    [string] $TimestampUrl = 'http://timestamp.digicert.com'
)

$ErrorActionPreference = 'Stop'
if ([string]::IsNullOrWhiteSpace($env:SIGNING_PFX_BASE64)) { throw 'SIGNING_PFX_BASE64 is not configured.' }
if ([string]::IsNullOrEmpty($env:SIGNING_PFX_PASSWORD)) { throw 'SIGNING_PFX_PASSWORD is not configured.' }

if ($Installer) {
    $files = @(Get-ChildItem -LiteralPath $Directory -Filter 'AnyFSE.Installer.*.exe' -File)
    if ($files.Count -ne 1) { throw 'Expected exactly one installer to sign.' }
} else {
    $names = 'AnyFSE.exe', 'AnyFSE.Elevated.exe', 'AnyFSE.Settings.dll', 'AnyFSE.ACSEFilterHook.dll', 'AnyFSE.ACSEFilterInjector.exe', 'unins000.exe'
    $files = @($names | ForEach-Object { Get-Item -LiteralPath (Join-Path $Directory $_) })
}

$projectPath = Join-Path (Split-Path $PSScriptRoot -Parent) 'AnyFSE.Installer.vcxproj'
$project = [xml](Get-Content -LiteralPath $projectPath -Raw)
$sdkVersion = $project.SelectSingleNode('//*[local-name()="WindowsTargetPlatformVersion"]').InnerText
$sdkRoot = if ($env:WindowsSdkDir) { $env:WindowsSdkDir } else { Join-Path ${env:ProgramFiles(x86)} 'Windows Kits/10' }
$signTool = Join-Path $sdkRoot "bin/$sdkVersion/x64/signtool.exe"
if (-not (Test-Path -LiteralPath $signTool -PathType Leaf)) { throw "Windows SDK SignTool was not found: $signTool" }

$temporaryDirectory = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { [IO.Path]::GetTempPath() }
$pfxPath = Join-Path $temporaryDirectory ("AnyFSE-signing-{0}.pfx" -f [Guid]::NewGuid())
try {
    [IO.File]::WriteAllBytes($pfxPath, [Convert]::FromBase64String($env:SIGNING_PFX_BASE64))
    $arguments = @('sign', '/f', $pfxPath, '/p', $env:SIGNING_PFX_PASSWORD, '/fd', 'SHA256')
    if ($TimestampUrl) { $arguments += @('/tr', $TimestampUrl, '/td', 'SHA256') }
    foreach ($file in $files) {
        Write-Host "Signing $($file.Name)"
        & $signTool @arguments $file.FullName
        if ($LASTEXITCODE -ne 0) { throw "SignTool failed for $($file.Name) with exit code $LASTEXITCODE." }
    }
} finally {
    if (Test-Path -LiteralPath $pfxPath) { Remove-Item -LiteralPath $pfxPath -Force }
    $arguments = $null
}
