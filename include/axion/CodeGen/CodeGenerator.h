
#pragma once

#include "axion/AST/AST.h"

#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Value.h>

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace axion {

class CodeGenerator {
public:
    CodeGenerator();

    void generate(const Program& program);
    void setTargetTriple(const std::string& triple);
    void dump() const;
    void writeToFile(const std::string& filename);

private:
    std::unique_ptr<llvm::LLVMContext> context;
    std::unique_ptr<llvm::Module> module;
    std::unique_ptr<llvm::IRBuilder<>> builder;

    std::unordered_map<std::string, llvm::Value*> namedValues;
    std::unordered_map<std::string, llvm::GlobalVariable*> globalValues;
    std::unordered_map<std::string, llvm::Function*> functions;
    std::unordered_map<std::string, llvm::StructType*> structTypes;
    std::unordered_map<std::string, std::vector<std::string>> structFieldNames;
    std::unordered_map<std::string, Type::Kind> variableTypes;

    llvm::Type* convertType(const Type& type);
    void generateStruct(const StructDecl& structDecl);
    void generateGlobalVar(const GlobalVarDecl& decl);
    llvm::Function* generateFunction(const FunctionDecl& func);
    void generateStmt(const Stmt& stmt);
    llvm::Value* generateExpr(const Expr& expr);

    llvm::AllocaInst* createEntryBlockAlloca(llvm::Function* function,
                                             llvm::Type* type,
                                             const std::string& name);

    llvm::Value* generateBinaryExpr(const BinaryExpr& expr);
    llvm::Value* generateUnaryExpr(const UnaryExpr& expr);
    llvm::Value* generateCallExpr(const CallExpr& expr);
    llvm::Value* generatePipeExpr(const PipeExpr& expr);
    llvm::Value* generateCastExpr(const CastExpr& expr);
    llvm::Value* generateAssignExpr(const AssignExpr& expr);
    llvm::Value* generateStringLiteral(const StringLiteral& expr);
    llvm::Value* generateIndexExpr(const IndexExpr& expr);
    llvm::Value* generateIndexExprAddress(const IndexExpr& expr);
    llvm::Value* generateMemberAccessExpr(const MemberAccessExpr& expr);
    llvm::Value* generateMemberAccessExprAddress(const MemberAccessExpr& expr);
    llvm::Value* generateAsmExpr(const AsmExpr& expr);
};

}
