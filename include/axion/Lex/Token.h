
#pragma once

#include "axion/Basic/TokenKinds.h"

#include <cstdint>
#include <string>
#include <variant>

namespace axion {

struct Token {
    TokenType type;
    std::string lexeme;
    std::variant<int64_t, double, std::string> value;
    int line;
    int column;

    Token(TokenType t, std::string lex, int l, int c)
        : type(t), lexeme(std::move(lex)), line(l), column(c) {}
};

}
