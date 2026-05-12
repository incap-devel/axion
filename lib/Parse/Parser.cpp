#include "axion/Parse/Parser.h"

#include "axion/Basic/CompileError.h"

#include <algorithm>
#include <limits>

namespace axion {

Parser::Parser(std::vector<Token> toks) : tokens(std::move(toks)) {}

bool Parser::isAtEnd() const {
    return peek().type == TokenType::END_OF_FILE;
}

Token Parser::peek() const {
    return tokens[current];
}

Token Parser::previous() const {
    return tokens[current - 1];
}

Token Parser::advance() {
    if (!isAtEnd()) current++;
    return previous();
}

bool Parser::check(TokenType type) const {
    if (isAtEnd()) return false;
    return peek().type == type;
}

bool Parser::match(std::initializer_list<TokenType> types) {
    for (auto type : types) {
        if (check(type)) {
            advance();
            return true;
        }
    }
    return false;
}

Token Parser::consume(TokenType type, const std::string& message) {
    if (check(type)) return advance();
    Token t = peek();
    throw CompileError(SourceLocation("", t.line, t.column), message);
}

std::unique_ptr<Program> Parser::parse() {
    auto program = std::make_unique<Program>();

    while (!isAtEnd()) {


        std::vector<std::string> attrs;
        while (check(TokenType::BANG)) {
            size_t saved = current;
            advance();
            if (!check(TokenType::IDENTIFIER)) {
                current = saved;
                break;
            }
            std::string attr = advance().lexeme;

            if (match({TokenType::LPAREN})) {
                attr += "(";
                int depth = 1;
                while (!isAtEnd() && depth > 0) {
                    Token t = advance();
                    if (t.type == TokenType::LPAREN) depth++;
                    else if (t.type == TokenType::RPAREN) { depth--; if (depth == 0) break; }
                    attr += t.lexeme;
                }
                attr += ")";
            }
            attrs.push_back(attr);
        }

        if (match({TokenType::STRUCT})) {
            program->structs.push_back(structDecl());
        } else if (match({TokenType::CONST})) {
            program->globals.push_back(globalVarDecl(true, std::move(attrs)));
        } else if (match({TokenType::STATIC})) {
            program->globals.push_back(globalVarDecl(false, std::move(attrs)));
        } else {
            bool isExtern = false;
            if (match({TokenType::EXTERN})) {
                isExtern = true;
            }
            program->functions.push_back(functionDecl(isExtern));
        }
    }

    return program;
}

std::vector<std::string> Parser::parseAttributes() {

    std::vector<std::string> attrs;
    while (!check(TokenType::RBRACKET) && !isAtEnd()) {

        std::string attr;
        int depth = 0;
        while (!isAtEnd()) {
            Token t = peek();
            if (depth == 0 && (t.type == TokenType::COMMA || t.type == TokenType::RBRACKET))
                break;
            if (t.type == TokenType::LPAREN) depth++;
            if (t.type == TokenType::RPAREN) depth--;
            attr += t.lexeme;
            advance();
        }
        if (!attr.empty()) attrs.push_back(attr);
        if (!match({TokenType::COMMA})) break;
    }
    consume(TokenType::RBRACKET, "Expected ']' after attributes");
    return attrs;
}

std::unique_ptr<GlobalVarDecl> Parser::globalVarDecl(bool isConst, std::vector<std::string> attrs) {
    Token name = consume(TokenType::IDENTIFIER, "Expected variable name");

    std::unique_ptr<Type> type;
    if (match({TokenType::COLON})) {
        type = parseType();
    }

    std::unique_ptr<Expr> initializer;
    if (match({TokenType::ASSIGN})) {
        initializer = expression();
    }

    return std::make_unique<GlobalVarDecl>(
        name.lexeme, std::move(type), std::move(initializer), isConst, std::move(attrs)
    );
}

std::unique_ptr<StructDecl> Parser::structDecl() {
    Token name = consume(TokenType::IDENTIFIER, "Expected struct name");
    consume(TokenType::LBRACE, "Expected '{' after struct name");

    std::vector<StructField> fields;
    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        Token fieldName = consume(TokenType::IDENTIFIER, "Expected field name");
        consume(TokenType::COLON, "Expected ':' after field name");
        auto fieldType = parseType();

        fields.emplace_back(fieldName.lexeme, std::move(fieldType));

        if (!check(TokenType::RBRACE)) {
            consume(TokenType::COMMA, "Expected ',' after field");
        }
    }

