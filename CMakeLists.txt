cmake_minimum_required(VERSION 3.20)
project(cppcomp VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Compiler flags
if(MSVC)
    add_compile_options(/W4 /WX)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor)
endif()

# Compiler sources
set(COMPILER_SOURCES
    Lexer.cpp
    SymbolTable.cpp
    Parser.cpp
    SemanticAnalyzer.cpp
    IRGen.cpp
)

add_executable(cppcomp main.cpp ${COMPILER_SOURCES})
target_include_directories(cppcomp PRIVATE ./)

find_program(POWERSHELL_EXECUTABLE powershell)
if(POWERSHELL_EXECUTABLE)
    add_custom_target(check
        COMMAND ${POWERSHELL_EXECUTABLE}
                -ExecutionPolicy Bypass
                -File ${CMAKE_SOURCE_DIR}/tools/run-cli-tests.ps1
                -CompilerPath ${CMAKE_BINARY_DIR}/$<CONFIG>/cppcomp.exe
        DEPENDS cppcomp
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Running CLI tests"
        VERBATIM
    )
endif()

# Optional tests. Requires GoogleTest when BUILD_TESTS is ON.
option(BUILD_TESTS "Build unit tests" OFF)
if(BUILD_TESTS)
    enable_testing()
    find_package(GTest REQUIRED)
    add_executable(cppcomp_tests
        LexerTest.cpp
        Lexer.cpp
    )
    target_link_libraries(cppcomp_tests GTest::gtest_main)
    target_include_directories(cppcomp_tests PRIVATE ./)
    include(GoogleTest)
    gtest_discover_tests(cppcomp_tests)
endif()
