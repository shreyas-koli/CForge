#include <catch2/catch.hpp>

#include "ast/compound_stmt.h"
#include "ast/var_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/checks/call_check.h"
#include "semantic/checks/return_check.h"
#include "semantic/symbol_table.h"
#include "semantic/type_checker.h"
#include "types/type.h"

#include <cstddef>
#include <limits>
#include <vector>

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
    auto intPtrConstObj = Type::getPointer(Type::getInt())->withConst(true);
    table.insert(Symbol::createVariable("ptrToConstIntPtr", Type::getPointer(intPtrConstObj)));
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

    SECTION("Multi-level immediate pointee const (int* const*): allows int**, rejects discard to int**") {
        const Symbol* sym = table.lookup("ptrToConstIntPtr");
        REQUIRE(sym != nullptr);
        REQUIRE(sym->type() != nullptr);
        const auto* outer = dynamic_cast<const PointerType*>(sym->type());
        REQUIRE(outer != nullptr);
        CHECK_FALSE(outer->isConst());
        CHECK_FALSE(outer->isVolatile());
        const auto* innerPtr = dynamic_cast<const PointerType*>(outer->pointeeType());
        REQUIRE(innerPtr != nullptr);
        CHECK(innerPtr->isConst());
        CHECK_FALSE(innerPtr->isVolatile());
        REQUIRE(innerPtr->pointeeType() != nullptr);
        CHECK(innerPtr->pointeeType()->isInt());
        CHECK_FALSE(innerPtr->pointeeType()->isConst());
        CHECK(outer->toString() == "int* const*");
        CHECK(*outer != *Type::getPointer(Type::getPointer(Type::getInt())));
        CHECK(*outer != *Type::getPointer(Type::getPointer(Type::getInt(true))));

        TypeChecker okChecker(table);
        auto okRes = okChecker.inferType(*makeParser("ptrToConstIntPtr = pp").parseExpression());
        REQUIRE(okRes != nullptr);
        CHECK_FALSE(okChecker.hasErrors());
        CHECK(okRes->toString() == "int* const*");

        TypeChecker badChecker(table);
        CHECK(badChecker.inferType(*makeParser("pp = ptrToConstIntPtr").parseExpression()) == nullptr);
        CHECK(badChecker.hasErrors());
        CHECK(badChecker.diagnostics()[0].message.find("incompatible types in assignment") != std::string::npos);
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

// =============================================================================
// DEF-001 REGRESSION TESTS — Null-Safe Pointer Compatibility Checking
// =============================================================================

TEST_CASE("PointerAssign: DEF-001 Group A - Malformed or unknown pointees never crash", "[semantic][type_check][pointer_assign][def001]") {
    auto intPtr = Type::getPointer(Type::getInt());
    auto voidPtr = Type::getPointer(Type::getVoid());
    auto unkConst = std::make_shared<Type>(TypeKind::Unknown, true, false);
    auto unkVol = std::make_shared<Type>(TypeKind::Unknown, false, true);
    auto unkConstVol = std::make_shared<PrimitiveType>(TypeKind::Unknown, true, true);
    auto ptrUnkConst = Type::getPointer(unkConst);
    auto ptrUnkVol = Type::getPointer(unkVol);
    auto ptrUnkConstVol = Type::getPointer(unkConstVol);

    SECTION("int* vs pointer to qualified TypeKind::Unknown safely returns false in both directions") {
        CHECK_FALSE(TypeChecker::isAssignable(*intPtr, *ptrUnkConst));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrUnkConst, *intPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*intPtr, *ptrUnkVol));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrUnkVol, *intPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*intPtr, *ptrUnkConstVol));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrUnkConstVol, *intPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*voidPtr, *ptrUnkConst));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrUnkConst, *voidPtr));
    }

    SECTION("Qualified unknown pointees on both sides safely return false") {
        CHECK_FALSE(TypeChecker::isAssignable(*ptrUnkConst, *ptrUnkConst));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrUnkVol, *ptrUnkVol));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrUnkConst, *ptrUnkConstVol));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrUnkConstVol, *ptrUnkConst));
    }

    SECTION("Malformed ArrayType with null or unknown element type safely returns false") {
        auto malformedNullArr = std::make_shared<ArrayType>(nullptr, 4);
        auto malformedUnkArr = std::make_shared<ArrayType>(unkConst, 4);
        auto validArrPtr = Type::getPointer(Type::getArray(Type::getInt(), 4));
        auto validConstArrPtr = Type::getPointer(Type::getArray(Type::getInt(true), 4));
        auto malformedNullArrPtr = Type::getPointer(malformedNullArr);
        auto malformedUnkArrPtr = Type::getPointer(malformedUnkArr);

        // Array-to-pointer decay on malformed arrays
        CHECK_FALSE(TypeChecker::isAssignable(*malformedNullArr, *intPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*malformedUnkArr, *intPtr));

        // Pointer-to-malformed-array in both source and destination positions
        CHECK_FALSE(TypeChecker::isAssignable(*malformedNullArrPtr, *validConstArrPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*validConstArrPtr, *malformedNullArrPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*malformedNullArrPtr, *validArrPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*validArrPtr, *malformedNullArrPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*malformedNullArrPtr, *malformedNullArrPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*malformedNullArrPtr, *voidPtr));

        CHECK_FALSE(TypeChecker::isAssignable(*malformedUnkArrPtr, *validConstArrPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*validConstArrPtr, *malformedUnkArrPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*malformedUnkArrPtr, *validArrPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*validArrPtr, *malformedUnkArrPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*malformedUnkArrPtr, *malformedUnkArrPtr));
    }
}

