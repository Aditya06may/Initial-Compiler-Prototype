#include "IRGen.h"
#include <iostream>

namespace cppcomp {

IRGenerator::IRGenerator(const std::string& moduleName) {
    ir_ << "; ModuleID = '" << moduleName << "'\n";
}

void IRGenerator::generate(const TranslationUnit& tu) {
    pushScope();
    for (const auto& decl : tu.decls) {
        if (decl) {
            genDecl(*decl);
        }
    }
    popScope();
}

void IRGenerator::printIR() const {
    std::cout << ir_.str();
}

std::string IRGenerator::newTemp() {
    return "%t" + std::to_string(tempVarCount_++);
}

std::string IRGenerator::newLabel(const std::string& prefix) {
    return prefix + std::to_string(labelCount_++);
}

void IRGenerator::pushScope() {
    scopes_.push_back({});
}

void IRGenerator::popScope() {
    if (!scopes_.empty()) {
        scopes_.pop_back();
    }
}

void IRGenerator::defineSymbol(const std::string& name, const std::string& val, const std::string& type) {
    if (!scopes_.empty()) {
        scopes_.back()[name] = {val, type};
    }
}

std::string IRGenerator::lookupSymbol(const std::string& name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) {
            return found->second.address;
        }
    }
    return {};
}

std::string IRGenerator::lookupSymbolType(const std::string& name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) {
            return found->second.type;
        }
    }
    return "i32";
}

std::string IRGenerator::inferExprType(const Expr& expr) const {
    if (dynamic_cast<const BoolLiteralExpr*>(&expr)) {
        return "i1";
    }
    if (dynamic_cast<const StringLiteralExpr*>(&expr)) {
        return "ptr";
    }
    if (const auto* idExpr = dynamic_cast<const IdentifierExpr*>(&expr)) {
        return lookupSymbolType(idExpr->name);
    }
    if (const auto* binExpr = dynamic_cast<const BinaryExpr*>(&expr)) {
        switch (binExpr->op) {
            case TokenType::LT:
            case TokenType::GT:
            case TokenType::LT_EQ:
            case TokenType::GT_EQ:
            case TokenType::EQ:
            case TokenType::BANG_EQ:
            case TokenType::AND_AND:
            case TokenType::PIPE_PIPE:
                return "i1";
            default:
                break;
        }
    }
    return "i32";
}

std::string IRGenerator::getLLVMType(const std::string& typeName) {
    if (typeName == "ptr" || typeName == "i32" || typeName == "i1" || typeName == "i8" || typeName == "void") {
        return typeName;
    }
    if (!typeName.empty() && typeName.back() == '*') return "ptr";
    if (typeName == "const char*") return "ptr";
    if (typeName == "int") return "i32";
    if (typeName == "float") return "float";
    if (typeName == "double") return "double";
    if (typeName == "bool") return "i1";
    if (typeName == "char") return "i8";
    if (typeName == "void") return "void";
    return "i32";
}

void IRGenerator::genDecl(const Decl& decl) {
    if (const auto* fnDecl = dynamic_cast<const FunctionDecl*>(&decl)) {
        genFunctionDecl(*fnDecl);
    } else if (const auto* varDecl = dynamic_cast<const VarDecl*>(&decl)) {
        genVarDecl(*varDecl);
    } else if (const auto* nsDecl = dynamic_cast<const NamespaceDecl*>(&decl)) {
        for (const auto& nested : nsDecl->decls) {
            if (nested) {
                genDecl(*nested);
            }
        }
    } else if (const auto* clsDecl = dynamic_cast<const ClassDecl*>(&decl)) {
        ir_ << "; class " << clsDecl->name << " omitted\n";
    }
}

