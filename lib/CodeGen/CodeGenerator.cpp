#include "axion/CodeGen/CodeGenerator.h"

#include <llvm/IR/InlineAsm.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/TargetParser/Triple.h>

#include <algorithm>
#include <map>
#include <sstream>
#include <stdexcept>

namespace axion {

CodeGenerator::CodeGenerator() {
    context = std::make_unique<llvm::LLVMContext>();
    module = std::make_unique<llvm::Module>("axion_module", *context);
    builder = std::make_unique<llvm::IRBuilder<>>(*context);
}

void CodeGenerator::setTargetTriple(const std::string& triple) {
    module->setTargetTriple(llvm::Triple(triple));
}

llvm::AllocaInst* CodeGenerator::createEntryBlockAlloca(llvm::Function* function, llvm::Type* type, const std::string& name) {
    llvm::IRBuilder<> tmpBuilder(&function->getEntryBlock(), function->getEntryBlock().begin());
    return tmpBuilder.CreateAlloca(type, nullptr, name);
}

llvm::Type* CodeGenerator::convertType(const Type& type) {
    switch (type.kind) {
        case Type::I32: return llvm::Type::getInt32Ty(*context);
        case Type::I64: return llvm::Type::getInt64Ty(*context);
        case Type::F32: return llvm::Type::getFloatTy(*context);
        case Type::F64: return llvm::Type::getDoubleTy(*context);
        case Type::BOOL: return llvm::Type::getInt1Ty(*context);
        case Type::VOID: return llvm::Type::getVoidTy(*context);
        case Type::U8: return llvm::Type::getInt8Ty(*context);
        case Type::U16: return llvm::Type::getInt16Ty(*context);
        case Type::U32: return llvm::Type::getInt32Ty(*context);
        case Type::U64: return llvm::Type::getInt64Ty(*context);
        case Type::I8: return llvm::Type::getInt8Ty(*context);
        case Type::I16: return llvm::Type::getInt16Ty(*context);
        case Type::POINTER:
            return llvm::PointerType::get(*context, 0);
        case Type::ARRAY:
            if (!type.elementType) {
                throw std::runtime_error("Array type missing element type");
            }
            return llvm::ArrayType::get(convertType(*type.elementType), type.arraySize);
        case Type::STRUCT: {
            auto it = structTypes.find(type.structName);
            if (it == structTypes.end()) {
                throw std::runtime_error("Unknown struct type: " + type.structName);
            }
            return it->second;
        }
        default:
            throw std::runtime_error("Unknown type");
    }
}

void CodeGenerator::generate(const Program& program) {

    for (const auto& structDecl : program.structs) {
        generateStruct(*structDecl);
    }


    for (const auto& global : program.globals) {
        generateGlobalVar(*global);
    }


    for (const auto& func : program.functions) {
        generateFunction(*func);
    }
}

void CodeGenerator::generateStruct(const StructDecl& structDecl) {
    std::vector<llvm::Type*> fieldTypes;
    std::vector<std::string> fieldNames;

    for (const auto& field : structDecl.fields) {
        fieldTypes.push_back(convertType(*field.type));
        fieldNames.push_back(field.name);
    }

    llvm::StructType* structType = llvm::StructType::create(*context, fieldTypes, structDecl.name);
    structTypes[structDecl.name] = structType;
    structFieldNames[structDecl.name] = fieldNames;
}

void CodeGenerator::generateGlobalVar(const GlobalVarDecl& decl) {
    llvm::Type* varType = nullptr;
    if (decl.type) {
        varType = convertType(*decl.type);
    }

    llvm::Constant* initializer = nullptr;

    if (decl.initializer) {
        if (auto* arrayInit = dynamic_cast<const ArrayInitExpr*>(decl.initializer.get())) {

            llvm::Type* elemType = nullptr;
            if (decl.type && decl.type->kind == Type::ARRAY && decl.type->elementType) {
                elemType = convertType(*decl.type->elementType);
            }

            std::vector<llvm::Constant*> elems;
            for (const auto& elemExpr : arrayInit->elements) {

                if (auto* intLit = dynamic_cast<const IntegerLiteral*>(elemExpr.get())) {
                    if (!elemType) elemType = llvm::Type::getInt32Ty(*context);
                    elems.push_back(llvm::ConstantInt::get(elemType, intLit->value, true));
                } else if (auto* castExpr = dynamic_cast<const CastExpr*>(elemExpr.get())) {
                    if (auto* intLit = dynamic_cast<const IntegerLiteral*>(castExpr->expr.get())) {
                        llvm::Type* castType = convertType(*castExpr->targetType);
                        if (!elemType) elemType = castType;
                        elems.push_back(llvm::ConstantInt::get(elemType, intLit->value, true));
                    }
                }
            }

            if (!elemType) elemType = llvm::Type::getInt8Ty(*context);
            llvm::ArrayType* arrType = llvm::ArrayType::get(elemType, elems.size());


            if (varType && varType->isArrayTy()) {
                size_t declaredSize = llvm::cast<llvm::ArrayType>(varType)->getNumElements();
                while (elems.size() < declaredSize) {
                    elems.push_back(llvm::ConstantInt::get(elemType, 0, true));
                }
                arrType = llvm::cast<llvm::ArrayType>(varType);
            } else {
                varType = arrType;
            }

            initializer = llvm::ConstantArray::get(arrType, elems);
        } else if (auto* intLit = dynamic_cast<const IntegerLiteral*>(decl.initializer.get())) {
            if (!varType) varType = llvm::Type::getInt32Ty(*context);
            initializer = llvm::ConstantInt::get(varType, intLit->value, true);
        } else if (auto* castExpr = dynamic_cast<const CastExpr*>(decl.initializer.get())) {
            if (auto* intLit = dynamic_cast<const IntegerLiteral*>(castExpr->expr.get())) {
                if (!varType) varType = convertType(*castExpr->targetType);
                initializer = llvm::ConstantInt::get(varType, intLit->value, true);
            }
        }
    }

    if (!varType) varType = llvm::Type::getInt32Ty(*context);
    if (!initializer) initializer = llvm::Constant::getNullValue(varType);


    bool isUsed = false;
    bool isVolatile = false;
    std::string sectionName;

    for (const auto& attr : decl.attributes) {
        if (attr == "used") {
            isUsed = true;
        } else if (attr == "volatile") {
            isVolatile = true;
        } else if (attr.substr(0, 7) == "section") {


            size_t open = attr.find('(');
            size_t close = attr.rfind(')');
            if (open != std::string::npos && close != std::string::npos && close > open) {
                sectionName = attr.substr(open + 1, close - open - 1);
            }
        }
    }

    auto linkage = (isUsed || !decl.isConst)
        ? llvm::GlobalValue::ExternalLinkage
        : llvm::GlobalValue::InternalLinkage;

    auto* gv = new llvm::GlobalVariable(
        *module,
        varType,
        decl.isConst && !isVolatile,
        linkage,
        initializer,
        decl.name
    );

    if (!sectionName.empty()) {
        gv->setSection(sectionName);
    }
    if (isUsed) {
        gv->setVisibility(llvm::GlobalValue::DefaultVisibility);
    }

    globalValues[decl.name] = gv;
}

llvm::Function* CodeGenerator::generateFunction(const FunctionDecl& func) {
    std::vector<llvm::Type*> paramTypes;
    for (const auto& param : func.params) {
        paramTypes.push_back(convertType(*param.type));
    }

    llvm::FunctionType* funcType = llvm::FunctionType::get(
        convertType(*func.returnType),
        paramTypes,
        false
    );

    llvm::Function* function = llvm::Function::Create(
        funcType,
        llvm::Function::ExternalLinkage,
        func.name,
        module.get()
    );

    functions[func.name] = function;


    if (func.isExtern) {
        return function;
    }


    llvm::BasicBlock* entry = llvm::BasicBlock::Create(*context, "entry", function);
    builder->SetInsertPoint(entry);

    namedValues.clear();
    size_t idx = 0;
    for (auto& arg : function->args()) {
        arg.setName(func.params[idx].name);
        llvm::AllocaInst* alloca = createEntryBlockAlloca(function, arg.getType(), func.params[idx].name);
        builder->CreateStore(&arg, alloca);
        namedValues[func.params[idx].name] = alloca;
        idx++;
    }

    for (const auto& stmt : func.body->statements) {
        generateStmt(*stmt);
    }

    if (func.returnType->kind == Type::VOID && !builder->GetInsertBlock()->getTerminator()) {
        builder->CreateRetVoid();
    }

    llvm::verifyFunction(*function);
    return function;
}

void CodeGenerator::generateStmt(const Stmt& stmt) {
    if (auto* exprStmt = dynamic_cast<const ExprStmt*>(&stmt)) {
        generateExpr(*exprStmt->expr);
    } else if (auto* retStmt = dynamic_cast<const ReturnStmt*>(&stmt)) {
        if (retStmt->value) {
            llvm::Value* retVal = generateExpr(*retStmt->value);
            builder->CreateRet(retVal);
        } else {
            builder->CreateRetVoid();
        }
    } else if (auto* varDecl = dynamic_cast<const VarDecl*>(&stmt)) {
        llvm::Function* function = builder->GetInsertBlock()->getParent();

        llvm::Type* varType = nullptr;
        Type::Kind typeKind = Type::I32;

        if (varDecl->type) {
            varType = convertType(*varDecl->type);
            typeKind = varDecl->type->kind;
        } else if (varDecl->initializer) {
            varType = generateExpr(*varDecl->initializer)->getType();
        } else {
            varType = llvm::Type::getInt32Ty(*context);
        }

        llvm::AllocaInst* alloca = createEntryBlockAlloca(function, varType, varDecl->name);
        namedValues[varDecl->name] = alloca;
        variableTypes[varDecl->name] = typeKind;

        if (varDecl->initializer) {
            llvm::Value* initVal = generateExpr(*varDecl->initializer);
            if (initVal->getType() != varType) {
                if (initVal->getType()->isIntegerTy() && varType->isIntegerTy()) {
                    initVal = builder->CreateIntCast(initVal, varType, true, "casttmp");
                }
            }
            builder->CreateStore(initVal, alloca);
        } else {
            builder->CreateStore(llvm::Constant::getNullValue(varType), alloca);
        }
    } else if (auto* blockStmt = dynamic_cast<const BlockStmt*>(&stmt)) {
        for (const auto& s : blockStmt->statements) {
            generateStmt(*s);
        }
    } else if (auto* ifStmt = dynamic_cast<const IfStmt*>(&stmt)) {
        llvm::Value* cond = generateExpr(*ifStmt->condition);

        llvm::Function* function = builder->GetInsertBlock()->getParent();
        llvm::BasicBlock* thenBB = llvm::BasicBlock::Create(*context, "then", function);
        llvm::BasicBlock* elseBB = llvm::BasicBlock::Create(*context, "else");
        llvm::BasicBlock* mergeBB = llvm::BasicBlock::Create(*context, "ifcont");

        if (ifStmt->elseBranch) {
            builder->CreateCondBr(cond, thenBB, elseBB);
        } else {
            builder->CreateCondBr(cond, thenBB, mergeBB);
        }

        builder->SetInsertPoint(thenBB);
        generateStmt(*ifStmt->thenBranch);
        bool thenHasTerminator = builder->GetInsertBlock()->getTerminator() != nullptr;
        if (!thenHasTerminator) {
            builder->CreateBr(mergeBB);
        }

        bool elseHasTerminator = false;
        if (ifStmt->elseBranch) {
            function->insert(function->end(), elseBB);
            builder->SetInsertPoint(elseBB);
            generateStmt(*ifStmt->elseBranch);
            elseHasTerminator = builder->GetInsertBlock()->getTerminator() != nullptr;
            if (!elseHasTerminator) {
                builder->CreateBr(mergeBB);
            }
        }


        if (!thenHasTerminator || !elseHasTerminator || !ifStmt->elseBranch) {
            function->insert(function->end(), mergeBB);
            builder->SetInsertPoint(mergeBB);
        } else {

            delete mergeBB;
        }
    } else if (auto* whileStmt = dynamic_cast<const WhileStmt*>(&stmt)) {
        llvm::Function* function = builder->GetInsertBlock()->getParent();
        llvm::BasicBlock* condBB = llvm::BasicBlock::Create(*context, "whilecond", function);
        llvm::BasicBlock* bodyBB = llvm::BasicBlock::Create(*context, "whilebody");
        llvm::BasicBlock* afterBB = llvm::BasicBlock::Create(*context, "afterwhile");

        builder->CreateBr(condBB);
        builder->SetInsertPoint(condBB);
        llvm::Value* cond = generateExpr(*whileStmt->condition);
        builder->CreateCondBr(cond, bodyBB, afterBB);

        function->insert(function->end(), bodyBB);
        builder->SetInsertPoint(bodyBB);
        generateStmt(*whileStmt->body);
        if (!builder->GetInsertBlock()->getTerminator()) {
            builder->CreateBr(condBB);
        }

        function->insert(function->end(), afterBB);
        builder->SetInsertPoint(afterBB);
    } else if (auto* asmStmt = dynamic_cast<const AsmStmt*>(&stmt)) {

        std::string asmCode = asmStmt->code;
        std::vector<llvm::Value*> inputs;
        std::vector<llvm::Type*> inputTypes;
        std::map<std::string, int> varToOperand;


        int operandIndex = 0;
        for (const auto& varName : asmStmt->inputVars) {
            auto it = namedValues.find(varName);
            if (it == namedValues.end()) {
                throw std::runtime_error("Unknown variable in asm: " + varName);
            }

            llvm::Value* ptr = it->second;
            llvm::Value* val;

            if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(ptr)) {
                val = builder->CreateLoad(alloca->getAllocatedType(), alloca, "asmload");
            } else {
                val = builder->CreateLoad(llvm::Type::getInt32Ty(*context), ptr, "asmload");
            }

            inputs.push_back(val);
            inputTypes.push_back(val->getType());
            varToOperand[varName] = operandIndex++;
        }


        for (const auto& [varName, operandIdx] : varToOperand) {
            std::string placeholder = "@" + varName;
            std::string replacement = "$" + std::to_string(operandIdx);

            size_t pos = 0;
            while ((pos = asmCode.find(placeholder, pos)) != std::string::npos) {
                asmCode.replace(pos, placeholder.length(), replacement);
                pos += replacement.length();
            }
        }


        while (!asmCode.empty() && asmCode.back() == '\n') {
            asmCode.pop_back();
        }


        std::string constraints;
        for (size_t i = 0; i < inputs.size(); i++) {
            if (i > 0) constraints += ",";
            constraints += "r";
        }
        if (!constraints.empty()) constraints += ",";
        constraints += "~{dirflag},~{fpsr},~{flags}";


        llvm::FunctionType* asmFuncType = llvm::FunctionType::get(
            llvm::Type::getVoidTy(*context),
            inputTypes,
            false
        );


        llvm::InlineAsm* inlineAsm = llvm::InlineAsm::get(
            asmFuncType,
            asmCode,
            constraints,
            true,
            false,
            llvm::InlineAsm::AD_Intel
        );

        builder->CreateCall(inlineAsm, inputs);
    }
}