    consume(TokenType::RBRACE, "Expected '}' after struct fields");
    return std::make_unique<StructDecl>(name.lexeme, std::move(fields));
}

std::unique_ptr<FunctionDecl> Parser::functionDecl(bool isExtern) {
    consume(TokenType::FN, "Expected 'fn'");
    Token name = consume(TokenType::IDENTIFIER, "Expected function name");

    consume(TokenType::LPAREN, "Expected '('");
    std::vector<Parameter> params;

    if (!check(TokenType::RPAREN)) {
        do {
            Token paramName = consume(TokenType::IDENTIFIER, "Expected parameter name");
            consume(TokenType::COLON, "Expected ':'");
            auto paramType = parseType();
            params.emplace_back(paramName.lexeme, std::move(paramType));
        } while (match({TokenType::COMMA}));
    }

    consume(TokenType::RPAREN, "Expected ')'");
    consume(TokenType::ARROW, "Expected '=>'");
    auto returnType = parseType();

    std::unique_ptr<BlockStmt> body = nullptr;
    if (!isExtern) {
        body = block();
    }

    return std::make_unique<FunctionDecl>(
        name.lexeme, std::move(params), std::move(returnType), std::move(body), isExtern
    );
}

std::unique_ptr<Type> Parser::parseType() {
    if (match({TokenType::I32})) return std::make_unique<Type>(Type::I32);
    if (match({TokenType::I64})) return std::make_unique<Type>(Type::I64);
    if (match({TokenType::F32})) return std::make_unique<Type>(Type::F32);
    if (match({TokenType::F64})) return std::make_unique<Type>(Type::F64);
    if (match({TokenType::BOOL})) return std::make_unique<Type>(Type::BOOL);
    if (match({TokenType::VOID})) return std::make_unique<Type>(Type::VOID);
    if (match({TokenType::U8})) return std::make_unique<Type>(Type::U8);
    if (match({TokenType::U16})) return std::make_unique<Type>(Type::U16);
    if (match({TokenType::U32})) return std::make_unique<Type>(Type::U32);
    if (match({TokenType::U64})) return std::make_unique<Type>(Type::U64);
    if (match({TokenType::I8})) return std::make_unique<Type>(Type::I8);
    if (match({TokenType::I16})) return std::make_unique<Type>(Type::I16);

    if (match({TokenType::STAR})) {
        auto pointee = parseType();
        return std::make_unique<Type>(Type::POINTER, std::move(pointee));
    }


    if (match({TokenType::LBRACKET})) {
        auto elementType = parseType();
        consume(TokenType::SEMICOLON, "Expected ';' in array type");
        Token sizeToken = consume(TokenType::INTEGER, "Expected array size");
        consume(TokenType::RBRACKET, "Expected ']' after array type");

        // Safe variant access with proper error handling
        if (!std::holds_alternative<int64_t>(sizeToken.value)) {
            throw CompileError(SourceLocation("", sizeToken.line, sizeToken.column),
                             "Array size must be an integer");
        }

        int64_t sizeValue = std::get<int64_t>(sizeToken.value);
        if (sizeValue < 0) {
            throw CompileError(SourceLocation("", sizeToken.line, sizeToken.column),
                             "Array size cannot be negative");
        }

        if (sizeValue > static_cast<int64_t>(std::numeric_limits<size_t>::max())) {
            throw CompileError(SourceLocation("", sizeToken.line, sizeToken.column),
                             "Array size too large");
        }

        size_t size = static_cast<size_t>(sizeValue);
        return std::make_unique<Type>(Type::ARRAY, std::move(elementType), size);
    }


    if (match({TokenType::IDENTIFIER})) {
        return std::make_unique<Type>(Type::STRUCT, previous().lexeme);
    }

    {
        Token t = peek();
        throw CompileError(SourceLocation("", t.line, t.column), "Expected type");
    }
}