void IRGenerator::genFunctionDecl(const FunctionDecl& fn) {
    std::string previousReturnType = currentFunctionReturnType_;
    currentFunctionReturnType_ = getLLVMType(fn.returnType);

    if (!scopes_.empty()) {
        scopes_[0][fn.name] = {"@" + fn.name, currentFunctionReturnType_};
    }

    if (!fn.body) {
        ir_ << "\ndeclare " << currentFunctionReturnType_ << " @" << fn.name << "(";
        for (size_t i = 0; i < fn.params.size(); ++i) {
            if (i > 0) {
                ir_ << ", ";
            }
            ir_ << getLLVMType(fn.params[i].typeName);
        }
        ir_ << ")\n";
        currentFunctionReturnType_ = previousReturnType;
        return;
    }

    ir_ << "\ndefine " << currentFunctionReturnType_ << " @" << fn.name << "(";
    for (size_t i = 0; i < fn.params.size(); ++i) {
        if (i > 0) {
            ir_ << ", ";
        }
        ir_ << getLLVMType(fn.params[i].typeName) << " %" << fn.params[i].name;
    }
    ir_ << ")";

    ir_ << " {\nentry:\n";
    blockTerminated_ = false;
    pushScope();
    for (const auto& param : fn.params) {
        std::string slot = "%" + param.name + ".addr";
        ir_ << "  " << slot << " = alloca " << getLLVMType(param.typeName) << "\n";
        ir_ << "  store " << getLLVMType(param.typeName) << " %" << param.name
            << ", ptr " << slot << "\n";
        defineSymbol(param.name, slot, getLLVMType(param.typeName));
    }

    genBlockStmt(*fn.body);
    if (!blockTerminated_ && fn.returnType == "void") {
        ir_ << "  ret void\n";
    } else if (!blockTerminated_) {
        ir_ << "  ret " << getLLVMType(fn.returnType) << " 0\n";
    }
    popScope();
    ir_ << "}\n";
    currentFunctionReturnType_ = previousReturnType;
}

void IRGenerator::genVarDecl(const VarDecl& var) {
    std::string type = getLLVMType(var.typeName);
    if (scopes_.size() <= 1) {
        ir_ << "@" << var.name << " = global " << type << " 0\n";
        defineSymbol(var.name, "@" + var.name, type);
        return;
    }

    std::string slot = "%" + var.name;
    ir_ << "  " << slot << " = alloca " << type << "\n";
    defineSymbol(var.name, slot, type);
    if (var.initializer) {
        std::string value = genExpr(*var.initializer);
        ir_ << "  store " << type << " " << value << ", ptr " << slot << "\n";
    }
}

void IRGenerator::genStmt(const Stmt& stmt) {
    if (blockTerminated_) {
        return;
    }

    if (const auto* block = dynamic_cast<const BlockStmt*>(&stmt)) {
        pushScope();
        genBlockStmt(*block);
        popScope();
    } else if (const auto* declStmt = dynamic_cast<const DeclStmt*>(&stmt)) {
        if (declStmt->decl) {
            genDecl(*declStmt->decl);
        }
    } else if (const auto* exprStmt = dynamic_cast<const ExprStmt*>(&stmt)) {
        if (exprStmt->expr) {
            genExpr(*exprStmt->expr);
        }
    } else if (const auto* retStmt = dynamic_cast<const ReturnStmt*>(&stmt)) {
        genReturnStmt(*retStmt);
    } else if (const auto* ifStmt = dynamic_cast<const IfStmt*>(&stmt)) {
        genIfStmt(*ifStmt);
    } else if (const auto* whileStmt = dynamic_cast<const WhileStmt*>(&stmt)) {
        genWhileStmt(*whileStmt);
    } else if (const auto* forStmt = dynamic_cast<const ForStmt*>(&stmt)) {
        genForStmt(*forStmt);
    }
}

void IRGenerator::genBlockStmt(const BlockStmt& block) {
    for (const auto& stmt : block.stmts) {
        if (blockTerminated_) {
            break;
        }
        if (stmt) {
            genStmt(*stmt);
        }
    }
}

void IRGenerator::genIfStmt(const IfStmt& stmt) {
    std::string thenLabel = newLabel("if.then");
    std::string elseLabel = newLabel("if.else");
    std::string endLabel = newLabel("if.end");
    std::string cond = stmt.condition ? genCondition(*stmt.condition) : "0";

    ir_ << "  br i1 " << cond << ", label %" << thenLabel << ", label %"
        << (stmt.elseBranch ? elseLabel : endLabel) << "\n";
    ir_ << thenLabel << ":\n";
    blockTerminated_ = false;
    if (stmt.thenBranch) {
        genStmt(*stmt.thenBranch);
    }
    bool thenTerminated = blockTerminated_;
    if (!thenTerminated) {
        ir_ << "  br label %" << endLabel << "\n";
    }

    bool elseTerminated = false;
    if (stmt.elseBranch) {
        ir_ << elseLabel << ":\n";
        blockTerminated_ = false;
        genStmt(*stmt.elseBranch);
        elseTerminated = blockTerminated_;
        if (!elseTerminated) {
            ir_ << "  br label %" << endLabel << "\n";
        }
    }
    ir_ << endLabel << ":\n";
    blockTerminated_ = stmt.elseBranch && thenTerminated && elseTerminated;
}