llvm::Value* CodeGenerator::generateExpr(const Expr& expr) {
    if (auto* intLit = dynamic_cast<const IntegerLiteral*>(&expr)) {
        return llvm::ConstantInt::get(*context, llvm::APInt(32, intLit->value, true));
    } else if (auto* floatLit = dynamic_cast<const FloatLiteral*>(&expr)) {
        return llvm::ConstantFP::get(*context, llvm::APFloat(floatLit->value));
    } else if (auto* strLit = dynamic_cast<const StringLiteral*>(&expr)) {
        return generateStringLiteral(*strLit);
    } else if (auto* id = dynamic_cast<const Identifier*>(&expr)) {
        auto it = namedValues.find(id->name);
        if (it != namedValues.end()) {
            llvm::Value* ptr = it->second;
            if (ptr->getType()->isPointerTy()) {
                if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(ptr)) {
                    return builder->CreateLoad(alloca->getAllocatedType(), alloca, "loadtmp");
                }
                return builder->CreateLoad(llvm::Type::getInt32Ty(*context), ptr, "loadtmp");
            }
            return ptr;
        }

        auto git = globalValues.find(id->name);
        if (git != globalValues.end()) {
            llvm::GlobalVariable* gv = git->second;
            llvm::Type* gvType = gv->getValueType();
            if (gvType->isArrayTy()) {

                std::vector<llvm::Value*> indices = {
                    llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0),
                    llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0)
                };
                return builder->CreateGEP(gvType, gv, indices, "arrptr");
            }
            return builder->CreateLoad(gvType, gv, "gload");
        }
        throw std::runtime_error("Unknown variable: " + id->name);
    } else if (auto* binExpr = dynamic_cast<const BinaryExpr*>(&expr)) {
        return generateBinaryExpr(*binExpr);
    } else if (auto* unExpr = dynamic_cast<const UnaryExpr*>(&expr)) {
        return generateUnaryExpr(*unExpr);
    } else if (auto* callExpr = dynamic_cast<const CallExpr*>(&expr)) {
        return generateCallExpr(*callExpr);
    } else if (auto* pipeExpr = dynamic_cast<const PipeExpr*>(&expr)) {
        return generatePipeExpr(*pipeExpr);
    } else if (auto* castExpr = dynamic_cast<const CastExpr*>(&expr)) {
        return generateCastExpr(*castExpr);
    } else if (auto* assignExpr = dynamic_cast<const AssignExpr*>(&expr)) {
        return generateAssignExpr(*assignExpr);
    } else if (auto* indexExpr = dynamic_cast<const IndexExpr*>(&expr)) {
        return generateIndexExpr(*indexExpr);
    } else if (auto* memberExpr = dynamic_cast<const MemberAccessExpr*>(&expr)) {
        return generateMemberAccessExpr(*memberExpr);
    } else if (auto* asmExpr = dynamic_cast<const AsmExpr*>(&expr)) {
        return generateAsmExpr(*asmExpr);
    } else if (auto* arrayInit = dynamic_cast<const ArrayInitExpr*>(&expr)) {
        throw std::runtime_error("Array initializer not supported in expression context; use global/static declaration");
    } else if (auto* interpStr = dynamic_cast<const InterpolatedString*>(&expr)) {
        throw std::runtime_error("InterpolatedString can only be used in write_str calls");
    }

    throw std::runtime_error("Unknown expression type");
}

