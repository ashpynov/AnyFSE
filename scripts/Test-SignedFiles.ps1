#Requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string] $Directory,
    [switch] $Installer
)

$ErrorActionPreference = 'Stop'
$files = @(Get-ChildItem -LiteralPath $Directory -File -Recurse)
if ($Installer) {
    if ($files.Count -ne 1 -or $files[0].Name -notlike 'AnyFSE.Installer.*.exe') {
        throw 'Expected exactly one AnyFSE installer from SignPath.'
    }
} else {
    $names = @('AnyFSE.exe', 'AnyFSE.UI.dll', 'AnyFSE.ACSEFilterHook.dll', 'AnyFSE.ACSEFilterInjector.exe', 'unins000.exe')
    if ($files.Count -ne $names.Count) { throw 'Expected exactly five binaries from SignPath.' }
    foreach ($name in $names) {
        if (-not (Test-Path -LiteralPath (Join-Path $Directory $name) -PathType Leaf)) {
            throw "Missing signed binary: $name"
        }
    }
}

foreach ($file in $files) {
    $signature = Get-AuthenticodeSignature -LiteralPath $file.FullName
    if ($signature.Status -ne 'Valid' -or -not $signature.SignerCertificate) {
        throw "Invalid signature for $($file.Name): $($signature.Status) - $($signature.StatusMessage)"
    }
    Write-Host "$($file.Name): signed by $($signature.SignerCertificate.Subject)"
}
