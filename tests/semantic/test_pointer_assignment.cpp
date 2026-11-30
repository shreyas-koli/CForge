#include <catch2/catch.hpp>

#include "ast/compound_stmt.h"
#include "ast/var_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/symbol_table.h"
#include "semantic/type_checker.h"
#include "types/type.h"

static Parser makeParser(const std::string& src) {
    Lexer lexer(src);
    return Parser(lexer.tokenize());
}

// =============================================================================
// DAY 60 TESTS — Pointer Assignment & Type Checking
// =============================================================================

TEST_CASE("PointerAssign: Valid pointer assignments and initializations", "[semantic][type_check][pointer_assign]") {
    SymbolTable table;
    table.insert(Symbol::createVariable("x", Type::getInt()));
    table.insert(Symbol::createVariable("c", Type::getChar()));
    table.insert(Symbol::createVariable("f", Type::getFloat()));
    table.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("q", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("pc", Type::getPointer(Type::getChar())));
    table.insert(Symbol::createVariable("pp", Type::getPointer(Type::getPointer(Type::getInt()))));
    table.insert(Symbol::createVariable("qq", Type::getPointer(Type::getPointer(Type::getInt()))));
    table.insert(Symbol::createVariable("pv", Type::getPointer(Type::getVoid())));

    SECTION("Assign &x to int*: p = &x") {
        Parser parser = makeParser("p = &x");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);

        TypeChecker checker(table);
        auto res = checker.inferType(*expr);
        REQUIRE(res != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(res->isPointer());
        CHECK(res->toString() == "int*");
    }

    SECTION("Assign compatible pointers: p = q") {
        Parser parser = makeParser("p = q");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);

        TypeChecker checker(table);
        auto res = checker.inferType(*expr);
        REQUIRE(res != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(res->isPointer());
        CHECK(res->toString() == "int*");
    }

    SECTION("Assign &c to char*: pc = &c") {
        Parser parser = makeParser("pc = &c");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);

        TypeChecker checker(table);
        auto res = checker.inferType(*expr);
        REQUIRE(res != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(res->isPointer());
        CHECK(res->toString() == "char*");
    }

    SECTION("Assign multi-level pointers: pp = qq and pp = &p") {
        TypeChecker checker(table);

        Parser p1 = makeParser("pp = qq");
        auto r1 = checker.inferType(*p1.parseExpression());
        REQUIRE(r1 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r1->toString() == "int**");

        Parser p2 = makeParser("pp = &p");
        auto r2 = checker.inferType(*p2.parseExpression());
        REQUIRE(r2 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r2->toString() == "int**");
    }

    SECTION("void* interoperability with object pointers") {
        TypeChecker checker(table);

        Parser p1 = makeParser("pv = &x");
        auto r1 = checker.inferType(*p1.parseExpression());
        REQUIRE(r1 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r1->toString() == "void*");

        Parser p2 = makeParser("p = pv");
        auto r2 = checker.inferType(*p2.parseExpression());
        REQUIRE(r2 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r2->toString() == "int*");
    }

    SECTION("Pointer variable declaration with initializer: int *ptr = &x;") {
        Parser parser = makeParser(
            "{\n"
            "    int x;\n"
            "    int *ptr = &x;\n"
            "}");
        auto block = parser.parseCompoundStatement();
        REQUIRE(block != nullptr);
        CHECK_FALSE(parser.hasError());

        TypeChecker checker;
        CHECK(checker.check(*block));
        CHECK_FALSE(checker.hasErrors());
    }
}

