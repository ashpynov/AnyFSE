[CmdletBinding()]
param(
    [ValidateSet('Build', 'Run', 'ComparePri')]
    [string] $Mode = 'Run',
    [ValidateSet('x64', 'x86')]
    [string] $Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$repositoryRoot = Split-Path $PSScriptRoot -Parent
$outputRoot = Join-Path $repositoryRoot 'build/tests'
$testRoot = Join-Path $outputRoot 'pri'

if ($Mode -eq 'ComparePri') {
    $fixtureRoot = Join-Path $testRoot 'fixture'
    $makePri = Get-Content -LiteralPath (Join-Path $testRoot 'makepri.path') -Raw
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
    exit 0
}

if ($Mode -eq 'Build') {
    New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null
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
    [IO.File]::WriteAllText((Join-Path $testRoot 'makepri.path'), $makePri, [Text.UTF8Encoding]::new($false))
    $compiler = Join-Path $env:VCToolsInstallDir "bin/Hostx64/$Architecture/cl.exe"
    if (!(Test-Path -LiteralPath $compiler)) { throw "MSVC compiler is missing: $compiler" }
    $flags = @('/nologo', '/EHsc', '/std:c++17', '/Z7', '/Od', '/MTd', '/DUNICODE', '/D_UNICODE', '/FC', "/I$repositoryRoot/src")
    $inputs = @(Get-ChildItem (Join-Path $repositoryRoot 'src'), (Join-Path $repositoryRoot 'tests') -Recurse -File |
        Where-Object Extension -In '.cpp', '.hpp', '.h') + @(Get-Item $PSCommandPath)
    $newestInput = ($inputs | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1).LastWriteTimeUtc
    Push-Location $outputRoot
    try {
        $mainObject = Join-Path $outputRoot 'TestMain.obj'
        if (!(Test-Path -LiteralPath $mainObject) -or (Get-Item $mainObject).LastWriteTimeUtc -lt $newestInput) {
            & $compiler @flags /c /Fo:TestMain.obj "$repositoryRoot/tests/TestMain.cpp"
            if ($LASTEXITCODE) { throw 'doctest runner compilation failed' }
        }
        $targets = @(
            @{ Name = 'ACSEFilter'; Sources = @('tests/ACSEFilterTest.cpp'); Extra = @() },
            @{ Name = 'Options'; Sources = @('tests/OptionsTest.cpp', 'src/Options/Options.cpp'); Extra = @() },
            @{ Name = 'CmdLineDispatch'; Sources = @('tests/CmdLineDispatchTest.cpp', 'src/App/CmdLine.cpp', 'src/Options/Options.cpp'); Extra = @() },
            @{ Name = 'Config'; Sources = @('tests/ConfigTest.cpp', 'src/Configuration/Config.cpp', 'src/Configuration/Config.Launchers.cpp',
                'src/Tools/Unicode.cpp', 'src/Tools/Event.cpp'); Extra = @() },
            @{ Name = 'DevMode'; Sources = @('tests/DevModeTest.cpp'); Extra = @() },
            @{ Name = 'Elevated'; Sources = @('tests/SystemTaskTest.cpp', 'src/Options/Options.cpp'); Extra = @() },
            @{ Name = 'EscalationProtection'; Sources = @('tests/EscalationProtectionTest.cpp'); Extra = @() },
            @{ Name = 'Installer'; Sources = @('tests/InstallerTest.cpp', 'src/Installer/AppRegister/AppRegister.cpp', 'src/Installer/UninstallRegistration.cpp',
                'src/Installer/AppUninstaller/AppUninstaller_Uninstall.cpp', 'src/Tools/Unicode.cpp'); Extra = @() },
            @{ Name = 'InstallModule'; Sources = @('tests/InstallModuleTest.cpp', 'src/AppSettings/AppSettings.cpp', 'src/Options/Options.cpp'); Extra = @() },
            @{ Name = 'Localization'; Sources = @('tests/LocalizationTest.cpp'); Extra = @() },
            @{ Name = 'ProcessCleanup'; Sources = @('tests/ProcessCleanupTest.cpp'); Extra = @() },
            @{ Name = 'PriIndexer'; Sources = @('tests/PriIndexerTest.cpp', 'src/Tools/PriIndexer.cpp', 'src/Tools/Unicode.cpp'); Extra = @() }
        )
        # Paths.cpp caches the effective user ID for the lifetime of a process.
        # Compile each identity scenario separately to preserve this behavior without test-only reset hooks.
        foreach ($scenario in @('normal', 'elevated', 'impersonated', 'headless', 'denied')) {
            $targets += @{ Name = "UserPaths-$scenario"; Sources = @('tests/UserPathsTest.cpp'); Extra = @("/DANYFSE_PATH_SCENARIO=$scenario") }
        }
        foreach ($target in $targets) {
            $executable = Join-Path $outputRoot "$($target.Name).tests.exe"
            if ((Test-Path -LiteralPath $executable) -and (Get-Item $executable).LastWriteTimeUtc -ge $newestInput) { continue }
            $sources = @($target.Sources | ForEach-Object { Join-Path $repositoryRoot $_ })
            & $compiler @flags @($target.Extra) "/Fe:$executable" @sources $mainObject /link /DEBUG /INCREMENTAL:NO user32.lib shell32.lib
            if ($LASTEXITCODE) { throw "Test compilation failed: $($target.Name)" }
        }
    } finally { Pop-Location }
    exit 0
}

$executables = @(Get-ChildItem -LiteralPath $outputRoot -Filter '*.tests.exe' | Sort-Object Name)
if (!$executables.Count) { throw 'No test executables found. Run the Build tests task first.' }
$failed = @()
Push-Location $outputRoot
try {
    foreach ($executable in $executables) {
        & $executable.FullName --no-colors
        if ($LASTEXITCODE) { $failed += $executable.Name }
    }
} finally { Pop-Location }
if ($failed.Count) { throw "Failed test suites: $($failed -join ', ')" }

