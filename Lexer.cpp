#include "Lexer.h"
#include <cctype>
#include <iostream>

namespace cppcomp {



// ── Keyword table ─────────────────────────────────────────────────────────────
static const std::unordered_map<std::string, TokenType> KEYWORDS = {
    {"auto",TokenType::KW_AUTO},{"bool",TokenType::KW_BOOL},{"break",TokenType::KW_BREAK},{"case",TokenType::KW_CASE},
    {"catch",TokenType::KW_CATCH},{"char",TokenType::KW_CHAR},{"class",TokenType::KW_CLASS},{"const",TokenType::KW_CONST},
    {"constexpr",TokenType::KW_CONSTEXPR},{"continue",TokenType::KW_CONTINUE},{"default",TokenType::KW_DEFAULT},
    {"delete",TokenType::KW_DELETE},{"do",TokenType::KW_DO},{"double",TokenType::KW_DOUBLE},{"else",TokenType::KW_ELSE},
    {"enum",TokenType::KW_ENUM},{"explicit",TokenType::KW_EXPLICIT},{"extern",TokenType::KW_EXTERN},
    {"false",TokenType::KW_FALSE},{"float",TokenType::KW_FLOAT},{"for",TokenType::KW_FOR},{"friend",TokenType::KW_FRIEND},
    {"if",TokenType::KW_IF},{"inline",TokenType::KW_INLINE},{"int",TokenType::KW_INT},{"long",TokenType::KW_LONG},
    {"namespace",TokenType::KW_NAMESPACE},{"new",TokenType::KW_NEW},{"nullptr",TokenType::KW_NULLPTR},
    {"operator",TokenType::KW_OPERATOR},{"private",TokenType::KW_PRIVATE},{"protected",TokenType::KW_PROTECTED},
    {"public",TokenType::KW_PUBLIC},{"return",TokenType::KW_RETURN},{"short",TokenType::KW_SHORT},
    {"signed",TokenType::KW_SIGNED},{"sizeof",TokenType::KW_SIZEOF},{"static",TokenType::KW_STATIC},
    {"struct",TokenType::KW_STRUCT},{"switch",TokenType::KW_SWITCH},{"template",TokenType::KW_TEMPLATE},
    {"this",TokenType::KW_THIS},{"throw",TokenType::KW_THROW},{"true",TokenType::KW_TRUE},{"try",TokenType::KW_TRY},
    {"typedef",TokenType::KW_TYPEDEF},{"typename",TokenType::KW_TYPENAME},{"union",TokenType::KW_UNION},
    {"unsigned",TokenType::KW_UNSIGNED},{"using",TokenType::KW_USING},{"virtual",TokenType::KW_VIRTUAL},
    {"void",TokenType::KW_VOID},{"volatile",TokenType::KW_VOLATILE},{"while",TokenType::KW_WHILE}
};

const std::unordered_map<std::string, TokenType>& getKeywordMap() { return KEYWORDS; }

// ── Constructor ───────────────────────────────────────────────────────────────
Lexer::Lexer(std::string source, std::string filename)
    : source_(std::move(source)), filename_(std::move(filename)) {}

// ── Primitive helpers ─────────────────────────────────────────────────────────
char Lexer::peek(int offset) const {
    size_t idx = pos_ + offset;
    return idx < source_.size() ? source_[idx] : '\0';
}

char Lexer::advance() {
    char c = source_[pos_++];
    if (c == '\n') { line_++; col_ = 1; } else { col_++; }
    return c;
}

bool Lexer::match(char expected) {
    if (pos_ < source_.size() && source_[pos_] == expected) {
        advance(); return true;
    }
    return false;
}

void Lexer::skipWhitespaceAndComments() {
    while (pos_ < source_.size()) {
        char c = peek();
        if (std::isspace(static_cast<unsigned char>(c))) { advance(); continue; }
        if (c == '/' && peek(1) == '/') {
            while (pos_ < source_.size() && peek() != '\n') advance();
            continue;
        }
        if (c == '/' && peek(1) == '*') {
            SourceLocation commentLoc = currentLoc();
            advance(); advance();
            while (pos_ < source_.size()) {
                if (peek() == '*' && peek(1) == '/') { advance(); advance(); break; }
                advance();
            }
            if (pos_ >= source_.size()) {
                hasError_ = true;
                std::cerr << "[Lexer Error] " << commentLoc.toString()
                          << ": Unterminated block comment\n";
            }
            continue;
        }
        break;
    }
}

Token Lexer::makeToken(TokenType type, const std::string& lexeme) {
    return Token(type, lexeme, tokenStartLoc_);
}

Token Lexer::errorToken(const std::string& msg) {
    hasError_ = true;
    std::cerr << "[Lexer Error] " << currentLoc().toString() << ": " << msg << "\n";
    return makeToken(TokenType::UNKNOWN, msg);
}

// ── Lexing rules ──────────────────────────────────────────────────────────────
Token Lexer::lexIdentifierOrKeyword() {
    size_t start = pos_ - 1;
    while (pos_ < source_.size() &&
           (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_'))
        advance();
    std::string text = source_.substr(start, pos_ - start);
    auto it = KEYWORDS.find(text);
    return makeToken(it != KEYWORDS.end() ? it->second : TokenType::IDENTIFIER, text);
}

Token Lexer::lexNumber() {
    size_t start = pos_ - 1;
    bool isFloat  = false;

    // Hex
    if (source_[start] == '0' && (peek() == 'x' || peek() == 'X')) {
        advance();
        while (std::isxdigit(static_cast<unsigned char>(peek()))) advance();
    } else {
        while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
        if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) {
            isFloat = true; advance();
            while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
        }
        if (peek() == 'e' || peek() == 'E') {
            isFloat = true; advance();
            if (peek() == '+' || peek() == '-') advance();
            while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
        }
    }
    // Suffixes
    while (peek()=='u'||peek()=='U'||peek()=='l'||peek()=='L'||peek()=='f'||peek()=='F')
        advance();

    return makeToken(isFloat ? TokenType::FLOAT_LITERAL : TokenType::INTEGER_LITERAL,
                     source_.substr(start, pos_ - start));
}

Token Lexer::lexString() {
    size_t start = pos_;
    while (pos_ < source_.size() && peek() != '"') {
        if (peek() == '\\') advance(); // skip escape char
        advance();
    }
    if (pos_ >= source_.size()) return errorToken("Unterminated string literal");
    advance(); // closing "
    return makeToken(TokenType::STRING_LITERAL, source_.substr(start, pos_ - start - 1));
}

Token Lexer::lexChar() {
    size_t start = pos_;
    if (peek() == '\\') advance(); // escape
    advance();
    if (peek() != '\'') return errorToken("Unterminated char literal");
    advance(); // closing '
    return makeToken(TokenType::CHAR_LITERAL, source_.substr(start, pos_ - start - 1));
}

Token Lexer::lexOperatorOrDelimiter() {
    char c = source_[pos_ - 1];
    switch (c) {
        case '(': return makeToken(TokenType::LPAREN,     "(");
        case ')': return makeToken(TokenType::RPAREN,     ")");
        case '{': return makeToken(TokenType::LBRACE,     "{");
        case '}': return makeToken(TokenType::RBRACE,     "}");
        case '[': return makeToken(TokenType::LBRACKET,   "[");
        case ']': return makeToken(TokenType::RBRACKET,   "]");
        case ';': return makeToken(TokenType::SEMICOLON,  ";");
        case ',': return makeToken(TokenType::COMMA,      ",");
        case '~': return makeToken(TokenType::TILDE,      "~");
        case '#': return makeToken(TokenType::HASH,       "#");
        case '?': return makeToken(TokenType::QUESTION,   "?");

        case '+':
            if (match('+')) return makeToken(TokenType::PLUS_PLUS, "++");
            if (match('=')) return makeToken(TokenType::PLUS_EQ,   "+=");
            return makeToken(TokenType::PLUS, "+");
        case '-':
            if (match('-')) return makeToken(TokenType::MINUS_MINUS, "--");
            if (match('=')) return makeToken(TokenType::MINUS_EQ,    "-=");
            if (match('>')) return makeToken(TokenType::ARROW,        "->");
            return makeToken(TokenType::MINUS, "-");
        case '*': return match('=') ? makeToken(TokenType::STAR_EQ,    "*=") : makeToken(TokenType::STAR,    "*");
        case '/': return match('=') ? makeToken(TokenType::SLASH_EQ,   "/=") : makeToken(TokenType::SLASH,   "/");
        case '%': return match('=') ? makeToken(TokenType::PERCENT_EQ, "%=") : makeToken(TokenType::PERCENT, "%");
        case '&':
            if (match('&')) return makeToken(TokenType::AND_AND, "&&");
            if (match('=')) return makeToken(TokenType::AMP_EQ,  "&=");
            return makeToken(TokenType::AMP, "&");
        case '|':
            if (match('|')) return makeToken(TokenType::PIPE_PIPE, "||");
            if (match('=')) return makeToken(TokenType::PIPE_EQ,   "|=");
            return makeToken(TokenType::PIPE, "|");
        case '^': return match('=') ? makeToken(TokenType::CARET_EQ, "^=") : makeToken(TokenType::CARET, "^");
        case '!': return match('=') ? makeToken(TokenType::BANG_EQ,  "!=") : makeToken(TokenType::BANG,  "!");
        case '=': return match('=') ? makeToken(TokenType::EQ,       "==") : makeToken(TokenType::ASSIGN,"=");
        case '<':
            if (match('<')) return match('=') ? makeToken(TokenType::LSHIFT_EQ,"<<=") : makeToken(TokenType::LSHIFT,"<<");
            if (match('=')) return makeToken(TokenType::LT_EQ, "<=");
            return makeToken(TokenType::LT, "<");
        case '>':
            if (match('>')) return match('=') ? makeToken(TokenType::RSHIFT_EQ,">>=") : makeToken(TokenType::RSHIFT,">>");
            if (match('=')) return makeToken(TokenType::GT_EQ, ">=");
            return makeToken(TokenType::GT, ">");
        case '.': return makeToken(TokenType::DOT,   ".");
        case ':': return match(':') ? makeToken(TokenType::SCOPE, "::") : makeToken(TokenType::COLON, ":");
    }
    return errorToken(std::string("Unexpected character: ") + c);
}

// ── Public interface ──────────────────────────────────────────────────────────
Token Lexer::nextToken() {
    skipWhitespaceAndComments();
    tokenStartLoc_ = currentLoc();
    if (pos_ >= source_.size())
        return makeToken(TokenType::END_OF_FILE, "");

    char c = advance();

    if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') return lexIdentifierOrKeyword();
    if (std::isdigit(static_cast<unsigned char>(c)))             return lexNumber();
    if (c == '"')                    return lexString();
    if (c == '\'')                   return lexChar();
    return lexOperatorOrDelimiter();
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    while (true) {
        Token tok = nextToken();
        tokens.push_back(tok);
        if (tok.isEOF()) break;
    }
    return tokens;
}

} // namespace cppcomp