TEST_CASE("PointerAssign: Incompatible pointer assignments are rejected", "[semantic][type_check][pointer_assign]") {
    SymbolTable table;
    table.insert(Symbol::createVariable("x", Type::getInt()));
    table.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("pf", Type::getPointer(Type::getFloat())));
    table.insert(Symbol::createVariable("pp", Type::getPointer(Type::getPointer(Type::getInt()))));
    table.insert(Symbol::createVariable("ppf", Type::getPointer(Type::getPointer(Type::getFloat()))));

    SECTION("Assign &x (int*) to float* is rejected: pf = &x") {
        Parser parser = makeParser("pf = &x");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);

        TypeChecker checker(table);
        CHECK(checker.inferType(*expr) == nullptr);
        CHECK(checker.hasErrors());
        REQUIRE(checker.errorCount() == 1);
        CHECK(checker.diagnostics()[0].message.find("incompatible types in assignment") != std::string::npos);
    }

    SECTION("Assign float* to int* is rejected: p = pf") {
        Parser parser = makeParser("p = pf");
        auto expr = parser.parseExpression();
        REQUIRE(expr != nullptr);

        TypeChecker checker(table);
        CHECK(checker.inferType(*expr) == nullptr);
        CHECK(checker.hasErrors());
        REQUIRE(checker.errorCount() == 1);
        CHECK(checker.diagnostics()[0].message.find("incompatible types in assignment") != std::string::npos);
    }

    SECTION("Incompatible nested pointers rejected: pp = ppf and p = pp") {
        TypeChecker c1(table);
        Parser p1 = makeParser("pp = ppf");
        CHECK(c1.inferType(*p1.parseExpression()) == nullptr);
        CHECK(c1.hasErrors());
        CHECK(c1.diagnostics()[0].message.find("incompatible types in assignment") != std::string::npos);

        TypeChecker c2(table);
        Parser p2 = makeParser("p = pp");
        CHECK(c2.inferType(*p2.parseExpression()) == nullptr);
        CHECK(c2.hasErrors());
        CHECK(c2.diagnostics()[0].message.find("incompatible types in assignment") != std::string::npos);
    }

    SECTION("Assign non-pointer integer to pointer is rejected: p = x and p = 42") {
        TypeChecker c1(table);
        CHECK(c1.inferType(*makeParser("p = x").parseExpression()) == nullptr);
        CHECK(c1.hasErrors());

        TypeChecker c2(table);
        CHECK(c2.inferType(*makeParser("p = 42").parseExpression()) == nullptr);
        CHECK(c2.hasErrors());
    }

    SECTION("Compound assignment on pointer is rejected: p += 1") {
        TypeChecker checker(table);
        CHECK(checker.inferType(*makeParser("p += 1").parseExpression()) == nullptr);
        CHECK(checker.hasErrors());
        CHECK(checker.diagnostics()[0].message.find("invalid operands to compound assignment") != std::string::npos);
    }
}

TEST_CASE("PointerAssign: Qualifier compatibility rules", "[semantic][type_check][pointer_assign]") {
    SymbolTable table;
    table.insert(Symbol::createVariable("x", Type::getInt()));
    table.insert(Symbol::createVariable("cx", Type::getInt(true)));
    table.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("pConstInt", Type::getPointer(Type::getInt(true))));
    table.insert(Symbol::createVariable("constPtrInt", Type::getPointer(Type::getInt(), true, false)));
    table.insert(Symbol::createVariable("pp", Type::getPointer(Type::getPointer(Type::getInt()))));
    table.insert(Symbol::createVariable("ppConstInt", Type::getPointer(Type::getPointer(Type::getInt(true)))));
    table.insert(Symbol::createVariable("pConstPtrInt", Type::getPointer(Type::getPointer(Type::getInt()), false, false)));
    table.insert(Symbol::createVariable("pv", Type::getPointer(Type::getVoid())));
    table.insert(Symbol::createVariable("pConstVoid", Type::getPointer(Type::getVoid(true))));

    SECTION("Adding const to immediate pointee is allowed: pConstInt = p and pConstInt = &x") {
        TypeChecker checker(table);
        auto r1 = checker.inferType(*makeParser("pConstInt = p").parseExpression());
        REQUIRE(r1 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r1->toString() == "const int*");

        auto r2 = checker.inferType(*makeParser("pConstInt = &x").parseExpression());
        REQUIRE(r2 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r2->toString() == "const int*");
    }

    SECTION("Discarding const from immediate pointee is rejected: p = pConstInt and p = &cx") {
        TypeChecker c1(table);
        CHECK(c1.inferType(*makeParser("p = pConstInt").parseExpression()) == nullptr);
        CHECK(c1.hasErrors());

        TypeChecker c2(table);
        CHECK(c2.inferType(*makeParser("p = &cx").parseExpression()) == nullptr);
        CHECK(c2.hasErrors());

        // Also cannot discard const via void*
        TypeChecker c3(table);
        CHECK(c3.inferType(*makeParser("pv = pConstInt").parseExpression()) == nullptr);
        CHECK(c3.hasErrors());

        // Adding const to void* target is allowed
        TypeChecker c4(table);
        auto r4 = c4.inferType(*makeParser("pConstVoid = pConstInt").parseExpression());
        REQUIRE(r4 != nullptr);
        CHECK_FALSE(c4.hasErrors());
    }

    SECTION("Top-level const pointer cannot be reassigned, but can be read as RHS") {
        TypeChecker c1(table);
        CHECK(c1.inferType(*makeParser("constPtrInt = &x").parseExpression()) == nullptr);
        CHECK(c1.hasErrors());
        CHECK(c1.diagnostics()[0].message.find("const-qualified") != std::string::npos);

        TypeChecker c2(table);
        auto r2 = c2.inferType(*makeParser("p = constPtrInt").parseExpression());
        REQUIRE(r2 != nullptr);
        CHECK_FALSE(c2.hasErrors());
        CHECK(r2->toString() == "int*");
    }

    SECTION("Nested const safety: int** cannot assign to const int**") {
        TypeChecker checker(table);
        CHECK(checker.inferType(*makeParser("ppConstInt = pp").parseExpression()) == nullptr);
        CHECK(checker.hasErrors());
    }
}

