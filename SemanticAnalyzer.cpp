#include "SemanticAnalyzer.h"
#include <iostream>

namespace cppcomp {

void SemanticAnalyzer::analyze(TranslationUnit& tu) {
    symTable_.pushScope();
    for (const auto& decl : tu.decls) {
        if (decl) {
            analyzeDecl(*decl);
        }
    }
    symTable_.popScope();
}

void SemanticAnalyzer::analyzeDecl(Decl& decl) {
    if (auto* varDecl = dynamic_cast<VarDecl*>(&decl)) {
        analyzeVarDecl(*varDecl);
    } else if (auto* fnDecl = dynamic_cast<FunctionDecl*>(&decl)) {
        analyzeFunctionDecl(*fnDecl);
    } else if (auto* classDecl = dynamic_cast<ClassDecl*>(&decl)) {
        analyzeClassDecl(*classDecl);
    } else if (auto* nsDecl = dynamic_cast<NamespaceDecl*>(&decl)) {
        // Just push a scope (simplified namespace handling)
        symTable_.pushScope();
        for (const auto& d : nsDecl->decls) {
            if (d) analyzeDecl(*d);
        }
        symTable_.popScope();
    }
}

void SemanticAnalyzer::analyzeVarDecl(VarDecl& var) {
    if (var.initializer) {
        std::string initType = analyzeExpr(*var.initializer);
        if (initType != "unknown" && initType != var.typeName) {
            // Very simplified type checking
            error(var.loc, "Type mismatch in initialization. Expected " + var.typeName + ", got " + initType);
        }
    }
    
    Symbol sym{var.name, var.typeName, SymbolKind::Variable, symTable_.currentDepth()};
    if (!symTable_.define(var.name, sym)) {
        error(var.loc, "Redefinition of variable '" + var.name + "'");
    }
}

void SemanticAnalyzer::analyzeFunctionDecl(FunctionDecl& fn) {
    Symbol sym{fn.name, fn.returnType, SymbolKind::Function, symTable_.currentDepth()};
    if (!symTable_.define(fn.name, sym)) {
        error(fn.loc, "Redefinition of function '" + fn.name + "'");
    }

    std::string previousReturnType = currentReturnType_;
    currentReturnType_ = fn.returnType;

    symTable_.pushScope();
    for (const auto& param : fn.params) {
        Symbol paramSym{param.name, param.typeName, SymbolKind::Parameter, symTable_.currentDepth()};
        if (!symTable_.define(param.name, paramSym)) {
            error(fn.loc, "Redefinition of parameter '" + param.name + "'");
        }
    }

    if (fn.body) {
        analyzeBlock(*fn.body);
    }
    symTable_.popScope();
    currentReturnType_ = previousReturnType;
}

void SemanticAnalyzer::analyzeClassDecl(ClassDecl& cls) {
    Symbol sym{cls.name, cls.name, SymbolKind::Type, symTable_.currentDepth()};
    if (!symTable_.define(cls.name, sym)) {
        error(cls.loc, "Redefinition of class '" + cls.name + "'");
    }

    symTable_.pushScope();
    for (const auto& member : cls.members) {
        if (member) analyzeDecl(*member);
    }
    symTable_.popScope();
}

void SemanticAnalyzer::analyzeStmt(Stmt& stmt) {
    if (auto* block = dynamic_cast<BlockStmt*>(&stmt)) {
        // create new scope for block
        symTable_.pushScope();
        analyzeBlock(*block);
        symTable_.popScope();
    } else if (auto* ifStmt = dynamic_cast<IfStmt*>(&stmt)) {
        if (ifStmt->condition) analyzeExpr(*ifStmt->condition);
        if (ifStmt->thenBranch) analyzeStmt(*ifStmt->thenBranch);
        if (ifStmt->elseBranch) analyzeStmt(*ifStmt->elseBranch);
    } else if (auto* whileStmt = dynamic_cast<WhileStmt*>(&stmt)) {
        if (whileStmt->condition) analyzeExpr(*whileStmt->condition);
        if (whileStmt->body) analyzeStmt(*whileStmt->body);
    } else if (auto* forStmt = dynamic_cast<ForStmt*>(&stmt)) {
        symTable_.pushScope();
        if (forStmt->init) analyzeStmt(*forStmt->init);
        if (forStmt->condition) analyzeExpr(*forStmt->condition);
        if (forStmt->increment) analyzeExpr(*forStmt->increment);
        if (forStmt->body) analyzeStmt(*forStmt->body);
        symTable_.popScope();
    } else if (auto* doWhileStmt = dynamic_cast<DoWhileStmt*>(&stmt)) {
        if (doWhileStmt->body) analyzeStmt(*doWhileStmt->body);
        if (doWhileStmt->condition) analyzeExpr(*doWhileStmt->condition);
    } else if (auto* declStmt = dynamic_cast<DeclStmt*>(&stmt)) {
        if (declStmt->decl) analyzeDecl(*declStmt->decl);
    } else if (auto* retStmt = dynamic_cast<ReturnStmt*>(&stmt)) {
        if (retStmt->value) {
            std::string valueType = analyzeExpr(*retStmt->value);
            if (currentReturnType_ == "void") {
                error(retStmt->loc, "Void function should not return a value");
            } else if (valueType != "unknown" && valueType != currentReturnType_) {
                error(retStmt->loc, "Return type mismatch. Expected " + currentReturnType_ +
                                    ", got " + valueType);
            }
        } else if (currentReturnType_ != "void") {
            error(retStmt->loc, "Non-void function must return a value");
        }
    } else if (auto* exprStmt = dynamic_cast<ExprStmt*>(&stmt)) {
        if (exprStmt->expr) analyzeExpr(*exprStmt->expr);
    }
}

void SemanticAnalyzer::analyzeBlock(BlockStmt& block) {
    // Note: We don't push scope here because analyzeFunctionDecl and 
    // analyzeStmt(BlockStmt) handle pushing scopes around block bodies 
    // depending on context.
    for (const auto& stmt : block.stmts) {
        if (stmt) analyzeStmt(*stmt);
    }
}

std::string SemanticAnalyzer::analyzeExpr(Expr& expr) {
    if (dynamic_cast<IntLiteralExpr*>(&expr)) {
        return "int";
    } else if (dynamic_cast<FloatLiteralExpr*>(&expr)) {
        return "double";
    } else if (dynamic_cast<BoolLiteralExpr*>(&expr)) {
        return "bool";
    } else if (dynamic_cast<StringLiteralExpr*>(&expr)) {
        return "const char*";
    } else if (dynamic_cast<NullptrExpr*>(&expr)) {
        return "nullptr_t";
    } else if (auto* idExpr = dynamic_cast<IdentifierExpr*>(&expr)) {
        auto sym = symTable_.lookup(idExpr->name);
        if (!sym) {
            error(idExpr->loc, "Undeclared identifier '" + idExpr->name + "'");
            return "unknown";
        }
        return sym->typeName;
    } else if (auto* binExpr = dynamic_cast<BinaryExpr*>(&expr)) {
        std::string lhsType = "unknown";
        std::string rhsType = "unknown";
        if (binExpr->lhs) lhsType = analyzeExpr(*binExpr->lhs);
        if (binExpr->rhs) rhsType = analyzeExpr(*binExpr->rhs);

        // Relational operators return bool
        if (binExpr->op == TokenType::LT || binExpr->op == TokenType::GT ||
            binExpr->op == TokenType::LT_EQ || binExpr->op == TokenType::GT_EQ ||
            binExpr->op == TokenType::EQ || binExpr->op == TokenType::BANG_EQ ||
            binExpr->op == TokenType::AND_AND || binExpr->op == TokenType::PIPE_PIPE) {
            return "bool";
        }
        
        // Otherwise, naive string match resolution
        return (lhsType != "unknown") ? lhsType : rhsType;
    } else if (auto* assignExpr = dynamic_cast<AssignExpr*>(&expr)) {
        std::string targetType = "unknown";
        std::string valType = "unknown";
        
        if (assignExpr->target) {
            targetType = analyzeExpr(*assignExpr->target);
        }
        if (assignExpr->value) {
            valType = analyzeExpr(*assignExpr->value);
        }

        if (targetType != "unknown" && valType != "unknown" && targetType != valType) {
            error(assignExpr->loc, "Type mismatch in assignment. Cannot assign " + valType + " to " + targetType);
        }
        return targetType;
    } else if (auto* callExpr = dynamic_cast<CallExpr*>(&expr)) {
        std::string calleeType = "unknown";
        if (callExpr->callee) {
            calleeType = analyzeExpr(*callExpr->callee);
        }
        for (const auto& arg : callExpr->args) {
            if (arg) analyzeExpr(*arg);
        }
        // In our naive system, the symbol type of a function is its return type.
        // So calleeType is the return type.
        return calleeType;
    } else if (auto* unExpr = dynamic_cast<UnaryExpr*>(&expr)) {
        if (unExpr->operand) {
            return analyzeExpr(*unExpr->operand);
        }
    } else if (auto* memExpr = dynamic_cast<MemberExpr*>(&expr)) {
        if (memExpr->object) {
            analyzeExpr(*memExpr->object);
            // Simplification: We don't look up member types for now
            return "unknown"; 
        }
    } else if (auto* castExpr = dynamic_cast<CastExpr*>(&expr)) {
        if (castExpr->operand) {
            analyzeExpr(*castExpr->operand);
        }
        return castExpr->targetType;
    } else if (auto* ternaryExpr = dynamic_cast<TernaryExpr*>(&expr)) {
        if (ternaryExpr->condition) analyzeExpr(*ternaryExpr->condition);
        std::string thenT = "unknown", elseT = "unknown";
        if (ternaryExpr->thenExpr) thenT = analyzeExpr(*ternaryExpr->thenExpr);
        if (ternaryExpr->elseExpr) elseT = analyzeExpr(*ternaryExpr->elseExpr);
        return (thenT != "unknown") ? thenT : elseT;
    }

    return "unknown";
}

void SemanticAnalyzer::error(const SourceLocation& loc, const std::string& msg) {
    hasError_ = true;
    std::string locStr = loc.filename.empty() ? "<unknown location>" : loc.toString();
    std::cerr << "Semantic Error at " << locStr << ": " << msg << "\n";
}

} // namespace cppcomp
