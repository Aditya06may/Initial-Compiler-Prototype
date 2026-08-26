#include "Parser.h"
#include <iostream>
#include <stdexcept>

namespace cppcomp {

namespace {
bool isTypeStart(TokenType type) {
    switch (type) {
        case TokenType::KW_CONST:
        case TokenType::KW_BOOL:
        case TokenType::KW_CHAR:
        case TokenType::KW_DOUBLE:
        case TokenType::KW_FLOAT:
        case TokenType::KW_INT:
        case TokenType::KW_LONG:
        case TokenType::KW_SHORT:
        case TokenType::KW_SIGNED:
        case TokenType::KW_UNSIGNED:
        case TokenType::KW_VOID:
            return true;
        default:
            return false;
    }
}

std::string stripIntegerSuffix(std::string text) {
    while (!text.empty()) {
        char c = text.back();
        if (c == 'u' || c == 'U' || c == 'l' || c == 'L') {
            text.pop_back();
        } else {
            break;
        }
    }
    return text;
}
}

Parser::Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)), pos_(0), hasError_(false) {}

TranslationUnit Parser::parse() {
    TranslationUnit tu;
    while (!peek().isEOF()) {
        if (DeclPtr decl = parseDecl()) {
            tu.decls.push_back(std::move(decl));
        } else {
            // If parseDecl returned nullptr, we probably hit an error. Try to synchronize.
            synchronize();
        }
    }
    return tu;
}

// ── Token helpers ─────────────────────────────────────────────────────────

const Token& Parser::peek(int offset) const {
    if (pos_ + offset >= tokens_.size()) {
        return tokens_.back(); // Assuming last token is EOF
    }
    return tokens_[pos_ + offset];
}

const Token& Parser::advance() {
    if (!peek().isEOF()) {
        pos_++;
    }
    return tokens_[pos_ - 1];
}

bool Parser::check(TokenType t) const {
    if (peek().isEOF() && t != TokenType::END_OF_FILE) return false;
    return peek().type == t;
}

bool Parser::match(TokenType t) {
    if (check(t)) {
        advance();
        return true;
    }
    return false;
}

const Token& Parser::expect(TokenType t, const std::string& msg) {
    if (check(t)) return advance();
    error(msg);
    return peek(); // Return current token instead of dummy to satisfy reference
}

void Parser::synchronize() {
    advance();

    while (!peek().isEOF()) {
        if (tokens_[pos_ - 1].type == TokenType::SEMICOLON) return;

        switch (peek().type) {
            case TokenType::KW_CLASS:
            case TokenType::KW_NAMESPACE:
            case TokenType::KW_IF:
            case TokenType::KW_WHILE:
            case TokenType::KW_FOR:
            case TokenType::KW_DO:
            case TokenType::KW_RETURN:
            case TokenType::KW_INT:
            case TokenType::KW_FLOAT:
            case TokenType::KW_DOUBLE:
            case TokenType::KW_BOOL:
            case TokenType::KW_VOID:
            case TokenType::KW_CHAR:
                return;
            default:
                break;
        }

        advance();
    }
}

void Parser::error(const std::string& msg) {
    hasError_ = true;
    std::cerr << "Error at " << peek().loc.toString() << ": " << msg << "\n";
}

// ── Helpers ───────────────────────────────────────────────────────────────

std::string Parser::parseTypeName(SourceLocation* loc) {
    std::string typeStr;
    if (match(TokenType::KW_CONST)) {
        typeStr += "const ";
    }
    if (peek().isKeyword() || check(TokenType::IDENTIFIER)) {
        const Token& token = advance();
        if (loc && typeStr.empty()) {
            *loc = token.loc;
        }
        typeStr += token.lexeme;
        while (match(TokenType::STAR)) {
            typeStr += "*";
        }
        return typeStr;
    }
    error("Expected type name");
    return "";
}

ParamDecl Parser::parseParam() {
    ParamDecl p;
    p.typeName = parseTypeName();
    if (check(TokenType::IDENTIFIER)) {
        p.name = advance().lexeme;
    }
    return p;
}

