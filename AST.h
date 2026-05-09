#pragma once
#include "Token.h"
#include <memory>
#include <vector>
#include <string>

namespace cppcomp {

// ── Base ──────────────────────────────────────────────────────────────────────
struct ASTNode {
    SourceLocation loc;
    virtual ~ASTNode() = default;
};

// ── Expressions ───────────────────────────────────────────────────────────────
struct Expr : ASTNode {};
using ExprPtr = std::unique_ptr<Expr>;

struct IntLiteralExpr   : Expr { long long   value; };
struct FloatLiteralExpr : Expr { double      value; };
struct BoolLiteralExpr  : Expr { bool        value; };
struct StringLiteralExpr: Expr { std::string value; };
struct NullptrExpr      : Expr {};

struct IdentifierExpr : Expr {
    std::string name;
};

struct BinaryExpr : Expr {
    TokenType op;
    ExprPtr   lhs, rhs;
};

struct UnaryExpr : Expr {
    TokenType op;
    bool      prefix;   // true = prefix (!x), false = postfix (x++)
    ExprPtr   operand;
};

struct AssignExpr : Expr {
    TokenType op;       // ASSIGN, PLUS_EQ, …
    ExprPtr   target, value;
};

struct CallExpr : Expr {
    ExprPtr              callee;
    std::vector<ExprPtr> args;
};

struct MemberExpr : Expr {
    ExprPtr     object;
    std::string member;
    bool        isArrow;    // -> vs .
};

struct CastExpr : Expr {
    std::string targetType;
    ExprPtr     operand;
};

struct TernaryExpr : Expr {
    ExprPtr condition, thenExpr, elseExpr;
};

// ── Statements ────────────────────────────────────────────────────────────────
struct Decl;
using DeclPtr = std::unique_ptr<Decl>;

struct Stmt : ASTNode {};
using StmtPtr = std::unique_ptr<Stmt>;

struct BlockStmt    : Stmt { std::vector<StmtPtr> stmts; };
struct DeclStmt     : Stmt { DeclPtr decl; };
struct ExprStmt     : Stmt { ExprPtr expr; };
struct ReturnStmt   : Stmt { ExprPtr value; };   // nullptr = bare return
struct BreakStmt    : Stmt {};
struct ContinueStmt : Stmt {};

struct IfStmt : Stmt {
    ExprPtr condition;
    StmtPtr thenBranch;
    StmtPtr elseBranch;   // nullptr if no else
};

struct WhileStmt : Stmt {
    ExprPtr condition;
    StmtPtr body;
};

struct ForStmt : Stmt {
    StmtPtr init;
    ExprPtr condition;
    ExprPtr increment;
    StmtPtr body;
};

struct DoWhileStmt : Stmt {
    StmtPtr body;
    ExprPtr condition;
};

// ── Declarations ──────────────────────────────────────────────────────────────
struct Decl : ASTNode {};

struct VarDecl : Decl {
    std::string typeName;
    std::string name;
    ExprPtr     initializer;
    bool        isConst     = false;
    bool        isStatic    = false;
};

struct ParamDecl {
    std::string typeName;
    std::string name;
};

struct FunctionDecl : Decl {
    std::string                returnType;
    std::string                name;
    std::vector<ParamDecl>     params;
    std::unique_ptr<BlockStmt> body;        // nullptr = forward declaration
    bool                       isInline   = false;
    bool                       isVirtual  = false;
    bool                       isStatic   = false;
    bool                       isExplicit = false;
};

struct FieldDecl : Decl {
    std::string typeName;
    std::string name;
    ExprPtr     defaultValue;
};

struct ClassDecl : Decl {
    struct Base {
        std::string name;
        std::string access;   // "public" / "protected" / "private"
    };
    std::string          name;
    std::vector<Base>    bases;
    std::vector<DeclPtr> members;
};

struct NamespaceDecl : Decl {
    std::string          name;
    std::vector<DeclPtr> decls;
};

// ── Root ──────────────────────────────────────────────────────────────────────
struct TranslationUnit {
    std::vector<DeclPtr> decls;
};

} // namespace cppcomp