llvm::Value* CodeGenerator::generateBinaryExpr(const BinaryExpr& expr) {
    llvm::Value* left = generateExpr(*expr.left);
    llvm::Value* right = generateExpr(*expr.right);

    switch (expr.op) {
        case BinaryOp::ADD: return builder->CreateAdd(left, right, "addtmp");
        case BinaryOp::SUB: return builder->CreateSub(left, right, "subtmp");
        case BinaryOp::MUL: return builder->CreateMul(left, right, "multmp");
        case BinaryOp::DIV: return builder->CreateSDiv(left, right, "divtmp");
        case BinaryOp::MOD: return builder->CreateSRem(left, right, "modtmp");
        case BinaryOp::EQ: return builder->CreateICmpEQ(left, right, "eqtmp");
        case BinaryOp::NEQ: return builder->CreateICmpNE(left, right, "neqtmp");
        case BinaryOp::LT: return builder->CreateICmpSLT(left, right, "lttmp");
        case BinaryOp::GT: return builder->CreateICmpSGT(left, right, "gttmp");
        case BinaryOp::LTE: return builder->CreateICmpSLE(left, right, "ltetmp");
        case BinaryOp::GTE: return builder->CreateICmpSGE(left, right, "gtetmp");
        case BinaryOp::BIT_AND: return builder->CreateAnd(left, right, "andtmp");
        case BinaryOp::BIT_OR: return builder->CreateOr(left, right, "ortmp");
        case BinaryOp::BIT_XOR: return builder->CreateXor(left, right, "xortmp");
        case BinaryOp::SHL: return builder->CreateShl(left, right, "shltmp");
        case BinaryOp::SHR: return builder->CreateAShr(left, right, "shrtmp");
        case BinaryOp::LOGICAL_AND: {

            if (left->getType()->getIntegerBitWidth() > 1) {
                left = builder->CreateICmpNE(left, llvm::ConstantInt::get(left->getType(), 0), "tobool");
            }
            if (right->getType()->getIntegerBitWidth() > 1) {
                right = builder->CreateICmpNE(right, llvm::ConstantInt::get(right->getType(), 0), "tobool");
            }
            return builder->CreateAnd(left, right, "logandtmp");
        }
        case BinaryOp::LOGICAL_OR: {

            if (left->getType()->getIntegerBitWidth() > 1) {
                left = builder->CreateICmpNE(left, llvm::ConstantInt::get(left->getType(), 0), "tobool");
            }
            if (right->getType()->getIntegerBitWidth() > 1) {
                right = builder->CreateICmpNE(right, llvm::ConstantInt::get(right->getType(), 0), "tobool");
            }
            return builder->CreateOr(left, right, "logortmp");
        }
        default:
            throw std::runtime_error("Unknown binary operator");
    }
}