// ── Declarations ──────────────────────────────────────────────────────────

DeclPtr Parser::parseDecl() {
    if (match(TokenType::KW_CLASS)) {
        return parseClassDecl();
    }
    if (match(TokenType::KW_NAMESPACE)) {
        return parseNamespaceDecl();
    }
    return parseFunctionOrVar();
}

DeclPtr Parser::parseFunctionOrVar() {
    // Very simplified for current scope: type identifier ( ...
    SourceLocation typeLoc = peek().loc;
    std::string typeName = parseTypeName(&typeLoc);
    if (typeName.empty()) return nullptr;

    if (!check(TokenType::IDENTIFIER)) {
        error("Expected identifier after type");
        return nullptr;
    }
    std::string name = advance().lexeme;

    if (match(TokenType::LPAREN)) {
        // Function
        auto func = std::make_unique<FunctionDecl>();
        func->loc = typeLoc;
        func->returnType = typeName;
        func->name = name;

        if (!check(TokenType::RPAREN)) {
            do {
                func->params.push_back(parseParam());
            } while (match(TokenType::COMMA));
        }
        expect(TokenType::RPAREN, "Expected ')' after parameters");

        if (match(TokenType::SEMICOLON)) {
            func->body = nullptr;
        } else {
            expect(TokenType::LBRACE, "Expected '{' before function body");
            StmtPtr bodyStmt = parseBlock();
            if (auto block = dynamic_cast<BlockStmt*>(bodyStmt.get())) {
                bodyStmt.release();
                func->body.reset(block);
            } else {
                error("Expected block for function body");
            }
        }
        return func;
    } else {
        // Variable
        auto var = std::make_unique<VarDecl>();
        var->loc = typeLoc;
        var->typeName = typeName;
        var->name = name;

        if (match(TokenType::ASSIGN)) {
            var->initializer = parseExpr();
        }
        expect(TokenType::SEMICOLON, "Expected ';' after variable declaration");
        return var;
    }
}

DeclPtr Parser::parseClassDecl() {
    auto cls = std::make_unique<ClassDecl>();
    cls->loc = tokens_[pos_ - 1].loc;
    if (check(TokenType::IDENTIFIER)) {
        cls->name = advance().lexeme;
    } else {
        error("Expected class name");
        return nullptr;
    }

    if (match(TokenType::COLON)) {
        // Parse bases simplified: just one for now, or loop
        do {
            std::string access = "private";
            if (match(TokenType::KW_PUBLIC)) access = "public";
            else if (match(TokenType::KW_PROTECTED)) access = "protected";
            else if (match(TokenType::KW_PRIVATE)) access = "private";

            if (check(TokenType::IDENTIFIER)) {
                cls->bases.push_back({advance().lexeme, access});
            } else {
                error("Expected base class name");
            }
        } while (match(TokenType::COMMA));
    }

    expect(TokenType::LBRACE, "Expected '{' before class body");
    while (!check(TokenType::RBRACE) && !peek().isEOF()) {
        // parse member simplified.
        // C++ classes can have access modifiers (public: private:)
        if (match(TokenType::KW_PUBLIC) || match(TokenType::KW_PRIVATE) || match(TokenType::KW_PROTECTED)) {
            expect(TokenType::COLON, "Expected ':' after access modifier");
            continue;
        }
        if (DeclPtr mem = parseDecl()) {
            cls->members.push_back(std::move(mem));
        } else {
            synchronize();
        }
    }
    expect(TokenType::RBRACE, "Expected '}' after class body");
    expect(TokenType::SEMICOLON, "Expected ';' after class declaration");
    return cls;
}

DeclPtr Parser::parseNamespaceDecl() {
    auto ns = std::make_unique<NamespaceDecl>();
    ns->loc = tokens_[pos_ - 1].loc;
    if (check(TokenType::IDENTIFIER)) {
        ns->name = advance().lexeme;
    }
    expect(TokenType::LBRACE, "Expected '{' before namespace body");
    while (!check(TokenType::RBRACE) && !peek().isEOF()) {
        if (DeclPtr d = parseDecl()) {
            ns->decls.push_back(std::move(d));
        } else {
            synchronize();
        }
    }
    expect(TokenType::RBRACE, "Expected '}' after namespace body");
    return ns;
}

