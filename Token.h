#pragma once
#include <string>
#include <unordered_map>

namespace cppcomp {

enum class TokenType {
    // Literals
    INTEGER_LITERAL, FLOAT_LITERAL, STRING_LITERAL, CHAR_LITERAL, BOOL_LITERAL,

    // Identifiers
    IDENTIFIER,

    // Keywords
    KW_AUTO, KW_BOOL, KW_BREAK, KW_CASE, KW_CATCH, KW_CHAR, KW_CLASS,
    KW_CONST, KW_CONSTEXPR, KW_CONTINUE, KW_DEFAULT, KW_DELETE, KW_DO,
    KW_DOUBLE, KW_ELSE, KW_ENUM, KW_EXPLICIT, KW_EXTERN, KW_FALSE,
    KW_FLOAT, KW_FOR, KW_FRIEND, KW_IF, KW_INLINE, KW_INT, KW_LONG,
    KW_NAMESPACE, KW_NEW, KW_NULLPTR, KW_OPERATOR, KW_PRIVATE, KW_PROTECTED,
    KW_PUBLIC, KW_RETURN, KW_SHORT, KW_SIGNED, KW_SIZEOF, KW_STATIC,
    KW_STRUCT, KW_SWITCH, KW_TEMPLATE, KW_THIS, KW_THROW, KW_TRUE,
    KW_TRY, KW_TYPEDEF, KW_TYPENAME, KW_UNION, KW_UNSIGNED, KW_USING,
    KW_VIRTUAL, KW_VOID, KW_VOLATILE, KW_WHILE,

    // Operators
    PLUS, MINUS, STAR, SLASH, PERCENT,
    AMP, PIPE, CARET, TILDE,
    LSHIFT, RSHIFT,
    PLUS_PLUS, MINUS_MINUS,
    PLUS_EQ, MINUS_EQ, STAR_EQ, SLASH_EQ,
    PERCENT_EQ, AMP_EQ, PIPE_EQ, CARET_EQ,
    LSHIFT_EQ, RSHIFT_EQ,
    EQ, BANG_EQ,
    LT, GT, LT_EQ, GT_EQ,
    AND_AND, PIPE_PIPE, BANG,
    ASSIGN,
    ARROW, DOT, SCOPE,
    QUESTION, COLON,

    // Delimiters
    LPAREN, RPAREN,
    LBRACE, RBRACE,
    LBRACKET, RBRACKET,
    SEMICOLON, COMMA,

    // Preprocessor
    HASH,

    // Special
    END_OF_FILE,
    UNKNOWN
};

struct SourceLocation {
    std::string filename;
    int line;
    int column;

    std::string toString() const {
        return filename + ":" + std::to_string(line) + ":" + std::to_string(column);
    }
};

struct Token {
    TokenType      type;
    std::string    lexeme;
    SourceLocation loc;

    Token(TokenType t, std::string lex, SourceLocation l)
        : type(t), lexeme(std::move(lex)), loc(l) {}

    bool is(TokenType t)  const { return type == t; }
    bool isKeyword()      const { return type >= TokenType::KW_AUTO && type <= TokenType::KW_WHILE; }
    bool isLiteral()      const { return type >= TokenType::INTEGER_LITERAL && type <= TokenType::BOOL_LITERAL; }
    bool isEOF()          const { return type == TokenType::END_OF_FILE; }
};

const std::unordered_map<std::string, TokenType>& getKeywordMap();

} // namespace cppcomp
