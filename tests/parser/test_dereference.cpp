#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/assign_expr.h"
#include "ast/binary_expr.h"
#include "ast/identifier_expression.h"
#include "ast/index_expr.h"
#include "ast/literal_expression.h"
#include "ast/printer.h"
#include "ast/unary_expr.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/checks/undeclared.h"
#include "semantic/symbol_table.h"
#include "semantic/type_checker.h"
#include "types/type.h"

static Parser makeParser(const std::string& src) {
    Lexer lexer(src);
    return Parser(lexer.tokenize());
}

// =============================================================================
// DAY 59 TESTS — Dereference Operator (*)
// =============================================================================

TEST_CASE("Dereference: Parsing unary '*' expressions", "[parser][expr][unary][dereference]") {
    SECTION("Single dereference: *p") {
        Parser parser = makeParser("*p");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(parser.isAtEnd());

        auto* un = dynamic_cast<const UnaryExpr*>(expr.get());
        REQUIRE(un != nullptr);
        CHECK(un->op() == "*");
        CHECK(un->toString() == "UnaryExpr(*, IdentifierExpression(p))");

        auto* id = dynamic_cast<const IdentifierExpression*>(un->operand());
        REQUIRE(id != nullptr);
        CHECK(id->name() == "p");
    }

    SECTION("Double dereference: **pp") {
        Parser parser = makeParser("**pp");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(parser.isAtEnd());

        auto* outer = dynamic_cast<const UnaryExpr*>(expr.get());
        REQUIRE(outer != nullptr);
        CHECK(outer->op() == "*");

        auto* inner = dynamic_cast<const UnaryExpr*>(outer->operand());
        REQUIRE(inner != nullptr);
        CHECK(inner->op() == "*");

        auto* id = dynamic_cast<const IdentifierExpression*>(inner->operand());
        REQUIRE(id != nullptr);
        CHECK(id->name() == "pp");
    }

    SECTION("Preserves source location and ASTPrinter output") {
        Parser parser = makeParser("  *p");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);
        CHECK_FALSE(parser.hasError());

        auto* un = dynamic_cast<const UnaryExpr*>(expr.get());
        REQUIRE(un != nullptr);
        CHECK(un->location().line == 1);
        CHECK(un->location().column == 3);

        ASTPrinter printer;
        std::string expected =
            "UnaryExpr: *\n"
            "  Operand:\n"
            "    IdentifierExpression: p\n";
        CHECK(printer.print(un) == expected);
    }

    SECTION("Distinguishes unary dereference from binary multiplication") {
        // a * b -> BinaryExpr(*, a, b)
        Parser pMul = makeParser("a * b");
        auto eMul = pMul.parseExpression();
        REQUIRE(eMul != nullptr);
        CHECK_FALSE(pMul.hasError());
        auto* mul = dynamic_cast<const BinaryExpr*>(eMul.get());
        REQUIRE(mul != nullptr);
        CHECK(mul->op() == "*");
        CHECK(mul->left()->toString() == "IdentifierExpression(a)");
        CHECK(mul->right()->toString() == "IdentifierExpression(b)");

        // a * *p -> BinaryExpr(*, a, UnaryExpr(*, p))
        Parser pMulDeref = makeParser("a * *p");
        auto eMulDeref = pMulDeref.parseExpression();
        REQUIRE(eMulDeref != nullptr);
        CHECK_FALSE(pMulDeref.hasError());
        auto* bin1 = dynamic_cast<const BinaryExpr*>(eMulDeref.get());
        REQUIRE(bin1 != nullptr);
        CHECK(bin1->op() == "*");
        CHECK(bin1->left()->toString() == "IdentifierExpression(a)");
        auto* rhsDeref = dynamic_cast<const UnaryExpr*>(bin1->right());
        REQUIRE(rhsDeref != nullptr);
        CHECK(rhsDeref->op() == "*");
        CHECK(rhsDeref->operand()->toString() == "IdentifierExpression(p)");

        // *p * q -> BinaryExpr(*, UnaryExpr(*, p), q)
        Parser pDerefMul = makeParser("*p * q");
        auto eDerefMul = pDerefMul.parseExpression();
        REQUIRE(eDerefMul != nullptr);
        CHECK_FALSE(pDerefMul.hasError());
        auto* bin2 = dynamic_cast<const BinaryExpr*>(eDerefMul.get());
        REQUIRE(bin2 != nullptr);
        CHECK(bin2->op() == "*");
        auto* lhsDeref = dynamic_cast<const UnaryExpr*>(bin2->left());
        REQUIRE(lhsDeref != nullptr);
        CHECK(lhsDeref->op() == "*");
        CHECK(lhsDeref->operand()->toString() == "IdentifierExpression(p)");
        CHECK(bin2->right()->toString() == "IdentifierExpression(q)");
    }

    SECTION("Interaction with address-of and existing unary operators") {
        Parser p1 = makeParser("*&x");
        auto e1 = p1.parseExpression();
        REQUIRE(e1 != nullptr);
        CHECK_FALSE(p1.hasError());
        auto* deref = dynamic_cast<const UnaryExpr*>(e1.get());
        REQUIRE(deref != nullptr);
        CHECK(deref->op() == "*");
        auto* addr = dynamic_cast<const UnaryExpr*>(deref->operand());
        REQUIRE(addr != nullptr);
        CHECK(addr->op() == "&");
        CHECK(addr->operand()->toString() == "IdentifierExpression(x)");

        Parser p2 = makeParser("-*p");
        auto e2 = p2.parseExpression();
        REQUIRE(e2 != nullptr);
        CHECK_FALSE(p2.hasError());
        auto* neg = dynamic_cast<const UnaryExpr*>(e2.get());
        REQUIRE(neg != nullptr);
        CHECK(neg->op() == "-");
        auto* innerDeref = dynamic_cast<const UnaryExpr*>(neg->operand());
        REQUIRE(innerDeref != nullptr);
        CHECK(innerDeref->op() == "*");
    }

    SECTION("Missing operand after '*' produces parser error") {
        Parser parser = makeParser("*");
        auto expr = parser.parseExpression();
        CHECK(expr == nullptr);
        CHECK(parser.hasError());
        CHECK(parser.errorMessage().find("Expected expression after '*'") != std::string::npos);
    }
}

