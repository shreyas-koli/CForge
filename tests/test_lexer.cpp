// Do NOT define CATCH_CONFIG_MAIN here.
// The runner entry point is defined in tests/test_main.cpp.
#include <catch2/catch.hpp>

#include "ast/literal_expression.h"
#include "ast/var_decl.h"
#include "lexer/lexer.h"
#include "lexer/token.h"
#include "parser/parser.h"
#include "semantic/type_checker.h"
#include "types/type.h"

#include <string>
#include <vector>

// =============================================================================
// Helper: tokenize a source string and return all tokens INCLUDING Eof.
// =============================================================================
static std::vector<Token> lex(const std::string& src) {
    Lexer lexer(src);
    return lexer.tokenize();
}

// Helper: tokenize and return only the first non-Eof token.
static Token lexFirst(const std::string& src) {
    return lex(src)[0];
}

// =============================================================================
// 1. lookupKeyword() — keyword table unit tests
//    Tested independently of Lexer so the table can be verified in isolation.
// =============================================================================

TEST_CASE("lookupKeyword: all 10 C keywords return Keyword", "[lexer][keyword]") {
    CHECK(lookupKeyword("int")    == TokenType::Keyword);
    CHECK(lookupKeyword("char")   == TokenType::Keyword);
    CHECK(lookupKeyword("float")  == TokenType::Keyword);
    CHECK(lookupKeyword("double") == TokenType::Keyword);
    CHECK(lookupKeyword("void")   == TokenType::Keyword);
    CHECK(lookupKeyword("if")     == TokenType::Keyword);
    CHECK(lookupKeyword("else")   == TokenType::Keyword);
    CHECK(lookupKeyword("while")  == TokenType::Keyword);
    CHECK(lookupKeyword("for")    == TokenType::Keyword);
    CHECK(lookupKeyword("return") == TokenType::Keyword);
}

TEST_CASE("lookupKeyword: non-keywords return Identifier", "[lexer][keyword]") {
    CHECK(lookupKeyword("variable")    == TokenType::Identifier);
    CHECK(lookupKeyword("myFunction")  == TokenType::Identifier);
    CHECK(lookupKeyword("counter")     == TokenType::Identifier);
    CHECK(lookupKeyword("returnValue") == TokenType::Identifier);
    CHECK(lookupKeyword("integer")     == TokenType::Identifier);
    CHECK(lookupKeyword("iff")         == TokenType::Identifier);
    CHECK(lookupKeyword("returns")     == TokenType::Identifier);
    CHECK(lookupKeyword("_counter")    == TokenType::Identifier);
    CHECK(lookupKeyword("Int")         == TokenType::Identifier); // case-sensitive
    CHECK(lookupKeyword("INT")         == TokenType::Identifier); // case-sensitive
}

// =============================================================================
// 2. Basic identifier scanning
// =============================================================================

TEST_CASE("Lexer scans basic identifier: variable", "[lexer][identifier]") {
    Token t = lexFirst("variable");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "variable");
}

TEST_CASE("Lexer scans function-like identifier: myFunction", "[lexer][identifier]") {
    Token t = lexFirst("myFunction");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "myFunction");
}

TEST_CASE("Lexer scans identifier with trailing digits: counter2", "[lexer][identifier]") {
    Token t = lexFirst("counter2");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "counter2");
}

TEST_CASE("Lexer scans identifier beginning with underscore: _counter", "[lexer][identifier]") {
    Token t = lexFirst("_counter");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "_counter");
}

TEST_CASE("Lexer scans identifier with underscore in middle: student_name", "[lexer][identifier]") {
    Token t = lexFirst("student_name");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "student_name");
}

// =============================================================================
// 3. Keyword scanning — all 10 Day 5 keywords
// =============================================================================

TEST_CASE("Lexer scans all 10 C keywords correctly", "[lexer][keyword]") {
    struct Case { std::string src; std::string lexeme; };
    std::vector<Case> cases = {
        {"int",    "int"},
        {"char",   "char"},
        {"float",  "float"},
        {"double", "double"},
        {"void",   "void"},
        {"if",     "if"},
        {"else",   "else"},
        {"while",  "while"},
        {"for",    "for"},
        {"return", "return"},
    };

    for (const auto& c : cases) {
        Token t = lexFirst(c.src);
        CHECK(t.type   == TokenType::Keyword);
        CHECK(t.lexeme == c.lexeme);
    }
}

// =============================================================================
// 4. Critical boundary: returnValue must NOT be split at "return"
// =============================================================================

TEST_CASE("returnValue is classified as Identifier, not split at 'return'", "[lexer][boundary]") {
    Token t = lexFirst("returnValue");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "returnValue");
}

// =============================================================================
// 5. Keyword-prefix boundary cases
//    Words that START WITH a keyword but are NOT keywords.
// =============================================================================

TEST_CASE("'integer' is Identifier, not split at 'int'", "[lexer][boundary]") {
    Token t = lexFirst("integer");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "integer");
}

TEST_CASE("'iff' is Identifier, not the keyword 'if'", "[lexer][boundary]") {
    Token t = lexFirst("iff");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "iff");
}

TEST_CASE("'returns' is Identifier, not the keyword 'return'", "[lexer][boundary]") {
    Token t = lexFirst("returns");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "returns");
}

TEST_CASE("'whileTrue' is Identifier, not the keyword 'while'", "[lexer][boundary]") {
    Token t = lexFirst("whileTrue");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "whileTrue");
}

TEST_CASE("'forLoop' is Identifier, not the keyword 'for'", "[lexer][boundary]") {
    Token t = lexFirst("forLoop");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "forLoop");
}

TEST_CASE("'elseif' is Identifier, not the keyword 'else'", "[lexer][boundary]") {
    Token t = lexFirst("elseif");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "elseif");
}

TEST_CASE("'doubled' is Identifier, not the keyword 'double'", "[lexer][boundary]") {
    Token t = lexFirst("doubled");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "doubled");
}

// =============================================================================
// 6. Keyword lookup is case-sensitive (C is case-sensitive)
// =============================================================================

TEST_CASE("Keywords are case-sensitive: 'Int' is Identifier", "[lexer][keyword]") {
    Token t = lexFirst("Int");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "Int");
}

TEST_CASE("Keywords are case-sensitive: 'RETURN' is Identifier", "[lexer][keyword]") {
    Token t = lexFirst("RETURN");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "RETURN");
}

// =============================================================================
// 7. Lexeme preservation — exact source text
// =============================================================================

TEST_CASE("Lexemes are preserved exactly as they appear in source", "[lexer][lexeme]") {
    CHECK(lexFirst("counter").lexeme    == "counter");
    CHECK(lexFirst("counter2").lexeme   == "counter2");
    CHECK(lexFirst("_count").lexeme     == "_count");
    CHECK(lexFirst("myVar").lexeme      == "myVar");
    CHECK(lexFirst("int").lexeme        == "int");
    CHECK(lexFirst("returnValue").lexeme == "returnValue");
}

// =============================================================================
// 8. Line and column tracking (1-based convention)
// =============================================================================

TEST_CASE("First token on first line starts at line=1, column=1", "[lexer][location]") {
    Token t = lexFirst("int");
    CHECK(t.line   == 1);
    CHECK(t.column == 1);
}

TEST_CASE("Token after leading spaces has correct column", "[lexer][location]") {
    // "    int" — 4 spaces then 'i', so column should be 5
    Token t = lexFirst("    int");
    CHECK(t.type   == TokenType::Keyword);
    CHECK(t.lexeme == "int");
    CHECK(t.line   == 1);
    CHECK(t.column == 5);
}

TEST_CASE("Token on second line has correct line number", "[lexer][location]") {
    // First token: "x" on line 1. Second token: "y" on line 2.
    auto tokens = lex("x\ny");
    REQUIRE(tokens.size() >= 2);

    CHECK(tokens[0].type   == TokenType::Identifier);
    CHECK(tokens[0].lexeme == "x");
    CHECK(tokens[0].line   == 1);
    CHECK(tokens[0].column == 1);

    CHECK(tokens[1].type   == TokenType::Identifier);
    CHECK(tokens[1].lexeme == "y");
    CHECK(tokens[1].line   == 2);
    CHECK(tokens[1].column == 1);
}

TEST_CASE("Second token on same line has correct column", "[lexer][location]") {
    // "int x" — 'i' at col 1, space at col 4, 'x' at col 5
    auto tokens = lex("int x");
    REQUIRE(tokens.size() >= 2);

    CHECK(tokens[0].lexeme == "int");
    CHECK(tokens[0].column == 1);

    CHECK(tokens[1].lexeme == "x");
    CHECK(tokens[1].column == 5);
}

// =============================================================================
// 9. Realistic source snippet: "int counter;"
//    Tests identifier + keyword in sequence.
// =============================================================================

TEST_CASE("Source 'int counter;' produces correct token sequence", "[lexer][sequence]") {
    auto tokens = lex("int counter;");

    // Expected: Keyword("int"), Identifier("counter"), Punctuation(";"), Eof
    REQUIRE(tokens.size() >= 3);

    CHECK(tokens[0].type   == TokenType::Keyword);
    CHECK(tokens[0].lexeme == "int");
    CHECK(tokens[0].line   == 1);
    CHECK(tokens[0].column == 1);

    CHECK(tokens[1].type   == TokenType::Identifier);
    CHECK(tokens[1].lexeme == "counter");
    CHECK(tokens[1].line   == 1);
    CHECK(tokens[1].column == 5);

    // Last token must be Eof
    CHECK(tokens.back().type == TokenType::Eof);
}

// =============================================================================
// 10. tokenize() always ends with Eof
// =============================================================================

TEST_CASE("Empty source tokenizes to just Eof", "[lexer][eof]") {
    auto tokens = lex("");
    REQUIRE(tokens.size() == 1);
    CHECK(tokens[0].type == TokenType::Eof);
}