llvm::Value* CodeGenerator::generateUnaryExpr(const UnaryExpr& expr) {
    switch (expr.op) {
        case UnaryOp::NEG: {
            llvm::Value* operand = generateExpr(*expr.operand);
            return builder->CreateNeg(operand, "negtmp");
        }
        case UnaryOp::NOT: {
            llvm::Value* operand = generateExpr(*expr.operand);
            return builder->CreateNot(operand, "nottmp");
        }
        case UnaryOp::BIT_NOT: {
            llvm::Value* operand = generateExpr(*expr.operand);
            return builder->CreateNot(operand, "bitnottmp");
        }
        case UnaryOp::LOGICAL_NOT: {
            llvm::Value* operand = generateExpr(*expr.operand);
            if (operand->getType()->getIntegerBitWidth() > 1) {
                operand = builder->CreateICmpEQ(operand, llvm::ConstantInt::get(operand->getType(), 0), "tobool");
            } else {
                operand = builder->CreateNot(operand, "lognottmp");
            }
            return operand;
        }
        case UnaryOp::DEREF: {
            llvm::Value* operand = generateExpr(*expr.operand);

            // Try to infer the pointee type from the expression
            llvm::Type* pointeeType = nullptr;

            // If dereferencing an identifier, check if we know its type
            if (auto* id = dynamic_cast<const Identifier*>(expr.operand.get())) {
                auto it = variableTypes.find(id->name);
                if (it != variableTypes.end()) {
                    Type::Kind kind = it->second;
                    // Map Type::Kind to LLVM type
                    switch (kind) {
                        case Type::I8:  pointeeType = llvm::Type::getInt8Ty(*context); break;
                        case Type::I16: pointeeType = llvm::Type::getInt16Ty(*context); break;
                        case Type::I32: pointeeType = llvm::Type::getInt32Ty(*context); break;
                        case Type::I64: pointeeType = llvm::Type::getInt64Ty(*context); break;
                        case Type::U8:  pointeeType = llvm::Type::getInt8Ty(*context); break;
                        case Type::U16: pointeeType = llvm::Type::getInt16Ty(*context); break;
                        case Type::U32: pointeeType = llvm::Type::getInt32Ty(*context); break;
                        case Type::U64: pointeeType = llvm::Type::getInt64Ty(*context); break;
                        case Type::F32: pointeeType = llvm::Type::getFloatTy(*context); break;
                        case Type::F64: pointeeType = llvm::Type::getDoubleTy(*context); break;
                        default: break;
                    }
                }
            }

            // If dereferencing a cast expression, use the target type
            if (!pointeeType && dynamic_cast<const CastExpr*>(expr.operand.get())) {
                // The cast should have set the pointer type, but we can't easily access it here
                // For now, try to infer from the LLVM value type if possible
            }

            // Default to i32 if we couldn't determine the type
            if (!pointeeType) {
                pointeeType = llvm::Type::getInt32Ty(*context);
            }

            return builder->CreateLoad(pointeeType, operand, "dereftmp");
        }
        case UnaryOp::ADDR: {
            // Address-of operator: get pointer to lvalue without loading
            if (auto* id = dynamic_cast<const Identifier*>(expr.operand.get())) {
                // Local variable
                auto it = namedValues.find(id->name);
                if (it != namedValues.end()) {
                    return it->second; // Return the alloca pointer directly
                }

                // Global variable
                auto git = globalValues.find(id->name);
                if (git != globalValues.end()) {
                    return git->second; // Return the global variable pointer
                }

                throw std::runtime_error("Unknown variable in address-of: " + id->name);
            } else if (auto* indexExpr = dynamic_cast<const IndexExpr*>(expr.operand.get())) {
                // Address of array element: &arr[i]
                return generateIndexExprAddress(*indexExpr);
            } else if (auto* memberExpr = dynamic_cast<const MemberAccessExpr*>(expr.operand.get())) {
                // Address of struct member: &obj.field
                return generateMemberAccessExprAddress(*memberExpr);
            } else {
                throw std::runtime_error("Address-of operator requires an lvalue (variable, array element, or struct field)");
            }
        }
        default:
            throw std::runtime_error("Unknown unary operator");
    }
}

