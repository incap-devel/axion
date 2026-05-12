
#pragma once

#include "axion/AST/Expr.h"
#include "axion/AST/Stmt.h"
#include "axion/AST/Type.h"

#include <memory>
#include <string>
#include <vector>

namespace axion {

struct Parameter {
    std::string name;
    std::unique_ptr<Type> type;

    Parameter(std::string n, std::unique_ptr<Type> t)
        : name(std::move(n)), type(std::move(t)) {}
};

struct StructField {
    std::string name;
    std::unique_ptr<Type> type;

    StructField(std::string n, std::unique_ptr<Type> t)
        : name(std::move(n)), type(std::move(t)) {}
};

struct StructDecl {
    std::string name;
    std::vector<StructField> fields;

    StructDecl(std::string n, std::vector<StructField> f)
        : name(std::move(n)), fields(std::move(f)) {}
};

struct FunctionDecl {
    std::string name;
    std::vector<Parameter> params;
    std::unique_ptr<Type> returnType;
    std::unique_ptr<BlockStmt> body;
    bool isExtern;

    FunctionDecl(std::string n, std::vector<Parameter> p,
                 std::unique_ptr<Type> r, std::unique_ptr<BlockStmt> b, bool ext = false)
        : name(std::move(n)), params(std::move(p)),
          returnType(std::move(r)), body(std::move(b)), isExtern(ext) {}
};

struct GlobalVarDecl {
    std::string name;
    std::unique_ptr<Type> type;
    std::unique_ptr<Expr> initializer;
    bool isConst;
    std::vector<std::string> attributes;

    GlobalVarDecl(std::string n, std::unique_ptr<Type> t, std::unique_ptr<Expr> i, bool c,
                  std::vector<std::string> attrs = {})
        : name(std::move(n)), type(std::move(t)), initializer(std::move(i)), isConst(c),
          attributes(std::move(attrs)) {}
};

}