TEST_CASE("Whitespace-only source tokenizes to just Eof", "[lexer][eof]") {
    auto tokens = lex("   \t\n  ");
    REQUIRE(tokens.size() == 1);
    CHECK(tokens[0].type == TokenType::Eof);
}

TEST_CASE("Token stream always ends with exactly one Eof", "[lexer][eof]") {
    auto tokens = lex("int x");
    CHECK(tokens.back().type == TokenType::Eof);
    // Verify there's exactly one Eof
    int eofCount = 0;
    for (const auto& t : tokens) {
        if (t.type == TokenType::Eof) ++eofCount;
    }
    CHECK(eofCount == 1);
}

// =============================================================================
// 11. Multi-keyword sequence
// =============================================================================

TEST_CASE("Multi-keyword sequence: 'int char float'", "[lexer][keyword]") {
    auto tokens = lex("int char float");

    REQUIRE(tokens.size() >= 4); // 3 keywords + Eof

    CHECK(tokens[0].type   == TokenType::Keyword);
    CHECK(tokens[0].lexeme == "int");

    CHECK(tokens[1].type   == TokenType::Keyword);
    CHECK(tokens[1].lexeme == "char");

    CHECK(tokens[2].type   == TokenType::Keyword);
    CHECK(tokens[2].lexeme == "float");

    CHECK(tokens.back().type == TokenType::Eof);
}

// =============================================================================
// 12. Mixed identifier/keyword sequence
// =============================================================================

TEST_CASE("'return counter' produces Keyword then Identifier", "[lexer][sequence]") {
    auto tokens = lex("return counter");
    REQUIRE(tokens.size() >= 3);

    CHECK(tokens[0].type   == TokenType::Keyword);
    CHECK(tokens[0].lexeme == "return");

    CHECK(tokens[1].type   == TokenType::Identifier);
    CHECK(tokens[1].lexeme == "counter");

    CHECK(tokens.back().type == TokenType::Eof);
}

// =============================================================================
// DAY 6 TESTS — Numeric Literals
// =============================================================================

// -----------------------------------------------------------------------------
// Decimal integers
// -----------------------------------------------------------------------------

TEST_CASE("Integer: 0", "[lexer][numeric][integer]") {
    Token t = lexFirst("0");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "0");
}

TEST_CASE("Integer: 10", "[lexer][numeric][integer]") {
    Token t = lexFirst("10");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "10");
}

TEST_CASE("Integer: 123", "[lexer][numeric][integer]") {
    Token t = lexFirst("123");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "123");
}

TEST_CASE("Integer: 42", "[lexer][numeric][integer]") {
    Token t = lexFirst("42");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "42");
}

TEST_CASE("Integer: large value 99999", "[lexer][numeric][integer]") {
    Token t = lexFirst("99999");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "99999");
}

// -----------------------------------------------------------------------------
// Hexadecimal integers
// -----------------------------------------------------------------------------

TEST_CASE("Integer hex: 0xFF", "[lexer][numeric][integer][hex]") {
    Token t = lexFirst("0xFF");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "0xFF");
}

TEST_CASE("Integer hex: 0xff (lowercase)", "[lexer][numeric][integer][hex]") {
    Token t = lexFirst("0xff");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "0xff");
}

TEST_CASE("Integer hex: 0X10 (uppercase X)", "[lexer][numeric][integer][hex]") {
    Token t = lexFirst("0X10");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "0X10");
}

TEST_CASE("Integer hex: 0xabcdef", "[lexer][numeric][integer][hex]") {
    Token t = lexFirst("0xabcdef");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "0xabcdef");
}

TEST_CASE("Integer hex: 0XCAFE", "[lexer][numeric][integer][hex]") {
    Token t = lexFirst("0XCAFE");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "0XCAFE");
}

TEST_CASE("Integer hex: 0x0 (zero in hex)", "[lexer][numeric][integer][hex]") {
    Token t = lexFirst("0x0");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "0x0");
}

// -----------------------------------------------------------------------------
// Decimal floats (decimal point)
// -----------------------------------------------------------------------------

TEST_CASE("Float: 3.14", "[lexer][numeric][float]") {
    Token t = lexFirst("3.14");
    CHECK(t.type   == TokenType::Float);
    CHECK(t.lexeme == "3.14");
}

TEST_CASE("Float: 0.5", "[lexer][numeric][float]") {
    Token t = lexFirst("0.5");
    CHECK(t.type   == TokenType::Float);
    CHECK(t.lexeme == "0.5");
}

TEST_CASE("Float: 10.0", "[lexer][numeric][float]") {
    Token t = lexFirst("10.0");
    CHECK(t.type   == TokenType::Float);
    CHECK(t.lexeme == "10.0");
}

TEST_CASE("Float: 123.456", "[lexer][numeric][float]") {
    Token t = lexFirst("123.456");
    CHECK(t.type   == TokenType::Float);
    CHECK(t.lexeme == "123.456");
}

TEST_CASE("Float with suffix: 3.14f, 3.14F, 3.14L, 3.14l", "[lexer][numeric][float][suffix]") {
    CHECK(lexFirst("3.14f").lexeme == "3.14f");
    CHECK(lexFirst("3.14f").type   == TokenType::Float);
    CHECK(lexFirst("3.14F").lexeme == "3.14F");
    CHECK(lexFirst("3.14F").type   == TokenType::Float);
    CHECK(lexFirst("3.14L").lexeme == "3.14L");
    CHECK(lexFirst("3.14L").type   == TokenType::Float);
    CHECK(lexFirst("3.14l").lexeme == "3.14l");
    CHECK(lexFirst("3.14l").type   == TokenType::Float);
}

// -----------------------------------------------------------------------------
// Exponent floats
// -----------------------------------------------------------------------------

TEST_CASE("Float exponent: 1e10", "[lexer][numeric][float][exponent]") {
    Token t = lexFirst("1e10");
    CHECK(t.type   == TokenType::Float);
    CHECK(t.lexeme == "1e10");
}

TEST_CASE("Float exponent: 1E10 (uppercase E)", "[lexer][numeric][float][exponent]") {
    Token t = lexFirst("1E10");
    CHECK(t.type   == TokenType::Float);
    CHECK(t.lexeme == "1E10");
}

TEST_CASE("Float exponent: 3.14e5", "[lexer][numeric][float][exponent]") {
    Token t = lexFirst("3.14e5");
    CHECK(t.type   == TokenType::Float);
    CHECK(t.lexeme == "3.14e5");
}

TEST_CASE("Float exponent: 3.14E5 (uppercase E)", "[lexer][numeric][float][exponent]") {
    Token t = lexFirst("3.14E5");
    CHECK(t.type   == TokenType::Float);
    CHECK(t.lexeme == "3.14E5");
}

TEST_CASE("Float exponent with negative sign: 2.5e-3", "[lexer][numeric][float][exponent]") {
    Token t = lexFirst("2.5e-3");
    CHECK(t.type   == TokenType::Float);
    CHECK(t.lexeme == "2.5e-3");
}

TEST_CASE("Float exponent with positive sign: 2.5e+3", "[lexer][numeric][float][exponent]") {
    Token t = lexFirst("2.5e+3");
    CHECK(t.type   == TokenType::Float);
    CHECK(t.lexeme == "2.5e+3");
}

TEST_CASE("Float exponent: integer base with exponent 1e10", "[lexer][numeric][float][exponent]") {
    // No decimal point, but has exponent -> Float
    Token t = lexFirst("1e10");
    CHECK(t.type   == TokenType::Float);
}

// -----------------------------------------------------------------------------
// INTEGER vs FLOAT distinction — critical cases
// -----------------------------------------------------------------------------

TEST_CASE("'123' is Integer, '123.0' is Float", "[lexer][numeric][boundary]") {
    CHECK(lexFirst("123").type  == TokenType::Integer);
    CHECK(lexFirst("123.0").type == TokenType::Float);
}

TEST_CASE("'0' is Integer, '0.5' is Float", "[lexer][numeric][boundary]") {
    CHECK(lexFirst("0").type   == TokenType::Integer);
    CHECK(lexFirst("0.5").type == TokenType::Float);
}

TEST_CASE("'0xFF' is Integer (hex never becomes float)", "[lexer][numeric][boundary]") {
    CHECK(lexFirst("0xFF").type == TokenType::Integer);
    CHECK(lexFirst("0XFF").type == TokenType::Integer);
}

// -----------------------------------------------------------------------------
// Critical: '3.14' must be ONE Float token, NOT three tokens
// -----------------------------------------------------------------------------

TEST_CASE("'3.14' is a single Float token, not split into 3/./14", "[lexer][numeric][boundary]") {
    auto tokens = lex("3.14");
    // Should be: Float("3.14"), Eof
    REQUIRE(tokens.size() == 2);
    CHECK(tokens[0].type   == TokenType::Float);
    CHECK(tokens[0].lexeme == "3.14");
    CHECK(tokens[1].type   == TokenType::Eof);
}

// -----------------------------------------------------------------------------
// Lexeme preservation — exact source text stored, no conversion
// -----------------------------------------------------------------------------

TEST_CASE("Numeric lexemes preserve exact source text", "[lexer][numeric][lexeme]") {
    CHECK(lexFirst("123").lexeme    == "123");
    CHECK(lexFirst("0xFF").lexeme   == "0xFF");
    CHECK(lexFirst("3.14").lexeme   == "3.14");
    CHECK(lexFirst("2.5e-3").lexeme == "2.5e-3");
    CHECK(lexFirst("1E10").lexeme   == "1E10");
    CHECK(lexFirst("0.5").lexeme    == "0.5");
}

// -----------------------------------------------------------------------------
// Location tracking for numeric tokens
// -----------------------------------------------------------------------------

