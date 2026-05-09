#pragma once
#include "AST.h"
#include "SymbolTable.h"

namespace cppcomp {

class SemanticAnalyzer {
public:
    void analyze(TranslationUnit& tu);
    bool hasError() const { return hasError_; }

private:
    SymbolTable symTable_;
    bool        hasError_ = false;
    std::string currentReturnType_ = "void";

    void        analyzeDecl(Decl& decl);
    void        analyzeFunctionDecl(FunctionDecl& fn);
    void        analyzeClassDecl(ClassDecl& cls);
    void        analyzeVarDecl(VarDecl& var);
    void        analyzeStmt(Stmt& stmt);
    void        analyzeBlock(BlockStmt& block);
    std::string analyzeExpr(Expr& expr);   // returns inferred type name

    void error(const SourceLocation& loc, const std::string& msg);
};

} // namespace cppcomp
