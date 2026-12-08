$ErrorActionPreference = 'Stop'
$repositoryRoot = Split-Path $PSScriptRoot -Parent
$testRoot = Join-Path $repositoryRoot 'build/user-path-tests'
New-Item -ItemType Directory -Force -Path $testRoot | Out-Null
Push-Location $testRoot
try {
    & cl.exe /nologo /EHsc /std:c++17 /DUNICODE /D_UNICODE "/I$repositoryRoot/src" /Fe:UserPathsTest.exe "$repositoryRoot/tests/UserPathsTest.cpp"
    if ($LASTEXITCODE) { throw 'User path test compilation failed' }
    foreach ($scenario in @('normal', 'elevated', 'impersonated', 'headless', 'denied')) {
        & ./UserPathsTest.exe $scenario
        if ($LASTEXITCODE) { throw "User path scenario failed: $scenario" }
    }
} finally { Pop-Location }