llvm::Value* CodeGenerator::generateCallExpr(const CallExpr& expr) {
    auto it = functions.find(expr.callee);
    if (it == functions.end()) {
        throw std::runtime_error("Unknown function: " + expr.callee);
    }

    llvm::Function* callee = it->second;


    if (expr.callee == "write_str" && expr.args.size() == 3) {
        if (auto* interpStr = dynamic_cast<const InterpolatedString*>(expr.args[2].get())) {
            llvm::Value* x = generateExpr(*expr.args[0]);
            llvm::Value* y = generateExpr(*expr.args[1]);

            int offset = 0;
            for (const auto& part : interpStr->parts) {
                if (part.is_literal) {

                    llvm::Constant* strConstant = llvm::ConstantDataArray::getString(*context, part.text, true);
                    llvm::GlobalVariable* globalStr = new llvm::GlobalVariable(
                        *module, strConstant->getType(), true,
                        llvm::GlobalValue::PrivateLinkage, strConstant, ".str"
                    );
                    llvm::Value* strPtr = builder->CreatePointerCast(
                        globalStr, llvm::PointerType::get(*context, 0)
                    );

                    llvm::Value* newX = builder->CreateAdd(
                        x, llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), offset)
                    );

                    std::vector<llvm::Value*> args = {newX, y, strPtr};
                    builder->CreateCall(callee, args);

                    offset += part.text.length();
                } else {

                    auto hexFunc = functions.find("print_hex32");
                    if (hexFunc != functions.end()) {
                        llvm::Value* varValue = generateExpr(*part.expr);
                        llvm::Value* newX = builder->CreateAdd(
                            x, llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), offset)
                        );

                        std::vector<llvm::Value*> args = {newX, y, varValue};
                        builder->CreateCall(hexFunc->second, args);

                        offset += 10;
                    }
                }
            }

            return nullptr;
        }
    }

    if (callee->arg_size() != expr.args.size()) {
        throw std::runtime_error("Incorrect number of arguments");
    }

    std::vector<llvm::Value*> args;
    for (const auto& arg : expr.args) {
        args.push_back(generateExpr(*arg));
    }


    if (callee->getReturnType()->isVoidTy()) {
        return builder->CreateCall(callee, args);
    }

    return builder->CreateCall(callee, args, "calltmp");
}

llvm::Value* CodeGenerator::generatePipeExpr(const PipeExpr& expr) {
    llvm::Value* input = generateExpr(*expr.input);

    if (auto* callExpr = dynamic_cast<const CallExpr*>(expr.output.get())) {
        auto it = functions.find(callExpr->callee);
        if (it == functions.end()) {
            throw std::runtime_error("Unknown function in pipe: " + callExpr->callee);
        }

        llvm::Function* callee = it->second;
        std::vector<llvm::Value*> args;
        args.push_back(input);

        for (const auto& arg : callExpr->args) {
            args.push_back(generateExpr(*arg));
        }

        return builder->CreateCall(callee, args, "pipetmp");
    } else if (auto* indexExpr = dynamic_cast<const IndexExpr*>(expr.output.get())) {

        llvm::Value* index = generateExpr(*indexExpr->index);

        if (auto* id = dynamic_cast<const Identifier*>(indexExpr->array.get())) {
            auto it = namedValues.find(id->name);
            if (it != namedValues.end()) {
                llvm::Value* arrayPtr = it->second;

                if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(arrayPtr)) {
                    llvm::Type* allocatedType = alloca->getAllocatedType();

                    if (allocatedType->isArrayTy()) {

                        std::vector<llvm::Value*> indices;
                        indices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                        indices.push_back(index);

                        llvm::Value* elementPtr = builder->CreateGEP(
                            allocatedType,
                            arrayPtr,
                            indices,
                            "arridx"
                        );

                        builder->CreateStore(input, elementPtr);
                        return input;
                    }
                }
            }
        }


        llvm::Value* array = generateExpr(*indexExpr->array);
        llvm::Value* elementPtr = builder->CreateGEP(
            llvm::Type::getInt8Ty(*context),
            array,
            index,
            "idxtmp"
        );
        builder->CreateStore(input, elementPtr);
        return input;
    } else if (auto* id = dynamic_cast<const Identifier*>(expr.output.get())) {
        auto it = namedValues.find(id->name);
        if (it == namedValues.end()) {
            llvm::Function* function = builder->GetInsertBlock()->getParent();
            llvm::AllocaInst* alloca = createEntryBlockAlloca(function, input->getType(), id->name);
            namedValues[id->name] = alloca;
            builder->CreateStore(input, alloca);
        } else {
            builder->CreateStore(input, it->second);
        }
        return input;
    }

    return generateExpr(*expr.output);
}

void CodeGenerator::dump() const {
    module->print(llvm::outs(), nullptr);
}

void CodeGenerator::writeToFile(const std::string& filename) {
    std::error_code EC;
    llvm::raw_fd_ostream dest(filename, EC, llvm::sys::fs::OF_None);

    if (EC) {
        throw std::runtime_error("Could not open file: " + EC.message());
    }

    module->print(dest, nullptr);
}

llvm::Value* CodeGenerator::generateCastExpr(const CastExpr& expr) {
    llvm::Value* value = generateExpr(*expr.expr);
    llvm::Type* targetType = convertType(*expr.targetType);


    if (value->getType() == targetType) {
        return value;
    }


    if (value->getType()->isPointerTy() && targetType->isPointerTy()) {
        return builder->CreatePointerCast(value, targetType, "casttmp");
    }


    if (targetType->isPointerTy() && value->getType()->isIntegerTy()) {
        return builder->CreateIntToPtr(value, targetType, "casttmp");
    }


    if (value->getType()->isPointerTy() && targetType->isIntegerTy()) {
        return builder->CreatePtrToInt(value, targetType, "casttmp");
    }


    if (value->getType()->isIntegerTy() && targetType->isIntegerTy()) {

        bool sourceIsUnsigned = false;


        if (auto* id = dynamic_cast<const Identifier*>(expr.expr.get())) {
            auto it = variableTypes.find(id->name);
            if (it != variableTypes.end()) {
                Type::Kind kind = it->second;
                sourceIsUnsigned = (kind == Type::U8 || kind == Type::U16 ||
                                   kind == Type::U32 || kind == Type::U64);
            }
        }

        unsigned srcBits = value->getType()->getIntegerBitWidth();
        unsigned dstBits = targetType->getIntegerBitWidth();

        if (srcBits < dstBits) {

            if (sourceIsUnsigned) {
                return builder->CreateZExt(value, targetType, "casttmp");
            } else {
                return builder->CreateSExt(value, targetType, "casttmp");
            }
        } else if (srcBits > dstBits) {

            return builder->CreateTrunc(value, targetType, "casttmp");
        } else {

            return value;
        }
    }

    throw std::runtime_error("Unsupported cast");
}

