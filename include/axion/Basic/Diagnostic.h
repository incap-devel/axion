#pragma once

#include "axion/Basic/SourceLocation.h"

#include <exception>
#include <string>
#include <vector>

namespace axion {

class Diagnostic {
public:
    static std::vector<std::string> splitLines(const std::string& source);

    static int extractLine(const std::string& message);

    static void printError(const std::string& file,
                           const std::string& message,
                           const std::vector<std::string>& sourceLines);

    static void printError(const SourceLocation& loc,
                           const std::string& message,
                           const std::vector<std::string>& sourceLines);

    static void reportException(const std::exception& e,
                                const std::string& fallbackFile,
                                const std::vector<std::string>& sourceLines);
};

} // namespace axion
