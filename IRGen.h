#pragma once

#include "AST.h"
#include <unordered_map>
#include <vector>
#include <string>
#include <sstream>

namespace cppcomp {

class IRGenerator {
public:
    explicit IRGenerator(const std::string& moduleName);

    void generate(const TranslationUnit& tu);
    std::string getIR() const { return globals_.str() + ir_.str(); }
    void printIR() const;

private:
    std::ostringstream globals_;
    int globalsCount_ = 0;
    std::ostringstream ir_;
    int tempVarCount_ = 0;
    int labelCount_ = 0;
    bool blockTerminated_ = false;
    
    std::string newTemp();
    std::string newLabel(const std::string& prefix = "label");

    struct SymbolBinding {
        std::string address;
        std::string type;
    };

    // Symbol table mapping variable names to their memory allocations
    std::vector<std::unordered_map<std::string, SymbolBinding>> scopes_;
    std::string currentFunctionReturnType_ = "i32";

    void pushScope();
    void popScope();
    void defineSymbol(const std::string& name, const std::string& val, const std::string& type);
    std::string lookupSymbol(const std::string& name) const;
    std::string lookupSymbolType(const std::string& name) const;
    std::string inferExprType(const Expr& expr) const;
    std::string genCondition(const Expr& expr);

    // AST Traversals
    void        genDecl(const Decl& decl);
    void        genFunctionDecl(const FunctionDecl& fn);
    void        genVarDecl(const VarDecl& var);
    
    void        genStmt(const Stmt& stmt);
    void        genBlockStmt(const BlockStmt& block);
    void        genIfStmt(const IfStmt& stmt);
    void        genWhileStmt(const WhileStmt& stmt);
    void        genForStmt(const ForStmt& stmt);
    void        genReturnStmt(const ReturnStmt& stmt);
    
    std::string genExpr(const Expr& expr);
    
    // Type Helpers
    std::string getLLVMType(const std::string& typeName);
};

} // namespace cppcomp