llvm::Value* CodeGenerator::generateAssignExpr(const AssignExpr& expr) {
    llvm::Value* value = generateExpr(*expr.value);

    // Handle dereference assignment: *ptr = value
    if (auto* unExpr = dynamic_cast<const UnaryExpr*>(expr.target.get())) {
        if (unExpr->op == UnaryOp::DEREF) {
            llvm::Value* ptr = generateExpr(*unExpr->operand);
            builder->CreateStore(value, ptr);
            return value;
        }
    }


    if (auto* indexExpr = dynamic_cast<const IndexExpr*>(expr.target.get())) {
        llvm::Value* index = generateExpr(*indexExpr->index);


        if (auto* memberExpr = dynamic_cast<const MemberAccessExpr*>(indexExpr->array.get())) {
            if (auto* id = dynamic_cast<const Identifier*>(memberExpr->object.get())) {
                auto it = namedValues.find(id->name);
                if (it != namedValues.end()) {
                    llvm::Value* structPtr = it->second;

                    if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(structPtr)) {
                        llvm::Type* allocatedType = alloca->getAllocatedType();

                        if (auto* structType = llvm::dyn_cast<llvm::StructType>(allocatedType)) {
                            std::string structName = structType->getName().str();
                            auto fieldIt = structFieldNames.find(structName);
                            if (fieldIt != structFieldNames.end()) {
                                const auto& fields = fieldIt->second;
                                int fieldIndex = -1;
                                for (size_t i = 0; i < fields.size(); i++) {
                                    if (fields[i] == memberExpr->member) {
                                        fieldIndex = i;
                                        break;
                                    }
                                }

                                if (fieldIndex != -1) {

                                    std::vector<llvm::Value*> structIndices;
                                    structIndices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                                    structIndices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), fieldIndex));

                                    llvm::Value* fieldPtr = builder->CreateGEP(
                                        allocatedType,
                                        structPtr,
                                        structIndices,
                                        "memberptr"
                                    );


                                    llvm::Type* fieldType = structType->getElementType(fieldIndex);
                                    if (fieldType->isArrayTy()) {
                                        std::vector<llvm::Value*> arrayIndices;
                                        arrayIndices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                                        arrayIndices.push_back(index);

                                        llvm::Value* elementPtr = builder->CreateGEP(
                                            fieldType,
                                            fieldPtr,
                                            arrayIndices,
                                            "idxtmp"
                                        );

                                        builder->CreateStore(value, elementPtr);
                                        return value;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }


        if (auto* id = dynamic_cast<const Identifier*>(indexExpr->array.get())) {
            auto it = namedValues.find(id->name);
            if (it != namedValues.end()) {
                llvm::Value* arrayPtr = it->second;

                if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(arrayPtr)) {
                    llvm::Type* allocatedType = alloca->getAllocatedType();

                    if (allocatedType->isArrayTy()) {

                        std::vector<llvm::Value*> indices;
                        indices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                        indices.push_back(index);

                        llvm::Value* elementPtr = builder->CreateGEP(
                            allocatedType,
                            arrayPtr,
                            indices,
                            "arridx"
                        );

                        builder->CreateStore(value, elementPtr);
                        return value;
                    }
                }
            }
        }


        llvm::Value* array = generateExpr(*indexExpr->array);
        llvm::Value* elementPtr = builder->CreateGEP(
            llvm::Type::getInt8Ty(*context),
            array,
            index,
            "idxtmp"
        );
        builder->CreateStore(value, elementPtr);
        return value;
    }


    if (auto* memberExpr = dynamic_cast<const MemberAccessExpr*>(expr.target.get())) {
        if (auto* id = dynamic_cast<const Identifier*>(memberExpr->object.get())) {
            auto it = namedValues.find(id->name);
            if (it != namedValues.end()) {
                llvm::Value* structPtr = it->second;

                if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(structPtr)) {
                    llvm::Type* allocatedType = alloca->getAllocatedType();

                    if (auto* structType = llvm::dyn_cast<llvm::StructType>(allocatedType)) {
                        std::string structName = structType->getName().str();

                        auto fieldIt = structFieldNames.find(structName);
                        if (fieldIt == structFieldNames.end()) {
                            throw std::runtime_error("Unknown struct type: " + structName);
                        }

                        const auto& fields = fieldIt->second;
                        int fieldIndex = -1;
                        for (size_t i = 0; i < fields.size(); i++) {
                            if (fields[i] == memberExpr->member) {
                                fieldIndex = i;
                                break;
                            }
                        }

                        if (fieldIndex == -1) {
                            throw std::runtime_error("Unknown field: " + memberExpr->member);
                        }

                        std::vector<llvm::Value*> indices;
                        indices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                        indices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), fieldIndex));

                        llvm::Value* fieldPtr = builder->CreateGEP(
                            allocatedType,
                            structPtr,
                            indices,
                            "memberptr"
                        );

                        builder->CreateStore(value, fieldPtr);
                        return value;
                    }
                }
            }
        }
    }


    if (auto* id = dynamic_cast<const Identifier*>(expr.target.get())) {
        auto it = namedValues.find(id->name);
        if (it == namedValues.end()) {
            throw std::runtime_error("Unknown variable: " + id->name);
        }
        builder->CreateStore(value, it->second);
        return value;
    }

    // Handle member access assignment: obj.field = value
    if (auto* memberExpr = dynamic_cast<const MemberAccessExpr*>(expr.target.get())) {
        llvm::Value* memberPtr = generateMemberAccessExprAddress(*memberExpr);
        builder->CreateStore(value, memberPtr);
        return value;
    }

    throw std::runtime_error("Invalid assignment target");
}

llvm::Value* CodeGenerator::generateStringLiteral(const StringLiteral& expr) {

    llvm::Constant* strConstant = llvm::ConstantDataArray::getString(*context, expr.value, true);


    llvm::GlobalVariable* globalStr = new llvm::GlobalVariable(
        *module,
        strConstant->getType(),
        true,
        llvm::GlobalValue::PrivateLinkage,
        strConstant,
        ".str"
    );


    return builder->CreatePointerCast(globalStr, llvm::PointerType::get(*context, 0), "strtmp");
}

