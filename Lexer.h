#pragma once
#include "Token.h"
#include <string>
#include <vector>

namespace cppcomp {

class Lexer {
public:
    explicit Lexer(std::string source, std::string filename = "<stdin>");

    // Tokenize entire source at once
    std::vector<Token> tokenize();

    // Lazy: return one token at a time
    Token nextToken();

    bool hasError() const { return hasError_; }

private:
    std::string source_;
    std::string filename_;
    size_t      pos_      = 0;
    int         line_     = 1;
    int         col_      = 1;
    bool        hasError_ = false;
    SourceLocation tokenStartLoc_{"", 1, 1};

    char   peek(int offset = 0) const;
    char   advance();
    bool   match(char expected);
    void   skipWhitespaceAndComments();

    Token  lexIdentifierOrKeyword();
    Token  lexNumber();
    Token  lexString();
    Token  lexChar();
    Token  lexOperatorOrDelimiter();

    SourceLocation currentLoc() const { return {filename_, line_, col_}; }
    Token makeToken(TokenType type, const std::string& lexeme);
    Token errorToken(const std::string& msg);
};

} // namespace cppcomp