TEST_CASE("PointerAssign: DEF-001 Group B - Valid qualifier, recursive, and pointer-to-array conversions", "[semantic][type_check][pointer_assign][def001]") {
    Parser parser = makeParser(
        "{\n"
        "    int *p;\n"
        "    int *q = p;\n"
        "    const int *cp = p;\n"
        "    volatile int *vp = p;\n"
        "    const volatile int *cvp = p;\n"
        "    void *v = p;\n"
        "    int *r = v;\n"
        "}");
    auto block = parser.parseCompoundStatement();
    REQUIRE(block != nullptr);
    CHECK_FALSE(parser.hasError());

    TypeChecker checker;
    CHECK(checker.check(*block));
    CHECK_FALSE(checker.hasErrors());

    SECTION("Compatible recursive pointers and pointer-to-array types") {
        auto pp = Type::getPointer(Type::getPointer(Type::getInt()));
        auto ppTopConst = Type::getPointer(Type::getPointer(Type::getInt(), true, false));
        CHECK(TypeChecker::isAssignable(*pp, *pp));
        CHECK(TypeChecker::isAssignable(*pp, *ppTopConst));

        auto ptrArr = Type::getPointer(Type::getArray(Type::getInt(), 4));
        auto ptrConstArr = Type::getPointer(Type::getArray(Type::getInt(true), 4));
        CHECK(TypeChecker::isAssignable(*ptrArr, *ptrArr));
        CHECK(TypeChecker::isAssignable(*ptrArr, *ptrConstArr));
    }
}

TEST_CASE("PointerAssign: DEF-001 Group C - Invalid conversions remain rejected", "[semantic][type_check][pointer_assign][def001]") {
    SECTION("Incompatible pointee types and qualifier discard in declarations") {
        for (const char* badProg : {
            "{\n    float *fp;\n    int *p = fp;\n}",
            "{\n    const int *cp;\n    int *q = cp;\n}",
            "{\n    volatile int *vp;\n    int *r = vp;\n}",
            "{\n    int **pp;\n    const int **cpp = pp;\n}"
        }) {
            DYNAMIC_SECTION("Rejects: " << badProg) {
                Parser parser = makeParser(badProg);
                auto block = parser.parseCompoundStatement();
                REQUIRE(block != nullptr);
                CHECK_FALSE(parser.hasError());

                TypeChecker checker;
                CHECK_FALSE(checker.check(*block));
                CHECK(checker.hasErrors());
                CHECK(checker.diagnostics()[0].message.find("incompatible types in initialization") != std::string::npos);
            }
        }
    }

    SECTION("Incompatible nested pointer and void* qualifier discards") {
        auto pp = Type::getPointer(Type::getPointer(Type::getInt()));
        auto fpp = Type::getPointer(Type::getPointer(Type::getFloat()));
        auto pConstPtr = Type::getPointer(Type::getPointer(Type::getInt(), true, false));
        auto cp = Type::getPointer(Type::getInt(true));
        auto vp = Type::getPointer(Type::getInt(false, true));
        auto voidPtr = Type::getPointer(Type::getVoid());
        auto ptrArr = Type::getPointer(Type::getArray(Type::getInt(), 4));
        auto ptrConstArr = Type::getPointer(Type::getArray(Type::getInt(true), 4));

        CHECK_FALSE(TypeChecker::isAssignable(*pp, *fpp));
        CHECK_FALSE(TypeChecker::isAssignable(*pConstPtr, *pp));
        CHECK_FALSE(TypeChecker::isAssignable(*cp, *voidPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*vp, *voidPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrConstArr, *ptrArr));
    }
}

// =============================================================================
// DEF-006 REGRESSION TESTS — Structural Fixtures, Qualification Matrix, and Subset Checks
// =============================================================================

