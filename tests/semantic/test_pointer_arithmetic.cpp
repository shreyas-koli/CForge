#include <catch2/catch.hpp>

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
// DAY 61 TESTS — Pointer Arithmetic Type Checking
// =============================================================================

TEST_CASE("PointerArith: Valid pointer + integer and pointer - integer", "[semantic][type_check][pointer_arith]") {
    SymbolTable table;
    table.insert(Symbol::createVariable("i", Type::getInt()));
    table.insert(Symbol::createVariable("ch", Type::getChar()));
    table.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("cp", Type::getPointer(Type::getChar())));
    table.insert(Symbol::createVariable("fp", Type::getPointer(Type::getFloat())));
    table.insert(Symbol::createVariable("dp", Type::getPointer(Type::getDouble())));
    table.insert(Symbol::createVariable("pp", Type::getPointer(Type::getPointer(Type::getInt()))));
    table.insert(Symbol::createVariable("pConstInt", Type::getPointer(Type::getInt(true))));
    table.insert(Symbol::createVariable("constPtrInt", Type::getPointer(Type::getInt(), true, false)));

    SECTION("Pointer + integer literal and integer variable: p + 1, p + 5, p + i, p + ch") {
        TypeChecker checker(table);

        for (const char* exprStr : {"p + 1", "p + 5", "p + i", "p + ch"}) {
            DYNAMIC_SECTION("Expression: " << exprStr) {
                auto expr = makeParser(exprStr).parseExpression();
                REQUIRE(expr != nullptr);
                auto res = checker.inferType(*expr);
                REQUIRE(res != nullptr);
                CHECK_FALSE(checker.hasErrors());
                CHECK(res->isPointer());
                CHECK(res->toString() == "int*");
            }
        }
    }

    SECTION("Pointer - integer: p - 1, p - 5, p - i") {
        TypeChecker checker(table);

        for (const char* exprStr : {"p - 1", "p - 5", "p - i"}) {
            DYNAMIC_SECTION("Expression: " << exprStr) {
                auto expr = makeParser(exprStr).parseExpression();
                REQUIRE(expr != nullptr);
                auto res = checker.inferType(*expr);
                REQUIRE(res != nullptr);
                CHECK_FALSE(checker.hasErrors());
                CHECK(res->isPointer());
                CHECK(res->toString() == "int*");
            }
        }
    }

    SECTION("Commutative integer + pointer: 1 + p, i + p") {
        TypeChecker checker(table);

        auto r1 = checker.inferType(*makeParser("1 + p").parseExpression());
        REQUIRE(r1 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r1->isPointer());
        CHECK(r1->toString() == "int*");

        auto r2 = checker.inferType(*makeParser("i + p").parseExpression());
        REQUIRE(r2 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r2->isPointer());
        CHECK(r2->toString() == "int*");
    }

    SECTION("Different pointee types preserve pointee type: char*, float*, double*, int**") {
        TypeChecker checker(table);

        auto rChar = checker.inferType(*makeParser("cp + 1").parseExpression());
        REQUIRE(rChar != nullptr);
        CHECK(rChar->toString() == "char*");

        auto rFloat = checker.inferType(*makeParser("fp + 2").parseExpression());
        REQUIRE(rFloat != nullptr);
        CHECK(rFloat->toString() == "float*");

        auto rDouble = checker.inferType(*makeParser("dp - 3").parseExpression());
        REQUIRE(rDouble != nullptr);
        CHECK(rDouble->toString() == "double*");

        auto rNested = checker.inferType(*makeParser("pp + 1").parseExpression());
        REQUIRE(rNested != nullptr);
        CHECK(rNested->toString() == "int**");
        CHECK_FALSE(checker.hasErrors());
    }

    SECTION("Qualifier preservation: const int* retains pointee const; int* const strips top-level const") {
        TypeChecker checker(table);

        auto rConstPointee = checker.inferType(*makeParser("pConstInt + 1").parseExpression());
        REQUIRE(rConstPointee != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(rConstPointee->toString() == "const int*");
        auto* ptr = dynamic_cast<const PointerType*>(rConstPointee.get());
        REQUIRE(ptr != nullptr);
        CHECK_FALSE(ptr->isConst());
        REQUIRE(ptr->pointeeType() != nullptr);
        CHECK(ptr->pointeeType()->isConst());

        auto rConstPtr = checker.inferType(*makeParser("constPtrInt + 1").parseExpression());
        REQUIRE(rConstPtr != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(rConstPtr->toString() == "int*");
        CHECK_FALSE(rConstPtr->isConst());
    }
}

TEST_CASE("PointerArith: Invalid pointer arithmetic operations are rejected", "[semantic][type_check][pointer_arith]") {
    SymbolTable table;
    table.insert(Symbol::createVariable("i", Type::getInt()));
    table.insert(Symbol::createVariable("f", Type::getFloat()));
    table.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("q", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("pf", Type::getPointer(Type::getFloat())));
    table.insert(Symbol::createVariable("pv", Type::getPointer(Type::getVoid())));

    SECTION("Pointer + pointer and pointer - pointer are rejected: p + q, p + pf, p - q, p - pf") {
        for (const char* exprStr : {"p + q", "p + pf", "p - q", "p - pf"}) {
            DYNAMIC_SECTION("Rejects: " << exprStr) {
                TypeChecker checker(table);
                auto res = checker.inferType(*makeParser(exprStr).parseExpression());
                CHECK(res == nullptr);
                CHECK(checker.hasErrors());
                REQUIRE(checker.errorCount() == 1);
                CHECK(checker.diagnostics()[0].message.find("invalid operands to binary operator") != std::string::npos);
            }
        }
    }

    SECTION("Pointer arithmetic with floating-point operands is rejected: p + 1.5, p - 2.5, p + f") {
        for (const char* exprStr : {"p + 1.5", "p - 2.5", "p + f", "1.5 + p"}) {
            DYNAMIC_SECTION("Rejects: " << exprStr) {
                TypeChecker checker(table);
                auto res = checker.inferType(*makeParser(exprStr).parseExpression());
                CHECK(res == nullptr);
                CHECK(checker.hasErrors());
                REQUIRE(checker.errorCount() == 1);
                CHECK(checker.diagnostics()[0].message.find("invalid operands to binary operator") != std::string::npos);
            }
        }
    }

    SECTION("Integer - pointer is rejected: 1 - p, i - p") {
        for (const char* exprStr : {"1 - p", "i - p"}) {
            DYNAMIC_SECTION("Rejects: " << exprStr) {
                TypeChecker checker(table);
                auto res = checker.inferType(*makeParser(exprStr).parseExpression());
                CHECK(res == nullptr);
                CHECK(checker.hasErrors());
                REQUIRE(checker.errorCount() == 1);
                CHECK(checker.diagnostics()[0].message.find("invalid operands to binary operator '-'") != std::string::npos);
            }
        }
    }

    SECTION("Multiplication and division with pointers remain rejected: p * 2, p / 2") {
        for (const char* exprStr : {"p * 2", "p / 2"}) {
            DYNAMIC_SECTION("Rejects: " << exprStr) {
                TypeChecker checker(table);
                auto res = checker.inferType(*makeParser(exprStr).parseExpression());
                CHECK(res == nullptr);
                CHECK(checker.hasErrors());
            }
        }
    }

    SECTION("void* pointer arithmetic is rejected: pv + 1, pv - 1, 1 + pv") {
        for (const char* exprStr : {"pv + 1", "pv - 1", "1 + pv"}) {
            DYNAMIC_SECTION("Rejects: " << exprStr) {
                TypeChecker checker(table);
                auto res = checker.inferType(*makeParser(exprStr).parseExpression());
                CHECK(res == nullptr);
                CHECK(checker.hasErrors());
                REQUIRE(checker.errorCount() == 1);
                CHECK(checker.diagnostics()[0].message.find("void") != std::string::npos);
            }
        }
    }
}

TEST_CASE("PointerArith: Interaction with dereference and assignment", "[semantic][type_check][pointer_arith]") {
    SymbolTable table;
    table.insert(Symbol::createVariable("i", Type::getInt()));
    table.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("q", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("pf", Type::getPointer(Type::getFloat())));

    SECTION("*(p + 1) infers int") {
        TypeChecker checker(table);
        auto res = checker.inferType(*makeParser("*(p + 1)").parseExpression());
        REQUIRE(res != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(res->isInt());
    }

    SECTION("q = p + 1 is valid; pf = p + 1 is invalid") {
        TypeChecker c1(table);
        auto r1 = c1.inferType(*makeParser("q = p + 1").parseExpression());
        REQUIRE(r1 != nullptr);
        CHECK_FALSE(c1.hasErrors());
        CHECK(r1->toString() == "int*");

        TypeChecker c2(table);
        CHECK(c2.inferType(*makeParser("pf = p + 1").parseExpression()) == nullptr);
        CHECK(c2.hasErrors());
    }
}

TEST_CASE("PointerArith: DEF-006 Rejection diagnostics and source locations", "[semantic][type_check][pointer_arith][def006]") {
    SymbolTable table;
    table.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("q", Type::getPointer(Type::getInt())));

    SECTION("Valid p + 1, 1 + p, and p - 1 remain accepted") {
        TypeChecker tc(table);
        for (const char* validSrc : {"p + 1", "1 + p", "p - 1"}) {
            auto res = tc.inferType(*makeParser(validSrc).parseExpression());
            REQUIRE(res != nullptr);
            CHECK(res->toString() == "int*");
        }
        CHECK_FALSE(tc.hasErrors());
    }

    SECTION("Invalid pointer arithmetic cases fail with accurate diagnostics and source locations") {
        struct BadArithCase {
            const char* src;
            int expectedLine;
            int expectedCol;
            const char* expectedSubstring;
        };
        // BinaryExpr diagnostics use the left-hand expression's start location in CForge
        const BadArithCase cases[] = {
            {"\n  p + 1.5", 2, 3, "invalid operands to binary operator '+'"},
            {"\n  p - 1.5", 2, 3, "invalid operands to binary operator '-'"},
            {"p + q", 1, 1, "invalid operands to binary operator '+'"},
            {"p * 2", 1, 1, "invalid operands to binary operator '*'"},
            {"p / 2", 1, 1, "invalid operands to binary operator '/'"},
            {"2 - p", 1, 1, "invalid operands to binary operator '-'"},
        };

        for (const auto& tc : cases) {
            INFO("Invalid expr: " << tc.src);
            Parser parser = makeParser(tc.src);
            auto expr = parser.parseExpression();
            REQUIRE(expr != nullptr);
            CHECK_FALSE(parser.hasError());

            TypeChecker checker(table);
            CHECK(checker.inferType(*expr) == nullptr);
            CHECK(checker.hasErrors());
            REQUIRE(checker.errorCount() == 1);
            const auto& diag = checker.diagnostics()[0];
            CHECK(diag.severity == DiagnosticSeverity::Error);
            CHECK(diag.message.find(tc.expectedSubstring) != std::string::npos);
            CHECK(diag.location.line == tc.expectedLine);
            CHECK(diag.location.column == tc.expectedCol);
        }
    }
}