void IRGenerator::genWhileStmt(const WhileStmt& stmt) {
    std::string condLabel = newLabel("while.cond");
    std::string bodyLabel = newLabel("while.body");
    std::string endLabel = newLabel("while.end");

    ir_ << "  br label %" << condLabel << "\n";
    ir_ << condLabel << ":\n";
    std::string cond = stmt.condition ? genCondition(*stmt.condition) : "0";
    ir_ << "  br i1 " << cond << ", label %" << bodyLabel << ", label %" << endLabel << "\n";
    ir_ << bodyLabel << ":\n";
    blockTerminated_ = false;
    if (stmt.body) {
        genStmt(*stmt.body);
    }
    if (!blockTerminated_) {
        ir_ << "  br label %" << condLabel << "\n";
    }
    ir_ << endLabel << ":\n";
    blockTerminated_ = false;
}

void IRGenerator::genForStmt(const ForStmt& stmt) {
    if (stmt.init) {
        genStmt(*stmt.init);
    }

    std::string condLabel = newLabel("for.cond");
    std::string bodyLabel = newLabel("for.body");
    std::string incLabel = newLabel("for.inc");
    std::string endLabel = newLabel("for.end");

    ir_ << "  br label %" << condLabel << "\n";
    ir_ << condLabel << ":\n";
    std::string cond = stmt.condition ? genCondition(*stmt.condition) : "1";
    ir_ << "  br i1 " << cond << ", label %" << bodyLabel << ", label %" << endLabel << "\n";
    ir_ << bodyLabel << ":\n";
    blockTerminated_ = false;
    if (stmt.body) {
        genStmt(*stmt.body);
    }
    if (!blockTerminated_) {
        ir_ << "  br label %" << incLabel << "\n";
    }
    ir_ << incLabel << ":\n";
    blockTerminated_ = false;
    if (stmt.increment) {
        genExpr(*stmt.increment);
    }
    ir_ << "  br label %" << condLabel << "\n";
    ir_ << endLabel << ":\n";
    blockTerminated_ = false;
}

void IRGenerator::genReturnStmt(const ReturnStmt& stmt) {
    if (stmt.value) {
        std::string value = genExpr(*stmt.value);
        ir_ << "  ret " << currentFunctionReturnType_ << " " << value << "\n";
    } else {
        ir_ << "  ret void\n";
    }
    blockTerminated_ = true;
}

std::string IRGenerator::genCondition(const Expr& expr) {
    std::string value = genExpr(expr);
    if (inferExprType(expr) == "i1") {
        return value;
    }

    std::string cond = newTemp();
    ir_ << "  " << cond << " = icmp ne i32 " << value << ", 0\n";
    return cond;
}

