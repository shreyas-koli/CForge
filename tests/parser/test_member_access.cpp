#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/assign_expr.h"
#include "ast/binary_expr.h"
#include "ast/identifier_expression.h"
#include "ast/index_expr.h"
#include "ast/literal_expression.h"
#include "ast/member_access_expr.h"
#include "ast/printer.h"
#include "ast/unary_expr.h"
#include "lexer/lexer.h"
#include "parser/parser.h"

#include <string>
#include <vector>

static Parser makeParser(const std::string& src) {
    Lexer lexer(src);
    return Parser(lexer.tokenize());
}

// =============================================================================
// DAY 66 TESTS — MemberAccessExpr Parsing, Precedence & Syntax Errors (Phase 8)
// =============================================================================

TEST_CASE("MemberAccess: Group A - Basic AST construction and printing", "[parser][struct][member_access][day66]") {
    SECTION("Parse s.age and verify AST, location, and printer output") {
        Parser p = makeParser("s.age");
        auto expr = p.parseExpression();
        REQUIRE(expr != nullptr);
        CHECK_FALSE(p.hasError());
        CHECK(p.isAtEnd());

        const auto* ma = dynamic_cast<const MemberAccessExpr*>(expr.get());
        REQUIRE(ma != nullptr);
        CHECK(ma->memberName() == "age");
        CHECK(ma->member() == "age");
        CHECK(ma->location().line == 1);
        CHECK(ma->location().column == 1);
        CHECK(ma->memberLocation().line == 1);
        CHECK(ma->memberLocation().column == 3);

        const auto* base = dynamic_cast<const IdentifierExpression*>(ma->base());
        REQUIRE(base != nullptr);
        CHECK(base->name() == "s");

        CHECK(ma->toString() == "MemberAccessExpr(IdentifierExpression(s).age)");
        std::string printed = ASTPrinter().print(ma);
        CHECK(printed.find("MemberAccessExpr") != std::string::npos);
        CHECK(printed.find("Member: age") != std::string::npos);
        CHECK(printed.find("IdentifierExpression: s") != std::string::npos);
    }

    SECTION("Parse s.grade cleanly") {
        Parser p = makeParser("s.grade");
        auto expr = p.parseExpression();
        REQUIRE(expr != nullptr);
        CHECK_FALSE(p.hasError());
        CHECK(p.isAtEnd());

        const auto* ma = dynamic_cast<const MemberAccessExpr*>(expr.get());
        REQUIRE(ma != nullptr);
        CHECK(ma->memberName() == "grade");
        const auto* base = dynamic_cast<const IdentifierExpression*>(ma->base());
        REQUIRE(base != nullptr);
        CHECK(base->name() == "s");
    }
}