std::unique_ptr<BlockStmt> Parser::block() {
    consume(TokenType::LBRACE, "Expected '{'");

    std::vector<std::unique_ptr<Stmt>> statements;
    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        statements.push_back(statement());
    }

    consume(TokenType::RBRACE, "Expected '}'");
    return std::make_unique<BlockStmt>(std::move(statements));
}

std::unique_ptr<Stmt> Parser::statement() {
    if (match({TokenType::RETURN})) return returnStmt();
    if (match({TokenType::IF})) return ifStmt();
    if (match({TokenType::WHILE})) return whileStmt();
    if (match({TokenType::ASM})) return asmStmt();
    if (match({TokenType::LET, TokenType::CONST})) return varDecl();
    if (match({TokenType::LBRACE})) {
        current--;
        return block();
    }
    return exprStmt();
}

std::unique_ptr<Stmt> Parser::varDecl() {
    bool isConst = previous().type == TokenType::CONST;
    Token name = consume(TokenType::IDENTIFIER, "Expected variable name");

    std::unique_ptr<Type> type;
    if (match({TokenType::COLON})) {
        type = parseType();
    }

    std::unique_ptr<Expr> initializer;
    if (match({TokenType::ASSIGN})) {
        initializer = expression();
    }

    return std::make_unique<VarDecl>(
        name.lexeme, std::move(type), std::move(initializer), isConst
    );
}

std::unique_ptr<Stmt> Parser::exprStmt() {
    auto expr = expression();


    if (auto* pipeExpr = dynamic_cast<PipeExpr*>(expr.get())) {
        if (auto* id = dynamic_cast<Identifier*>(pipeExpr->output.get())) {
            if (id->name == "return") {
                return std::make_unique<ReturnStmt>(std::move(pipeExpr->input));
            }
        }
    }

    return std::make_unique<ExprStmt>(std::move(expr));
}

std::unique_ptr<Stmt> Parser::returnStmt() {
    auto value = expression();
    return std::make_unique<ReturnStmt>(std::move(value));
}

std::unique_ptr<Stmt> Parser::ifStmt() {
    auto condition = expression();
    auto thenBranch = statement();

    std::unique_ptr<Stmt> elseBranch;
    if (match({TokenType::ELSE})) {
        elseBranch = statement();
    }

    return std::make_unique<IfStmt>(
        std::move(condition), std::move(thenBranch), std::move(elseBranch)
    );
}

std::unique_ptr<Stmt> Parser::whileStmt() {
    auto condition = expression();
    auto body = statement();

    return std::make_unique<WhileStmt>(std::move(condition), std::move(body));
}

std::unique_ptr<Stmt> Parser::asmStmt() {
    consume(TokenType::LBRACE, "Expected '{' after 'asm'");

    std::string asmCode;
    std::vector<std::string> inputVars;
    std::vector<std::string> outputVars;


    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        if (match({TokenType::STRING})) {
            std::string line = std::get<std::string>(previous().value);


            size_t pos = 0;
            while ((pos = line.find('@', pos)) != std::string::npos) {

                if (pos + 1 < line.length() && line[pos + 1] == '@') {
                    pos += 2;
                    continue;
                }


                size_t start = pos + 1;
                size_t end = start;
                while (end < line.length() &&
                       (std::isalnum(line[end]) || line[end] == '_')) {
                    end++;
                }

                if (end > start) {
                    std::string varName = line.substr(start, end - start);



                    bool isOutput = false;
                    size_t commaPos = line.find(',', pos);
                    if (commaPos != std::string::npos) {

                        if (pos < commaPos) {

                            size_t nextAt = line.find('@', commaPos);
                            if (nextAt != std::string::npos) {
                                isOutput = true;
                            }
                        }
                    }


                    if (isOutput) {
                        if (std::find(outputVars.begin(), outputVars.end(), varName) == outputVars.end()) {
                            outputVars.push_back(varName);
                        }
                    }


                    if (std::find(inputVars.begin(), inputVars.end(), varName) == inputVars.end()) {
                        inputVars.push_back(varName);
                    }
                }

                pos = end;
            }

            asmCode += line;
            asmCode += "\n";
        } else {
            Token t = peek();
            throw CompileError(SourceLocation("", t.line, t.column),
                               "Expected string literal in asm block");
        }
    }

    consume(TokenType::RBRACE, "Expected '}' after asm block");

    return std::make_unique<AsmStmt>(asmCode, inputVars, outputVars);
}