TEST_CASE("Numeric token at start has line=1, column=1", "[lexer][numeric][location]") {
    Token t = lexFirst("42");
    CHECK(t.line   == 1);
    CHECK(t.column == 1);
}

TEST_CASE("Numeric token after spaces has correct column", "[lexer][numeric][location]") {
    // "   123" -> 3 spaces, then '1' at column 4
    Token t = lexFirst("   123");
    CHECK(t.type   == TokenType::Integer);
    CHECK(t.lexeme == "123");
    CHECK(t.line   == 1);
    CHECK(t.column == 4);
}

TEST_CASE("Numeric token on second line has correct line number", "[lexer][numeric][location]") {
    // "x\n42" -> identifier on line 1, integer on line 2
    auto tokens = lex("x\n42");
    REQUIRE(tokens.size() >= 2);
    CHECK(tokens[0].line == 1);
    CHECK(tokens[1].type == TokenType::Integer);
    CHECK(tokens[1].line == 2);
    CHECK(tokens[1].column == 1);
}

// -----------------------------------------------------------------------------
// Realistic source snippets
// -----------------------------------------------------------------------------

TEST_CASE("'int x = 123;' produces Keyword Identifier Punct Integer Punct Eof",
          "[lexer][numeric][sequence]") {
    auto tokens = lex("int x = 123;");
    // Expected types: Keyword, Identifier, Punct('='), Integer, Punct(';'), Eof
    REQUIRE(tokens.size() >= 5);

    CHECK(tokens[0].type   == TokenType::Keyword);
    CHECK(tokens[0].lexeme == "int");

    CHECK(tokens[1].type   == TokenType::Identifier);
    CHECK(tokens[1].lexeme == "x");

    // tokens[2] is '=' (Punctuation fallthrough)

    CHECK(tokens[3].type   == TokenType::Integer);
    CHECK(tokens[3].lexeme == "123");

    CHECK(tokens.back().type == TokenType::Eof);
}

TEST_CASE("'float value = 3.14;' produces Keyword Identifier Punct Float Punct Eof",
          "[lexer][numeric][sequence]") {
    auto tokens = lex("float value = 3.14;");
    REQUIRE(tokens.size() >= 5);

    CHECK(tokens[0].type   == TokenType::Keyword);
    CHECK(tokens[0].lexeme == "float");

    CHECK(tokens[1].type   == TokenType::Identifier);
    CHECK(tokens[1].lexeme == "value");

    // tokens[2] is '=' (Punctuation fallthrough)

    CHECK(tokens[3].type   == TokenType::Float);
    CHECK(tokens[3].lexeme == "3.14");

    CHECK(tokens.back().type == TokenType::Eof);
}

TEST_CASE("Sequence of mixed numeric literals tokenizes correctly",
          "[lexer][numeric][sequence]") {
    // "10 3.14 0xFF 1e10"
    auto tokens = lex("10 3.14 0xFF 1e10");
    REQUIRE(tokens.size() >= 5);  // 4 numbers + Eof

    CHECK(tokens[0].type   == TokenType::Integer);
    CHECK(tokens[0].lexeme == "10");

    CHECK(tokens[1].type   == TokenType::Float);
    CHECK(tokens[1].lexeme == "3.14");

    CHECK(tokens[2].type   == TokenType::Integer);
    CHECK(tokens[2].lexeme == "0xFF");

    CHECK(tokens[3].type   == TokenType::Float);
    CHECK(tokens[3].lexeme == "1e10");

    CHECK(tokens.back().type == TokenType::Eof);
}

// -----------------------------------------------------------------------------
// Identifier interaction — digits do NOT make an identifier start valid
// Day 5 behavior preserved: identifiers/keywords still scan correctly
// alongside numeric literals.
// -----------------------------------------------------------------------------

TEST_CASE("'counter123' after integer is still Identifier", "[lexer][numeric][interaction]") {
    // A word starting with a letter is always an identifier.
    Token t = lexFirst("counter123");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "counter123");
}

TEST_CASE("Integer and identifier are separate tokens: '42abc'",
          "[lexer][numeric][interaction]") {
    // In C, '42abc' is not a valid token. The lexer scans '42' as Integer,
    // then 'abc' as Identifier (the parser/semantic phase will reject it).
    auto tokens = lex("42abc");
    REQUIRE(tokens.size() >= 3);  // Integer + Identifier + Eof
    CHECK(tokens[0].type   == TokenType::Integer);
    CHECK(tokens[0].lexeme == "42");
    CHECK(tokens[1].type   == TokenType::Identifier);
    CHECK(tokens[1].lexeme == "abc");
}

// =============================================================================
// DAY 7 TESTS — Character & String Literals
// =============================================================================

// Helper: confirm a token is NOT a lexer error
static void requireNotError(const Token& t) {
    REQUIRE_FALSE(isLexerError(t));
}

// =============================================================================
// decodeEscape() — unit tests (tested independently of Lexer)
// =============================================================================

TEST_CASE("decodeEscape: \\n -> newline", "[lexer][escape]") {
    char ch = '\0';
    REQUIRE(decodeEscape('n', ch));
    CHECK(ch == '\n');
}
TEST_CASE("decodeEscape: \\t -> tab", "[lexer][escape]") {
    char ch = '\0';
    REQUIRE(decodeEscape('t', ch));
    CHECK(ch == '\t');
}
TEST_CASE("decodeEscape: \\\\ -> backslash", "[lexer][escape]") {
    char ch = '\0';
    REQUIRE(decodeEscape('\\', ch));
    CHECK(ch == '\\');
}
TEST_CASE("decodeEscape: \\' -> single quote", "[lexer][escape]") {
    char ch = '\0';
    REQUIRE(decodeEscape('\'', ch));
    CHECK(ch == '\'');
}
TEST_CASE("decodeEscape: \\\" -> double quote", "[lexer][escape]") {
    char ch = '\0';
    REQUIRE(decodeEscape('"', ch));
    CHECK(ch == '"');
}
TEST_CASE("decodeEscape: \\0 -> null", "[lexer][escape]") {
    char ch = 'x';
    REQUIRE(decodeEscape('0', ch));
    CHECK(ch == '\0');
}
TEST_CASE("decodeEscape: \\r -> carriage return", "[lexer][escape]") {
    char ch = '\0';
    REQUIRE(decodeEscape('r', ch));
    CHECK(ch == '\r');
}
TEST_CASE("decodeEscape: unknown escape fails cleanly", "[lexer][escape]") {
    char ch = 'x';
    CHECK_FALSE(decodeEscape('q', ch));
    CHECK_FALSE(decodeEscape('z', ch));
}

// =============================================================================
// isLexerError() helper
// =============================================================================

TEST_CASE("isLexerError returns false for normal tokens", "[lexer][error]") {
    Token normal{TokenType::String, "\"hello\"", 1, 1};
    CHECK_FALSE(isLexerError(normal));

    Token kw{TokenType::Keyword, "int", 1, 1};
    CHECK_FALSE(isLexerError(kw));
}

TEST_CASE("isLexerError returns true for error sentinel lexemes", "[lexer][error]") {
    Token err{TokenType::Punctuation, "<error: unterminated string>", 1, 1};
    CHECK(isLexerError(err));
}

// =============================================================================
// String literal scanning — basic
// =============================================================================

TEST_CASE("String: \"hello\" is a single String token", "[lexer][string]") {
    auto tokens = lex("\"hello\"");
    REQUIRE(tokens.size() == 2);   // String + Eof
    CHECK(tokens[0].type   == TokenType::String);
    CHECK(tokens[0].lexeme == "\"hello\"");
    CHECK(tokens[1].type   == TokenType::Eof);
}

TEST_CASE("String: \"hello world\" (with space)", "[lexer][string]") {
    Token t = lexFirst("\"hello world\"");
    CHECK(t.type   == TokenType::String);
    CHECK(t.lexeme == "\"hello world\"");
}

TEST_CASE("String: empty string \"\"", "[lexer][string]") {
    Token t = lexFirst("\"\"");
    CHECK(t.type   == TokenType::String);
    CHECK(t.lexeme == "\"\"");
}

TEST_CASE("String: single character \"a\"", "[lexer][string]") {
    Token t = lexFirst("\"a\"");
    CHECK(t.type   == TokenType::String);
    CHECK(t.lexeme == "\"a\"");
}

// =============================================================================
// String literal — escape sequences
// =============================================================================

TEST_CASE("String escape: \"\\n\" contains newline escape", "[lexer][string][escape]") {
    // Source: "  \n  "  (the two-character source sequence backslash + n)
    Token t = lexFirst("\"\\n\"");
    CHECK(t.type == TokenType::String);
    // Lexeme preserves source spelling: opening quote, backslash, n, closing quote
    CHECK(t.lexeme == "\"\\n\"");
    requireNotError(t);
}

TEST_CASE("String escape: \"\\t\" contains tab escape", "[lexer][string][escape]") {
    Token t = lexFirst("\"\\t\"");
    CHECK(t.type   == TokenType::String);
    CHECK(t.lexeme == "\"\\t\"");
}

TEST_CASE("String escape: \"\\\\\" contains escaped backslash", "[lexer][string][escape]") {
    Token t = lexFirst("\"\\\\\"");
    CHECK(t.type   == TokenType::String);
    CHECK(t.lexeme == "\"\\\\\"");
}

TEST_CASE("String escape: \"\\\"\" contains escaped double quote", "[lexer][string][escape]") {
    Token t = lexFirst("\"\\\"\"");
    CHECK(t.type   == TokenType::String);
    CHECK(t.lexeme == "\"\\\"\"");
}

TEST_CASE("String escape: \"hello\\n\" mixed content", "[lexer][string][escape]") {
    Token t = lexFirst("\"hello\\n\"");
    CHECK(t.type   == TokenType::String);
    CHECK(t.lexeme == "\"hello\\n\"");
}