TEST_CASE("Dereference: Semantic type checking and diagnostics", "[semantic][type_check][dereference]") {
    SymbolTable table;
    table.insert(Symbol::createVariable("x", Type::getInt()));
    table.insert(Symbol::createVariable("f", Type::getFloat()));
    table.insert(Symbol::createVariable("pi", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("pc", Type::getPointer(Type::getChar())));
    table.insert(Symbol::createVariable("pf", Type::getPointer(Type::getFloat())));
    table.insert(Symbol::createVariable("pp", Type::getPointer(Type::getPointer(Type::getInt()))));
    table.insert(Symbol::createVariable("ppp", Type::getPointer(Type::getPointer(Type::getPointer(Type::getInt())))));
    table.insert(Symbol::createVariable("pConstInt", Type::getPointer(Type::getInt(true))));
    table.insert(Symbol::createVariable("constPtrInt", Type::getPointer(Type::getInt(), true, false)));
    table.insert(Symbol::createVariable("pv", Type::getPointer(Type::getVoid())));
    table.insert(Symbol::createVariable("arr", Type::getArray(Type::getInt(), 4)));

    SECTION("Valid single-level pointer dereference") {
        TypeChecker checker(table);

        Parser p1 = makeParser("*pi");
        auto t1 = checker.inferType(*p1.parseExpression());
        REQUIRE(t1 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(t1->isInt());
        CHECK_FALSE(t1->isPointer());
        CHECK(t1->toString() == "int");

        Parser p2 = makeParser("*pc");
        auto t2 = checker.inferType(*p2.parseExpression());
        REQUIRE(t2 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(t2->isChar());
        CHECK(t2->toString() == "char");

        Parser p3 = makeParser("*pf");
        auto t3 = checker.inferType(*p3.parseExpression());
        REQUIRE(t3 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(t3->isFloat());
        CHECK(t3->toString() == "float");
    }

    SECTION("Valid multi-level pointer dereference") {
        TypeChecker checker(table);

        // *pp -> int*
        Parser p1 = makeParser("*pp");
        auto t1 = checker.inferType(*p1.parseExpression());
        REQUIRE(t1 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(t1->isPointer());
        CHECK(t1->toString() == "int*");

        // **pp -> int
        Parser p2 = makeParser("**pp");
        auto t2 = checker.inferType(*p2.parseExpression());
        REQUIRE(t2 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(t2->isInt());
        CHECK(t2->toString() == "int");

        // ***ppp -> int
        Parser p3 = makeParser("***ppp");
        auto t3 = checker.inferType(*p3.parseExpression());
        REQUIRE(t3 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(t3->isInt());
    }

    SECTION("Preserves pointee qualifiers and strips top-level pointer const") {
        TypeChecker checker(table);

        // *pConstInt -> const int
        Parser p1 = makeParser("*pConstInt");
        auto t1 = checker.inferType(*p1.parseExpression());
        REQUIRE(t1 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(t1->isInt());
        CHECK(t1->isConst());
        CHECK(t1->toString() == "const int");

        // *constPtrInt -> int (non-const pointee)
        Parser p2 = makeParser("*constPtrInt");
        auto t2 = checker.inferType(*p2.parseExpression());
        REQUIRE(t2 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(t2->isInt());
        CHECK_FALSE(t2->isConst());
        CHECK(t2->toString() == "int");

        // *&x -> int
        Parser p3 = makeParser("*&x");
        auto t3 = checker.inferType(*p3.parseExpression());
        REQUIRE(t3 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(t3->isInt());
    }

    SECTION("Invalid dereference of non-pointer operands") {
        for (const char* invalidExpr : {"*x", "*f", "*5", "*arr"}) {
            DYNAMIC_SECTION("Rejects '" << invalidExpr << "'") {
                Parser parser = makeParser(invalidExpr);
                auto expr = parser.parseExpression();
                REQUIRE(expr != nullptr);
                CHECK_FALSE(parser.hasError());

                TypeChecker checker(table);
                auto res = checker.inferType(*expr);
                CHECK(res == nullptr);
                CHECK(checker.hasErrors());
                REQUIRE(checker.errorCount() >= 1);
                CHECK(checker.diagnostics()[0].message.find("indirection requires pointer operand") != std::string::npos);
            }
        }
    }

    SECTION("Invalid dereference of void*") {
        Parser parser = makeParser("*pv");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);

        TypeChecker checker(table);
        auto res = checker.inferType(*expr);
        CHECK(res == nullptr);
        CHECK(checker.hasErrors());
        REQUIRE(checker.errorCount() >= 1);
        CHECK(checker.diagnostics()[0].message.find("void") != std::string::npos);
    }

    SECTION("UndeclaredChecker detects undeclared operand inside '*'") {
        Parser parser = makeParser("*missing_ptr");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);

        auto diags = checkUndeclared(*expr, table);
        REQUIRE(diags.size() == 1);
        CHECK(diags[0].identifier == "missing_ptr");
    }
}

TEST_CASE("Dereference: DEF-006 Precedence distinction between *pp[0] and (*pp)[0]", "[parser][expr][unary][indexing][dereference][def006]") {
    SymbolTable table;
    table.insert(Symbol::createVariable("pp", Type::getPointer(Type::getPointer(Type::getInt()))));

    SECTION("*pp[0] parses as UnaryExpr(*, IndexExpr(pp, 0))") {
        Parser parser = makeParser("*pp[0]");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(parser.isAtEnd());

        const auto* outerUnary = dynamic_cast<const UnaryExpr*>(expr.get());
        REQUIRE(outerUnary != nullptr);
        CHECK(outerUnary->op() == "*");

        const auto* innerIdx = dynamic_cast<const IndexExpr*>(outerUnary->operand());
        REQUIRE(innerIdx != nullptr);
        const auto* baseId = dynamic_cast<const IdentifierExpression*>(innerIdx->base());
        REQUIRE(baseId != nullptr);
        CHECK(baseId->name() == "pp");
        const auto* idxLit = dynamic_cast<const LiteralExpression*>(innerIdx->index());
        REQUIRE(idxLit != nullptr);
        CHECK(idxLit->value() == "0");

        TypeChecker tc(table);
        auto inferred = tc.inferType(*expr);
        REQUIRE(inferred != nullptr);
        CHECK(inferred->isInt());
        CHECK_FALSE(tc.hasErrors());

        auto assignRes = tc.inferType(*makeParser("*pp[0] = 1").parseExpression());
        REQUIRE(assignRes != nullptr);
        CHECK(assignRes->isInt());
        CHECK_FALSE(tc.hasErrors());
    }

    SECTION("(*pp)[0] parses as IndexExpr(UnaryExpr(*, pp), 0)") {
        Parser parser = makeParser("(*pp)[0]");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(parser.isAtEnd());

        const auto* outerIdx = dynamic_cast<const IndexExpr*>(expr.get());
        REQUIRE(outerIdx != nullptr);

        const auto* innerUnary = dynamic_cast<const UnaryExpr*>(outerIdx->base());
        REQUIRE(innerUnary != nullptr);
        CHECK(innerUnary->op() == "*");
        const auto* innerId = dynamic_cast<const IdentifierExpression*>(innerUnary->operand());
        REQUIRE(innerId != nullptr);
        CHECK(innerId->name() == "pp");

        const auto* idxLit = dynamic_cast<const LiteralExpression*>(outerIdx->index());
        REQUIRE(idxLit != nullptr);
        CHECK(idxLit->value() == "0");

        TypeChecker tc(table);
        auto inferred = tc.inferType(*expr);
        REQUIRE(inferred != nullptr);
        CHECK(inferred->isInt());
        CHECK_FALSE(tc.hasErrors());

        auto assignRes = tc.inferType(*makeParser("(*pp)[0] = 2").parseExpression());
        REQUIRE(assignRes != nullptr);
        CHECK(assignRes->isInt());
        CHECK_FALSE(tc.hasErrors());
    }
}