std::unique_ptr<Expr> Parser::expression() {
    return assignment();
}

std::unique_ptr<Expr> Parser::assignment() {
    auto expr = pipe();

    if (match({TokenType::ASSIGN})) {
        auto value = assignment();
        return std::make_unique<AssignExpr>(std::move(expr), std::move(value));
    }


    if (match({TokenType::PLUS_ASSIGN, TokenType::MINUS_ASSIGN, TokenType::STAR_ASSIGN,
               TokenType::SLASH_ASSIGN, TokenType::PERCENT_ASSIGN, TokenType::AMP_ASSIGN,
               TokenType::CARET_ASSIGN, TokenType::SHL_ASSIGN, TokenType::SHR_ASSIGN})) {
        Token op = previous();
        auto right = assignment();


        BinaryOp binaryOp;
        switch (op.type) {
            case TokenType::PLUS_ASSIGN: binaryOp = BinaryOp::ADD; break;
            case TokenType::MINUS_ASSIGN: binaryOp = BinaryOp::SUB; break;
            case TokenType::STAR_ASSIGN: binaryOp = BinaryOp::MUL; break;
            case TokenType::SLASH_ASSIGN: binaryOp = BinaryOp::DIV; break;
            case TokenType::PERCENT_ASSIGN: binaryOp = BinaryOp::MOD; break;
            case TokenType::AMP_ASSIGN: binaryOp = BinaryOp::BIT_AND; break;
            case TokenType::CARET_ASSIGN: binaryOp = BinaryOp::BIT_XOR; break;
            case TokenType::SHL_ASSIGN: binaryOp = BinaryOp::SHL; break;
            case TokenType::SHR_ASSIGN: binaryOp = BinaryOp::SHR; break;
            default: {
                Token t = previous();
                throw CompileError(SourceLocation("", t.line, t.column),
                                   "Invalid compound assignment operator");
            }
        }



        std::unique_ptr<Expr> leftClone;
        if (auto* id = dynamic_cast<Identifier*>(expr.get())) {
            leftClone = std::make_unique<Identifier>(id->name);
        } else if (auto* indexExpr = dynamic_cast<IndexExpr*>(expr.get())) {

            if (auto* arrayId = dynamic_cast<Identifier*>(indexExpr->array.get())) {
                if (auto* indexId = dynamic_cast<Identifier*>(indexExpr->index.get())) {
                    leftClone = std::make_unique<IndexExpr>(
                        std::make_unique<Identifier>(arrayId->name),
                        std::make_unique<Identifier>(indexId->name)
                    );
                } else if (auto* indexLit = dynamic_cast<IntegerLiteral*>(indexExpr->index.get())) {
                    leftClone = std::make_unique<IndexExpr>(
                        std::make_unique<Identifier>(arrayId->name),
                        std::make_unique<IntegerLiteral>(indexLit->value)
                    );
                }
            } else if (auto* memberExpr = dynamic_cast<MemberAccessExpr*>(indexExpr->array.get())) {

                if (auto* objId = dynamic_cast<Identifier*>(memberExpr->object.get())) {
                    std::unique_ptr<Expr> clonedIndex;
                    if (auto* indexId = dynamic_cast<Identifier*>(indexExpr->index.get())) {
                        clonedIndex = std::make_unique<Identifier>(indexId->name);
                    } else if (auto* indexLit = dynamic_cast<IntegerLiteral*>(indexExpr->index.get())) {
                        clonedIndex = std::make_unique<IntegerLiteral>(indexLit->value);
                    }
                    if (clonedIndex) {
                        leftClone = std::make_unique<IndexExpr>(
                            std::make_unique<MemberAccessExpr>(
                                std::make_unique<Identifier>(objId->name),
                                memberExpr->member
                            ),
                            std::move(clonedIndex)
                        );
                    }
                }
            }
        } else if (auto* memberExpr = dynamic_cast<MemberAccessExpr*>(expr.get())) {

            if (auto* objId = dynamic_cast<Identifier*>(memberExpr->object.get())) {
                leftClone = std::make_unique<MemberAccessExpr>(
                    std::make_unique<Identifier>(objId->name),
                    memberExpr->member
                );
            }
        }

        if (!leftClone) {
            Token t = previous();
            throw CompileError(SourceLocation("", t.line, t.column),
                               "Compound assignment requires simple lvalue");
        }


        auto binaryExpr = std::make_unique<BinaryExpr>(binaryOp, std::move(leftClone), std::move(right));
        return std::make_unique<AssignExpr>(std::move(expr), std::move(binaryExpr));
    }

    return expr;
}

