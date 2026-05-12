
#pragma once

#include "axion/AST/AST.h"
#include "axion/Lex/Token.h"

#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

namespace axion {

class Parser {
public:
    explicit Parser(std::vector<Token> tokens);


    std::unique_ptr<Program> parse();

private:
    std::vector<Token> tokens;
    std::size_t current = 0;

    bool isAtEnd() const;
    Token peek() const;
    Token previous() const;
    Token advance();
    bool check(TokenType type) const;
    bool match(std::initializer_list<TokenType> types);
    Token consume(TokenType type, const std::string& message);

    std::unique_ptr<StructDecl> structDecl();
    std::vector<std::string> parseAttributes();
    std::unique_ptr<GlobalVarDecl> globalVarDecl(bool isConst,
                                                 std::vector<std::string> attrs = {});
    std::unique_ptr<FunctionDecl> functionDecl(bool isExtern = false);
    std::unique_ptr<Stmt> statement();
    std::unique_ptr<Stmt> varDecl();
    std::unique_ptr<Stmt> exprStmt();
    std::unique_ptr<Stmt> returnStmt();
    std::unique_ptr<Stmt> ifStmt();
    std::unique_ptr<Stmt> whileStmt();
    std::unique_ptr<Stmt> asmStmt();
    std::unique_ptr<BlockStmt> block();

    std::unique_ptr<Expr> expression();
    std::unique_ptr<Expr> assignment();
    std::unique_ptr<Expr> pipe();
    std::unique_ptr<Expr> cast();
    std::unique_ptr<Expr> ternary();
    std::unique_ptr<Expr> logicalOr();
    std::unique_ptr<Expr> logicalAnd();
    std::unique_ptr<Expr> bitwiseOr();
    std::unique_ptr<Expr> bitwiseXor();
    std::unique_ptr<Expr> bitwiseAnd();
    std::unique_ptr<Expr> equality();
    std::unique_ptr<Expr> comparison();
    std::unique_ptr<Expr> shift();
    std::unique_ptr<Expr> term();
    std::unique_ptr<Expr> factor();
    std::unique_ptr<Expr> unary();
    std::unique_ptr<Expr> call();
    std::unique_ptr<Expr> primary();

    std::unique_ptr<Type> parseType();
};

}
