#pragma once

#include "axion/Basic/SourceLocation.h"

#include <stdexcept>
#include <string>

namespace axion {

class CompileError : public std::runtime_error {
public:
    CompileError(SourceLocation loc, std::string msg)
        : std::runtime_error(msg), loc_(std::move(loc)), message_(std::move(msg)) {}

    const SourceLocation& location() const { return loc_; }
    const std::string&    message()  const { return message_; }

private:
    SourceLocation loc_;
    std::string    message_;
};

} // namespace axion