TEST_CASE("String escape: \"hello\\tworld\" with tab escape", "[lexer][string][escape]") {
    Token t = lexFirst("\"hello\\tworld\"");
    CHECK(t.type   == TokenType::String);
    CHECK(t.lexeme == "\"hello\\tworld\"");
}

TEST_CASE("String escape: \"C:\\\\code\" with double backslash", "[lexer][string][escape]") {
    Token t = lexFirst("\"C:\\\\code\"");
    CHECK(t.type   == TokenType::String);
    CHECK(t.lexeme == "\"C:\\\\code\"");
}

// =============================================================================
// Character literal scanning — basic
// =============================================================================

TEST_CASE("Char: 'a' is a single Char token", "[lexer][char]") {
    auto tokens = lex("'a'");
    REQUIRE(tokens.size() == 2);   // Char + Eof
    CHECK(tokens[0].type   == TokenType::Char);
    CHECK(tokens[0].lexeme == "'a'");
    CHECK(tokens[1].type   == TokenType::Eof);
}

TEST_CASE("Char: 'b'", "[lexer][char]") {
    Token t = lexFirst("'b'");
    CHECK(t.type   == TokenType::Char);
    CHECK(t.lexeme == "'b'");
}

TEST_CASE("Char: '1' (digit character)", "[lexer][char]") {
    Token t = lexFirst("'1'");
    CHECK(t.type   == TokenType::Char);
    CHECK(t.lexeme == "'1'");
}

TEST_CASE("Char: 'Z' (uppercase letter)", "[lexer][char]") {
    Token t = lexFirst("'Z'");
    CHECK(t.type   == TokenType::Char);
    CHECK(t.lexeme == "'Z'");
}

// =============================================================================
// Character literal — escape sequences
// =============================================================================

TEST_CASE("Char escape: '\\n' newline escape", "[lexer][char][escape]") {
    Token t = lexFirst("'\\n'");
    CHECK(t.type   == TokenType::Char);
    CHECK(t.lexeme == "'\\n'");
    requireNotError(t);
}

TEST_CASE("Char escape: '\\t' tab escape", "[lexer][char][escape]") {
    Token t = lexFirst("'\\t'");
    CHECK(t.type   == TokenType::Char);
    CHECK(t.lexeme == "'\\t'");
}

TEST_CASE("Char escape: '\\\\' backslash escape", "[lexer][char][escape]") {
    Token t = lexFirst("'\\\\' ");
    CHECK(t.type   == TokenType::Char);
    CHECK(t.lexeme == "'\\\\'");
}

TEST_CASE("Char escape: '\\'' single-quote escape", "[lexer][char][escape]") {
    Token t = lexFirst("'\\''");
    CHECK(t.type   == TokenType::Char);
    CHECK(t.lexeme == "'\\''");
}

TEST_CASE("Char escape: '\\\"' double-quote escape", "[lexer][char][escape]") {
    Token t = lexFirst("'\\\"'");
    CHECK(t.type   == TokenType::Char);
    CHECK(t.lexeme == "'\\\"'");
}

// =============================================================================
// Lexeme preservation — quoted literals store source text including quotes
// =============================================================================

TEST_CASE("String lexeme includes surrounding double quotes", "[lexer][string][lexeme]") {
    Token t = lexFirst("\"abc\"");
    // Lexeme must start and end with '"'
    REQUIRE(t.lexeme.size() >= 2);
    CHECK(t.lexeme.front() == '"');
    CHECK(t.lexeme.back()  == '"');
    CHECK(t.lexeme == "\"abc\"");
}

TEST_CASE("Char lexeme includes surrounding single quotes", "[lexer][char][lexeme]") {
    Token t = lexFirst("'x'");
    REQUIRE(t.lexeme.size() >= 3);
    CHECK(t.lexeme.front() == '\'');
    CHECK(t.lexeme.back()  == '\'');
    CHECK(t.lexeme == "'x'");
}

// =============================================================================
// Location tracking — 1-based, points to opening quote
// =============================================================================

TEST_CASE("String token at start: line=1, column=1", "[lexer][string][location]") {
    Token t = lexFirst("\"hello\"");
    CHECK(t.type   == TokenType::String);
    CHECK(t.line   == 1);
    CHECK(t.column == 1);
}

TEST_CASE("String token after spaces: correct column", "[lexer][string][location]") {
    // "   \"hi\"" -> 3 spaces then opening quote at column 4
    Token t = lexFirst("   \"hi\"");
    CHECK(t.type   == TokenType::String);
    CHECK(t.line   == 1);
    CHECK(t.column == 4);
}

TEST_CASE("Char token at start: line=1, column=1", "[lexer][char][location]") {
    Token t = lexFirst("'a'");
    CHECK(t.type   == TokenType::Char);
    CHECK(t.line   == 1);
    CHECK(t.column == 1);
}

TEST_CASE("Char token after spaces: correct column", "[lexer][char][location]") {
    // "  'a'" -> 2 spaces then '\'' at column 3
    Token t = lexFirst("  'a'");
    CHECK(t.type   == TokenType::Char);
    CHECK(t.line   == 1);
    CHECK(t.column == 3);
}

// =============================================================================
// Unterminated literal error handling
// =============================================================================

TEST_CASE("Unterminated string returns error token, does not crash", "[lexer][string][error]") {
    // "hello  (no closing quote, no newline before EOF)
    Token t = lexFirst("\"hello");
    CHECK(isLexerError(t));
    // Must not crash and must be safe to inspect
    CHECK_FALSE(t.lexeme.empty());
}

TEST_CASE("String terminated by newline is unterminated error", "[lexer][string][error]") {
    // "hello\n  (raw newline before closing quote)
    Token t = lexFirst("\"hello\n");
    CHECK(isLexerError(t));
}

TEST_CASE("Unterminated char literal returns error token, does not crash", "[lexer][char][error]") {
    // 'a  (no closing quote)
    Token t = lexFirst("'a");
    CHECK(isLexerError(t));
}

TEST_CASE("Empty char literal '' returns error token", "[lexer][char][error]") {
    Token t = lexFirst("''");
    CHECK(isLexerError(t));
}

// =============================================================================
// Day 5–6 interactions preserved
// =============================================================================

TEST_CASE("Identifiers still scanned correctly after Day 7", "[lexer][string][interaction]") {
    Token t = lexFirst("counter");
    CHECK(t.type   == TokenType::Identifier);
    CHECK(t.lexeme == "counter");
}

TEST_CASE("Keywords still scanned correctly after Day 7", "[lexer][char][interaction]") {
    Token t = lexFirst("int");
    CHECK(t.type   == TokenType::Keyword);
    CHECK(t.lexeme == "int");
}

TEST_CASE("Numeric literals still scanned correctly after Day 7", "[lexer][string][interaction]") {
    CHECK(lexFirst("42").type   == TokenType::Integer);
    CHECK(lexFirst("3.14").type == TokenType::Float);
    CHECK(lexFirst("0xFF").type == TokenType::Integer);
}

// =============================================================================
// Realistic source snippets
// =============================================================================

TEST_CASE("'char c = 'a';' — keyword, identifier, char literal in sequence",
          "[lexer][char][sequence]") {
    auto tokens = lex("char c = 'a';");
    // Expected: Keyword("char"), Identifier("c"), Punct("="), Char("'a'"), Punct(";"), Eof
    REQUIRE(tokens.size() >= 5);

    CHECK(tokens[0].type   == TokenType::Keyword);
    CHECK(tokens[0].lexeme == "char");

    CHECK(tokens[1].type   == TokenType::Identifier);
    CHECK(tokens[1].lexeme == "c");

    // tokens[2] = '=' (Punctuation fallthrough)

    CHECK(tokens[3].type   == TokenType::Char);
    CHECK(tokens[3].lexeme == "'a'");

    CHECK(tokens.back().type == TokenType::Eof);
}

TEST_CASE("String assignment: identifier and string literal in sequence",
          "[lexer][string][sequence]") {
    // char* msg = "hello\n";
    auto tokens = lex("msg = \"hello\\n\";");
    // Identifier("msg"), Punct("="), String("\"hello\\n\""), Punct(";"), Eof
    REQUIRE(tokens.size() >= 4);

    CHECK(tokens[0].type   == TokenType::Identifier);
    CHECK(tokens[0].lexeme == "msg");

    // tokens[1] = '=' (Punctuation fallthrough)

    CHECK(tokens[2].type   == TokenType::String);
    CHECK(tokens[2].lexeme == "\"hello\\n\"");

    CHECK(tokens.back().type == TokenType::Eof);
}

TEST_CASE("Multiple string tokens in sequence", "[lexer][string][sequence]") {
    auto tokens = lex("\"hello\" \"world\"");
    REQUIRE(tokens.size() >= 3);  // String + String + Eof

    CHECK(tokens[0].type   == TokenType::String);
    CHECK(tokens[0].lexeme == "\"hello\"");

    CHECK(tokens[1].type   == TokenType::String);
    CHECK(tokens[1].lexeme == "\"world\"");

    CHECK(tokens.back().type == TokenType::Eof);
}

// =============================================================================
// DAY 8 TESTS — Operators & Punctuation
// =============================================================================

// -----------------------------------------------------------------------------
// 1. Single-character operators
// -----------------------------------------------------------------------------

TEST_CASE("Single-character operators scan as TokenType::Operator", "[lexer][operator]") {
    struct OpCase { std::string src; std::string expected; };
    std::vector<OpCase> cases = {
        {"+", "+"},
        {"-", "-"},
        {"*", "*"},
        {"/", "/"},
        {"%", "%"},
        {"=", "="},
        {"!", "!"},
        {"<", "<"},
        {">", ">"},
        {"&", "&"},
        {"|", "|"},
        {"^", "^"},
        {"~", "~"},
    };

    for (const auto& c : cases) {
        Token t = lexFirst(c.src);
        CHECK(t.type   == TokenType::Operator);
        CHECK(t.lexeme == c.expected);
    }
}

