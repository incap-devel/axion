
#pragma once

#include "axion/AST/Expr.h"
#include "axion/AST/Type.h"

#include <memory>
#include <string>
#include <vector>

namespace axion {

struct Stmt {
    virtual ~Stmt() = default;
};

struct ExprStmt : Stmt {
    std::unique_ptr<Expr> expr;
    explicit ExprStmt(std::unique_ptr<Expr> e) : expr(std::move(e)) {}
};

struct ReturnStmt : Stmt {
    std::unique_ptr<Expr> value;
    explicit ReturnStmt(std::unique_ptr<Expr> v) : value(std::move(v)) {}
};

struct VarDecl : Stmt {
    std::string name;
    std::unique_ptr<Type> type;
    std::unique_ptr<Expr> initializer;
    bool isConst;

    VarDecl(std::string n, std::unique_ptr<Type> t, std::unique_ptr<Expr> i, bool c)
        : name(std::move(n)), type(std::move(t)), initializer(std::move(i)), isConst(c) {}
};

struct BlockStmt : Stmt {
    std::vector<std::unique_ptr<Stmt>> statements;
    explicit BlockStmt(std::vector<std::unique_ptr<Stmt>> s) : statements(std::move(s)) {}
};

struct IfStmt : Stmt {
    std::unique_ptr<Expr> condition;
    std::unique_ptr<Stmt> thenBranch;
    std::unique_ptr<Stmt> elseBranch;

    IfStmt(std::unique_ptr<Expr> c, std::unique_ptr<Stmt> t, std::unique_ptr<Stmt> e)
        : condition(std::move(c)), thenBranch(std::move(t)), elseBranch(std::move(e)) {}
};

struct WhileStmt : Stmt {
    std::unique_ptr<Expr> condition;
    std::unique_ptr<Stmt> body;

    WhileStmt(std::unique_ptr<Expr> c, std::unique_ptr<Stmt> b)
        : condition(std::move(c)), body(std::move(b)) {}
};

struct AsmStmt : Stmt {
    std::string code;
    std::vector<std::string> inputVars;
    std::vector<std::string> outputVars;

    AsmStmt(std::string c, std::vector<std::string> in, std::vector<std::string> out)
        : code(std::move(c)), inputVars(std::move(in)), outputVars(std::move(out)) {}
};

}