TEST_CASE("PointerAssign: DEF-006 Structural fixtures and pointer qualification matrix", "[semantic][type_check][pointer_assign][def006]") {
    auto tInt = Type::getInt();
    auto tConstInt = Type::getInt(true, false);
    auto tVolInt = Type::getInt(false, true);
    auto tConstVolInt = Type::getInt(true, true);

    auto intPtr = Type::getPointer(tInt);
    auto constIntPtr = Type::getPointer(tConstInt);
    auto volIntPtr = Type::getPointer(tVolInt);
    auto constVolIntPtr = Type::getPointer(tConstVolInt);

    auto intPP = Type::getPointer(intPtr);
    auto ptrToConstIntPtr = Type::getPointer(intPtr->withConst(true));
    auto constIntPP = Type::getPointer(constIntPtr);
    auto ptrToVolIntPtr = Type::getPointer(intPtr->withVolatile(true));
    auto volIntPP = Type::getPointer(volIntPtr);
    auto ptrToCVIntPtr = Type::getPointer(intPtr->withConst(true)->withVolatile(true));
    auto ptrToConstIntConstPtr = Type::getPointer(constIntPtr->withConst(true));

    SECTION("Structural verification of int* const*, int* volatile*, int**, and const int**") {
        const auto* outerConst = dynamic_cast<const PointerType*>(ptrToConstIntPtr.get());
        REQUIRE(outerConst != nullptr);
        CHECK_FALSE(outerConst->isConst());
        CHECK_FALSE(outerConst->isVolatile());
        const auto* innerConst = dynamic_cast<const PointerType*>(outerConst->pointeeType());
        REQUIRE(innerConst != nullptr);
        CHECK(innerConst->isConst());
        CHECK_FALSE(innerConst->isVolatile());
        REQUIRE(innerConst->pointeeType() != nullptr);
        CHECK(innerConst->pointeeType()->isInt());
        CHECK_FALSE(innerConst->pointeeType()->isConst());
        CHECK(outerConst->toString() == "int* const*");
        CHECK(*ptrToConstIntPtr != *intPP);
        CHECK(*ptrToConstIntPtr != *constIntPP);

        const auto* outerVol = dynamic_cast<const PointerType*>(ptrToVolIntPtr.get());
        REQUIRE(outerVol != nullptr);
        CHECK_FALSE(outerVol->isVolatile());
        const auto* innerVol = dynamic_cast<const PointerType*>(outerVol->pointeeType());
        REQUIRE(innerVol != nullptr);
        CHECK_FALSE(innerVol->isConst());
        CHECK(innerVol->isVolatile());
        REQUIRE(innerVol->pointeeType() != nullptr);
        CHECK_FALSE(innerVol->pointeeType()->isVolatile());
        CHECK(*ptrToVolIntPtr != *volIntPP);
        CHECK(*ptrToVolIntPtr != *intPP);
    }

    SECTION("Group A: Single-level const qualification matrix") {
        CHECK(TypeChecker::isAssignable(*intPtr, *intPtr));
        CHECK(TypeChecker::isAssignable(*intPtr, *constIntPtr));
        CHECK(TypeChecker::isAssignable(*constIntPtr, *constIntPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*constIntPtr, *intPtr));
    }

    SECTION("Group B: Single-level volatile and const-volatile qualification matrix") {
        CHECK(TypeChecker::isAssignable(*intPtr, *volIntPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*volIntPtr, *intPtr));
        CHECK(TypeChecker::isAssignable(*volIntPtr, *volIntPtr));
        CHECK(TypeChecker::isAssignable(*constIntPtr, *constVolIntPtr));
        CHECK(TypeChecker::isAssignable(*volIntPtr, *constVolIntPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*constVolIntPtr, *constIntPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*constVolIntPtr, *volIntPtr));
    }

    SECTION("Group C: Multi-level pointer qualification matrix") {
        CHECK(TypeChecker::isAssignable(*intPP, *intPP));
        CHECK(TypeChecker::isAssignable(*intPP, *ptrToConstIntPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrToConstIntPtr, *intPP));
        CHECK_FALSE(TypeChecker::isAssignable(*intPP, *constIntPP));
        CHECK_FALSE(TypeChecker::isAssignable(*constIntPP, *intPP));
        CHECK(TypeChecker::isAssignable(*constIntPP, *constIntPP));
        CHECK(TypeChecker::isAssignable(*intPP, *ptrToVolIntPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrToVolIntPtr, *intPP));
        CHECK_FALSE(TypeChecker::isAssignable(*intPP, *volIntPP));

        // Immediate pointee const volatile & const int** -> const int* const*
        CHECK(TypeChecker::isAssignable(*intPP, *ptrToCVIntPtr));
        CHECK(TypeChecker::isAssignable(*ptrToConstIntPtr, *ptrToCVIntPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrToCVIntPtr, *ptrToConstIntPtr));
        CHECK(TypeChecker::isAssignable(*constIntPP, *ptrToConstIntConstPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrToConstIntConstPtr, *constIntPP));
    }
}

