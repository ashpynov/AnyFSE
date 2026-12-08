param(
    [Parameter(Mandatory)]
    [ValidateSet('x64', 'x86')]
    [string] $Architecture,
    [Parameter(ValueFromRemainingArguments)]
    [string[]] $CompilerArguments
)
$ErrorActionPreference = 'Stop'
if (!$env:VCToolsInstallDir) { throw 'Visual Studio developer environment is not initialized' }
$compiler = Join-Path $env:VCToolsInstallDir "bin/Hostx64/$Architecture/cl.exe"
if (!(Test-Path -LiteralPath $compiler)) { throw "Compiler is missing: $compiler" }
& $compiler @CompilerArguments
exit $LASTEXITCODE