TEST_CASE("MemberAccess: Group B - Postfix precedence and syntactic composition", "[parser][struct][member_access][day66]") {
    SECTION("s.age + 1 binds dot tighter than addition") {
        Parser p = makeParser("s.age + 1");
        auto expr = p.parseExpression();
        REQUIRE(expr != nullptr);
        CHECK_FALSE(p.hasError());
        CHECK(p.isAtEnd());

        const auto* bin = dynamic_cast<const BinaryExpr*>(expr.get());
        REQUIRE(bin != nullptr);
        CHECK(bin->op() == "+");
        const auto* ma = dynamic_cast<const MemberAccessExpr*>(bin->left());
        REQUIRE(ma != nullptr);
        CHECK(ma->memberName() == "age");
        CHECK(dynamic_cast<const LiteralExpression*>(bin->right()) != nullptr);
    }

    SECTION("s.age * 2 binds dot tighter than multiplication") {
        Parser p = makeParser("s.age * 2");
        auto expr = p.parseExpression();
        REQUIRE(expr != nullptr);
        const auto* bin = dynamic_cast<const BinaryExpr*>(expr.get());
        REQUIRE(bin != nullptr);
        CHECK(bin->op() == "*");
        const auto* ma = dynamic_cast<const MemberAccessExpr*>(bin->left());
        REQUIRE(ma != nullptr);
        CHECK(ma->memberName() == "age");
    }

    SECTION("-s.age and &s.age bind dot tighter than unary prefix operators") {
        Parser pNeg = makeParser("-s.age");
        auto neg = pNeg.parseExpression();
        REQUIRE(neg != nullptr);
        const auto* uNeg = dynamic_cast<const UnaryExpr*>(neg.get());
        REQUIRE(uNeg != nullptr);
        CHECK(uNeg->op() == "-");
        const auto* maNeg = dynamic_cast<const MemberAccessExpr*>(uNeg->operand());
        REQUIRE(maNeg != nullptr);
        CHECK(maNeg->memberName() == "age");

        Parser pAddr = makeParser("&s.age");
        auto addr = pAddr.parseExpression();
        REQUIRE(addr != nullptr);
        const auto* uAddr = dynamic_cast<const UnaryExpr*>(addr.get());
        REQUIRE(uAddr != nullptr);
        CHECK(uAddr->op() == "&");
        const auto* maAddr = dynamic_cast<const MemberAccessExpr*>(uAddr->operand());
        REQUIRE(maAddr != nullptr);
        CHECK(maAddr->memberName() == "age");
    }

    SECTION("s.age = 20 places MemberAccessExpr on left side of AssignExpr") {
        Parser p = makeParser("s.age = 20");
        auto expr = p.parseExpression();
        REQUIRE(expr != nullptr);
        const auto* assign = dynamic_cast<const AssignExpr*>(expr.get());
        REQUIRE(assign != nullptr);
        CHECK(assign->op() == "=");
        const auto* ma = dynamic_cast<const MemberAccessExpr*>(assign->left());
        REQUIRE(ma != nullptr);
        CHECK(ma->memberName() == "age");
        CHECK(dynamic_cast<const LiteralExpression*>(assign->right()) != nullptr);
    }

    SECTION("s.values[0] parses IndexExpr over MemberAccessExpr") {
        Parser p = makeParser("s.values[0]");
        auto expr = p.parseExpression();
        REQUIRE(expr != nullptr);
        const auto* idx = dynamic_cast<const IndexExpr*>(expr.get());
        REQUIRE(idx != nullptr);
        const auto* ma = dynamic_cast<const MemberAccessExpr*>(idx->base());
        REQUIRE(ma != nullptr);
        CHECK(ma->memberName() == "values");
        CHECK(dynamic_cast<const LiteralExpression*>(idx->index()) != nullptr);
    }

    SECTION("(s).age and (*p).age compose parenthesized and dereference bases with dot") {
        Parser pParen = makeParser("(s).age");
        auto eParen = pParen.parseExpression();
        REQUIRE(eParen != nullptr);
        const auto* maParen = dynamic_cast<const MemberAccessExpr*>(eParen.get());
        REQUIRE(maParen != nullptr);
        CHECK(maParen->memberName() == "age");
        CHECK(dynamic_cast<const IdentifierExpression*>(maParen->base()) != nullptr);

        Parser pDeref = makeParser("(*p).age");
        auto eDeref = pDeref.parseExpression();
        REQUIRE(eDeref != nullptr);
        const auto* maDeref = dynamic_cast<const MemberAccessExpr*>(eDeref.get());
        REQUIRE(maDeref != nullptr);
        CHECK(maDeref->memberName() == "age");
        const auto* deref = dynamic_cast<const UnaryExpr*>(maDeref->base());
        REQUIRE(deref != nullptr);
        CHECK(deref->op() == "*");
    }

    SECTION("Chained member access a.b.c nests left-to-right") {
        Parser p = makeParser("a.b.c");
        auto expr = p.parseExpression();
        REQUIRE(expr != nullptr);
        const auto* outer = dynamic_cast<const MemberAccessExpr*>(expr.get());
        REQUIRE(outer != nullptr);
        CHECK(outer->memberName() == "c");
        const auto* inner = dynamic_cast<const MemberAccessExpr*>(outer->base());
        REQUIRE(inner != nullptr);
        CHECK(inner->memberName() == "b");
        const auto* root = dynamic_cast<const IdentifierExpression*>(inner->base());
        REQUIRE(root != nullptr);
        CHECK(root->name() == "a");
    }
}

TEST_CASE("MemberAccess: Group J - Lexer dot/float preservation and parser syntax errors", "[lexer][parser][struct][member_access][day66]") {
    SECTION("Dot tokenization preserves floating-point literals and separates dot punctuation") {
        auto toks = Lexer("s.age + 3.14").tokenize();
        REQUIRE(toks.size() == 6);
        CHECK(toks[0].type == TokenType::Identifier);
        CHECK(toks[0].lexeme == "s");
        CHECK(toks[1].type == TokenType::Punctuation);
        CHECK(toks[1].lexeme == ".");
        CHECK(toks[2].type == TokenType::Identifier);
        CHECK(toks[2].lexeme == "age");
        CHECK(toks[3].type == TokenType::Operator);
        CHECK(toks[3].lexeme == "+");
        CHECK(toks[4].type == TokenType::Float);
        CHECK(toks[4].lexeme == "3.14");
        CHECK(toks[5].type == TokenType::Eof);

        auto spaced = Lexer("(s) . age").tokenize();
        REQUIRE(spaced.size() == 6);
        CHECK(spaced[3].type == TokenType::Punctuation);
        CHECK(spaced[3].lexeme == ".");
        CHECK(spaced[4].type == TokenType::Identifier);
        CHECK(spaced[4].lexeme == "age");
    }

    SECTION("Malformed dot expressions and deferred arrow syntax fail cleanly") {
        for (const char* badSrc : {"s.", "s.123", "s.int", "s..age", ".age", "s.+", "s.;", "s.(", "p->age"}) {
            INFO("Source: " << badSrc);
            Parser p = makeParser(badSrc);
            auto expr = p.parseExpression();
            const bool rejected = (expr == nullptr) || p.hasError() || !p.isAtEnd();
            CHECK(rejected);
        }
    }
}