TEST_CASE("PointerAssign: DEF-006 Volatile declarations, deferred null pointer, and compound assignment", "[semantic][type_check][pointer_assign][def006]") {
    SECTION("Group E: Parsed volatile pointer declarations distinguish pointee vs pointer qualification") {
        Parser pBlock = makeParser(
            "{\n"
            "    int x;\n"
            "    volatile int *vp = &x;\n"
            "    int *volatile pv = &x;\n"
            "    const volatile int *cvp = &x;\n"
            "}");
        auto block = pBlock.parseCompoundStatement();
        REQUIRE(block != nullptr);
        CHECK_FALSE(pBlock.hasError());
        REQUIRE(block->statementCount() == 4);

        const auto* vpDecl = dynamic_cast<const VarDecl*>(block->statements()[1].get());
        const auto* pvDecl = dynamic_cast<const VarDecl*>(block->statements()[2].get());
        const auto* cvpDecl = dynamic_cast<const VarDecl*>(block->statements()[3].get());
        REQUIRE(vpDecl != nullptr);
        REQUIRE(pvDecl != nullptr);
        REQUIRE(cvpDecl != nullptr);

        const auto* vpTy = dynamic_cast<const PointerType*>(vpDecl->type());
        const auto* pvTy = dynamic_cast<const PointerType*>(pvDecl->type());
        const auto* cvpTy = dynamic_cast<const PointerType*>(cvpDecl->type());
        REQUIRE(vpTy != nullptr);
        REQUIRE(pvTy != nullptr);
        REQUIRE(cvpTy != nullptr);

        CHECK_FALSE(vpTy->isVolatile());
        CHECK(vpTy->pointeeType()->isVolatile());
        CHECK(vpTy->toString() == "volatile int*");

        CHECK(pvTy->isVolatile());
        CHECK_FALSE(pvTy->pointeeType()->isVolatile());
        CHECK(pvTy->toString() == "int* volatile");

        CHECK_FALSE(cvpTy->isConst());
        CHECK_FALSE(cvpTy->isVolatile());
        CHECK(cvpTy->pointeeType()->isConst());
        CHECK(cvpTy->pointeeType()->isVolatile());
        CHECK(cvpTy->toString() == "const volatile int*");

        TypeChecker validChecker;
        CHECK(validChecker.check(*block));
        CHECK_FALSE(validChecker.hasErrors());

        // Address-of and dereference preserve exact qualification distinctions
        SymbolTable tbl;
        tbl.insert(Symbol::createVariable("x", Type::getInt()));
        tbl.insert(Symbol::createVariable("vx", Type::getInt(false, true)));
        tbl.insert(Symbol::createVariable("vp", vpDecl->typeShared()));
        tbl.insert(Symbol::createVariable("pv", pvDecl->typeShared()));
        tbl.insert(Symbol::createVariable("cvp", cvpDecl->typeShared()));
        tbl.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));

        TypeChecker exprTc(tbl);
        auto addrVx = exprTc.inferType(*makeParser("&vx").parseExpression());
        REQUIRE(addrVx != nullptr);
        CHECK(addrVx->toString() == "volatile int*");

        auto derefVp = exprTc.inferType(*makeParser("*vp").parseExpression());
        REQUIRE(derefVp != nullptr);
        CHECK(derefVp->toString() == "volatile int");

        auto derefPv = exprTc.inferType(*makeParser("*pv").parseExpression());
        REQUIRE(derefPv != nullptr);
        CHECK(derefPv->toString() == "int");
        CHECK_FALSE(derefPv->isVolatile());

        auto derefCvp = exprTc.inferType(*makeParser("*cvp").parseExpression());
        REQUIRE(derefCvp != nullptr);
        CHECK(derefCvp->toString() == "const volatile int");

        // Widening vp -> cvp allowed; modifying *pv allowed; reassigning pv to &x allowed (non-const pointer)
        CHECK(exprTc.inferType(*makeParser("cvp = vp").parseExpression()) != nullptr);
        CHECK(exprTc.inferType(*makeParser("*pv = 7").parseExpression()) != nullptr);
        CHECK(exprTc.inferType(*makeParser("pv = &x").parseExpression()) != nullptr);
        CHECK_FALSE(exprTc.hasErrors());

        // Discarding volatile / const qualifiers is rejected
        for (const char* badExpr : {"p = vp", "p = cvp", "vp = cvp", "*cvp = 5"}) {
            INFO("Rejects qualifier discard/write: " << badExpr);
            TypeChecker badTc(tbl);
            CHECK(badTc.inferType(*makeParser(badExpr).parseExpression()) == nullptr);
            CHECK(badTc.hasErrors());
        }
    }

    SECTION("Group G: Deferred C17 null pointer constant (0 -> pointer) subset boundary") {
        // Note: Standard C17 §6.3.2.3 permits integer constant 0 as a null pointer constant;
        // CForge currently defers null pointer constant conversions.
        SymbolTable tbl;
        tbl.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));

        TypeChecker tcAssign(tbl);
        CHECK(tcAssign.inferType(*makeParser("p = 0").parseExpression()) == nullptr);
        CHECK(tcAssign.hasErrors());
        CHECK(tcAssign.diagnostics()[0].message.find("incompatible types in assignment") != std::string::npos);

        Parser pDecl = makeParser("int *pz = 0;");
        auto decl = pDecl.parseVarDecl();
        REQUIRE(decl != nullptr);
        TypeChecker tcDecl;
        CHECK_FALSE(tcDecl.check(*decl));
        CHECK(tcDecl.hasErrors());
        CHECK(tcDecl.diagnostics()[0].message.find("incompatible types in initialization") != std::string::npos);
    }

    SECTION("Group H: Compound assignment on subscripted and dereferenced array/pointer lvalues") {
        SymbolTable tbl;
        tbl.insert(Symbol::createVariable("arr", Type::getArray(Type::getInt(), 4)));
        tbl.insert(Symbol::createVariable("carr", Type::getArray(Type::getInt(true), 4)));
        tbl.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));

        Parser p = makeParser("arr[0] += 2.5");
        auto expr = p.parseExpression();
        REQUIRE(expr != nullptr);
        CHECK_FALSE(p.hasError());
        CHECK(expr->toString().find("AssignExpr(+=,") != std::string::npos);

        TypeChecker tc(tbl);
        auto res = tc.inferType(*expr);
        REQUIRE(res != nullptr);
        CHECK_FALSE(tc.hasErrors());
        CHECK(res->isInt());

        auto resDeref = tc.inferType(*makeParser("*p += 2.5").parseExpression());
        REQUIRE(resDeref != nullptr);
        CHECK(resDeref->isInt());
        CHECK_FALSE(tc.hasErrors());

        TypeChecker badConst(tbl);
        CHECK(badConst.inferType(*makeParser("carr[0] += 1").parseExpression()) == nullptr);
        CHECK(badConst.hasErrors());
        CHECK(badConst.diagnostics()[0].message.find("const-qualified") != std::string::npos);

        TypeChecker badRvalue(tbl);
        CHECK(badRvalue.inferType(*makeParser("(arr[0] + 1) += 1").parseExpression()) == nullptr);
        CHECK(badRvalue.hasErrors());
        CHECK(badRvalue.diagnostics()[0].message.find("expression is not assignable") != std::string::npos);
    }
}

