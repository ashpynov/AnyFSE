#Requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string] $Label
)

$ErrorActionPreference = 'Stop'
$repositoryRoot = Split-Path $PSScriptRoot -Parent
$taskFile = Join-Path $repositoryRoot '.vscode/tasks.json'
$taskConfiguration = Get-Content -LiteralPath $taskFile -Raw | ConvertFrom-Json
$shell = $taskConfiguration.windows.options.shell
if (-not $shell.executable -or -not $shell.args) {
    throw "Windows shell setup is missing from $taskFile"
}

function Expand-WorkspaceFolder([string] $Value) {
    return $Value.Replace('${workspaceFolder}', $repositoryRoot)
}

$completed = [Collections.Generic.HashSet[string]]::new()
$active = [Collections.Generic.HashSet[string]]::new()
function Invoke-ConfiguredTask([string] $TaskLabel) {
    if ($completed.Contains($TaskLabel)) { return }
    if (-not $active.Add($TaskLabel)) { throw "Circular task dependency: $TaskLabel" }
    $task = @($taskConfiguration.tasks | Where-Object label -EQ $TaskLabel)
    if ($task.Count -ne 1) { throw "Expected exactly one build task with label: $TaskLabel" }
    $task = $task[0]
    foreach ($dependency in $task.dependsOn) {
        Invoke-ConfiguredTask $dependency
    }

    # Task commands are trusted repository code. Quote each argument for cmd.exe.
    $command = Expand-WorkspaceFolder $task.command
    $arguments = @($task.args | ForEach-Object { '"' + (Expand-WorkspaceFolder $_) + '"' })
    $setupArguments = @($shell.args | ForEach-Object { Expand-WorkspaceFolder $_ })
    $startInfo = [Diagnostics.ProcessStartInfo]::new()
    $startInfo.FileName = Expand-WorkspaceFolder $shell.executable
    $startInfo.WorkingDirectory = $repositoryRoot
    if ($task.options.cwd) { $startInfo.WorkingDirectory = Expand-WorkspaceFolder $task.options.cwd }
    # Outer quotes preserve cmd.exe /C commands beginning with a quoted setup path.
    $startInfo.Arguments = $setupArguments[0] + ' "' + (($setupArguments | Select-Object -Skip 1) -join ' ') +
        ' "' + $command + '" ' + ($arguments -join ' ') + '"'
    $startInfo.UseShellExecute = $false
    Write-Host "Running task: $TaskLabel"
    $process = [Diagnostics.Process]::Start($startInfo)
    $process.WaitForExit()
    if ($process.ExitCode -ne 0) { throw "Task '$TaskLabel' failed with exit code $($process.ExitCode)." }
    [void] $active.Remove($TaskLabel)
    [void] $completed.Add($TaskLabel)
}

Invoke-ConfiguredTask $Label