// -----------------------------------------------------------------------------
// 2. Multi-character operators
// -----------------------------------------------------------------------------

TEST_CASE("Multi-character operators scan as TokenType::Operator", "[lexer][operator]") {
    struct OpCase { std::string src; std::string expected; };
    std::vector<OpCase> cases = {
        {"==", "=="},
        {"!=", "!="},
        {"<=", "<="},
        {">=", ">="},
        {"&&", "&&"},
        {"||", "||"},
        {"++", "++"},
        {"--", "--"},
        {"<<", "<<"},
        {">>", ">>"},
    };

    for (const auto& c : cases) {
        Token t = lexFirst(c.src);
        CHECK(t.type   == TokenType::Operator);
        CHECK(t.lexeme == c.expected);
    }
}

TEST_CASE("Compound assignment operators scan as TokenType::Operator", "[lexer][operator][assignment]") {
    struct OpCase { std::string src; std::string expected; };
    std::vector<OpCase> cases = {
        {"+=", "+="},
        {"-=", "-="},
        {"*=", "*="},
        {"/=", "/="},
    };

    for (const auto& c : cases) {
        Token t = lexFirst(c.src);
        CHECK(t.type   == TokenType::Operator);
        CHECK(t.lexeme == c.expected);
    }
}

TEST_CASE("Compound assignment operator location tracking", "[lexer][operator][assignment]") {
    Token t1 = lexFirst("   +=");
    CHECK(t1.type == TokenType::Operator);
    CHECK(t1.lexeme == "+=");
    CHECK(t1.line == 1);
    CHECK(t1.column == 4);

    Token t2 = lexFirst("   /=");
    CHECK(t2.type == TokenType::Operator);
    CHECK(t2.lexeme == "/=");
    CHECK(t2.line == 1);
    CHECK(t2.column == 4);
}

// -----------------------------------------------------------------------------
// 3. Punctuation
// -----------------------------------------------------------------------------

TEST_CASE("Punctuation characters scan as TokenType::Punctuation", "[lexer][punctuation]") {
    struct PunctCase { std::string src; std::string expected; };
    std::vector<PunctCase> cases = {
        {"(", "("},
        {")", ")"},
        {"{", "{"},
        {"}", "}"},
        {"[", "["},
        {"]", "]"},
        {";", ";"},
        {",", ","},
        {".", "."},
    };

    for (const auto& c : cases) {
        Token t = lexFirst(c.src);
        CHECK(t.type   == TokenType::Punctuation);
        CHECK(t.lexeme == c.expected);
    }
}

// -----------------------------------------------------------------------------
// 4. Longest-match behavior
// -----------------------------------------------------------------------------

TEST_CASE("Longest-match: '===' produces '==' followed by '='", "[lexer][operator][longest-match]") {
    auto tokens = lex("===");
    REQUIRE(tokens.size() == 3); // ==, =, Eof
    CHECK(tokens[0].type   == TokenType::Operator);
    CHECK(tokens[0].lexeme == "==");
    CHECK(tokens[1].type   == TokenType::Operator);
    CHECK(tokens[1].lexeme == "=");
    CHECK(tokens[2].type   == TokenType::Eof);
}

TEST_CASE("Longest-match: '+++' produces '++' followed by '+'", "[lexer][operator][longest-match]") {
    auto tokens = lex("+++");
    REQUIRE(tokens.size() == 3);
    CHECK(tokens[0].type   == TokenType::Operator);
    CHECK(tokens[0].lexeme == "++");
    CHECK(tokens[1].type   == TokenType::Operator);
    CHECK(tokens[1].lexeme == "+");
    CHECK(tokens[2].type   == TokenType::Eof);
}

TEST_CASE("Longest-match: '---' produces '--' followed by '-'", "[lexer][operator][longest-match]") {
    auto tokens = lex("---");
    REQUIRE(tokens.size() == 3);
    CHECK(tokens[0].type   == TokenType::Operator);
    CHECK(tokens[0].lexeme == "--");
    CHECK(tokens[1].type   == TokenType::Operator);
    CHECK(tokens[1].lexeme == "-");
    CHECK(tokens[2].type   == TokenType::Eof);
}

TEST_CASE("Longest-match: '&&&' produces '&&' followed by '&'", "[lexer][operator][longest-match]") {
    auto tokens = lex("&&&");
    REQUIRE(tokens.size() == 3);
    CHECK(tokens[0].type   == TokenType::Operator);
    CHECK(tokens[0].lexeme == "&&");
    CHECK(tokens[1].type   == TokenType::Operator);
    CHECK(tokens[1].lexeme == "&");
    CHECK(tokens[2].type   == TokenType::Eof);
}

TEST_CASE("Longest-match: '|||' produces '||' followed by '|'", "[lexer][operator][longest-match]") {
    auto tokens = lex("|||");
    REQUIRE(tokens.size() == 3);
    CHECK(tokens[0].type   == TokenType::Operator);
    CHECK(tokens[0].lexeme == "||");
    CHECK(tokens[1].type   == TokenType::Operator);
    CHECK(tokens[1].lexeme == "|");
    CHECK(tokens[2].type   == TokenType::Eof);
}

TEST_CASE("Longest-match: '<=' produces '<=' token", "[lexer][operator][longest-match]") {
    auto tokens = lex("<=");
    REQUIRE(tokens.size() == 2);
    CHECK(tokens[0].type   == TokenType::Operator);
    CHECK(tokens[0].lexeme == "<=");
    CHECK(tokens[1].type   == TokenType::Eof);
}

TEST_CASE("Longest-match: '>=' produces '>=' token", "[lexer][operator][longest-match]") {
    auto tokens = lex(">=");
    REQUIRE(tokens.size() == 2);
    CHECK(tokens[0].type   == TokenType::Operator);
    CHECK(tokens[0].lexeme == ">=");
    CHECK(tokens[1].type   == TokenType::Eof);
}

// -----------------------------------------------------------------------------
// 5. Mixed expressions
// -----------------------------------------------------------------------------

TEST_CASE("Mixed expression: 'a+b'", "[lexer][operator][expression]") {
    auto tokens = lex("a+b");
    REQUIRE(tokens.size() == 4);
    CHECK(tokens[0].type   == TokenType::Identifier);
    CHECK(tokens[0].lexeme == "a");
    CHECK(tokens[1].type   == TokenType::Operator);
    CHECK(tokens[1].lexeme == "+");
    CHECK(tokens[2].type   == TokenType::Identifier);
    CHECK(tokens[2].lexeme == "b");
    CHECK(tokens[3].type   == TokenType::Eof);
}

TEST_CASE("Mixed expression: 'a==b'", "[lexer][operator][expression]") {
    auto tokens = lex("a==b");
    REQUIRE(tokens.size() == 4);
    CHECK(tokens[0].type   == TokenType::Identifier);
    CHECK(tokens[0].lexeme == "a");
    CHECK(tokens[1].type   == TokenType::Operator);
    CHECK(tokens[1].lexeme == "==");
    CHECK(tokens[2].type   == TokenType::Identifier);
    CHECK(tokens[2].lexeme == "b");
    CHECK(tokens[3].type   == TokenType::Eof);
}

TEST_CASE("Mixed expression: 'a<=b'", "[lexer][operator][expression]") {
    auto tokens = lex("a<=b");
    REQUIRE(tokens.size() == 4);
    CHECK(tokens[0].type   == TokenType::Identifier);
    CHECK(tokens[0].lexeme == "a");
    CHECK(tokens[1].type   == TokenType::Operator);
    CHECK(tokens[1].lexeme == "<=");
    CHECK(tokens[2].type   == TokenType::Identifier);
    CHECK(tokens[2].lexeme == "b");
    CHECK(tokens[3].type   == TokenType::Eof);
}

TEST_CASE("Mixed expression: 'i++'", "[lexer][operator][expression]") {
    auto tokens = lex("i++");
    REQUIRE(tokens.size() == 3);
    CHECK(tokens[0].type   == TokenType::Identifier);
    CHECK(tokens[0].lexeme == "i");
    CHECK(tokens[1].type   == TokenType::Operator);
    CHECK(tokens[1].lexeme == "++");
    CHECK(tokens[2].type   == TokenType::Eof);
}

TEST_CASE("Mixed expression: '--i'", "[lexer][operator][expression]") {
    auto tokens = lex("--i");
    REQUIRE(tokens.size() == 3);
    CHECK(tokens[0].type   == TokenType::Operator);
    CHECK(tokens[0].lexeme == "--");
    CHECK(tokens[1].type   == TokenType::Identifier);
    CHECK(tokens[1].lexeme == "i");
    CHECK(tokens[2].type   == TokenType::Eof);
}

TEST_CASE("Mixed expression: 'a&&b'", "[lexer][operator][expression]") {
    auto tokens = lex("a&&b");
    REQUIRE(tokens.size() == 4);
    CHECK(tokens[0].type   == TokenType::Identifier);
    CHECK(tokens[0].lexeme == "a");
    CHECK(tokens[1].type   == TokenType::Operator);
    CHECK(tokens[1].lexeme == "&&");
    CHECK(tokens[2].type   == TokenType::Identifier);
    CHECK(tokens[2].lexeme == "b");
    CHECK(tokens[3].type   == TokenType::Eof);
}

TEST_CASE("Mixed expression: 'a||b'", "[lexer][operator][expression]") {
    auto tokens = lex("a||b");
    REQUIRE(tokens.size() == 4);
    CHECK(tokens[0].type   == TokenType::Identifier);
    CHECK(tokens[0].lexeme == "a");
    CHECK(tokens[1].type   == TokenType::Operator);
    CHECK(tokens[1].lexeme == "||");
    CHECK(tokens[2].type   == TokenType::Identifier);
    CHECK(tokens[2].lexeme == "b");
    CHECK(tokens[3].type   == TokenType::Eof);
}