std::unique_ptr<Expr> Parser::pipe() {
    auto expr = ternary();

    while (match({TokenType::PIPE})) {
        auto right = ternary();


        if (auto* asmExpr = dynamic_cast<AsmExpr*>(right.get())) {
            asmExpr->inputs.push_back(std::move(expr));
            expr = std::move(right);
        } else {
            expr = std::make_unique<PipeExpr>(std::move(expr), std::move(right));
        }
    }

    return expr;
}

std::unique_ptr<Expr> Parser::ternary() {
    auto expr = logicalOr();

    if (match({TokenType::QUESTION})) {
        auto thenExpr = expression();
        consume(TokenType::COLON, "Expected ':' in ternary");
        auto elseExpr = expression();

    }

    return expr;
}

std::unique_ptr<Expr> Parser::logicalOr() {
    auto expr = logicalAnd();

    while (match({TokenType::DOUBLE_PIPE})) {
        auto right = logicalAnd();
        expr = std::make_unique<BinaryExpr>(BinaryOp::LOGICAL_OR, std::move(expr), std::move(right));
    }

    return expr;
}

std::unique_ptr<Expr> Parser::logicalAnd() {
    auto expr = bitwiseOr();

    while (match({TokenType::DOUBLE_AMP})) {
        auto right = bitwiseOr();
        expr = std::make_unique<BinaryExpr>(BinaryOp::LOGICAL_AND, std::move(expr), std::move(right));
    }

    return expr;
}

std::unique_ptr<Expr> Parser::bitwiseOr() {
    return bitwiseXor();
}

std::unique_ptr<Expr> Parser::bitwiseXor() {
    auto expr = bitwiseAnd();

    while (match({TokenType::CARET})) {
        auto right = bitwiseAnd();
        expr = std::make_unique<BinaryExpr>(BinaryOp::BIT_XOR, std::move(expr), std::move(right));
    }

    return expr;
}

std::unique_ptr<Expr> Parser::bitwiseAnd() {
    auto expr = equality();

    while (match({TokenType::AMPERSAND})) {
        auto right = equality();
        expr = std::make_unique<BinaryExpr>(BinaryOp::BIT_AND, std::move(expr), std::move(right));
    }

    return expr;
}

std::unique_ptr<Expr> Parser::equality() {
    auto expr = comparison();

    while (match({TokenType::EQ, TokenType::NEQ})) {
        Token op = previous();
        auto right = comparison();
        BinaryOp bop = (op.type == TokenType::EQ) ? BinaryOp::EQ : BinaryOp::NEQ;
        expr = std::make_unique<BinaryExpr>(bop, std::move(expr), std::move(right));
    }

    return expr;
}

