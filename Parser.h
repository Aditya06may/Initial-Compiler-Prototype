#pragma once
#include "AST.h"
#include "Token.h"
#include <vector>

namespace cppcomp {

class Parser {
public:
    explicit Parser(std::vector<Token> tokens);

    TranslationUnit parse();
    bool hasError() const { return hasError_; }

private:
    std::vector<Token> tokens_;
    size_t             pos_      = 0;
    bool               hasError_ = false;

    // ── Token helpers ─────────────────────────────────────────────────────────
    const Token& peek(int offset = 0) const;
    const Token& advance();
    bool         check(TokenType t) const;
    bool         match(TokenType t);
    const Token& expect(TokenType t, const std::string& msg);
    void         synchronize();   // panic-mode error recovery

    // ── Declarations ──────────────────────────────────────────────────────────
    DeclPtr    parseDecl();
    DeclPtr    parseFunctionOrVar();
    DeclPtr    parseClassDecl();
    DeclPtr    parseNamespaceDecl();

    // ── Statements ────────────────────────────────────────────────────────────
    StmtPtr    parseStmt();
    StmtPtr    parseBlock();
    StmtPtr    parseIfStmt();
    StmtPtr    parseWhileStmt();
    StmtPtr    parseDoWhileStmt();
    StmtPtr    parseForStmt();
    StmtPtr    parseReturnStmt();

    // ── Expressions (Pratt / precedence-climbing) ─────────────────────────────
    ExprPtr    parseExpr();
    ExprPtr    parseAssignment();
    ExprPtr    parseTernary();
    ExprPtr    parseLogicalOr();
    ExprPtr    parseLogicalAnd();
    ExprPtr    parseBitwiseOr();
    ExprPtr    parseBitwiseXor();
    ExprPtr    parseBitwiseAnd();
    ExprPtr    parseEquality();
    ExprPtr    parseRelational();
    ExprPtr    parseShift();
    ExprPtr    parseAddSub();
    ExprPtr    parseMulDiv();
    ExprPtr    parseUnary();
    ExprPtr    parsePostfix();
    ExprPtr    parsePrimary();

    // ── Helpers ───────────────────────────────────────────────────────────────
    std::string parseTypeName(SourceLocation* loc = nullptr);
    ParamDecl   parseParam();

    void error(const std::string& msg);
};

} // namespace cppcomp
