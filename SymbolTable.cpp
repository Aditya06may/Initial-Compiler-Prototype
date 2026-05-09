#include "SymbolTable.h"

namespace cppcomp {

void SymbolTable::pushScope() {
    scopes_.push_back({});
}

void SymbolTable::popScope() {
    if (!scopes_.empty()) scopes_.pop_back();
}

bool SymbolTable::define(const std::string& name, Symbol sym) {
    if (scopes_.empty()) return false;
    auto& top = scopes_.back();
    if (top.count(name)) return false;   // already defined in this scope
    sym.scopeDepth = currentDepth();
    top[name] = std::move(sym);
    return true;
}

std::optional<Symbol> SymbolTable::lookup(const std::string& name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) return found->second;
    }
    return std::nullopt;
}

} // namespace cppcomp
