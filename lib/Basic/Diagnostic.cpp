#include "axion/Basic/Diagnostic.h"
#include "axion/Basic/CompileError.h"

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

constexpr const char* kRed   = "\033[1;31m";
constexpr const char* kBold  = "\033[1m";
constexpr const char* kCyan  = "\033[1;36m";
constexpr const char* kReset = "\033[0m";

void renderHeader(const std::string& file, int line, int column,
                  const std::string& msg) {
    std::cerr << kBold << file;
    if (line > 0) {
        std::cerr << ":" << line;
        if (column > 0) std::cerr << ":" << column;
    }
    std::cerr << ": " << kRed << "error: " << kReset
              << kBold << msg << kReset << "\n";
}

void renderSnippet(int line, int column, const std::string& srcLine) {
    std::cerr << "   " << line << " | " << srcLine << "\n";
    std::string indent(std::to_string(line).size() + 3, ' ');
    int col = column > 0 ? column : 1;
    std::string spaces(static_cast<size_t>(col - 1), ' ');
    std::cerr << indent << "| " << kCyan << spaces << "^" << kReset << "\n";
}

} // namespace

namespace axion {

std::vector<std::string> Diagnostic::splitLines(const std::string& source) {
    std::vector<std::string> lines;
    std::istringstream ss(source);
    std::string line;
    while (std::getline(ss, line)) lines.push_back(line);
    return lines;
}

int Diagnostic::extractLine(const std::string& message) {
    auto pos = message.rfind("at line ");
    if (pos == std::string::npos) return -1;
    try {
        return std::stoi(message.substr(pos + 8));
    } catch (...) {
        return -1;
    }
}

void Diagnostic::printError(const std::string& file,
                            const std::string& message,
                            const std::vector<std::string>& sourceLines) {
    int lineNo = extractLine(message);

    std::string cleanMsg = message;
    auto atPos = cleanMsg.rfind(" at line ");
    if (atPos != std::string::npos) cleanMsg = cleanMsg.substr(0, atPos);

    if (lineNo > 0 && lineNo <= static_cast<int>(sourceLines.size())) {
        renderHeader(file, lineNo, 0, cleanMsg);
        renderSnippet(lineNo, 0, sourceLines[lineNo - 1]);
    } else {
        renderHeader(file, 0, 0, cleanMsg);
    }
}

void Diagnostic::printError(const SourceLocation& loc,
                            const std::string& message,
                            const std::vector<std::string>& sourceLines) {
    if (!loc.isValid()) {
        renderHeader(loc.file, 0, 0, message);
        return;
    }

    renderHeader(loc.file, loc.line, loc.column, message);
    if (loc.line >= 1 && loc.line <= static_cast<int>(sourceLines.size())) {
        renderSnippet(loc.line, loc.column, sourceLines[loc.line - 1]);
    }
}

void Diagnostic::reportException(const std::exception& e,
                                 const std::string& fallbackFile,
                                 const std::vector<std::string>& sourceLines) {
    if (auto* ce = dynamic_cast<const CompileError*>(&e)) {
        SourceLocation loc = ce->location();
        if (loc.file.empty()) loc.file = fallbackFile;
        printError(loc, ce->message(), sourceLines);
        return;
    }
    printError(fallbackFile, e.what(), sourceLines);
}

} // namespace axion
