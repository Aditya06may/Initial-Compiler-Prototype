#include <gtest/gtest.h>
#include "Lexer.h"

using namespace cppcomp;

TEST(LexerTest, BasicDeclaration) {
    Lexer lexer("int x = 42;");
    auto  toks = lexer.tokenize();

    ASSERT_GE(toks.size(), 5u);
    EXPECT_EQ(toks[0].type, TokenType::KW_INT);
    EXPECT_EQ(toks[1].type, TokenType::IDENTIFIER);
    EXPECT_EQ(toks[1].lexeme, "x");
    EXPECT_EQ(toks[2].type, TokenType::ASSIGN);
    EXPECT_EQ(toks[3].type, TokenType::INTEGER_LITERAL);
    EXPECT_EQ(toks[3].lexeme, "42");
    EXPECT_EQ(toks[4].type, TokenType::SEMICOLON);
}

TEST(LexerTest, ClassKeyword) {
    Lexer lexer("class Foo : public Bar {};");
    auto  toks = lexer.tokenize();
    EXPECT_EQ(toks[0].type, TokenType::KW_CLASS);
    EXPECT_EQ(toks[3].type, TokenType::KW_PUBLIC);
}

TEST(LexerTest, StringLiteral) {
    Lexer lexer(R"("hello world")");
    auto  toks = lexer.tokenize();
    EXPECT_EQ(toks[0].type, TokenType::STRING_LITERAL);
    EXPECT_EQ(toks[0].lexeme, "hello world");
}

TEST(LexerTest, CompoundOperators) {
    Lexer lexer("x += 1; y -= 2; z++;");
    auto  toks = lexer.tokenize();
    EXPECT_EQ(toks[1].type, TokenType::PLUS_EQ);
    EXPECT_EQ(toks[5].type, TokenType::MINUS_EQ);
    EXPECT_EQ(toks[9].type, TokenType::PLUS_PLUS);
}

TEST(LexerTest, LineComment) {
    Lexer lexer("int x; // this is a comment\nint y;");
    auto  toks = lexer.tokenize();
    // Should see: int x ; int y ; EOF  (comment skipped)
    EXPECT_EQ(toks[0].type, TokenType::KW_INT);
    EXPECT_EQ(toks[3].type, TokenType::KW_INT);
}

TEST(LexerTest, ScopeOperator) {
    Lexer lexer("std::cout");
    auto  toks = lexer.tokenize();
    EXPECT_EQ(toks[0].lexeme, "std");
    EXPECT_EQ(toks[1].type, TokenType::SCOPE);
    EXPECT_EQ(toks[2].lexeme, "cout");
}
