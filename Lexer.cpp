#include "Lexer.h"
#include <cctype>
#include <iostream>

namespace cppcomp {

using enum TokenType;

// ── Keyword table ─────────────────────────────────────────────────────────────
static const std::unordered_map<std::string, TokenType> KEYWORDS = {
    {"auto",KW_AUTO},{"bool",KW_BOOL},{"break",KW_BREAK},{"case",KW_CASE},
    {"catch",KW_CATCH},{"char",KW_CHAR},{"class",KW_CLASS},{"const",KW_CONST},
    {"constexpr",KW_CONSTEXPR},{"continue",KW_CONTINUE},{"default",KW_DEFAULT},
    {"delete",KW_DELETE},{"do",KW_DO},{"double",KW_DOUBLE},{"else",KW_ELSE},
    {"enum",KW_ENUM},{"explicit",KW_EXPLICIT},{"extern",KW_EXTERN},
    {"false",KW_FALSE},{"float",KW_FLOAT},{"for",KW_FOR},{"friend",KW_FRIEND},
    {"if",KW_IF},{"inline",KW_INLINE},{"int",KW_INT},{"long",KW_LONG},
    {"namespace",KW_NAMESPACE},{"new",KW_NEW},{"nullptr",KW_NULLPTR},
    {"operator",KW_OPERATOR},{"private",KW_PRIVATE},{"protected",KW_PROTECTED},
    {"public",KW_PUBLIC},{"return",KW_RETURN},{"short",KW_SHORT},
    {"signed",KW_SIGNED},{"sizeof",KW_SIZEOF},{"static",KW_STATIC},
    {"struct",KW_STRUCT},{"switch",KW_SWITCH},{"template",KW_TEMPLATE},
    {"this",KW_THIS},{"throw",KW_THROW},{"true",KW_TRUE},{"try",KW_TRY},
    {"typedef",KW_TYPEDEF},{"typename",KW_TYPENAME},{"union",KW_UNION},
    {"unsigned",KW_UNSIGNED},{"using",KW_USING},{"virtual",KW_VIRTUAL},
    {"void",KW_VOID},{"volatile",KW_VOLATILE},{"while",KW_WHILE}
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
    return makeToken(UNKNOWN, msg);
}

// ── Lexing rules ──────────────────────────────────────────────────────────────
Token Lexer::lexIdentifierOrKeyword() {
    size_t start = pos_ - 1;
    while (pos_ < source_.size() &&
           (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_'))
        advance();
    std::string text = source_.substr(start, pos_ - start);
    auto it = KEYWORDS.find(text);
    return makeToken(it != KEYWORDS.end() ? it->second : IDENTIFIER, text);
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

    return makeToken(isFloat ? FLOAT_LITERAL : INTEGER_LITERAL,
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
    return makeToken(STRING_LITERAL, source_.substr(start, pos_ - start - 1));
}

Token Lexer::lexChar() {
    size_t start = pos_;
    if (peek() == '\\') advance(); // escape
    advance();
    if (peek() != '\'') return errorToken("Unterminated char literal");
    advance(); // closing '
    return makeToken(CHAR_LITERAL, source_.substr(start, pos_ - start - 1));
}

Token Lexer::lexOperatorOrDelimiter() {
    char c = source_[pos_ - 1];
    switch (c) {
        case '(': return makeToken(LPAREN,     "(");
        case ')': return makeToken(RPAREN,     ")");
        case '{': return makeToken(LBRACE,     "{");
        case '}': return makeToken(RBRACE,     "}");
        case '[': return makeToken(LBRACKET,   "[");
        case ']': return makeToken(RBRACKET,   "]");
        case ';': return makeToken(SEMICOLON,  ";");
        case ',': return makeToken(COMMA,      ",");
        case '~': return makeToken(TILDE,      "~");
        case '#': return makeToken(HASH,       "#");
        case '?': return makeToken(QUESTION,   "?");

        case '+':
            if (match('+')) return makeToken(PLUS_PLUS, "++");
            if (match('=')) return makeToken(PLUS_EQ,   "+=");
            return makeToken(PLUS, "+");
        case '-':
            if (match('-')) return makeToken(MINUS_MINUS, "--");
            if (match('=')) return makeToken(MINUS_EQ,    "-=");
            if (match('>')) return makeToken(ARROW,        "->");
            return makeToken(MINUS, "-");
        case '*': return match('=') ? makeToken(STAR_EQ,    "*=") : makeToken(STAR,    "*");
        case '/': return match('=') ? makeToken(SLASH_EQ,   "/=") : makeToken(SLASH,   "/");
        case '%': return match('=') ? makeToken(PERCENT_EQ, "%=") : makeToken(PERCENT, "%");
        case '&':
            if (match('&')) return makeToken(AND_AND, "&&");
            if (match('=')) return makeToken(AMP_EQ,  "&=");
            return makeToken(AMP, "&");
        case '|':
            if (match('|')) return makeToken(PIPE_PIPE, "||");
            if (match('=')) return makeToken(PIPE_EQ,   "|=");
            return makeToken(PIPE, "|");
        case '^': return match('=') ? makeToken(CARET_EQ, "^=") : makeToken(CARET, "^");
        case '!': return match('=') ? makeToken(BANG_EQ,  "!=") : makeToken(BANG,  "!");
        case '=': return match('=') ? makeToken(EQ,       "==") : makeToken(ASSIGN,"=");
        case '<':
            if (match('<')) return match('=') ? makeToken(LSHIFT_EQ,"<<=") : makeToken(LSHIFT,"<<");
            if (match('=')) return makeToken(LT_EQ, "<=");
            return makeToken(LT, "<");
        case '>':
            if (match('>')) return match('=') ? makeToken(RSHIFT_EQ,">>=") : makeToken(RSHIFT,">>");
            if (match('=')) return makeToken(GT_EQ, ">=");
            return makeToken(GT, ">");
        case '.': return makeToken(DOT,   ".");
        case ':': return match(':') ? makeToken(SCOPE, "::") : makeToken(COLON, ":");
    }
    return errorToken(std::string("Unexpected character: ") + c);
}

// ── Public interface ──────────────────────────────────────────────────────────
Token Lexer::nextToken() {
    skipWhitespaceAndComments();
    tokenStartLoc_ = currentLoc();
    if (pos_ >= source_.size())
        return makeToken(END_OF_FILE, "");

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