// =============================================================================
// DEF-007 REGRESSION TESTS — Invalid ArrayType Semantic Validation Enforcement
// =============================================================================

TEST_CASE("PointerAssign: DEF-007 Invalid ArrayType semantic validation and decay rejection", "[semantic][type_check][pointer_assign][array][pointer][conversions][def007]") {
    const std::size_t maxSize = std::numeric_limits<std::size_t>::max();
    const std::size_t intSize = Type::getInt()->size();
    REQUIRE(intSize > 1);
    const std::size_t maxValidIntCount = maxSize / intSize;
    REQUIRE(maxValidIntCount < maxSize);
    const std::size_t overflowingIntCount = maxValidIntCount + 1;

    auto tInt = Type::getInt();
    auto tVoid = Type::getVoid();
    auto tUnknown = std::make_shared<Type>(TypeKind::Unknown);

    auto intPtr = Type::getPointer(tInt);
    auto constIntPtr = Type::getPointer(Type::getInt(true));
    auto volIntPtr = Type::getPointer(Type::getInt(false, true));
    auto voidPtr = Type::getPointer(tVoid);
    auto constVoidPtr = Type::getPointer(Type::getVoid(true));
    auto unknownPtr = Type::getPointer(tUnknown);
    auto validIntArr = Type::getArray(tInt, 4);
    auto ptrToValidIntArr = Type::getPointer(validIntArr);

    auto zeroArr = std::make_shared<ArrayType>(tInt, 0);
    auto zeroArrClone = std::make_shared<ArrayType>(tInt, 0);
    auto nullArr = std::make_shared<ArrayType>(nullptr, 4);
    auto voidArr = std::make_shared<ArrayType>(tVoid, 4);
    auto unknownArr = std::make_shared<ArrayType>(tUnknown, 4);
    auto overArr = std::make_shared<ArrayType>(tInt, overflowingIntCount);
    auto overArrClone = std::make_shared<ArrayType>(tInt, overflowingIntCount);
    auto nestedOverArr = std::make_shared<ArrayType>(overArr, 2);
    auto nestedZeroArr = std::make_shared<ArrayType>(zeroArr, 3);
    auto nestedVoidArr = std::make_shared<ArrayType>(voidArr, 2);
    auto arrOfPtrToZero = std::make_shared<ArrayType>(Type::getPointer(zeroArr), 4);

    SECTION("Group A: Invalid array decay is rejected across assignment, binary arithmetic, subscript, call, and return") {
        const std::vector<std::shared_ptr<ArrayType>> invalidArrays = {
            zeroArr, nullArr, voidArr, unknownArr, overArr,
            nestedOverArr, nestedZeroArr, nestedVoidArr, arrOfPtrToZero
        };

        for (const auto& badArr : invalidArrays) {
            INFO("Invalid array: " << badArr->toString());
            if (badArr != arrOfPtrToZero) {
                CHECK_FALSE(badArr->hasValidSize());
                std::size_t bytes = 999;
                CHECK_FALSE(badArr->trySizeInBytes(bytes));
                CHECK(bytes == 0);
            } else {
                CHECK(badArr->hasValidSize());
            }

            CHECK_FALSE(TypeChecker::isAssignable(*badArr, *intPtr));
            CHECK_FALSE(TypeChecker::isAssignable(*badArr, *constIntPtr));
            CHECK_FALSE(TypeChecker::isAssignable(*badArr, *voidPtr));
            CHECK_FALSE(TypeChecker::isAssignable(*badArr, *constVoidPtr));
            CHECK_FALSE(TypeChecker::isAssignable(*badArr, *unknownPtr));
            if (badArr->elementTypeShared()) {
                auto elemPtr = Type::getPointer(badArr->elementTypeShared());
                CHECK_FALSE(TypeChecker::isAssignable(*badArr, *elemPtr));
            }

            SymbolTable tbl;
            tbl.insert(Symbol::createVariable("bad", badArr));
            tbl.insert(Symbol::createFunction("takeIntPtr", tVoid, {intPtr}, false, ParameterListKind::Typed));
            tbl.insert(Symbol::createFunction("takeVoidPtr", tVoid, {voidPtr}, false, ParameterListKind::Typed));

            TypeChecker tcAdd(tbl);
            CHECK(tcAdd.inferType(*makeParser("bad + 1").parseExpression()) == nullptr);

            TypeChecker tcIdx(tbl);
            CHECK(tcIdx.inferType(*makeParser("bad[0]").parseExpression()) == nullptr);
            CHECK(tcIdx.hasErrors());

            CallChecker ccInt(tbl);
            CHECK_FALSE(ccInt.check(*makeParser("takeIntPtr(bad)").parseExpression()));
            CHECK(ccInt.hasErrors());

            CallChecker ccVoid(tbl);
            CHECK_FALSE(ccVoid.check(*makeParser("takeVoidPtr(bad)").parseExpression()));
            CHECK(ccVoid.hasErrors());

            auto retStmt = makeParser("return bad;").parseReturnStatement();
            REQUIRE(retStmt != nullptr);
            ReturnChecker rcInt(tbl);
            CHECK_FALSE(rcInt.checkReturn(*retStmt, *intPtr, "f"));
            CHECK(rcInt.hasErrors());

            ReturnChecker rcVoid(tbl);
            CHECK_FALSE(rcVoid.checkReturn(*retStmt, *voidPtr, "g"));
            CHECK(rcVoid.hasErrors());
        }
    }

    SECTION("Group B: Invalid pointers to arrays are rejected in self, cross, void*, and nested contexts") {
        const std::vector<std::shared_ptr<ArrayType>> invalidPointees = {
            zeroArr, nullArr, voidArr, unknownArr, overArr,
            nestedOverArr, nestedZeroArr, nestedVoidArr, arrOfPtrToZero
        };

        for (const auto& badArr : invalidPointees) {
            INFO("Pointer to invalid array: " << badArr->toString());
            auto pBad = Type::getPointer(badArr);
            auto pConstBad = Type::getPointer(badArr, true, false);
            auto pDeepBad = Type::getPointer(pBad);
            auto pTripleBad = Type::getPointer(pDeepBad);

            // Self-comparison must fail rather than short-circuiting on equals()
            CHECK_FALSE(TypeChecker::isAssignable(*pBad, *pBad));
            CHECK_FALSE(TypeChecker::isAssignable(*pBad, *pConstBad));
            CHECK_FALSE(TypeChecker::isAssignable(*pConstBad, *pBad));

            // Valid <-> invalid pointer-to-array in both directions
            CHECK_FALSE(TypeChecker::isAssignable(*pBad, *ptrToValidIntArr));
            CHECK_FALSE(TypeChecker::isAssignable(*ptrToValidIntArr, *pBad));

            // void* <-> invalid pointer-to-array in both directions
            CHECK_FALSE(TypeChecker::isAssignable(*pBad, *voidPtr));
            CHECK_FALSE(TypeChecker::isAssignable(*voidPtr, *pBad));
            CHECK_FALSE(TypeChecker::isAssignable(*pBad, *constVoidPtr));
            CHECK_FALSE(TypeChecker::isAssignable(*constVoidPtr, *pBad));

            // Deeper pointer nesting levels
            CHECK_FALSE(TypeChecker::isAssignable(*pDeepBad, *pDeepBad));
            CHECK_FALSE(TypeChecker::isAssignable(*pTripleBad, *pTripleBad));
            CHECK_FALSE(TypeChecker::isAssignable(*pDeepBad, *voidPtr));
            CHECK_FALSE(TypeChecker::isAssignable(*voidPtr, *pDeepBad));
        }

        // Two separately constructed but structurally equal invalid array types
        auto pZero1 = Type::getPointer(zeroArr);
        auto pZero2 = Type::getPointer(zeroArrClone);
        CHECK(*zeroArr == *zeroArrClone);
        CHECK_FALSE(TypeChecker::isAssignable(*pZero1, *pZero2));
        CHECK_FALSE(TypeChecker::isAssignable(*pZero2, *pZero1));

        auto pOver1 = Type::getPointer(overArr);
        auto pOver2 = Type::getPointer(overArrClone);
        CHECK(*overArr == *overArrClone);
        CHECK_FALSE(TypeChecker::isAssignable(*pOver1, *pOver2));
        CHECK_FALSE(TypeChecker::isAssignable(*pOver2, *pOver1));
    }

    SECTION("Group C: Valid array decay and qualifier rules remain preserved") {
        auto arrInt5 = Type::getArray(tInt, 5);
        auto arrConstInt5 = Type::getArray(Type::getInt(true), 5);
        auto arrVolInt5 = Type::getArray(Type::getInt(false, true), 5);
        auto mat3x4 = Type::getArray(Type::getArray(tInt, 4), 3);
        auto constMat3x4 = Type::getArray(Type::getArray(Type::getInt(true), 4), 3);
        auto ptrToInt4 = Type::getPointer(Type::getArray(tInt, 4));
        auto ptrToConstInt4 = Type::getPointer(Type::getArray(Type::getInt(true), 4));

        CHECK(TypeChecker::isAssignable(*arrInt5, *intPtr));
        CHECK(TypeChecker::isAssignable(*arrInt5, *constIntPtr));
        CHECK(TypeChecker::isAssignable(*arrInt5, *volIntPtr));
        CHECK(TypeChecker::isAssignable(*arrInt5, *voidPtr));
        CHECK(TypeChecker::isAssignable(*arrConstInt5, *constIntPtr));
        CHECK(TypeChecker::isAssignable(*arrVolInt5, *volIntPtr));
        CHECK(TypeChecker::isAssignable(*mat3x4, *ptrToInt4));
        CHECK(TypeChecker::isAssignable(*mat3x4, *ptrToConstInt4));
        CHECK(TypeChecker::isAssignable(*constMat3x4, *ptrToConstInt4));
        CHECK(TypeChecker::isAssignable(*mat3x4, *voidPtr));

        // Invalid qualifier discard or dimension mismatch still rejected
        CHECK_FALSE(TypeChecker::isAssignable(*arrConstInt5, *intPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*arrConstInt5, *voidPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*arrVolInt5, *intPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*arrVolInt5, *voidPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*constMat3x4, *ptrToInt4));
        CHECK_FALSE(TypeChecker::isAssignable(*mat3x4, *intPtr));

        // Expression-level decay in binary arithmetic continues to yield pointer types
        SymbolTable tbl;
        tbl.insert(Symbol::createVariable("arr", arrInt5));
        tbl.insert(Symbol::createVariable("matrix", mat3x4));
        TypeChecker tc(tbl);
        auto addArr = tc.inferType(*makeParser("arr + 1").parseExpression());
        REQUIRE(addArr != nullptr);
        CHECK(addArr->toString() == "int*");
        auto addMat = tc.inferType(*makeParser("matrix + 1").parseExpression());
        REQUIRE(addMat != nullptr);
        CHECK(addMat->toString() == "int[4]*");
        CHECK_FALSE(tc.hasErrors());
    }

    SECTION("Group D: Valid pointer-to-array compatibility rules remain preserved") {
        auto pInt4 = Type::getPointer(Type::getArray(tInt, 4));
        auto pInt5 = Type::getPointer(Type::getArray(tInt, 5));
        auto pFloat4 = Type::getPointer(Type::getArray(Type::getFloat(), 4));
        auto pConstInt4 = Type::getPointer(Type::getArray(Type::getInt(true), 4));
        auto pVolInt4 = Type::getPointer(Type::getArray(Type::getInt(false, true), 4));
        auto pCVInt4 = Type::getPointer(Type::getArray(Type::getInt(true, true), 4));

        auto mat3x4 = Type::getArray(Type::getArray(tInt, 4), 3);
        auto matConst3x4 = Type::getArray(Type::getArray(Type::getInt(true), 4), 3);
        auto mat3x5 = Type::getArray(Type::getArray(tInt, 5), 3);
        auto pMat3x4 = Type::getPointer(mat3x4);
        auto pMatConst3x4 = Type::getPointer(matConst3x4);
        auto pMat3x5 = Type::getPointer(mat3x5);

        CHECK(TypeChecker::isAssignable(*pInt4, *pInt4));
        CHECK_FALSE(TypeChecker::isAssignable(*pInt4, *pInt5));
        CHECK_FALSE(TypeChecker::isAssignable(*pInt4, *pFloat4));

        // Qualified element types
        CHECK(TypeChecker::isAssignable(*pInt4, *pConstInt4));
        CHECK_FALSE(TypeChecker::isAssignable(*pConstInt4, *pInt4));
        CHECK(TypeChecker::isAssignable(*pInt4, *pVolInt4));
        CHECK_FALSE(TypeChecker::isAssignable(*pVolInt4, *pInt4));
        CHECK(TypeChecker::isAssignable(*pConstInt4, *pCVInt4));
        CHECK(TypeChecker::isAssignable(*pVolInt4, *pCVInt4));
        CHECK_FALSE(TypeChecker::isAssignable(*pCVInt4, *pConstInt4));

        // Multidimensional array pointees
        CHECK(TypeChecker::isAssignable(*pMat3x4, *pMat3x4));
        CHECK(TypeChecker::isAssignable(*pMat3x4, *pMatConst3x4));
        CHECK_FALSE(TypeChecker::isAssignable(*pMatConst3x4, *pMat3x4));
        CHECK_FALSE(TypeChecker::isAssignable(*pMat3x4, *pMat3x5));

        // Valid pointer-to-array <-> void* conversions
        CHECK(TypeChecker::isAssignable(*pInt4, *voidPtr));
        CHECK(TypeChecker::isAssignable(*voidPtr, *pInt4));
        CHECK(TypeChecker::isAssignable(*pInt4, *constVoidPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*pConstInt4, *voidPtr));
        CHECK(TypeChecker::isAssignable(*pConstInt4, *constVoidPtr));
        CHECK(TypeChecker::isAssignable(*constVoidPtr, *pConstInt4));
        CHECK_FALSE(TypeChecker::isAssignable(*constVoidPtr, *pInt4));
        CHECK(TypeChecker::isAssignable(*pMat3x4, *voidPtr));
        CHECK(TypeChecker::isAssignable(*voidPtr, *pMat3x4));
    }

    SECTION("Group E: DEF-001 malformed types and DEF-004 checked factory behavior remain intact") {
        auto ptrUnknown = Type::getPointer(tUnknown);
        auto constUnknownPtr = Type::getPointer(std::make_shared<Type>(TypeKind::Unknown, true, false));
        auto ptrUnknownPtr = Type::getPointer(ptrUnknown);
        auto ptrNull = Type::getPointer(nullptr);

        CHECK_FALSE(TypeChecker::isAssignable(*intPtr, *constUnknownPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrUnknown, *voidPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrUnknownPtr, *ptrUnknownPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrNull, *ptrNull));
        CHECK_FALSE(TypeChecker::isAssignable(*nullArr, *nullArr));

        CHECK(Type::getArray(tInt, 0) == nullptr);
        CHECK(Type::getArray(tVoid, 4) == nullptr);
        CHECK(Type::getArray(tUnknown, 4) == nullptr);
        CHECK(Type::getArray(tInt, overflowingIntCount) == nullptr);
        CHECK(Type::getArray(overArr, 2) == nullptr);
        CHECK(Type::getArray(tInt, 4) != nullptr);
    }

    SECTION("Group F: Valid representable boundary arrays succeed while just-over-boundary arrays are rejected") {
        // 1. Largest valid char array: SIZE_MAX bytes
        auto maxCharArr = Type::getArray(Type::getChar(), maxSize);
        REQUIRE(maxCharArr != nullptr);
        CHECK(maxCharArr->hasValidSize());
        std::size_t charBytes = 0;
        CHECK(maxCharArr->trySizeInBytes(charBytes));
        CHECK(charBytes == maxSize);
        auto charPtr = Type::getPointer(Type::getChar());
        auto pMaxChar = Type::getPointer(maxCharArr);
        CHECK(TypeChecker::isAssignable(*maxCharArr, *charPtr));
        CHECK(TypeChecker::isAssignable(*pMaxChar, *pMaxChar));
        CHECK(TypeChecker::isAssignable(*pMaxChar, *voidPtr));

        // 2. Largest valid int array: (SIZE_MAX / sizeof(int)) elements
        auto maxIntArr = Type::getArray(tInt, maxValidIntCount);
        REQUIRE(maxIntArr != nullptr);
        CHECK(maxIntArr->hasValidSize());
        std::size_t intBytes = 0;
        CHECK(maxIntArr->trySizeInBytes(intBytes));
        CHECK(intBytes == maxValidIntCount * intSize);
        auto pMaxInt = Type::getPointer(maxIntArr);
        CHECK(TypeChecker::isAssignable(*maxIntArr, *intPtr));
        CHECK(TypeChecker::isAssignable(*maxIntArr, *constIntPtr));
        CHECK(TypeChecker::isAssignable(*maxIntArr, *voidPtr));
        CHECK(TypeChecker::isAssignable(*pMaxInt, *pMaxInt));
        CHECK(TypeChecker::isAssignable(*pMaxInt, *voidPtr));

        // 3. Valid nested array near representable limit: int[N][2]
        auto innerInt2 = Type::getArray(tInt, 2);
        REQUIRE(innerInt2 != nullptr);
        const std::size_t inner2Bytes = innerInt2->sizeInBytes();
        REQUIRE(inner2Bytes == 2 * intSize);
        const std::size_t maxOuterCount = maxSize / inner2Bytes;
        REQUIRE(maxOuterCount < maxSize);
        auto maxNestedArr = Type::getArray(innerInt2, maxOuterCount);
        REQUIRE(maxNestedArr != nullptr);
        CHECK(maxNestedArr->hasValidSize());
        CHECK(maxNestedArr->sizeInBytes() == maxOuterCount * inner2Bytes);
        auto pInnerInt2 = Type::getPointer(innerInt2);
        auto pMaxNested = Type::getPointer(maxNestedArr);
        CHECK(TypeChecker::isAssignable(*maxNestedArr, *pInnerInt2));
        CHECK(TypeChecker::isAssignable(*pMaxNested, *pMaxNested));
        CHECK(TypeChecker::isAssignable(*pMaxNested, *voidPtr));

        // 4. Just beyond representable boundary: direct construction rejected semantically
        auto overIntArr = std::make_shared<ArrayType>(tInt, maxValidIntCount + 1);
        CHECK_FALSE(overIntArr->hasValidSize());
        CHECK_FALSE(TypeChecker::isAssignable(*overIntArr, *intPtr));
        CHECK_FALSE(TypeChecker::isAssignable(*Type::getPointer(overIntArr), *voidPtr));

        auto overNestedArr = std::make_shared<ArrayType>(innerInt2, maxOuterCount + 1);
        CHECK_FALSE(overNestedArr->hasValidSize());
        CHECK(Type::getArray(innerInt2, maxOuterCount + 1) == nullptr);
        CHECK_FALSE(TypeChecker::isAssignable(*overNestedArr, *pInnerInt2));
        CHECK_FALSE(TypeChecker::isAssignable(*Type::getPointer(overNestedArr), *voidPtr));
    }
}