std::unique_ptr<Expr> Parser::comparison() {
    auto expr = shift();

    while (match({TokenType::LT, TokenType::GT, TokenType::LTE, TokenType::GTE})) {
        Token op = previous();
        auto right = shift();
        BinaryOp bop;
        switch (op.type) {
            case TokenType::LT: bop = BinaryOp::LT; break;
            case TokenType::GT: bop = BinaryOp::GT; break;
            case TokenType::LTE: bop = BinaryOp::LTE; break;
            case TokenType::GTE: bop = BinaryOp::GTE; break;
            default: {
                Token t = previous();
                throw CompileError(SourceLocation("", t.line, t.column),
                                   "Invalid comparison operator");
            }
        }
        expr = std::make_unique<BinaryExpr>(bop, std::move(expr), std::move(right));
    }

    return expr;
}

std::unique_ptr<Expr> Parser::shift() {
    auto expr = term();

    while (match({TokenType::SHL, TokenType::SHR})) {
        Token op = previous();
        auto right = term();
        BinaryOp bop = (op.type == TokenType::SHL) ? BinaryOp::SHL : BinaryOp::SHR;
        expr = std::make_unique<BinaryExpr>(bop, std::move(expr), std::move(right));
    }

    return expr;
}

std::unique_ptr<Expr> Parser::term() {
    auto expr = factor();

    while (match({TokenType::PLUS, TokenType::MINUS})) {
        Token op = previous();
        auto right = factor();
        BinaryOp bop = (op.type == TokenType::PLUS) ? BinaryOp::ADD : BinaryOp::SUB;
        expr = std::make_unique<BinaryExpr>(bop, std::move(expr), std::move(right));
    }

    return expr;
}

std::unique_ptr<Expr> Parser::factor() {
    auto expr = cast();

    while (match({TokenType::STAR, TokenType::SLASH, TokenType::PERCENT})) {
        Token op = previous();
        auto right = cast();
        BinaryOp bop;
        switch (op.type) {
            case TokenType::STAR: bop = BinaryOp::MUL; break;
            case TokenType::SLASH: bop = BinaryOp::DIV; break;
            case TokenType::PERCENT: bop = BinaryOp::MOD; break;
            default: {
                Token t = previous();
                throw CompileError(SourceLocation("", t.line, t.column),
                                   "Invalid operator");
            }
        }
        expr = std::make_unique<BinaryExpr>(bop, std::move(expr), std::move(right));
    }

    return expr;
}

std::unique_ptr<Expr> Parser::cast() {
    auto expr = unary();

    if (match({TokenType::AS})) {
        auto targetType = parseType();
        return std::make_unique<CastExpr>(std::move(expr), std::move(targetType));
    }

    return expr;
}

std::unique_ptr<Expr> Parser::unary() {
    if (match({TokenType::MINUS})) {
        auto operand = unary();
        return std::make_unique<UnaryExpr>(UnaryOp::NEG, std::move(operand));
    }

    if (match({TokenType::TILDE})) {
        auto operand = unary();
        return std::make_unique<UnaryExpr>(UnaryOp::BIT_NOT, std::move(operand));
    }

    if (match({TokenType::BANG})) {
        auto operand = unary();
        return std::make_unique<UnaryExpr>(UnaryOp::LOGICAL_NOT, std::move(operand));
    }

    if (match({TokenType::STAR})) {
        auto operand = unary();
        return std::make_unique<UnaryExpr>(UnaryOp::DEREF, std::move(operand));
    }

    if (match({TokenType::AMPERSAND})) {
        auto operand = unary();
        return std::make_unique<UnaryExpr>(UnaryOp::ADDR, std::move(operand));
    }

    return call();
}