// -----------------------------------------------------------------------------
// 6. Punctuation mixed with existing tokens
// -----------------------------------------------------------------------------

TEST_CASE("Punctuation snippet: 'int main() { return 0; }'", "[lexer][punctuation][sequence]") {
    auto tokens = lex("int main() { return 0; }");
    REQUIRE(tokens.size() == 10);

    CHECK(tokens[0].type   == TokenType::Keyword);
    CHECK(tokens[0].lexeme == "int");

    CHECK(tokens[1].type   == TokenType::Identifier);
    CHECK(tokens[1].lexeme == "main");

    CHECK(tokens[2].type   == TokenType::Punctuation);
    CHECK(tokens[2].lexeme == "(");

    CHECK(tokens[3].type   == TokenType::Punctuation);
    CHECK(tokens[3].lexeme == ")");

    CHECK(tokens[4].type   == TokenType::Punctuation);
    CHECK(tokens[4].lexeme == "{");

    CHECK(tokens[5].type   == TokenType::Keyword);
    CHECK(tokens[5].lexeme == "return");

    CHECK(tokens[6].type   == TokenType::Integer);
    CHECK(tokens[6].lexeme == "0");

    CHECK(tokens[7].type   == TokenType::Punctuation);
    CHECK(tokens[7].lexeme == ";");

    CHECK(tokens[8].type   == TokenType::Punctuation);
    CHECK(tokens[8].lexeme == "}");

    CHECK(tokens[9].type   == TokenType::Eof);
}

// -----------------------------------------------------------------------------
// 7. Location tracking for operators and punctuation
// -----------------------------------------------------------------------------

TEST_CASE("Location tracking for operator: '+' at col 3", "[lexer][operator][location]") {
    Token t = lexFirst("  +");
    CHECK(t.type   == TokenType::Operator);
    CHECK(t.lexeme == "+");
    CHECK(t.line   == 1);
    CHECK(t.column == 3);
}

TEST_CASE("Location tracking for multi-char operator: '==' at col 4", "[lexer][operator][location]") {
    Token t = lexFirst("   ==");
    CHECK(t.type   == TokenType::Operator);
    CHECK(t.lexeme == "==");
    CHECK(t.line   == 1);
    CHECK(t.column == 4);
}

TEST_CASE("Location tracking for punctuation: '(' at line 2", "[lexer][punctuation][location]") {
    auto tokens = lex("\n(");
    REQUIRE(tokens.size() >= 1);
    CHECK(tokens[0].type   == TokenType::Punctuation);
    CHECK(tokens[0].lexeme == "(");
    CHECK(tokens[0].line   == 2);
    CHECK(tokens[0].column == 1);
}

// =============================================================================
// DAY 9 TESTS - Comments
// =============================================================================

static void checkEquivalentTokens(const std::vector<Token>& actual,
                                  const std::vector<Token>& expected) {
    REQUIRE(actual.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        CHECK(actual[i].type == expected[i].type);
        CHECK(actual[i].lexeme == expected[i].lexeme);
    }
}

TEST_CASE("Line comment by itself produces only Eof", "[lexer][comment][line]") {
    auto tokens = lex("// comment");
    REQUIRE(tokens.size() == 1);
    CHECK(tokens[0].type == TokenType::Eof);
}

TEST_CASE("Line comment after tokens is skipped", "[lexer][comment][line]") {
    auto tokens = lex("int x; // comment");
    REQUIRE(tokens.size() == 4);
    CHECK(tokens[0].lexeme == "int");
    CHECK(tokens[1].lexeme == "x");
    CHECK(tokens[2].lexeme == ";");
    CHECK(tokens[3].type == TokenType::Eof);
}

TEST_CASE("Line comment preserves the next line location", "[lexer][comment][line][location]") {
    auto tokens = lex("// comment\nint x;");
    REQUIRE(tokens.size() == 4);
    CHECK(tokens[0].lexeme == "int");
    CHECK(tokens[0].line == 2);
    CHECK(tokens[0].column == 1);
    CHECK(tokens[1].lexeme == "x");
    CHECK(tokens[1].line == 2);
    CHECK(tokens[1].column == 5);
}

TEST_CASE("Line comment at EOF without newline is safe", "[lexer][comment][line]") {
    auto tokens = lex("int x; // comment");
    REQUIRE(tokens.back().type == TokenType::Eof);
    CHECK_FALSE(isLexerError(tokens.back()));
}

TEST_CASE("Multiple consecutive line comments are skipped", "[lexer][comment][line]") {
    auto tokens = lex("// one\n// two\nint x;");
    REQUIRE(tokens.size() == 4);
    CHECK(tokens[0].lexeme == "int");
    CHECK(tokens[0].line == 3);
    CHECK(tokens[1].lexeme == "x");
    CHECK(tokens[2].lexeme == ";");
}

TEST_CASE("Block comment by itself produces only Eof", "[lexer][comment][block]") {
    auto tokens = lex("/* comment */");
    REQUIRE(tokens.size() == 1);
    CHECK(tokens[0].type == TokenType::Eof);
}

TEST_CASE("Block comments between tokens are skipped", "[lexer][comment][block]") {
    auto tokens = lex("int /* comment */ x /* another */ = 10;");
    REQUIRE(tokens.size() == 6);
    CHECK(tokens[0].lexeme == "int");
    CHECK(tokens[1].lexeme == "x");
    CHECK(tokens[2].lexeme == "=");
    CHECK(tokens[3].lexeme == "10");
    CHECK(tokens[4].lexeme == ";");
    CHECK(tokens[5].type == TokenType::Eof);
}

TEST_CASE("Empty block comment is skipped", "[lexer][comment][block]") {
    auto tokens = lex("/**/int x;");
    REQUIRE(tokens.size() == 4);
    CHECK(tokens[0].lexeme == "int");
    CHECK(tokens[1].lexeme == "x");
    CHECK(tokens[2].lexeme == ";");
}

TEST_CASE("Multiline block comment updates line and column", "[lexer][comment][block][location]") {
    auto tokens = lex("int /* first\nsecond\nthird */ x;");
    REQUIRE(tokens.size() == 4);
    CHECK(tokens[1].lexeme == "x");
    CHECK(tokens[1].line == 3);
    CHECK(tokens[1].column == 10);
    CHECK(tokens[2].lexeme == ";");
    CHECK(tokens[2].line == 3);
    CHECK(tokens[2].column == 11);
}

TEST_CASE("Comments are equivalent to whitespace", "[lexer][comment][equivalence]") {
    checkEquivalentTokens(lex("int x = 10;"),
                          lex("int /* comment */ x = /* another */ 10;"));
    checkEquivalentTokens(lex("a + b"), lex("a + /* comment */ b"));
}

TEST_CASE("Comment markers inside strings remain string text", "[lexer][comment][literal]") {
    auto tokens = lex("\"// hello\" \"/* hello */\"");
    REQUIRE(tokens.size() == 3);
    CHECK(tokens[0].type == TokenType::String);
    CHECK(tokens[0].lexeme == "\"// hello\"");
    CHECK(tokens[1].type == TokenType::String);
    CHECK(tokens[1].lexeme == "\"/* hello */\"");
}

TEST_CASE("Slash and star inside character literals remain char text", "[lexer][comment][literal]") {
    auto tokens = lex("char a = '/'; char b = '*';");
    REQUIRE(tokens.size() == 11);
    CHECK(tokens[3].type == TokenType::Char);
    CHECK(tokens[3].lexeme == "'/'");
    CHECK(tokens[8].type == TokenType::Char);
    CHECK(tokens[8].lexeme == "'*'");
}

TEST_CASE("Single slash and star remain operators", "[lexer][comment][operator]") {
    auto tokens = lex("/ * a / b a * b");
    REQUIRE(tokens.size() == 9);
    CHECK(tokens[0].type == TokenType::Operator);
    CHECK(tokens[0].lexeme == "/");
    CHECK(tokens[1].type == TokenType::Operator);
    CHECK(tokens[1].lexeme == "*");
    CHECK(tokens[3].lexeme == "/");
    CHECK(tokens[6].lexeme == "*");
    CHECK(tokens[8].type == TokenType::Eof);
}

TEST_CASE("Unterminated block comment returns a located error", "[lexer][comment][error]") {
    auto tokens = lex("  /* unterminated");
    REQUIRE(tokens.size() == 2);
    CHECK(isLexerError(tokens[0]));
    CHECK(tokens[0].lexeme == "<error: unterminated block comment>");
    CHECK(tokens[0].line == 1);
    CHECK(tokens[0].column == 3);
    CHECK(tokens[1].type == TokenType::Eof);
}

// =============================================================================
// DAY 10 TESTS - End-to-end lexer integration
// =============================================================================

TEST_CASE("Small C program produces the complete token stream", "[lexer][integration]") {
    auto tokens = lex(
        "int main() {\n"
        "    int x = 10;\n"
        "    return x + 20;\n"
        "}");

    std::vector<Token> expected = {
        {TokenType::Keyword, "int", 0, 0},
        {TokenType::Identifier, "main", 0, 0},
        {TokenType::Punctuation, "(", 0, 0},
        {TokenType::Punctuation, ")", 0, 0},
        {TokenType::Punctuation, "{", 0, 0},
        {TokenType::Keyword, "int", 0, 0},
        {TokenType::Identifier, "x", 0, 0},
        {TokenType::Operator, "=", 0, 0},
        {TokenType::Integer, "10", 0, 0},
        {TokenType::Punctuation, ";", 0, 0},
        {TokenType::Keyword, "return", 0, 0},
        {TokenType::Identifier, "x", 0, 0},
        {TokenType::Operator, "+", 0, 0},
        {TokenType::Integer, "20", 0, 0},
        {TokenType::Punctuation, ";", 0, 0},
        {TokenType::Punctuation, "}", 0, 0},
        {TokenType::Eof, "", 0, 0},
    };

    checkEquivalentTokens(tokens, expected);
}

