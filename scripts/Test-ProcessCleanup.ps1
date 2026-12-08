$ErrorActionPreference = 'Stop'
$repositoryRoot = Split-Path $PSScriptRoot -Parent
$testRoot = Join-Path $repositoryRoot 'build/process-cleanup-tests'
New-Item -ItemType Directory -Force -Path $testRoot | Out-Null
Push-Location $testRoot
try {
    & cl.exe /nologo /EHsc /std:c++17 /DUNICODE /D_UNICODE "/I$repositoryRoot/src" /Fe:ProcessCleanupTest.exe `
        "$repositoryRoot/tests/ProcessCleanupTest.cpp" /link user32.lib shell32.lib
    if ($LASTEXITCODE) { throw 'Process cleanup test compilation failed' }
    foreach ($scenario in @('success', 'denied', 'terminate-denied', 'timeout', 'gone', 'snapshot-failed', 'enumeration-failed', 'no-privilege', 'empty')) {
        & ./ProcessCleanupTest.exe $scenario
        if ($LASTEXITCODE) { throw "Process cleanup scenario failed: $scenario" }
    }
} finally { Pop-Location }
