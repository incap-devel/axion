
#pragma once

#include "axion/AST/OperatorKinds.h"
#include "axion/AST/Type.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace axion {

struct Expr {
    virtual ~Expr() = default;
};

struct IntegerLiteral : Expr {
    int64_t value;
    explicit IntegerLiteral(int64_t v) : value(v) {}
};

struct FloatLiteral : Expr {
    double value;
    explicit FloatLiteral(double v) : value(v) {}
};

struct StringLiteral : Expr {
    std::string value;
    explicit StringLiteral(std::string v) : value(std::move(v)) {}
};

struct InterpolatedString : Expr {
    struct Part {
        bool is_literal;
        std::string text;
        std::unique_ptr<Expr> expr;
    };
    std::vector<Part> parts;
};

struct Identifier : Expr {
    std::string name;
    explicit Identifier(std::string n) : name(std::move(n)) {}
};

struct BinaryExpr : Expr {
    BinaryOp op;
    std::unique_ptr<Expr> left;
    std::unique_ptr<Expr> right;
    BinaryExpr(BinaryOp o, std::unique_ptr<Expr> l, std::unique_ptr<Expr> r)
        : op(o), left(std::move(l)), right(std::move(r)) {}
};

struct UnaryExpr : Expr {
    UnaryOp op;
    std::unique_ptr<Expr> operand;
    UnaryExpr(UnaryOp o, std::unique_ptr<Expr> e)
        : op(o), operand(std::move(e)) {}
};

struct CallExpr : Expr {
    std::string callee;
    std::vector<std::unique_ptr<Expr>> args;
    CallExpr(std::string c, std::vector<std::unique_ptr<Expr>> a)
        : callee(std::move(c)), args(std::move(a)) {}
};

struct PipeExpr : Expr {
    std::unique_ptr<Expr> input;
    std::unique_ptr<Expr> output;
    PipeExpr(std::unique_ptr<Expr> i, std::unique_ptr<Expr> o)
        : input(std::move(i)), output(std::move(o)) {}
};

struct CastExpr : Expr {
    std::unique_ptr<Expr> expr;
    std::unique_ptr<Type> targetType;
    CastExpr(std::unique_ptr<Expr> e, std::unique_ptr<Type> t)
        : expr(std::move(e)), targetType(std::move(t)) {}
};

struct AssignExpr : Expr {
    std::unique_ptr<Expr> target;
    std::unique_ptr<Expr> value;
    AssignExpr(std::unique_ptr<Expr> t, std::unique_ptr<Expr> v)
        : target(std::move(t)), value(std::move(v)) {}
};

struct IndexExpr : Expr {
    std::unique_ptr<Expr> array;
    std::unique_ptr<Expr> index;
    IndexExpr(std::unique_ptr<Expr> a, std::unique_ptr<Expr> i)
        : array(std::move(a)), index(std::move(i)) {}
};

struct MemberAccessExpr : Expr {
    std::unique_ptr<Expr> object;
    std::string member;
    MemberAccessExpr(std::unique_ptr<Expr> o, std::string m)
        : object(std::move(o)), member(std::move(m)) {}
};

struct ArrayInitExpr : Expr {
    std::vector<std::unique_ptr<Expr>> elements;
    explicit ArrayInitExpr(std::vector<std::unique_ptr<Expr>> e) : elements(std::move(e)) {}
};

struct AsmExpr : Expr {
    std::string code;
    std::vector<std::unique_ptr<Expr>> inputs;
    AsmExpr(std::string c, std::vector<std::unique_ptr<Expr>> in)
        : code(std::move(c)), inputs(std::move(in)) {}
};

}