llvm::Value* CodeGenerator::generateIndexExpr(const IndexExpr& expr) {
    llvm::Value* index = generateExpr(*expr.index);


    if (auto* memberExpr = dynamic_cast<const MemberAccessExpr*>(expr.array.get())) {
        if (auto* id = dynamic_cast<const Identifier*>(memberExpr->object.get())) {
            auto it = namedValues.find(id->name);
            if (it != namedValues.end()) {
                llvm::Value* structPtr = it->second;

                if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(structPtr)) {
                    llvm::Type* allocatedType = alloca->getAllocatedType();

                    if (auto* structType = llvm::dyn_cast<llvm::StructType>(allocatedType)) {
                        std::string structName = structType->getName().str();
                        auto fieldIt = structFieldNames.find(structName);
                        if (fieldIt != structFieldNames.end()) {
                            const auto& fields = fieldIt->second;
                            int fieldIndex = -1;
                            for (size_t i = 0; i < fields.size(); i++) {
                                if (fields[i] == memberExpr->member) {
                                    fieldIndex = i;
                                    break;
                                }
                            }

                            if (fieldIndex != -1) {

                                std::vector<llvm::Value*> structIndices;
                                structIndices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                                structIndices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), fieldIndex));

                                llvm::Value* fieldPtr = builder->CreateGEP(
                                    allocatedType,
                                    structPtr,
                                    structIndices,
                                    "memberptr"
                                );


                                llvm::Type* fieldType = structType->getElementType(fieldIndex);
                                if (fieldType->isArrayTy()) {
                                    std::vector<llvm::Value*> arrayIndices;
                                    arrayIndices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                                    arrayIndices.push_back(index);

                                    llvm::Value* elementPtr = builder->CreateGEP(
                                        fieldType,
                                        fieldPtr,
                                        arrayIndices,
                                        "idxtmp"
                                    );


                                    llvm::Type* elementType = fieldType->getArrayElementType();
                                    return builder->CreateLoad(elementType, elementPtr, "loadtmp");
                                }
                            }
                        }
                    }
                }
            }
        }
    }


    if (auto* id = dynamic_cast<const Identifier*>(expr.array.get())) {
        auto it = namedValues.find(id->name);
        if (it != namedValues.end()) {
            llvm::Value* arrayPtr = it->second;


            if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(arrayPtr)) {
                llvm::Type* allocatedType = alloca->getAllocatedType();

                if (allocatedType->isArrayTy()) {

                    std::vector<llvm::Value*> indices;
                    indices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                    indices.push_back(index);

                    llvm::Value* elementPtr = builder->CreateGEP(
                        allocatedType,
                        arrayPtr,
                        indices,
                        "arridx"
                    );


                    llvm::Type* elementType = allocatedType->getArrayElementType();
                    return builder->CreateLoad(elementType, elementPtr, "arrload");
                }
            }
        }
    }


    if (auto* id = dynamic_cast<const Identifier*>(expr.array.get())) {
        auto git = globalValues.find(id->name);
        if (git != globalValues.end()) {
            llvm::GlobalVariable* gv = git->second;
            llvm::Type* gvType = gv->getValueType();
            if (gvType->isArrayTy()) {
                std::vector<llvm::Value*> indices = {
                    llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0),
                    index
                };
                llvm::Value* elementPtr = builder->CreateGEP(gvType, gv, indices, "garridx");
                llvm::Type* elemType = gvType->getArrayElementType();
                return builder->CreateLoad(elemType, elementPtr, "garrload");
            }
        }
    }


    llvm::Value* array = generateExpr(*expr.array);
    llvm::Value* elementPtr = builder->CreateGEP(
        llvm::Type::getInt8Ty(*context),
        array,
        index,
        "idxtmp"
    );

    llvm::Value* loaded = builder->CreateLoad(llvm::Type::getInt8Ty(*context), elementPtr, "loadtmp");
    return builder->CreateZExt(loaded, llvm::Type::getInt32Ty(*context), "exttmp");
}

llvm::Value* CodeGenerator::generateMemberAccessExpr(const MemberAccessExpr& expr) {

    if (auto* id = dynamic_cast<const Identifier*>(expr.object.get())) {
        auto it = namedValues.find(id->name);
        if (it != namedValues.end()) {
            llvm::Value* structPtr = it->second;

            if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(structPtr)) {
                llvm::Type* allocatedType = alloca->getAllocatedType();

                if (auto* structType = llvm::dyn_cast<llvm::StructType>(allocatedType)) {

                    std::string structName = structType->getName().str();


                    auto fieldIt = structFieldNames.find(structName);
                    if (fieldIt == structFieldNames.end()) {
                        throw std::runtime_error("Unknown struct type: " + structName);
                    }

                    const auto& fields = fieldIt->second;
                    int fieldIndex = -1;
                    for (size_t i = 0; i < fields.size(); i++) {
                        if (fields[i] == expr.member) {
                            fieldIndex = i;
                            break;
                        }
                    }

                    if (fieldIndex == -1) {
                        throw std::runtime_error("Unknown field: " + expr.member);
                    }


                    std::vector<llvm::Value*> indices;
                    indices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                    indices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), fieldIndex));

                    llvm::Value* fieldPtr = builder->CreateGEP(
                        allocatedType,
                        structPtr,
                        indices,
                        "memberptr"
                    );


                    llvm::Type* fieldType = structType->getElementType(fieldIndex);
                    return builder->CreateLoad(fieldType, fieldPtr, "memberload");
                }
            }
        }
        throw std::runtime_error("Unknown variable: " + id->name);
    }

    throw std::runtime_error("Complex member access not yet implemented");
}

