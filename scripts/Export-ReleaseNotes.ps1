#Requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string] $Tag,
    [Parameter(Mandatory)]
    [string] $OutputPath,
    [string] $ReleasePath = (Join-Path (Split-Path $PSScriptRoot -Parent) 'RELEASE.md'),
    [string] $Repository,
    [string] $VirusTotalReportUrl
)

$ErrorActionPreference = 'Stop'
$version = $Tag -replace '^v', ''
$notes = (Get-Content -LiteralPath $ReleasePath -Raw).Trim()

if ($Repository -or $VirusTotalReportUrl) {
    if ($Repository -notmatch '^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$') { throw 'A GitHub owner/repository is required for release badges.' }
    if ($VirusTotalReportUrl -notmatch '^https://www\.virustotal\.com/gui/file/[a-fA-F0-9]{64}$') {
        throw 'A VirusTotal file report URL is required for the Passed badge.'
    }
    $assetName = "AnyFSE.Installer.$version.exe"
    $encodedTag = [Uri]::EscapeDataString($Tag)
    $encodedAsset = [Uri]::EscapeDataString($assetName)
    $label = [Uri]::EscapeDataString("AnyFSE Installer v.$version")
    $downloadUrl = "https://github.com/$Repository/releases/download/$encodedTag/$encodedAsset"
    $downloadBadge = "https://img.shields.io/github/downloads/$Repository/$encodedTag/${encodedAsset}?style=plastic&displayAssetName=false&label=$label"
    $virusTotalBadge = 'https://img.shields.io/badge/VirusTotal-Passed-brightgreen?style=plastic'
    $download = "📦 Download: [$assetName]($downloadUrl)"
    $badges = "[![$Tag]($downloadBadge)]($downloadUrl) [![VirusTotal | Passed]($virusTotalBadge)]($VirusTotalReportUrl)"
    $notes = "$badges`n`n$download`n`n$notes"
}

$destination = [IO.Path]::GetFullPath($OutputPath)
[void][IO.Directory]::CreateDirectory((Split-Path $destination -Parent))
[IO.File]::WriteAllText($destination, $notes + "`n", [Text.UTF8Encoding]::new($false))
Write-Host "Exported release notes for $Tag to $OutputPath"
