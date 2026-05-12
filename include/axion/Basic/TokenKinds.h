
#pragma once

namespace axion {

enum class TokenType {

    INTEGER,
    FLOAT,
    STRING,
    IDENTIFIER,


    FN,
    RETURN,
    IF,
    ELSE,
    WHILE,
    LET,
    CONST,
    AS,
    USE,
    ASM,
    EXTERN,
    STRUCT,
    STATIC,


    I32, I64, F32, F64, BOOL, VOID,
    U8, U16, U32, U64, I8, I16,


    PIPE,
    DOUBLE_PIPE,
    DOUBLE_AMP,
    ARROW,
    AT,
    HASH,
    QUESTION,
    COLON,
    AMPERSAND,
    CARET,
    TILDE,
    SHL,
    SHR,
    BANG,


    PLUS, MINUS, STAR, SLASH, PERCENT,


    EQ, NEQ, LT, GT, LTE, GTE,


    ASSIGN,
    PLUS_ASSIGN, MINUS_ASSIGN, STAR_ASSIGN, SLASH_ASSIGN, PERCENT_ASSIGN,
    AMP_ASSIGN, CARET_ASSIGN, SHL_ASSIGN, SHR_ASSIGN,


    LPAREN, RPAREN,
    LBRACE, RBRACE,
    LBRACKET, RBRACKET,
    COMMA, SEMICOLON, DOT,


    END_OF_FILE,
    INVALID
};

}
