#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include <optional>

namespace cppcomp {

enum class SymbolKind { Variable, Function, Type, Parameter };

struct Symbol {
    std::string name;
    std::string typeName;
    SymbolKind  kind;
    int         scopeDepth = 0;
};

class SymbolTable {
public:
    void pushScope();
    void popScope();

    // Returns false if name already exists in the current scope
    bool define(const std::string& name, Symbol sym);

    // Searches from innermost to outermost scope
    std::optional<Symbol> lookup(const std::string& name) const;

    int currentDepth() const { return static_cast<int>(scopes_.size()) - 1; }

private:
    std::vector<std::unordered_map<std::string, Symbol>> scopes_;
};

} // namespace cppcomp
