param(
    [string]$CompilerPath = ".\build\Debug\cppcomp.exe"
)

$ErrorActionPreference = "Stop"

$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
if ([System.IO.Path]::IsPathRooted($CompilerPath)) {
    $compiler = Resolve-Path -Path $CompilerPath -ErrorAction SilentlyContinue
} else {
    $compiler = Resolve-Path -Path (Join-Path $repoRoot $CompilerPath) -ErrorAction SilentlyContinue
}

if (-not $compiler) {
    Write-Error "Compiler executable not found: $CompilerPath"
    exit 1
}

function Invoke-Compiler {
    param(
        [string]$Executable,
        [string]$InputPath
    )

    $startInfo = [System.Diagnostics.ProcessStartInfo]::new()
    $startInfo.FileName = $Executable
    $startInfo.Arguments = "`"$InputPath`""
    $startInfo.RedirectStandardOutput = $true
    $startInfo.RedirectStandardError = $true
    $startInfo.UseShellExecute = $false
    $startInfo.CreateNoWindow = $true

    $process = [System.Diagnostics.Process]::new()
    $process.StartInfo = $startInfo
    [void]$process.Start()

    $stdout = $process.StandardOutput.ReadToEnd()
    $stderr = $process.StandardError.ReadToEnd()
    $process.WaitForExit()

    return @{
        ExitCode = $process.ExitCode
        Output = $stdout + $stderr
    }
}

$cases = @(
    @{
        Name = "valid_basic"
        File = "tests\cli\valid_basic.cpp"
        ExpectSuccess = $true
        ExpectedText = "Compilation successful."
    },
    @{
        Name = "valid_control_flow"
        File = "tests\cli\valid_control_flow.cpp"
        ExpectSuccess = $true
        ExpectedText = "Compilation successful."
    },
    @{
        Name = "valid_print"
        File = "tests\cli\valid_print.cpp"
        ExpectSuccess = $true
        ExpectedText = "Compilation successful."
    },
    @{
        Name = "invalid_syntax"
        File = "tests\cli\invalid_syntax.cpp"
        ExpectSuccess = $false
        ExpectedText = "Compilation stopped: parser errors."
    },
    @{
        Name = "invalid_undeclared"
        File = "tests\cli\invalid_undeclared.cpp"
        ExpectSuccess = $false
        ExpectedText = "Undeclared identifier"
    },
    @{
        Name = "invalid_return"
        File = "tests\cli\invalid_return.cpp"
        ExpectSuccess = $false
        ExpectedText = "Return type mismatch"
    }
)

$failures = 0

foreach ($case in $cases) {
    $inputPath = Join-Path $repoRoot $case.File
    $result = Invoke-Compiler -Executable $compiler -InputPath $inputPath
    $output = $result.Output
    $exitCode = $result.ExitCode
    $passedExitCode = if ($case.ExpectSuccess) { $exitCode -eq 0 } else { $exitCode -ne 0 }
    $passedText = $output.Contains($case.ExpectedText)

    if ($passedExitCode -and $passedText) {
        Write-Host "[PASS] $($case.Name)"
        continue
    }

    $failures++
    Write-Host "[FAIL] $($case.Name)"
    Write-Host "  File: $($case.File)"
    Write-Host "  Exit code: $exitCode"
    Write-Host "  Expected success: $($case.ExpectSuccess)"
    Write-Host "  Expected text: $($case.ExpectedText)"
    Write-Host "  Output:"
    Write-Host $output
}

if ($failures -gt 0) {
    Write-Host "$failures test(s) failed."
    exit 1
}

Write-Host "All CLI tests passed."