TEST_CASE("PointerAssign: Dereference expression as assignment target (*p = value)", "[semantic][type_check][pointer_assign]") {
    SymbolTable table;
    table.insert(Symbol::createVariable("x", Type::getInt()));
    table.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("pp", Type::getPointer(Type::getPointer(Type::getInt()))));
    table.insert(Symbol::createVariable("pConstInt", Type::getPointer(Type::getInt(true))));
    table.insert(Symbol::createVariable("constPtrInt", Type::getPointer(Type::getInt(), true, false)));
    table.insert(Symbol::createVariable("pv", Type::getPointer(Type::getVoid())));

    SECTION("Valid dereference assignment: *p = 20 and *p += 5") {
        TypeChecker checker(table);
        auto r1 = checker.inferType(*makeParser("*p = 20").parseExpression());
        REQUIRE(r1 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r1->isInt());

        auto r2 = checker.inferType(*makeParser("*p += 5").parseExpression());
        REQUIRE(r2 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r2->isInt());
    }

    SECTION("Valid multi-level dereference assignment: **pp = 42 and *pp = &x") {
        TypeChecker checker(table);
        auto r1 = checker.inferType(*makeParser("**pp = 42").parseExpression());
        REQUIRE(r1 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r1->isInt());

        auto r2 = checker.inferType(*makeParser("*pp = &x").parseExpression());
        REQUIRE(r2 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r2->toString() == "int*");
    }

    SECTION("const pointee vs const pointer target behavior") {
        // *pConstInt = 20 is rejected (pointee is const int)
        TypeChecker c1(table);
        CHECK(c1.inferType(*makeParser("*pConstInt = 20").parseExpression()) == nullptr);
        CHECK(c1.hasErrors());
        CHECK(c1.diagnostics()[0].message.find("const-qualified") != std::string::npos);

        // *constPtrInt = 20 is allowed (pointer is const, pointee is mutable int)
        TypeChecker c2(table);
        auto r2 = c2.inferType(*makeParser("*constPtrInt = 20").parseExpression());
        REQUIRE(r2 != nullptr);
        CHECK_FALSE(c2.hasErrors());
        CHECK(r2->isInt());
    }

    SECTION("Invalid non-lvalue unary targets and invalid dereference targets are rejected") {
        TypeChecker c1(table);
        CHECK(c1.inferType(*makeParser("&x = p").parseExpression()) == nullptr);
        CHECK(c1.hasErrors());
        CHECK(c1.diagnostics()[0].message.find("expression is not assignable") != std::string::npos);

        TypeChecker c2(table);
        CHECK(c2.inferType(*makeParser("-x = 5").parseExpression()) == nullptr);
        CHECK(c2.hasErrors());
        CHECK(c2.diagnostics()[0].message.find("expression is not assignable") != std::string::npos);

        TypeChecker c3(table);
        CHECK(c3.inferType(*makeParser("*x = 5").parseExpression()) == nullptr);
        CHECK(c3.hasErrors());
        CHECK(c3.diagnostics()[0].message.find("indirection requires pointer operand") != std::string::npos);

        TypeChecker c4(table);
        CHECK(c4.inferType(*makeParser("*pv = 5").parseExpression()) == nullptr);
        CHECK(c4.hasErrors());
        CHECK(c4.diagnostics()[0].message.find("void") != std::string::npos);
    }
}
