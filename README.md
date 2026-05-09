# cppcomp

A small C++-like compiler prototype with lexing, parsing, semantic analysis,
and LLVM-like IR generation.

## Build

```powershell
cmake -S . -B build
cmake --build build --config Debug
```

## Run

```powershell
.\build\Debug\cppcomp.exe .\test.cpp
.\build\Debug\cppcomp.exe .\test.cpp --tokens
.\build\Debug\cppcomp.exe .\test.cpp --emit-ir
.\build\Debug\cppcomp.exe .\test.cpp --output .\build\test.ll
```

## Test

```powershell
cmake --build build --target check --config Debug
```

## Status

Prototype. Supports a focused C++-like subset and is suitable for demos,
experiments, and continued compiler development.