TEST_CASE("Realistic source combines literals, punctuation, operators, and comments",
          "[lexer][integration]") {
    auto tokens = lex(
        "int main() {\n"
        "  float value = 3.14; // numeric value\n"
        "  char newline = '\\n';\n"
        "  string message = \"hello world\";\n"
        "  if (value >= 3.0 && value != 4.0) { value++; }\n"
        "  return 0;\n"
        "}");

    std::vector<std::string> lexemes;
    for (const Token& token : tokens) {
        lexemes.push_back(token.lexeme);
    }

    CHECK(lexemes == std::vector<std::string>{
        "int", "main", "(", ")", "{", "float", "value", "=", "3.14", ";",
        "char", "newline", "=", "'\\n'", ";", "string", "message", "=",
        "\"hello world\"", ";", "if", "(", "value", ">=", "3.0", "&&",
        "value", "!=", "4.0", ")", "{", "value", "++", ";", "}",
        "return", "0", ";", "}", ""});
}

TEST_CASE("Comments disappear from an integrated program token stream",
          "[lexer][integration][comment]") {
    const std::string withoutComments =
        "int x = 10;\n"
        "int y = x + 20;";
    const std::string withComments =
        "int /* declaration */ x = 10; // first value\n"
        "/* next declaration */ int y = x + /* between */ 20;";

    checkEquivalentTokens(lex(withComments), lex(withoutComments));
}

TEST_CASE("Longest-match operators remain intact in source context",
          "[lexer][integration][operator]") {
    auto tokens = lex("a == b != c <= d >= e && f || g ++ h -- i === j +++ k --- l &&& m ||| n");
    std::vector<std::string> operators;
    for (const Token& token : tokens) {
        if (token.type == TokenType::Operator) {
            operators.push_back(token.lexeme);
        }
    }

    CHECK(operators == std::vector<std::string>{
        "==", "!=", "<=", ">=", "&&", "||", "++", "--",
        "==", "=", "++", "+", "--", "-", "&&", "&", "||", "|"});
}

TEST_CASE("Shift operators longest-match scanning '<<<' and '>>>'",
          "[lexer][integration][shift]") {
    auto tokens = lex("a << 2 >> 3 <<< 4 >>> 5 <= < >= >");
    std::vector<std::string> operators;
    for (const Token& token : tokens) {
        if (token.type == TokenType::Operator) {
            operators.push_back(token.lexeme);
        }
    }

    CHECK(operators == std::vector<std::string>{
        "<<", ">>", "<<", "<", ">>", ">", "<=", "<", ">=", ">"});
}

TEST_CASE("Literals preserve comment markers and escape source text",
          "[lexer][integration][literal]") {
    auto tokens = lex("char slash = '/'; char star = '*'; string text = \"// /* */ \\n\";");

    CHECK(tokens[3].type == TokenType::Char);
    CHECK(tokens[3].lexeme == "'/'");
    CHECK(tokens[8].type == TokenType::Char);
    CHECK(tokens[8].lexeme == "'*'");
    CHECK(tokens[13].type == TokenType::String);
    CHECK(tokens[13].lexeme == "\"// /* */ \\n\"");
}

TEST_CASE("Integrated locations and edge cases remain stable", "[lexer][integration][location]") {
    auto tokens = lex(
        "int main() {\n"
        "// ignored line\n"
        "  int /* across\n"
        "     lines */ x = 1;\n"
        "}");

    CHECK(tokens[5].lexeme == "int");
    CHECK(tokens[5].line == 3);
    CHECK(tokens[5].column == 3);
    CHECK(tokens[6].lexeme == "x");
    CHECK(tokens[6].line == 4);
    CHECK(tokens[6].column == 15);

    auto empty = lex("");
    REQUIRE(empty.size() == 1);
    CHECK(empty[0].type == TokenType::Eof);

    CHECK(isLexerError(lex("\"unterminated")[0]));
    CHECK(isLexerError(lex("'x")[0]));
    CHECK(isLexerError(lex("''")[0]));
    CHECK(isLexerError(lex("/* unterminated")[0]));
}