// ── Statements ────────────────────────────────────────────────────────────

StmtPtr Parser::parseStmt() {
    if (match(TokenType::LBRACE)) return parseBlock();
    if (match(TokenType::KW_IF)) return parseIfStmt();
    if (match(TokenType::KW_WHILE)) return parseWhileStmt();
    if (match(TokenType::KW_DO)) return parseDoWhileStmt();
    if (match(TokenType::KW_FOR)) return parseForStmt();
    if (match(TokenType::KW_RETURN)) return parseReturnStmt();
    if (match(TokenType::KW_BREAK)) {
        auto stmt = std::make_unique<BreakStmt>();
        stmt->loc = tokens_[pos_ - 1].loc;
        expect(TokenType::SEMICOLON, "Expected ';' after break");
        return stmt;
    }
    if (match(TokenType::KW_CONTINUE)) {
        auto stmt = std::make_unique<ContinueStmt>();
        stmt->loc = tokens_[pos_ - 1].loc;
        expect(TokenType::SEMICOLON, "Expected ';' after continue");
        return stmt;
    }
    if (isTypeStart(peek().type)) {
        auto stmt = std::make_unique<DeclStmt>();
        stmt->decl = parseFunctionOrVar();
        return stmt;
    }

    auto exprStmt = std::make_unique<ExprStmt>();
    exprStmt->expr = parseExpr();
    expect(TokenType::SEMICOLON, "Expected ';' after expression");
    return exprStmt;
}

StmtPtr Parser::parseBlock() {
    auto block = std::make_unique<BlockStmt>();
    block->loc = tokens_[pos_ - 1].loc;
    if (check(TokenType::LBRACE)) {
        advance();
    }
    while (!check(TokenType::RBRACE) && !peek().isEOF()) {
        block->stmts.push_back(parseStmt());
    }
    expect(TokenType::RBRACE, "Expected '}' after block");
    return block;
}

StmtPtr Parser::parseIfStmt() {
    auto stmt = std::make_unique<IfStmt>();
    stmt->loc = tokens_[pos_ - 1].loc;
    expect(TokenType::LPAREN, "Expected '(' after 'if'");
    stmt->condition = parseExpr();
    expect(TokenType::RPAREN, "Expected ')' after if condition");
    
    stmt->thenBranch = parseStmt();
    
    if (match(TokenType::KW_ELSE)) {
        stmt->elseBranch = parseStmt();
    }
    return stmt;
}

StmtPtr Parser::parseWhileStmt() {
    auto stmt = std::make_unique<WhileStmt>();
    stmt->loc = tokens_[pos_ - 1].loc;
    expect(TokenType::LPAREN, "Expected '(' after 'while'");
    stmt->condition = parseExpr();
    expect(TokenType::RPAREN, "Expected ')' after while condition");
    stmt->body = parseStmt();
    return stmt;
}

StmtPtr Parser::parseDoWhileStmt() {
    auto stmt = std::make_unique<DoWhileStmt>();
    stmt->loc = tokens_[pos_ - 1].loc;
    stmt->body = parseStmt();
    expect(TokenType::KW_WHILE, "Expected 'while' after do-block");
    expect(TokenType::LPAREN, "Expected '(' after 'while'");
    stmt->condition = parseExpr();
    expect(TokenType::RPAREN, "Expected ')' after while condition");
    expect(TokenType::SEMICOLON, "Expected ';' after do-while condition");
    return stmt;
}