std::string IRGenerator::genExpr(const Expr& expr) {
    if (const auto* intLit = dynamic_cast<const IntLiteralExpr*>(&expr)) {
        return std::to_string(intLit->value);
    }
    if (const auto* strLit = dynamic_cast<const StringLiteralExpr*>(&expr)) {
        auto escapeLLVMString = [](const std::string& s) {
            std::string result;
            for (size_t i = 0; i < s.length(); ++i) {
                if (s[i] == '\\' && i + 1 < s.length()) {
                    char next = s[i+1];
                    if (next == 'n') {
                        result += "\\0A";
                        i++;
                    } else if (next == 't') {
                        result += "\\09";
                        i++;
                    } else if (next == '\\') {
                        result += "\\5C";
                        i++;
                    } else if (next == '"') {
                        result += "\\22";
                        i++;
                    } else {
                        result += s[i];
                    }
                } else {
                    result += s[i];
                }
            }
            return result;
        };

        auto getResolvedLength = [](const std::string& s) {
            size_t len = 0;
            for (size_t i = 0; i < s.length(); ++i) {
                if (s[i] == '\\' && i + 1 < s.length()) {
                    i++;
                }
                len++;
            }
            return len + 1; // +1 for null terminator
        };

        std::string label = "@.str" + std::to_string(globalsCount_++);
        std::string escaped = escapeLLVMString(strLit->value);
        size_t len = getResolvedLength(strLit->value);
        globals_ << label << " = private unnamed_addr constant [" << len << " x i8] c\"" << escaped << "\\00\", align 1\n";
        return label;
    }
    if (const auto* boolLit = dynamic_cast<const BoolLiteralExpr*>(&expr)) {
        return boolLit->value ? "1" : "0";
    }
    if (const auto* idExpr = dynamic_cast<const IdentifierExpr*>(&expr)) {
        std::string slot = lookupSymbol(idExpr->name);
        if (slot.empty()) {
            std::cerr << "Unknown variable name: " << idExpr->name << "\n";
            return "0";
        }
        std::string value = newTemp();
        ir_ << "  " << value << " = load " << lookupSymbolType(idExpr->name)
            << ", ptr " << slot << "\n";
        return value;
    }
    if (const auto* binExpr = dynamic_cast<const BinaryExpr*>(&expr)) {
        if (binExpr->op == TokenType::AND_AND || binExpr->op == TokenType::PIPE_PIPE) {
            std::string lhs = binExpr->lhs ? genCondition(*binExpr->lhs) : "0";
            std::string rhs = binExpr->rhs ? genCondition(*binExpr->rhs) : "0";
            std::string value = newTemp();
            ir_ << "  " << value << " = "
                << (binExpr->op == TokenType::AND_AND ? "and" : "or")
                << " i1 " << lhs << ", " << rhs << "\n";
            return value;
        }

        std::string lhs = binExpr->lhs ? genExpr(*binExpr->lhs) : "0";
        std::string rhs = binExpr->rhs ? genExpr(*binExpr->rhs) : "0";
        std::string value = newTemp();

        switch (binExpr->op) {
            case TokenType::PLUS:
                ir_ << "  " << value << " = add i32 " << lhs << ", " << rhs << "\n";
                break;
            case TokenType::MINUS:
                ir_ << "  " << value << " = sub i32 " << lhs << ", " << rhs << "\n";
                break;
            case TokenType::STAR:
                ir_ << "  " << value << " = mul i32 " << lhs << ", " << rhs << "\n";
                break;
            case TokenType::SLASH:
                ir_ << "  " << value << " = sdiv i32 " << lhs << ", " << rhs << "\n";
                break;
            case TokenType::PERCENT:
                ir_ << "  " << value << " = srem i32 " << lhs << ", " << rhs << "\n";
                break;
            case TokenType::LT:
                ir_ << "  " << value << " = icmp slt i32 " << lhs << ", " << rhs << "\n";
                break;
            case TokenType::GT:
                ir_ << "  " << value << " = icmp sgt i32 " << lhs << ", " << rhs << "\n";
                break;
            case TokenType::LT_EQ:
                ir_ << "  " << value << " = icmp sle i32 " << lhs << ", " << rhs << "\n";
                break;
            case TokenType::GT_EQ:
                ir_ << "  " << value << " = icmp sge i32 " << lhs << ", " << rhs << "\n";
                break;
            case TokenType::EQ:
                ir_ << "  " << value << " = icmp eq i32 " << lhs << ", " << rhs << "\n";
                break;
            case TokenType::BANG_EQ:
                ir_ << "  " << value << " = icmp ne i32 " << lhs << ", " << rhs << "\n";
                break;
            default:
                ir_ << "  " << value << " = add i32 " << lhs << ", " << rhs << "\n";
                break;
        }
        return value;
    }
    if (const auto* assignExpr = dynamic_cast<const AssignExpr*>(&expr)) {
        std::string value = assignExpr->value ? genExpr(*assignExpr->value) : "0";
        if (const auto* idExpr = dynamic_cast<const IdentifierExpr*>(assignExpr->target.get())) {
            std::string slot = lookupSymbol(idExpr->name);
            if (!slot.empty()) {
                ir_ << "  store " << lookupSymbolType(idExpr->name) << " " << value
                    << ", ptr " << slot << "\n";
            }
        }
        return value;
    }
    if (const auto* callExpr = dynamic_cast<const CallExpr*>(&expr)) {
        const auto* callee = dynamic_cast<const IdentifierExpr*>(callExpr->callee.get());
        std::string name = callee ? callee->name : "<expr>";
        std::string retType = callee ? lookupSymbolType(name) : "i32";

        // Evaluate all arguments BEFORE emitting the call instruction,
        // so that argument expression instructions appear before the call line.
        std::vector<std::string> argValues;
        std::vector<std::string> argTypes;
        for (size_t i = 0; i < callExpr->args.size(); ++i) {
            argTypes.push_back(getLLVMType(inferExprType(*callExpr->args[i])));
            argValues.push_back(genExpr(*callExpr->args[i]));
        }

        std::string result = newTemp();
        ir_ << "  " << result << " = call " << retType << " @" << name << "(";
        for (size_t i = 0; i < argValues.size(); ++i) {
            if (i > 0) ir_ << ", ";
            ir_ << argTypes[i] << " " << argValues[i];
        }
        ir_ << ")\n";
        return result;
    }
    if (const auto* unaryExpr = dynamic_cast<const UnaryExpr*>(&expr)) {
        std::string operand = unaryExpr->operand ? genExpr(*unaryExpr->operand) : "0";
        if (unaryExpr->op == TokenType::MINUS) {
            std::string value = newTemp();
            ir_ << "  " << value << " = sub i32 0, " << operand << "\n";
            return value;
        }
        return operand;
    }

    return "0";
}

} // namespace cppcomp
