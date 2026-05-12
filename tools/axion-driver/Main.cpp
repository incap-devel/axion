







#include "axion/Basic/Diagnostic.h"
#include "axion/CodeGen/CodeGenerator.h"
#include "axion/Lex/Lexer.h"
#include "axion/Lex/Preprocessor.h"
#include "axion/Parse/Parser.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string readFile(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        throw std::runtime_error("Could not open file: " + filename);
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

void printUsage(const char* prog) {
    std::cerr << "Usage: " << prog
              << " <source.ax> [-o output.ll] [-I path] [--target triple] [-v|--verbose]\n";
}

}

int main(int argc, char* argv[]) {
    using namespace axion;

    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    std::string outputFile;
    std::string targetTriple;
    std::vector<std::string> includePaths;
    bool verbose = false;

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if      (arg == "-o"       && i + 1 < argc) { outputFile = argv[++i]; }
        else if (arg == "-I"       && i + 1 < argc) { includePaths.push_back(argv[++i]); }
        else if (arg == "--target" && i + 1 < argc) { targetTriple = argv[++i]; }
        else if (arg == "-v" || arg == "--verbose") { verbose = true; }
        else if (arg == "-h" || arg == "--help")    { printUsage(argv[0]); return 0; }
    }

    const std::string sourceFile = argv[1];
    std::string source;

    try {
        source = readFile(sourceFile);
    } catch (const std::exception& e) {
        std::cerr << "\033[1;31merror: \033[0m" << e.what() << "\n";
        return 1;
    }

    auto sourceLines = Diagnostic::splitLines(source);

    std::string baseDir = ".";
    auto lastSlash = sourceFile.find_last_of("/\\");
    if (lastSlash != std::string::npos) baseDir = sourceFile.substr(0, lastSlash);

    try {
        Preprocessor pp(source, baseDir, includePaths);
        std::string processed = pp.process();

        if (verbose) {
            std::cerr << "=== Preprocessed Source ===\n"
                      << processed
                      << "\n=== End ===\n";
        }

        Lexer lexer(processed);
        auto tokens = lexer.tokenize();

        if (verbose) {
            for (const auto& tok : tokens)
                std::cerr << "  tok " << tok.line << ": " << tok.lexeme << "\n";
        }

        Parser parser(std::move(tokens));
        auto program = parser.parse();

        CodeGenerator cg;
        if (!targetTriple.empty()) cg.setTargetTriple(targetTriple);
        cg.generate(*program);

        if (verbose) cg.dump();

        if (!outputFile.empty()) {
            cg.writeToFile(outputFile);
            std::cerr << "\033[1m" << sourceFile << ":\033[0m compiled to "
                      << outputFile << "\n";
        }
    } catch (const std::exception& e) {
        Diagnostic::printError(sourceFile, e.what(), sourceLines);
        return 1;
    }

    return 0;
}