StmtPtr Parser::parseForStmt() {
    auto stmt = std::make_unique<ForStmt>();
    stmt->loc = tokens_[pos_ - 1].loc;
    expect(TokenType::LPAREN, "Expected '(' after 'for'");
    
    if (match(TokenType::SEMICOLON)) {
        stmt->init = nullptr;
    } else if (isTypeStart(peek().type)) {
        auto initDecl = std::make_unique<DeclStmt>();
        initDecl->decl = parseFunctionOrVar();
        stmt->init = std::move(initDecl);
    } else {
        auto initExpr = std::make_unique<ExprStmt>();
        initExpr->expr = parseExpr();
        expect(TokenType::SEMICOLON, "Expected ';' after loop init");
        stmt->init = std::move(initExpr);
    }
    
    if (!check(TokenType::SEMICOLON)) {
        stmt->condition = parseExpr();
    }
    expect(TokenType::SEMICOLON, "Expected ';' after loop condition");
    
    if (!check(TokenType::RPAREN)) {
        stmt->increment = parseExpr();
    }
    expect(TokenType::RPAREN, "Expected ')' after for clauses");
    
    stmt->body = parseStmt();
    return stmt;
}

StmtPtr Parser::parseReturnStmt() {
    auto stmt = std::make_unique<ReturnStmt>();
    stmt->loc = tokens_[pos_ - 1].loc;
    if (!check(TokenType::SEMICOLON)) {
        stmt->value = parseExpr();
    }
    expect(TokenType::SEMICOLON, "Expected ';' after return");
    return stmt;
}

// ── Expressions ───────────────────────────────────────────────────────────

ExprPtr Parser::parseExpr() {
    return parseAssignment();
}

ExprPtr Parser::parseAssignment() {
    ExprPtr expr = parseTernary();

    if (match(TokenType::ASSIGN) || match(TokenType::PLUS_EQ) || match(TokenType::MINUS_EQ) ||
        match(TokenType::STAR_EQ) || match(TokenType::SLASH_EQ) || match(TokenType::PERCENT_EQ)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr value = parseAssignment(); // Right-associative

        auto assign = std::make_unique<AssignExpr>();
        assign->loc = tokens_[pos_ - 1].loc;
        assign->op = op;
        assign->target = std::move(expr);
        assign->value = std::move(value);
        return assign;
    }

    return expr;
}

ExprPtr Parser::parseTernary() {
    ExprPtr expr = parseLogicalOr();

    if (match(TokenType::QUESTION)) {
        ExprPtr thenExpr = parseExpr();
        expect(TokenType::COLON, "Expected ':' in ternary operator");
        ExprPtr elseExpr = parseTernary(); // Right-associative

        auto ternary = std::make_unique<TernaryExpr>();
        ternary->loc = tokens_[pos_ - 1].loc;
        ternary->condition = std::move(expr);
        ternary->thenExpr = std::move(thenExpr);
        ternary->elseExpr = std::move(elseExpr);
        return ternary;
    }

    return expr;
}

ExprPtr Parser::parseLogicalOr() {
    ExprPtr expr = parseLogicalAnd();

    while (match(TokenType::PIPE_PIPE)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr right = parseLogicalAnd();
        
        auto binary = std::make_unique<BinaryExpr>();
        binary->loc = tokens_[pos_ - 1].loc;
        binary->op = op;
        binary->lhs = std::move(expr);
        binary->rhs = std::move(right);
        expr = std::move(binary);
    }

    return expr;
}

ExprPtr Parser::parseLogicalAnd() {
    ExprPtr expr = parseBitwiseOr();

    while (match(TokenType::AND_AND)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr right = parseBitwiseOr();
        
        auto binary = std::make_unique<BinaryExpr>();
        binary->loc = tokens_[pos_ - 1].loc;
        binary->op = op;
        binary->lhs = std::move(expr);
        binary->rhs = std::move(right);
        expr = std::move(binary);
    }

    return expr;
}

ExprPtr Parser::parseBitwiseOr() {
    ExprPtr expr = parseBitwiseXor();

    while (match(TokenType::PIPE)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr right = parseBitwiseXor();
        
        auto binary = std::make_unique<BinaryExpr>();
        binary->loc = tokens_[pos_ - 1].loc;
        binary->op = op;
        binary->lhs = std::move(expr);
        binary->rhs = std::move(right);
        expr = std::move(binary);
    }

    return expr;
}

