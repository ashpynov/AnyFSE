$ErrorActionPreference = 'Stop'
$repositoryRoot = Split-Path $PSScriptRoot -Parent
$testRoot = Join-Path $repositoryRoot 'build/pri-tests'
$fixtureRoot = Join-Path $testRoot 'fixture'
New-Item -ItemType Directory -Force -Path $testRoot, $fixtureRoot | Out-Null
Copy-Item -LiteralPath (Join-Path $repositoryRoot 'Assets') -Destination $fixtureRoot -Recurse -Force
foreach ($oldFile in @('resources.pri', 'resources.xml')) {
    $oldIndex = Join-Path $fixtureRoot $oldFile
    if (Test-Path -LiteralPath $oldIndex) { Remove-Item -LiteralPath $oldIndex }
}
$sourceImage = Join-Path $fixtureRoot 'Assets/Square44x44Logo.png'
foreach ($name in @('Mixed.png', 'Mixed.targetsize-32_theme-dark_altform-unplated.png',
    'MixedScale.png', 'MixedScale.scale-125_theme-light_altform-colorful.png')) {
    Copy-Item -LiteralPath $sourceImage -Destination (Join-Path $fixtureRoot "Assets/$name") -Force
}
foreach ($scale in @(50, 75, 99, 100, 101, 150, 199, 201, 300, 400, 999, 1000)) {
    Copy-Item -LiteralPath $sourceImage -Destination (Join-Path $fixtureRoot "Assets/MixedScale.scale-$scale.png") -Force
}
$makePri = Join-Path $env:WindowsSdkDir "bin/$($env:WindowsSDKVersion.TrimEnd('\'))/x64/makepri.exe"
if (!(Test-Path -LiteralPath $makePri)) { throw "MakePri is missing: $makePri" }
$config = Join-Path $testRoot 'priconfig.xml'
& $makePri createconfig /cf $config /dq en-US /o | Out-Null
if ($LASTEXITCODE) { throw 'MakePri createconfig failed' }
[xml] $configuration = Get-Content -LiteralPath $config -Raw
[void] $configuration.resources.RemoveChild($configuration.resources.packaging)
$configuration.Save($config)
$reference = Join-Path $testRoot 'reference.pri'
& $makePri new /pr $fixtureRoot /cf $config /of $reference /in AnyFSE.PriTest /o | Out-Null
if ($LASTEXITCODE) { throw 'MakePri reference generation failed' }
& $makePri dump /if $reference /of (Join-Path $testRoot 'reference.xml') /dt detailed /o | Out-Null
if ($LASTEXITCODE) { throw 'MakePri reference dump failed' }

Push-Location $testRoot
try {
    & cl.exe /nologo /EHsc /std:c++17 /DUNICODE /D_UNICODE "/I$repositoryRoot/src" /Fe:PriIndexerTest.exe `
        "$repositoryRoot/tests/PriIndexerTest.cpp" "$repositoryRoot/src/Tools/PriIndexer.cpp" "$repositoryRoot/src/Tools/Unicode.cpp"
    if ($LASTEXITCODE) { throw 'PRI test compilation failed' }
    & ./PriIndexerTest.exe $testRoot
    if ($LASTEXITCODE) { throw 'PNG qualifier parsing tests failed' }
} finally { Pop-Location }

foreach ($name in @('generated', 'legacy')) {
    $inputPri = if ($name -eq 'generated') { Join-Path $fixtureRoot 'resources.pri' } else { Join-Path $testRoot 'legacy.pri' }
    & $makePri dump /if $inputPri /of (Join-Path $testRoot "$name.xml") /dt detailed /o | Out-Null
    if ($LASTEXITCODE) { throw "MakePri could not read $name.pri" }
}
function Get-Candidates([string] $File) {
    [xml] $dump = Get-Content -LiteralPath $File -Raw
    foreach ($resource in $dump.SelectNodes('//NamedResource')) {
        foreach ($candidate in $resource.Candidate) {
            $qualifiers = @($candidate.QualifierSet.Qualifier | Where-Object { $_ } | ForEach-Object {
                '{0}={1}:{2}:{3}' -f $_.name, $_.value, $_.priority, $_.scoreAsDefault
            } | Sort-Object)
            '{0}|{1}|{2}' -f $resource.uri, $candidate.Value, ($qualifiers -join ',')
        }
    }
}
$expected = @(Get-Candidates (Join-Path $testRoot 'reference.xml') | Sort-Object)
$actual = @(Get-Candidates (Join-Path $testRoot 'generated.xml') | Sort-Object)
$differences = Compare-Object $expected $actual
if ($differences) {
    $differences | Format-Table -AutoSize | Out-String | Write-Host
    throw 'Generated PRI candidates differ from MakePri'
}
$legacy = @(Get-Candidates (Join-Path $testRoot 'legacy.xml'))
if ($legacy.Count -ne 3 -or !($legacy -match 'AlternateForm=UNPLATED') -or !($legacy -match 'AlternateForm=LIGHTUNPLATED')) {
    throw 'Explicit alternate-form candidates were not preserved'
}
Write-Host "PRI matches MakePri: $($actual.Count) candidates, including combined qualifiers."