std::unique_ptr<Expr> Parser::call() {
    auto expr = primary();

    while (true) {
        if (match({TokenType::LPAREN})) {
            if (auto* id = dynamic_cast<Identifier*>(expr.get())) {
                std::vector<std::unique_ptr<Expr>> args;

                if (!check(TokenType::RPAREN)) {
                    do {
                        args.push_back(expression());
                    } while (match({TokenType::COMMA}));
                }

                consume(TokenType::RPAREN, "Expected ')'");
                expr = std::make_unique<CallExpr>(id->name, std::move(args));
            }
        } else if (match({TokenType::LBRACKET})) {
            auto index = expression();
            consume(TokenType::RBRACKET, "Expected ']'");
            expr = std::make_unique<IndexExpr>(std::move(expr), std::move(index));
        } else if (match({TokenType::DOT})) {
            Token member = consume(TokenType::IDENTIFIER, "Expected member name after '.'");
            expr = std::make_unique<MemberAccessExpr>(std::move(expr), member.lexeme);
        } else {
            break;
        }
    }

    return expr;
}

std::unique_ptr<Expr> Parser::primary() {
    if (match({TokenType::INTEGER})) {
        return std::make_unique<IntegerLiteral>(
            std::get<int64_t>(previous().value)
        );
    }

    if (match({TokenType::FLOAT})) {
        return std::make_unique<FloatLiteral>(
            std::get<double>(previous().value)
        );
    }

    if (match({TokenType::STRING})) {
        std::string str = std::get<std::string>(previous().value);


        if (str.find('@') != std::string::npos) {
            auto interpolated = std::make_unique<InterpolatedString>();
            size_t pos = 0;

            while (pos < str.length()) {
                size_t at_pos = str.find('@', pos);

                if (at_pos == std::string::npos) {

                    InterpolatedString::Part part;
                    part.is_literal = true;
                    part.text = str.substr(pos);
                    interpolated->parts.push_back(std::move(part));
                    break;
                }


                if (at_pos > pos) {
                    InterpolatedString::Part part;
                    part.is_literal = true;
                    part.text = str.substr(pos, at_pos - pos);
                    interpolated->parts.push_back(std::move(part));
                }


                size_t var_start = at_pos + 1;
                size_t var_end = var_start;
                while (var_end < str.length() &&
                       (std::isalnum(str[var_end]) || str[var_end] == '_')) {
                    var_end++;
                }

                InterpolatedString::Part part;
                part.is_literal = false;
                part.text = str.substr(var_start, var_end - var_start);
                part.expr = std::make_unique<Identifier>(part.text);
                interpolated->parts.push_back(std::move(part));

                pos = var_end;
            }

            return interpolated;
        }

        return std::make_unique<StringLiteral>(str);
    }

    if (match({TokenType::IDENTIFIER})) {
        return std::make_unique<Identifier>(previous().lexeme);
    }


    if (match({TokenType::RETURN})) {
        return std::make_unique<Identifier>("return");
    }

    if (match({TokenType::LPAREN})) {
        auto expr = expression();
        consume(TokenType::RPAREN, "Expected ')'");
        return expr;
    }


    if (match({TokenType::LBRACKET})) {
        std::vector<std::unique_ptr<Expr>> elements;
        if (!check(TokenType::RBRACKET)) {
            do {
                elements.push_back(expression());
            } while (match({TokenType::COMMA}));
        }
        consume(TokenType::RBRACKET, "Expected ']' after array initializer");
        return std::make_unique<ArrayInitExpr>(std::move(elements));
    }


    if (match({TokenType::ASM})) {
        consume(TokenType::LBRACE, "Expected '{' after 'asm'");

        std::string asmCode;


        while (!check(TokenType::RBRACE) && !isAtEnd()) {
            if (match({TokenType::STRING})) {
                asmCode += std::get<std::string>(previous().value);
                asmCode += "\n";
            } else {
                Token t = peek();
                throw CompileError(SourceLocation("", t.line, t.column),
                                   "Expected string literal in asm block");
            }
        }

        consume(TokenType::RBRACE, "Expected '}' after asm block");


        return std::make_unique<AsmExpr>(asmCode, std::vector<std::unique_ptr<Expr>>());
    }

    {
        Token t = peek();
        throw CompileError(SourceLocation("", t.line, t.column), "Expected expression");
    }
}

}
