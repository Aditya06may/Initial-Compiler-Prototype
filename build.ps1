# PowerShell script to build the compiler and run tests

$ErrorActionPreference = "Stop"

# 1. Locate g++
$gpp = Get-Command g++ -ErrorAction SilentlyContinue
if (-not $gpp) {
    if (Test-Path "C:\MinGW\bin\g++.exe") {
        $gppPath = "C:\MinGW\bin\g++.exe"
    } else {
        Write-Error "Could not find 'g++' compiler. Please install MinGW or ensure it is in your PATH."
        exit 1
    }
} else {
    $gppPath = $gpp.Source
}

Write-Host "Using compiler: $gppPath"

# 2. Compile sources
Write-Host "Compiling compiler..."
$sources = @(
    "main.cpp",
    "Lexer.cpp",
    "SymbolTable.cpp",
    "Parser.cpp",
    "SemanticAnalyzer.cpp",
    "IRGen.cpp"
)

& $gppPath -std=c++17 -O2 $sources -o cppcomp.exe

if ($LASTEXITCODE -eq 0) {
    Write-Host "Compilation successful: cppcomp.exe created." -ForegroundColor Green
} else {
    Write-Error "Compilation failed."
    exit 1
}

# 3. Run tests
Write-Host "Running CLI tests..."
& powershell -ExecutionPolicy Bypass -File .\tools\run-cli-tests.ps1 -CompilerPath .\cppcomp.exe
