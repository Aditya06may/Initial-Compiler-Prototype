#include "IRGen.h"
#include "Lexer.h"
#include "Parser.h"
#include "SemanticAnalyzer.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct Options {
    std::string inputPath;
    std::string outputPath;
    bool showHelp = false;
    bool showTokens = false;
    bool emitIR = false;
    bool verbose = false;
};

void printUsage(std::ostream& out) {
    out << "Usage: cppcomp <source.cpp> [options]\n"
        << "\n"
        << "Options:\n"
        << "  --help, -h        Show this help message\n"
        << "  --tokens          Print lexer tokens\n"
        << "  --emit-ir         Print generated LLVM-like IR\n"
        << "  --verbose         Print tokens and generated IR\n"
        << "  -o, --output FILE Write generated IR to FILE\n";
}

bool parseArgs(int argc, char* argv[], Options& options) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "--help" || arg == "-h") {
            options.showHelp = true;
        } else if (arg == "--tokens") {
            options.showTokens = true;
        } else if (arg == "--emit-ir") {
            options.emitIR = true;
        } else if (arg == "--verbose") {
            options.verbose = true;
            options.showTokens = true;
            options.emitIR = true;
        } else if (arg == "-o" || arg == "--output") {
            if (i + 1 >= argc) {
                std::cerr << "Error: " << arg << " requires a file path.\n";
                return false;
            }
            options.outputPath = argv[++i];
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "Error: Unknown option '" << arg << "'.\n";
            return false;
        } else if (options.inputPath.empty()) {
            options.inputPath = arg;
        } else {
            std::cerr << "Error: Multiple input files are not supported yet.\n";
            return false;
        }
    }

    if (options.showHelp) {
        return true;
    }

    if (options.inputPath.empty()) {
        std::cerr << "Error: Missing input file.\n";
        return false;
    }

    return true;
}

bool readFile(const std::string& path, std::string& contents) {
    std::ifstream file(path);
    if (!file) {
        std::cerr << "Error: Cannot open file '" << path << "'.\n";
        return false;
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();
    contents = buffer.str();
    return true;
}

bool writeFile(const std::string& path, const std::string& contents) {
    std::ofstream file(path);
    if (!file) {
        std::cerr << "Error: Cannot write output file '" << path << "'.\n";
        return false;
    }

    file << contents;
    return true;
}

void printTokens(const std::vector<cppcomp::Token>& tokens) {
    std::cout << "=== Lexer output (" << tokens.size() << " tokens) ===\n";
    for (const auto& token : tokens) {
        std::cout << token.loc.toString() << "\t" << token.lexeme << "\n";
    }
}

} // namespace

int main(int argc, char* argv[]) {
    Options options;
    if (!parseArgs(argc, argv, options)) {
        printUsage(std::cerr);
        return 1;
    }

    if (options.showHelp) {
        printUsage(std::cout);
        return 0;
    }

    std::string source;
    if (!readFile(options.inputPath, source)) {
        return 1;
    }

    cppcomp::Lexer lexer(source, options.inputPath);
    auto tokens = lexer.tokenize();

    if (options.showTokens) {
        printTokens(tokens);
    }

    if (lexer.hasError()) {
        std::cerr << "Compilation stopped: lexer errors.\n";
        return 1;
    }
    std::cout << "Lexing: OK\n";

    cppcomp::Parser parser(std::move(tokens));
    cppcomp::TranslationUnit tu = parser.parse();

    if (parser.hasError()) {
        std::cerr << "Compilation stopped: parser errors.\n";
        return 1;
    }
    std::cout << "Parsing: OK\n";

    cppcomp::SemanticAnalyzer analyzer;
    analyzer.analyze(tu);

    if (analyzer.hasError()) {
        std::cerr << "Compilation stopped: semantic errors.\n";
        return 1;
    }
    std::cout << "Semantic analysis: OK\n";

    cppcomp::IRGenerator irGen("cppcomp_module");
    irGen.generate(tu);
    std::string ir = irGen.getIR();
    std::cout << "IR generation: OK\n";

    if (!options.outputPath.empty() && !writeFile(options.outputPath, ir)) {
        return 1;
    }

    if (options.emitIR) {
        std::cout << "=== IR Generator output ===\n";
        std::cout << ir;
    }

    if (!options.outputPath.empty()) {
        std::cout << "Wrote IR: " << options.outputPath << "\n";
    }

    std::cout << "Compilation successful.\n";
    return 0;
}