llvm::Value* CodeGenerator::generateIndexExprAddress(const IndexExpr& expr) {
    // Same as generateIndexExpr but returns pointer without loading
    llvm::Value* index = generateExpr(*expr.index);

    // Handle struct member array access
    if (auto* memberExpr = dynamic_cast<const MemberAccessExpr*>(expr.array.get())) {
        if (auto* id = dynamic_cast<const Identifier*>(memberExpr->object.get())) {
            auto it = namedValues.find(id->name);
            if (it != namedValues.end()) {
                llvm::Value* structPtr = it->second;

                if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(structPtr)) {
                    llvm::Type* allocatedType = alloca->getAllocatedType();

                    if (auto* structType = llvm::dyn_cast<llvm::StructType>(allocatedType)) {
                        std::string structName = structType->getName().str();
                        auto fieldIt = structFieldNames.find(structName);
                        if (fieldIt != structFieldNames.end()) {
                            const auto& fields = fieldIt->second;
                            int fieldIndex = -1;
                            for (size_t i = 0; i < fields.size(); i++) {
                                if (fields[i] == memberExpr->member) {
                                    fieldIndex = i;
                                    break;
                                }
                            }

                            if (fieldIndex != -1) {
                                std::vector<llvm::Value*> structIndices;
                                structIndices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                                structIndices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), fieldIndex));

                                llvm::Value* fieldPtr = builder->CreateGEP(
                                    allocatedType,
                                    structPtr,
                                    structIndices,
                                    "memberptr"
                                );

                                llvm::Type* fieldType = structType->getElementType(fieldIndex);
                                if (fieldType->isArrayTy()) {
                                    std::vector<llvm::Value*> arrayIndices;
                                    arrayIndices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                                    arrayIndices.push_back(index);

                                    return builder->CreateGEP(
                                        fieldType,
                                        fieldPtr,
                                        arrayIndices,
                                        "idxtmp"
                                    );
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Handle local array
    if (auto* id = dynamic_cast<const Identifier*>(expr.array.get())) {
        auto it = namedValues.find(id->name);
        if (it != namedValues.end()) {
            llvm::Value* arrayPtr = it->second;

            if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(arrayPtr)) {
                llvm::Type* allocatedType = alloca->getAllocatedType();

                if (allocatedType->isArrayTy()) {
                    std::vector<llvm::Value*> indices;
                    indices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                    indices.push_back(index);

                    return builder->CreateGEP(
                        allocatedType,
                        arrayPtr,
                        indices,
                        "arridx"
                    );
                }
            }
        }
    }

    // Handle global array
    if (auto* id = dynamic_cast<const Identifier*>(expr.array.get())) {
        auto git = globalValues.find(id->name);
        if (git != globalValues.end()) {
            llvm::GlobalVariable* gv = git->second;
            llvm::Type* gvType = gv->getValueType();
            if (gvType->isArrayTy()) {
                std::vector<llvm::Value*> indices = {
                    llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0),
                    index
                };
                return builder->CreateGEP(gvType, gv, indices, "garridx");
            }
        }
    }

    // Fallback: pointer arithmetic
    llvm::Value* array = generateExpr(*expr.array);
    return builder->CreateGEP(
        llvm::Type::getInt8Ty(*context),
        array,
        index,
        "idxtmp"
    );
}

llvm::Value* CodeGenerator::generateMemberAccessExprAddress(const MemberAccessExpr& expr) {
    // Same as generateMemberAccessExpr but returns pointer without loading
    if (auto* id = dynamic_cast<const Identifier*>(expr.object.get())) {
        auto it = namedValues.find(id->name);
        if (it != namedValues.end()) {
            llvm::Value* structPtr = it->second;

            if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(structPtr)) {
                llvm::Type* allocatedType = alloca->getAllocatedType();

                if (auto* structType = llvm::dyn_cast<llvm::StructType>(allocatedType)) {
                    std::string structName = structType->getName().str();

                    auto fieldIt = structFieldNames.find(structName);
                    if (fieldIt == structFieldNames.end()) {
                        throw std::runtime_error("Unknown struct type: " + structName);
                    }

                    const auto& fields = fieldIt->second;
                    int fieldIndex = -1;
                    for (size_t i = 0; i < fields.size(); i++) {
                        if (fields[i] == expr.member) {
                            fieldIndex = i;
                            break;
                        }
                    }

                    if (fieldIndex == -1) {
                        throw std::runtime_error("Unknown field: " + expr.member);
                    }

                    std::vector<llvm::Value*> indices;
                    indices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), 0));
                    indices.push_back(llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context), fieldIndex));

                    return builder->CreateGEP(
                        allocatedType,
                        structPtr,
                        indices,
                        "memberptr"
                    );
                }
            }
        }
        throw std::runtime_error("Unknown variable: " + id->name);
    }

    throw std::runtime_error("Complex member access not yet implemented");
}

llvm::Value* CodeGenerator::generateAsmExpr(const AsmExpr& expr) {

    std::vector<llvm::Value*> inputs;
    std::vector<llvm::Type*> inputTypes;

    for (const auto& inputExpr : expr.inputs) {
        llvm::Value* val = generateExpr(*inputExpr);
        inputs.push_back(val);
        inputTypes.push_back(val->getType());
    }


    std::string asmCode = expr.code;
    while (!asmCode.empty() && asmCode.back() == '\n') {
        asmCode.pop_back();
    }









    llvm::Type* returnType = llvm::Type::getVoidTy(*context);
    std::string outputConstraint;


    {
        std::istringstream ss(asmCode);
        std::string line;
        std::string lastOutputReg;
        while (std::getline(ss, line)) {


            auto lower = line;
            std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

            size_t s = lower.find_first_not_of(" \t");
            if (s != std::string::npos) lower = lower.substr(s);

            if (lower.substr(0, 2) == "in" && lower.size() > 2 &&
                (lower[2] == ' ' || lower[2] == '\t' || lower[2] == 'b' || lower[2] == 'w' || lower[2] == 'l')) {

                if (lower.find("rax") != std::string::npos) lastOutputReg = "={rax}";
                else if (lower.find("eax") != std::string::npos) lastOutputReg = "={eax}";
                else if (lower.find("ax") != std::string::npos) lastOutputReg = "={ax}";
                else lastOutputReg = "={al}";
            }


            if (lower.substr(0, 3) == "mov") {


                bool destRax = (lower.find("rax") != std::string::npos &&
                                (lower.find("mov rax,") != std::string::npos ||
                                 lower.find("mov rax ,") != std::string::npos));
                bool srcMem = (lower.find('[') != std::string::npos);
                if (destRax && srcMem) {
                    lastOutputReg = "={rax}";
                } else if (lower.substr(0, 3) == "mov" &&
                           lower.find("eax") != std::string::npos && srcMem &&
                           lower.find("mov eax,") != std::string::npos) {
                    lastOutputReg = "={eax}";
                } else {


                }
            }
        }
        outputConstraint = lastOutputReg;
    }

    bool hasReturnValue = !outputConstraint.empty();




    {
        int outputOffset = hasReturnValue ? 1 : 0;
        std::string replaced;
        replaced.reserve(asmCode.size());
        for (size_t i = 0; i < asmCode.size(); i++) {
            if (asmCode[i] == '%' && i + 1 < asmCode.size() && std::isdigit(asmCode[i + 1])) {
                size_t j = i + 1;
                int n = 0;
                while (j < asmCode.size() && std::isdigit(asmCode[j])) {
                    n = n * 10 + (asmCode[j] - '0');
                    j++;
                }
                replaced += '$';
                replaced += std::to_string(n + outputOffset);
                i = j - 1;
            } else {
                replaced += asmCode[i];
            }
        }
        asmCode = std::move(replaced);
    }

    if (hasReturnValue) {

        if (outputConstraint == "={al}")       returnType = llvm::Type::getInt8Ty(*context);
        else if (outputConstraint == "={ax}")  returnType = llvm::Type::getInt16Ty(*context);
        else if (outputConstraint == "={eax}") returnType = llvm::Type::getInt32Ty(*context);
        else                                   returnType = llvm::Type::getInt64Ty(*context);
    }


    std::string constraints = outputConstraint;

    for (size_t i = 0; i < inputs.size(); i++) {
        if (!constraints.empty()) constraints += ",";
        constraints += "r";
    }


    if (!constraints.empty()) constraints += ",";
    constraints += "~{dirflag},~{fpsr},~{flags}";


    llvm::FunctionType* asmFuncType = llvm::FunctionType::get(returnType, inputTypes, false);

    llvm::InlineAsm* inlineAsm = llvm::InlineAsm::get(
        asmFuncType,
        asmCode,
        constraints,
        true,
        false,
        llvm::InlineAsm::AD_Intel
    );

    return builder->CreateCall(inlineAsm, inputs);
}

}