ExprPtr Parser::parseBitwiseXor() {
    ExprPtr expr = parseBitwiseAnd();

    while (match(TokenType::CARET)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr right = parseBitwiseAnd();
        
        auto binary = std::make_unique<BinaryExpr>();
        binary->loc = tokens_[pos_ - 1].loc;
        binary->op = op;
        binary->lhs = std::move(expr);
        binary->rhs = std::move(right);
        expr = std::move(binary);
    }

    return expr;
}

ExprPtr Parser::parseBitwiseAnd() {
    ExprPtr expr = parseEquality();

    while (match(TokenType::AMP)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr right = parseEquality();
        
        auto binary = std::make_unique<BinaryExpr>();
        binary->loc = tokens_[pos_ - 1].loc;
        binary->op = op;
        binary->lhs = std::move(expr);
        binary->rhs = std::move(right);
        expr = std::move(binary);
    }

    return expr;
}

ExprPtr Parser::parseEquality() {
    ExprPtr expr = parseRelational();

    while (match(TokenType::EQ) || match(TokenType::BANG_EQ)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr right = parseRelational();
        
        auto binary = std::make_unique<BinaryExpr>();
        binary->loc = tokens_[pos_ - 1].loc;
        binary->op = op;
        binary->lhs = std::move(expr);
        binary->rhs = std::move(right);
        expr = std::move(binary);
    }

    return expr;
}

ExprPtr Parser::parseRelational() {
    ExprPtr expr = parseShift();

    while (match(TokenType::LT) || match(TokenType::GT) || match(TokenType::LT_EQ) || match(TokenType::GT_EQ)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr right = parseShift();
        
        auto binary = std::make_unique<BinaryExpr>();
        binary->loc = tokens_[pos_ - 1].loc;
        binary->op = op;
        binary->lhs = std::move(expr);
        binary->rhs = std::move(right);
        expr = std::move(binary);
    }

    return expr;
}

ExprPtr Parser::parseShift() {
    ExprPtr expr = parseAddSub();

    while (match(TokenType::LSHIFT) || match(TokenType::RSHIFT)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr right = parseAddSub();
        
        auto binary = std::make_unique<BinaryExpr>();
        binary->loc = tokens_[pos_ - 1].loc;
        binary->op = op;
        binary->lhs = std::move(expr);
        binary->rhs = std::move(right);
        expr = std::move(binary);
    }

    return expr;
}

ExprPtr Parser::parseAddSub() {
    ExprPtr expr = parseMulDiv();

    while (match(TokenType::PLUS) || match(TokenType::MINUS)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr right = parseMulDiv();
        
        auto binary = std::make_unique<BinaryExpr>();
        binary->loc = tokens_[pos_ - 1].loc;
        binary->op = op;
        binary->lhs = std::move(expr);
        binary->rhs = std::move(right);
        expr = std::move(binary);
    }

    return expr;
}

ExprPtr Parser::parseMulDiv() {
    ExprPtr expr = parseUnary();

    while (match(TokenType::STAR) || match(TokenType::SLASH) || match(TokenType::PERCENT)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr right = parseUnary();
        
        auto binary = std::make_unique<BinaryExpr>();
        binary->loc = tokens_[pos_ - 1].loc;
        binary->op = op;
        binary->lhs = std::move(expr);
        binary->rhs = std::move(right);
        expr = std::move(binary);
    }

    return expr;
}

ExprPtr Parser::parseUnary() {
    if (match(TokenType::BANG) || match(TokenType::MINUS) || match(TokenType::PLUS) || 
        match(TokenType::TILDE) || match(TokenType::PLUS_PLUS) || match(TokenType::MINUS_MINUS) ||
        match(TokenType::STAR) || match(TokenType::AMP)) {
        TokenType op = tokens_[pos_ - 1].type;
        ExprPtr operand = parseUnary();
        
        auto unary = std::make_unique<UnaryExpr>();
        unary->loc = tokens_[pos_ - 1].loc;
        unary->op = op;
        unary->prefix = true;
        unary->operand = std::move(operand);
        return unary;
    }

    return parsePostfix();
}

