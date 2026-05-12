
#pragma once

#include "axion/Lex/Token.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace axion {

class Lexer {
public:
    explicit Lexer(std::string source);



    std::vector<Token> tokenize();

private:
    std::string source;
    std::size_t current = 0;
    int line = 1;
    int column = 1;

    static std::unordered_map<std::string, TokenType> keywords;

    bool isAtEnd() const;
    char advance();
    char peek() const;
    char peekNext() const;
    bool match(char expected);

    void skipWhitespace();
    void skipComment();
    void skipMultiLineComment();

    Token makeToken(TokenType type, const std::string& lexeme);
    Token number();
    Token identifier();
    Token string();
};

}
