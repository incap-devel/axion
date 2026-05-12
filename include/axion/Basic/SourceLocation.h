#pragma once

#include <string>

namespace axion {

struct SourceLocation {
    std::string file;
    int line   = 0;
    int column = 0;

    SourceLocation() = default;
    SourceLocation(std::string f, int l, int c)
        : file(std::move(f)), line(l), column(c) {}

    bool isValid() const { return line > 0; }
};

} // namespace axion