// =============================================================================
// DEF-005 REGRESSION TESTS — Escape Sequence Validation & NUL Distinction
// =============================================================================
TEST_CASE("Lexer: DEF-005 rejects unsupported escapes while preserving supported escapes", "[lexer][escape][def005]") {
    auto decodeBytes = [](const std::string& lexeme) -> std::vector<unsigned char> {
        LiteralExpression lit(LiteralKind::String, lexeme);
        std::string decoded;
        REQUIRE(lit.tryDecodeString(decoded));
        std::vector<unsigned char> bytes;
        bytes.reserve(decoded.size());
        for (char c : decoded) {
            bytes.push_back(static_cast<unsigned char>(c));
        }
        return bytes;
    };

    SECTION("Group A: Existing supported escape sequences in string and char literals") {
        struct SupportedStrCase {
            const char* src;
            unsigned char expectedByte;
        };
        const SupportedStrCase strCases[] = {
            {"\"\\n\"", static_cast<unsigned char>('\n')},
            {"\"\\t\"", static_cast<unsigned char>('\t')},
            {"\"\\\\\"", static_cast<unsigned char>('\\')},
            {"\"\\\"\"", static_cast<unsigned char>('"')},
            {"\"\\0\"", 0},
            {"\"\\r\"", static_cast<unsigned char>('\r')},
            {"\"\\'\"", static_cast<unsigned char>('\'')},
        };
        for (const auto& tc : strCases) {
            INFO("String literal: " << tc.src);
            auto toks = lex(tc.src);
            REQUIRE(toks.size() == 2);
            CHECK(toks[0].type == TokenType::String);
            CHECK_FALSE(isLexerError(toks[0]));
            CHECK(toks[0].lexeme == tc.src);
            CHECK(decodeBytes(toks[0].lexeme) == std::vector<unsigned char>{tc.expectedByte});
        }

        struct SupportedCharCase {
            const char* src;
            char escapedChar;
            char expectedVal;
        };
        const SupportedCharCase charCases[] = {
            {"'\\n'", 'n', '\n'},
            {"'\\t'", 't', '\t'},
            {"'\\\\'", '\\', '\\'},
            {"'\\''", '\'', '\''},
            {"'\\\"'", '"', '"'},
            {"'\\0'", '0', '\0'},
            {"'\\r'", 'r', '\r'},
        };
        for (const auto& tc : charCases) {
            INFO("Char literal: " << tc.src);
            auto toks = lex(tc.src);
            REQUIRE(toks.size() == 2);
            CHECK(toks[0].type == TokenType::Char);
            CHECK_FALSE(isLexerError(toks[0]));
            CHECK(toks[0].lexeme == tc.src);
            char out = 'X';
            REQUIRE(decodeEscape(tc.escapedChar, out));
            CHECK(out == tc.expectedVal);
        }
    }

    SECTION("Group B: Unsupported and invalid escape sequences are rejected cleanly") {
        struct UnsupportedCase {
            const char* src;
            const char* expectedSubstring;
        };
        const UnsupportedCase badCases[] = {
            {"\"\\q\"", "invalid escape sequence '\\q'"},
            {"\"a\\qb\"", "invalid escape sequence '\\q'"},
            {"\"\\x41\"", "unsupported hexadecimal escape sequence '\\x'"},
            {"\"\\101\"", "unsupported octal escape sequence '\\1'"},
            {"\"\\a\"", "unsupported escape sequence '\\a'"},
            {"\"\\b\"", "unsupported escape sequence '\\b'"},
            {"\"\\f\"", "unsupported escape sequence '\\f'"},
            {"\"\\v\"", "unsupported escape sequence '\\v'"},
            {"\"\\?\"", "unsupported escape sequence '\\?'"},
            {"'\\q'", "invalid escape sequence '\\q'"},
            {"'\\x41'", "unsupported hexadecimal escape sequence '\\x'"},
            {"'\\101'", "unsupported octal escape sequence '\\1'"},
        };

        for (const auto& tc : badCases) {
            INFO("Input: " << tc.src);
            auto toks = lex(tc.src);
            REQUIRE(toks.size() == 2);
            CHECK(toks[0].type == TokenType::Punctuation);
            CHECK(toks[0].type != TokenType::String);
            CHECK(toks[0].type != TokenType::Char);
            CHECK(isLexerError(toks[0]));
            CHECK(toks[0].lexeme.find(tc.expectedSubstring) != std::string::npos);
            CHECK(toks[1].type == TokenType::Eof);
        }

        // Direct LiteralExpression decoding refuses unsupported escapes without NUL fallback
        for (const char* rawLexeme : {"\"\\q\"", "\"a\\qb\"", "\"\\x41\"", "\"\\101\""}) {
            LiteralExpression lit(LiteralKind::String, rawLexeme);
            std::string decoded = "sentinel";
            CHECK_FALSE(lit.tryDecodeString(decoded));
            CHECK(decoded.empty());
            CHECK(lit.decodedString().empty());
        }
    }

    SECTION("Group C: Legitimate NUL and embedded NUL bytes remain preserved") {
        struct EmbeddedNulCase {
            const char* src;
            std::vector<unsigned char> expected;
        };
        const EmbeddedNulCase nulCases[] = {
            {"\"\\0\"", {0}},
            {"\"a\\0b\"", {97, 0, 98}},
            {"\"\\0\\0\"", {0, 0}},
            {"\"\\0abc\"", {0, 97, 98, 99}},
            {"\"abc\\0\"", {97, 98, 99, 0}},
        };

        for (const auto& tc : nulCases) {
            INFO("Input: " << tc.src);
            Token t = lexFirst(tc.src);
            REQUIRE(t.type == TokenType::String);
            CHECK_FALSE(isLexerError(t));
            CHECK(decodeBytes(t.lexeme) == tc.expected);
        }

        // Day 62 character array declaration with embedded NUL yields char[4]
        Lexer lexDecl("char value[] = \"a\\0b\";");
        auto declToks = lexDecl.tokenize();
        for (const auto& t : declToks) {
            CHECK_FALSE(isLexerError(t));
        }
        Parser parser(declToks);
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(decl->type()->toString() == "char[4]");

        // Multi-digit octal sequences starting with \0 (e.g. \00, \012) are rejected
        // rather than silently decoded as NUL followed by ordinary digits.
        for (const char* octalSrc : {"\"\\00\"", "\"\\012\"", "'\\00'", "'\\012'"}) {
            INFO("Multi-digit zero-octal input: " << octalSrc);
            auto toks = lex(octalSrc);
            REQUIRE(toks.size() == 2);
            CHECK(toks[0].type == TokenType::Punctuation);
            CHECK(isLexerError(toks[0]));
            CHECK(toks[0].lexeme.find("unsupported octal escape sequence") != std::string::npos);
            CHECK(toks[1].type == TokenType::Eof);
        }
        {
            LiteralExpression lit00(LiteralKind::String, "\"\\00\"");
            LiteralExpression lit012(LiteralKind::String, "\"\\012\"");
            std::string tmp;
            CHECK_FALSE(lit00.tryDecodeString(tmp));
            CHECK_FALSE(lit012.tryDecodeString(tmp));
            CHECK(lit00.decodedString().empty());
            CHECK(lit012.decodedString().empty());
        }
    }

    SECTION("Group D: Double-decoding protection for escaped backslashes and quotes") {
        CHECK(decodeBytes("\"\\\\n\"") == std::vector<unsigned char>{92, 110});
        CHECK(decodeBytes("\"\\\\0\"") == std::vector<unsigned char>{92, 48});
        CHECK(decodeBytes("\"\\\\q\"") == std::vector<unsigned char>{92, 113});
        CHECK(decodeBytes("\"\\\\\\\\\"") == std::vector<unsigned char>{92, 92});
        CHECK(decodeBytes("\"\\\\\\\"q\"") == std::vector<unsigned char>{92, 34, 113});
        CHECK(decodeBytes("\"\\\\na\\t\\\\\\\\\\0b\"") ==
              std::vector<unsigned char>{92, 110, 97, 9, 92, 92, 0, 98});
    }

    SECTION("Group E: Malformed literal safety, locations, and recovery") {
        // Trailing backslash at EOF / newline never reads past end of source
        for (const char* malformed : {"\"trailing\\", "\"unterminated\\q", "'trailing\\", "'\\", "'a", "''", "'\\q", "'\\q\\'"}) {
            INFO("Malformed input: " << malformed);
            auto toks = lex(malformed);
            REQUIRE(toks.size() >= 2);
            CHECK(isLexerError(toks[0]));
            CHECK(toks.back().type == TokenType::Eof);
        }

        // Raw newline right after backslash in string literal is unterminated string
        auto rawNewlineStr = lex("\"abc\\\ndef\"");
        REQUIRE(rawNewlineStr.size() >= 2);
        CHECK(isLexerError(rawNewlineStr[0]));
        CHECK(rawNewlineStr[0].lexeme == "<error: unterminated string>");

        // Positioned error retains starting quote line and column
        auto located = lex("\n  \"a\\qb\"");
        REQUIRE(located.size() == 2);
        CHECK(isLexerError(located[0]));
        CHECK(located[0].line == 2);
        CHECK(located[0].column == 3);

        // Clean recovery after closed string or char with invalid escape (including escaped quotes inside literal)
        for (const char* recoverSrc : {"\"a\\qb\" int x = 1;", "\"a\\q \\\"ok\\\"\" int x = 1;", "'\\q' int x = 1;", "'\\x41' int x = 1;"}) {
            INFO("Recovery input: " << recoverSrc);
            auto toks = lex(recoverSrc);
            REQUIRE(toks.size() == 7);
            CHECK(isLexerError(toks[0]));
            CHECK(toks[1].type == TokenType::Keyword);
            CHECK(toks[1].lexeme == "int");
            CHECK(toks[2].type == TokenType::Identifier);
            CHECK(toks[2].lexeme == "x");
            CHECK(toks[3].type == TokenType::Operator);
            CHECK(toks[3].lexeme == "=");
            CHECK(toks[4].type == TokenType::Integer);
            CHECK(toks[4].lexeme == "1");
            CHECK(toks[5].type == TokenType::Punctuation);
            CHECK(toks[5].lexeme == ";");
            CHECK(toks[6].type == TokenType::Eof);
        }
    }

    SECTION("Group F: Day 62 character-array regression and invalid escape rejection") {
        struct ValidDeclCase {
            const char* src;
            std::size_t expectedDim;
            bool expectConst;
            bool expectVolatile;
        };
        const ValidDeclCase validCases[] = {
            {"char name[] = \"Hello\";", 6, false, false},
            {"char empty[] = \"\";", 1, false, false},
            {"char exact[5] = \"Hello\";", 5, false, false},
            {"char terminated[6] = \"Hello\";", 6, false, false},
            {"char larger[10] = \"Hello\";", 10, false, false},
            {"const char text[] = \"Hello\";", 6, true, false},
            {"volatile char buffer[] = \"Hello\";", 6, false, true},
            {"char a[] = \"a\\nb\";", 4, false, false},
            {"char b[] = \"\\t\";", 2, false, false},
            {"char c[] = \"\\\\\";", 2, false, false},
            {"char d[] = \"\\\"\";", 2, false, false},
            {"char e[] = \"\\0\";", 2, false, false},
            {"char f[] = \"a\\0b\";", 4, false, false},
        };

        for (const auto& tc : validCases) {
            INFO("Valid Day 62 decl: " << tc.src);
            auto toks = lex(tc.src);
            for (const auto& t : toks) {
                CHECK_FALSE(isLexerError(t));
            }
            Parser p(toks);
            auto decl = p.parseVarDecl();
            REQUIRE(decl != nullptr);
            CHECK_FALSE(p.hasError());
            const auto* arr = dynamic_cast<const ArrayType*>(decl->type());
            REQUIRE(arr != nullptr);
            CHECK(arr->arraySize() == tc.expectedDim);
            CHECK(arr->hasValidSize());
            CHECK(arr->sizeInBytes() == tc.expectedDim);
            CHECK(arr->elementType()->isChar());
            CHECK(arr->elementType()->isConst() == tc.expectConst);
            CHECK(arr->elementType()->isVolatile() == tc.expectVolatile);

            TypeChecker tcChecker;
            CHECK(tcChecker.check(*decl));
            CHECK_FALSE(tcChecker.hasErrors());
        }

        // Unsupported escape string initializer cannot silently yield valid char array
        for (const char* badInit : {"char bad[] = \"\\q\";", "char hex[] = \"\\x41\";"}) {
            INFO("Invalid escape decl: " << badInit);
            auto toks = lex(badInit);
            bool anyLexErr = false;
            for (const auto& t : toks) {
                if (isLexerError(t)) {
                    anyLexErr = true;
                }
            }
            CHECK(anyLexErr);
            Parser p(toks);
            CHECK(p.parseVarDecl() == nullptr);
            CHECK(p.hasError());
        }

        // Defense-in-depth on direct AST bypass into TypeChecker
        auto directBad = std::make_unique<VarDecl>(
            Type::getArray(Type::getChar(), 2),
            "bad",
            std::make_unique<LiteralExpression>(LiteralKind::String, "\"\\q\""));
        TypeChecker directTc;
        CHECK_FALSE(directTc.check(*directBad));
        REQUIRE(directTc.errorCount() == 1);
        CHECK(directTc.diagnostics()[0].message.find("invalid escape sequence") != std::string::npos);
    }

    SECTION("Group G: DEF-003 semantic diagnostics remain unchanged for valid strings") {
        for (const char* exprSrc : {"\"hello\"[0]", "\"hello\" + 1"}) {
            Parser p(lex(exprSrc));
            auto expr = p.parseExpression();
            REQUIRE(expr != nullptr);
            TypeChecker tc;
            CHECK(tc.inferType(*expr) == nullptr);
            REQUIRE(tc.errorCount() == 1);
            CHECK(tc.diagnostics()[0].message.find("general string-literal expressions are not supported") != std::string::npos);
        }

        Parser pDecl(lex("char ch = \"hello\"[0];"));
        auto decl = pDecl.parseVarDecl();
        REQUIRE(decl != nullptr);
        TypeChecker tcDecl;
        CHECK_FALSE(tcDecl.check(*decl));
        REQUIRE(tcDecl.errorCount() == 1);
        CHECK(tcDecl.diagnostics()[0].message.find("general string-literal expressions are not supported") != std::string::npos);

        // Unsupported escape inside general expression is caught at lexer boundary
        auto badExprToks = lex("\"a\\q\"[0]");
        REQUIRE(badExprToks.size() >= 2);
        CHECK(isLexerError(badExprToks[0]));
        Parser pBad(badExprToks);
        CHECK(pBad.parseExpression() == nullptr);
    }

    SECTION("Group H: Unrelated lexer tokenization remains intact") {
        auto toks = lex("  char c = 'a'; string s = \"hi\"; int n = 42; float f = 1.5; /* c */ n + 1;");
        for (const auto& t : toks) {
            CHECK_FALSE(isLexerError(t));
        }
        CHECK(toks[0].line == 1);
        CHECK(toks[0].column == 3);
        CHECK(toks.back().type == TokenType::Eof);
    }
}

