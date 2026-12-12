#Requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string] $Directory,
    [switch] $Installer,
    [ValidateNotNullOrEmpty()]
    [string] $InstallerName = 'AnyFSE.Installer.*.exe',
    [string] $Subject,
    [AllowEmptyString()]
    [string] $TimestampUrl = 'http://timestamp.digicert.com'
)

$ErrorActionPreference = 'Stop'
if (-not $Subject) {
    if ([string]::IsNullOrWhiteSpace($env:SIGNING_PFX_BASE64)) { throw 'Specify -Subject or configure SIGNING_PFX_BASE64.' }
    if ([string]::IsNullOrEmpty($env:SIGNING_PFX_PASSWORD)) { throw 'SIGNING_PFX_PASSWORD is not configured.' }
}

function Find-CodeSigningCertificate([string] $CertificateSubject) {
    $now = Get-Date
    $matches = @(foreach ($location in @('CurrentUser', 'LocalMachine')) {
        foreach ($candidate in Get-ChildItem -LiteralPath "Cert:\$location" -Recurse) {
            if ($candidate.Subject -ne $CertificateSubject -or -not $candidate.HasPrivateKey -or
                $candidate.NotBefore -gt $now -or $candidate.NotAfter -le $now) { continue }
            $constraints = $candidate.Extensions | Where-Object { $_.Oid.Value -eq '2.5.29.19' }
            if ($constraints -and $constraints.CertificateAuthority) { continue }
            $usage = $candidate.Extensions | Where-Object { $_.Oid.Value -eq '2.5.29.37' }
            if (-not $usage -or $usage.EnhancedKeyUsages.Value -notcontains '1.3.6.1.5.5.7.3.3') { continue }
            [pscustomobject]@{
                Certificate = $candidate
                Location = $location
                Store = Split-Path -Path $candidate.PSParentPath -Leaf
            }
        }
    })
    $selected = $matches | Sort-Object -Property @{ Expression = { $_.Certificate.NotAfter }; Descending = $true },
        @{ Expression = { $_.Certificate.NotBefore }; Descending = $true }, Location, Store,
        @{ Expression = { $_.Certificate.Thumbprint } } | Select-Object -First 1
    if (-not $selected) {
        throw "No valid end-entity code-signing certificate with a private key was found for Subject: $CertificateSubject"
    }
    return $selected
}

if ($Installer) {
    $files = @(Get-ChildItem -LiteralPath $Directory -Filter $InstallerName -File)
    if ($files.Count -ne 1) { throw 'Expected exactly one installer to sign.' }
} else {
    $names = 'AnyFSE.exe', 'AnyFSE.Settings.dll', 'AnyFSE.Register.dll', 'AnyFSE.ACSEFilterHook.dll', 'AnyFSE.ACSEFilterInjector.exe', 'unins000.exe'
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
    if ($Subject) {
        $selected = Find-CodeSigningCertificate $Subject
        $arguments = @('sign', '/s', $selected.Store, '/sha1', $selected.Certificate.Thumbprint, '/fd', 'SHA256')
        if ($selected.Location -eq 'LocalMachine') { $arguments += '/sm' }
        Write-Host "Using certificate '$Subject' ($($selected.Certificate.Thumbprint)) from $($selected.Location)/$($selected.Store)."
    } else {
        [IO.File]::WriteAllBytes($pfxPath, [Convert]::FromBase64String($env:SIGNING_PFX_BASE64))
        $arguments = @('sign', '/f', $pfxPath, '/p', $env:SIGNING_PFX_PASSWORD, '/fd', 'SHA256')
    }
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
