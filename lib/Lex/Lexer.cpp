#include "axion/Lex/Lexer.h"

#include "axion/Basic/CompileError.h"

#include <cctype>
#include <cstdint>
#include <stdexcept>

namespace axion {

std::unordered_map<std::string, TokenType> Lexer::keywords = {
    {"fn", TokenType::FN},
    {"return", TokenType::RETURN},
    {"if", TokenType::IF},
    {"else", TokenType::ELSE},
    {"while", TokenType::WHILE},
    {"let", TokenType::LET},
    {"const", TokenType::CONST},
    {"as", TokenType::AS},
    {"use", TokenType::USE},
    {"asm", TokenType::ASM},
    {"extern", TokenType::EXTERN},
    {"struct", TokenType::STRUCT},
    {"static", TokenType::STATIC},
    {"i32", TokenType::I32},
    {"i64", TokenType::I64},
    {"f32", TokenType::F32},
    {"f64", TokenType::F64},
    {"bool", TokenType::BOOL},
    {"void", TokenType::VOID},
    {"u8", TokenType::U8},
    {"u16", TokenType::U16},
    {"u32", TokenType::U32},
    {"u64", TokenType::U64},
    {"i8", TokenType::I8},
    {"i16", TokenType::I16},
};

Lexer::Lexer(std::string src) : source(std::move(src)) {}

bool Lexer::isAtEnd() const {
    return current >= source.length();
}

char Lexer::advance() {
    column++;
    return source[current++];
}

char Lexer::peek() const {
    if (isAtEnd()) return '\0';
    return source[current];
}

char Lexer::peekNext() const {
    if (current + 1 >= source.length()) return '\0';
    return source[current + 1];
}

bool Lexer::match(char expected) {
    if (isAtEnd() || source[current] != expected) return false;
    advance();
    return true;
}

void Lexer::skipWhitespace() {
    while (!isAtEnd()) {
        char c = peek();
        if (c == ' ' || c == '\r' || c == '\t') {
            advance();
        } else if (c == '\n') {
            line++;
            column = 0;
            advance();
        } else if (c == '/' && peekNext() == '/') {
            skipComment();
        } else if (c == '/' && peekNext() == '*') {
            skipMultiLineComment();
        } else {
            break;
        }
    }
}

void Lexer::skipComment() {
    // Skip single-line comment: //
    while (!isAtEnd() && peek() != '\n') {
        advance();
    }
}

void Lexer::skipMultiLineComment() {
    // Skip multi-line comment: /* ... */
    int startLine = line;
    int startCol = column;

    advance(); // consume '/'
    advance(); // consume '*'

    while (!isAtEnd()) {
        if (peek() == '*' && peekNext() == '/') {
            advance(); // consume '*'
            advance(); // consume '/'
            return;
        }

        if (peek() == '\n') {
            line++;
            column = 0;
        }
        advance();
    }

    // Unterminated comment
    throw CompileError(SourceLocation("", startLine, startCol),
                     "Unterminated multi-line comment");
}

Token Lexer::makeToken(TokenType type, const std::string& lexeme) {
    return Token(type, lexeme, line, column - lexeme.length());
}

Token Lexer::number() {
    int startCol = column - 1;
    std::string num;
    num += source[current - 1];

    // Hexadecimal: 0x or 0X
    if (num == "0" && !isAtEnd() && (peek() == 'x' || peek() == 'X')) {
        num += advance();
        if (isAtEnd() || !std::isxdigit(peek())) {
            throw CompileError(SourceLocation("", line, column),
                             "Invalid hexadecimal literal: expected at least one hex digit after 0x");
        }
        while (!isAtEnd() && std::isxdigit(peek())) {
            num += advance();
        }
        Token tok(TokenType::INTEGER, num, line, startCol);
        try {
            uint64_t uval = std::stoull(num, nullptr, 16);
            tok.value = static_cast<int64_t>(uval);
        } catch (const std::out_of_range&) {
            throw CompileError(SourceLocation("", line, startCol),
                             "Hexadecimal literal too large: " + num);
        } catch (const std::invalid_argument&) {
            throw CompileError(SourceLocation("", line, startCol),
                             "Invalid hexadecimal literal: " + num);
        }
        return tok;
    }

    // Octal: 0o or 0O
    if (num == "0" && !isAtEnd() && (peek() == 'o' || peek() == 'O')) {
        advance(); // skip 'o' or 'O'
        if (isAtEnd() || peek() < '0' || peek() > '7') {
            throw CompileError(SourceLocation("", line, column),
                             "Invalid octal literal: expected at least one octal digit after 0o");
        }
        std::string octalDigits;
        while (!isAtEnd() && peek() >= '0' && peek() <= '7') {
            octalDigits += advance();
        }
        std::string fullLiteral = "0o" + octalDigits;
        Token tok(TokenType::INTEGER, fullLiteral, line, startCol);
        try {
            uint64_t uval = std::stoull(octalDigits, nullptr, 8);
            tok.value = static_cast<int64_t>(uval);
        } catch (const std::out_of_range&) {
            throw CompileError(SourceLocation("", line, startCol),
                             "Octal literal too large: " + fullLiteral);
        } catch (const std::invalid_argument&) {
            throw CompileError(SourceLocation("", line, startCol),
                             "Invalid octal literal: " + fullLiteral);
        }
        return tok;
    }

    // Binary: 0b or 0B
    if (num == "0" && !isAtEnd() && (peek() == 'b' || peek() == 'B')) {
        advance(); // skip 'b' or 'B'
        if (isAtEnd() || (peek() != '0' && peek() != '1')) {
            throw CompileError(SourceLocation("", line, column),
                             "Invalid binary literal: expected at least one binary digit after 0b");
        }
        std::string binaryDigits;
        while (!isAtEnd() && (peek() == '0' || peek() == '1')) {
            binaryDigits += advance();
        }
        std::string fullLiteral = "0b" + binaryDigits;
        Token tok(TokenType::INTEGER, fullLiteral, line, startCol);
        try {
            uint64_t uval = std::stoull(binaryDigits, nullptr, 2);
            tok.value = static_cast<int64_t>(uval);
        } catch (const std::out_of_range&) {
            throw CompileError(SourceLocation("", line, startCol),
                             "Binary literal too large: " + fullLiteral);
        } catch (const std::invalid_argument&) {
            throw CompileError(SourceLocation("", line, startCol),
                             "Invalid binary literal: " + fullLiteral);
        }
        return tok;
    }

    // Decimal or floating point
    while (!isAtEnd() && std::isdigit(peek())) {
        num += advance();
    }

    // Floating point
    if (peek() == '.' && std::isdigit(peekNext())) {
        num += advance();
        while (!isAtEnd() && std::isdigit(peek())) {
            num += advance();
        }
        Token tok(TokenType::FLOAT, num, line, startCol);
        try {
            tok.value = std::stod(num);
        } catch (const std::out_of_range&) {
            throw CompileError(SourceLocation("", line, startCol),
                             "Floating point literal too large: " + num);
        } catch (const std::invalid_argument&) {
            throw CompileError(SourceLocation("", line, startCol),
                             "Invalid floating point literal: " + num);
        }
        return tok;
    }

    // Decimal integer
    Token tok(TokenType::INTEGER, num, line, startCol);
    try {
        uint64_t uval = std::stoull(num);
        tok.value = static_cast<int64_t>(uval);
    } catch (const std::out_of_range&) {
        throw CompileError(SourceLocation("", line, startCol),
                         "Decimal literal too large: " + num);
    } catch (const std::invalid_argument&) {
        throw CompileError(SourceLocation("", line, startCol),
                         "Invalid decimal literal: " + num);
    }
    return tok;
}

Token Lexer::identifier() {
    int startCol = column - 1;
    std::string id;
    id += source[current - 1];

    while (!isAtEnd() && (std::isalnum(peek()) || peek() == '_')) {
        id += advance();
    }

    auto it = keywords.find(id);
    TokenType type = (it != keywords.end()) ? it->second : TokenType::IDENTIFIER;

    return makeToken(type, id);
}

Token Lexer::string() {
    int startCol = column - 1;
    std::string str;

    while (!isAtEnd() && peek() != '"') {
        if (peek() == '\\') {
            advance(); // consume backslash
            if (isAtEnd()) {
                throw CompileError(SourceLocation("", line, column),
                                 "Unterminated string: unexpected end after escape character");
            }

            char escaped = advance();
            switch (escaped) {
                case 'n':  str += '\n'; break;
                case 't':  str += '\t'; break;
                case 'r':  str += '\r'; break;
                case '\\': str += '\\'; break;
                case '"':  str += '"';  break;
                case '0':  str += '\0'; break;
                case '\'': str += '\''; break;
                case 'a':  str += '\a'; break;  // bell
                case 'b':  str += '\b'; break;  // backspace
                case 'f':  str += '\f'; break;  // form feed
                case 'v':  str += '\v'; break;  // vertical tab
                case 'x': {
                    // Hexadecimal escape sequence \xHH
                    if (isAtEnd() || !std::isxdigit(peek())) {
                        throw CompileError(SourceLocation("", line, column),
                                         "Invalid hexadecimal escape sequence: expected hex digit after \\x");
                    }

                    std::string hexStr;
                    for (int i = 0; i < 2 && !isAtEnd() && std::isxdigit(peek()); i++) {
                        hexStr += advance();
                    }

                    if (hexStr.length() != 2) {
                        throw CompileError(SourceLocation("", line, column),
                                         "Invalid hexadecimal escape sequence: expected exactly 2 hex digits");
                    }

                    try {
                        unsigned long value = std::stoul(hexStr, nullptr, 16);
                        if (value > 255) {
                            throw CompileError(SourceLocation("", line, column),
                                             "Hexadecimal escape sequence out of range: \\x" + hexStr);
                        }
                        str += static_cast<char>(value);
                    } catch (const std::exception&) {
                        throw CompileError(SourceLocation("", line, column),
                                         "Invalid hexadecimal escape sequence: \\x" + hexStr);
                    }
                    break;
                }
                default:
                    throw CompileError(SourceLocation("", line, column),
                                     "Unknown escape sequence: \\" + std::string(1, escaped));
            }
        } else {
            if (peek() == '\n') {
                line++;
                column = 0;
            }
            str += advance();
        }
    }

    if (isAtEnd()) {
        throw CompileError(SourceLocation("", line, column), "Unterminated string");
    }

    advance(); // consume closing quote
    Token tok(TokenType::STRING, str, line, startCol);
    tok.value = str;
    return tok;
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;

    while (!isAtEnd()) {
        skipWhitespace();
        if (isAtEnd()) break;

        int startCol = column;
        char c = advance();

        switch (c) {
            case '|':
                if (match('|')) {
                    tokens.push_back(makeToken(TokenType::DOUBLE_PIPE, "||"));
                } else {
                    tokens.push_back(makeToken(TokenType::PIPE, "|"));
                }
                break;
            case '=':
                if (match('>')) {
                    tokens.push_back(makeToken(TokenType::ARROW, "=>"));
                } else if (match('=')) {
                    tokens.push_back(makeToken(TokenType::EQ, "=="));
                } else {
                    tokens.push_back(makeToken(TokenType::ASSIGN, "="));
                }
                break;
            case '@': tokens.push_back(makeToken(TokenType::AT, "@")); break;
            case '#': tokens.push_back(makeToken(TokenType::HASH, "#")); break;
            case '?': tokens.push_back(makeToken(TokenType::QUESTION, "?")); break;
            case ':': tokens.push_back(makeToken(TokenType::COLON, ":")); break;
            case '+':
                if (match('=')) {
                    tokens.push_back(makeToken(TokenType::PLUS_ASSIGN, "+="));
                } else {
                    tokens.push_back(makeToken(TokenType::PLUS, "+"));
                }
                break;
            case '-':
                if (match('=')) {
                    tokens.push_back(makeToken(TokenType::MINUS_ASSIGN, "-="));
                } else {
                    tokens.push_back(makeToken(TokenType::MINUS, "-"));
                }
                break;
            case '*':
                if (match('=')) {
                    tokens.push_back(makeToken(TokenType::STAR_ASSIGN, "*="));
                } else {
                    tokens.push_back(makeToken(TokenType::STAR, "*"));
                }
                break;
            case '/':
                if (match('=')) {
                    tokens.push_back(makeToken(TokenType::SLASH_ASSIGN, "/="));
                } else {
                    tokens.push_back(makeToken(TokenType::SLASH, "/"));
                }
                break;
            case '%':
                if (match('=')) {
                    tokens.push_back(makeToken(TokenType::PERCENT_ASSIGN, "%="));
                } else {
                    tokens.push_back(makeToken(TokenType::PERCENT, "%"));
                }
                break;
            case '!':
                if (match('=')) {
                    tokens.push_back(makeToken(TokenType::NEQ, "!="));
                } else {
                    tokens.push_back(makeToken(TokenType::BANG, "!"));
                }
                break;
            case '<':
                if (match('=')) {
                    tokens.push_back(makeToken(TokenType::LTE, "<="));
                } else if (match('<')) {
                    if (match('=')) {
                        tokens.push_back(makeToken(TokenType::SHL_ASSIGN, "<<="));
                    } else {
                        tokens.push_back(makeToken(TokenType::SHL, "<<"));
                    }
                } else {
                    tokens.push_back(makeToken(TokenType::LT, "<"));
                }
                break;
            case '>':
                if (match('=')) {
                    tokens.push_back(makeToken(TokenType::GTE, ">="));
                } else if (match('>')) {
                    if (match('=')) {
                        tokens.push_back(makeToken(TokenType::SHR_ASSIGN, ">>="));
                    } else {
                        tokens.push_back(makeToken(TokenType::SHR, ">>"));
                    }
                } else {
                    tokens.push_back(makeToken(TokenType::GT, ">"));
                }
                break;
            case '(': tokens.push_back(makeToken(TokenType::LPAREN, "(")); break;
            case ')': tokens.push_back(makeToken(TokenType::RPAREN, ")")); break;
            case '{': tokens.push_back(makeToken(TokenType::LBRACE, "{")); break;
            case '}': tokens.push_back(makeToken(TokenType::RBRACE, "}")); break;
            case '[': tokens.push_back(makeToken(TokenType::LBRACKET, "[")); break;
            case ']': tokens.push_back(makeToken(TokenType::RBRACKET, "]")); break;
            case ',': tokens.push_back(makeToken(TokenType::COMMA, ",")); break;
            case ';': tokens.push_back(makeToken(TokenType::SEMICOLON, ";")); break;
            case '.': tokens.push_back(makeToken(TokenType::DOT, ".")); break;
            case '&':
                if (match('&')) {
                    tokens.push_back(makeToken(TokenType::DOUBLE_AMP, "&&"));
                } else if (match('=')) {
                    tokens.push_back(makeToken(TokenType::AMP_ASSIGN, "&="));
                } else {
                    tokens.push_back(makeToken(TokenType::AMPERSAND, "&"));
                }
                break;
            case '^':
                if (match('=')) {
                    tokens.push_back(makeToken(TokenType::CARET_ASSIGN, "^="));
                } else {
                    tokens.push_back(makeToken(TokenType::CARET, "^"));
                }
                break;
            case '~': tokens.push_back(makeToken(TokenType::TILDE, "~")); break;
            case '"': tokens.push_back(string()); break;
            default:
                if (std::isdigit(c)) {
                    tokens.push_back(number());
                } else if (std::isalpha(c) || c == '_') {
                    tokens.push_back(identifier());
                } else {
                    tokens.push_back(makeToken(TokenType::INVALID, std::string(1, c)));
                }
        }
    }

    tokens.push_back(Token(TokenType::END_OF_FILE, "", line, column));
    return tokens;
}

}