ExprPtr Parser::parsePostfix() {
    ExprPtr expr = parsePrimary();

    while (true) {
        if (match(TokenType::LPAREN)) {
            auto call = std::make_unique<CallExpr>();
            call->callee = std::move(expr);
            if (!check(TokenType::RPAREN)) {
                do {
                    call->args.push_back(parseExpr());
                } while (match(TokenType::COMMA));
            }
            expect(TokenType::RPAREN, "Expected ')' after arguments");
            expr = std::move(call);
        } else if (match(TokenType::DOT) || match(TokenType::ARROW)) {
            bool isArrow = (tokens_[pos_ - 1].type == TokenType::ARROW);
            if (!check(TokenType::IDENTIFIER)) {
                error("Expected property name after '.' or '->'");
                break;
            }
            std::string member = advance().lexeme;
            auto memExpr = std::make_unique<MemberExpr>();
            memExpr->loc = tokens_[pos_ - 1].loc;
            memExpr->object = std::move(expr);
            memExpr->member = member;
            memExpr->isArrow = isArrow;
            expr = std::move(memExpr);
        } else if (match(TokenType::PLUS_PLUS) || match(TokenType::MINUS_MINUS)) {
            auto unary = std::make_unique<UnaryExpr>();
            unary->loc = tokens_[pos_ - 1].loc;
            unary->op = tokens_[pos_ - 1].type;
            unary->prefix = false;
            unary->operand = std::move(expr);
            expr = std::move(unary);
        } else {
            break;
        }
    }

    return expr;
}

ExprPtr Parser::parsePrimary() {
    if (match(TokenType::INTEGER_LITERAL)) {
        const Token& token = tokens_[pos_ - 1];
        auto expr = std::make_unique<IntLiteralExpr>();
        expr->loc = token.loc;
        try {
            expr->value = std::stoll(stripIntegerSuffix(token.lexeme), nullptr, 0);
        } catch (const std::exception&) {
            error("Invalid integer literal");
            expr->value = 0;
        }
        return expr;
    }
    if (match(TokenType::FLOAT_LITERAL)) {
        const Token& token = tokens_[pos_ - 1];
        auto expr = std::make_unique<FloatLiteralExpr>();
        expr->loc = token.loc;
        expr->value = std::stod(token.lexeme);
        return expr;
    }
    if (match(TokenType::STRING_LITERAL)) {
        const Token& token = tokens_[pos_ - 1];
        auto expr = std::make_unique<StringLiteralExpr>();
        expr->loc = token.loc;
        // String literal usually includes quotes, we'll strip them or assume lexer did
        expr->value = token.lexeme;
        return expr;
    }
    if (match(TokenType::BOOL_LITERAL) || match(TokenType::KW_TRUE) || match(TokenType::KW_FALSE)) {
        const Token& token = tokens_[pos_ - 1];
        auto expr = std::make_unique<BoolLiteralExpr>();
        expr->loc = token.loc;
        expr->value = (token.type == TokenType::KW_TRUE || token.lexeme == "true");
        return expr;
    }
    if (match(TokenType::KW_NULLPTR)) {
        auto expr = std::make_unique<NullptrExpr>();
        expr->loc = tokens_[pos_ - 1].loc;
        return expr;
    }
    if (match(TokenType::IDENTIFIER)) {
        const Token& token = tokens_[pos_ - 1];
        auto expr = std::make_unique<IdentifierExpr>();
        expr->loc = token.loc;
        expr->name = token.lexeme;
        return expr;
    }
    if (match(TokenType::LPAREN)) {
        ExprPtr expr = parseExpr();
        expect(TokenType::RPAREN, "Expected ')' after expression");
        return expr;
    }

    error("Expected expression");
    // Return a dummy to avoid crash
    auto dummy = std::make_unique<IdentifierExpr>();
    dummy->loc = peek().loc;
    dummy->name = "<error>";
    return dummy;
}

} // namespace cppcomp
