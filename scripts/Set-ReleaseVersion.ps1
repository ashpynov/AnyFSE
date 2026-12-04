#Requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string] $Tag,
    [string] $VersionPath = (Join-Path (Split-Path $PSScriptRoot -Parent) 'AnyFSE.Version.props')
)

$ErrorActionPreference = 'Stop'
if ($Tag -notmatch '^v([0-9]+\.[0-9]+\.[0-9]+)$') { throw "Expected a version tag such as v0.90.27; received '$Tag'." }
$version = $Matches[1]
$document = [Xml.XmlDocument]::new()
$document.PreserveWhitespace = $true
$document.Load([IO.Path]::GetFullPath($VersionPath))
$versionNode = $document.SelectSingleNode('/*[local-name()="Project"]/*[local-name()="PropertyGroup"]/*[local-name()="AssemblyVersion"]')
$versionNode.InnerText = $version
$document.Save([IO.Path]::GetFullPath($VersionPath))
Write-Host "Set AssemblyVersion to $version from tag $Tag"
Write-Output $version
