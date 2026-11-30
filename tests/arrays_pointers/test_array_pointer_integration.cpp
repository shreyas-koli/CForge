#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/compound_stmt.h"
#include "ast/index_expr.h"
#include "ast/var_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/checks/call_check.h"
#include "semantic/checks/return_check.h"
#include "semantic/checks/undeclared.h"
#include "semantic/symbol_table.h"
#include "semantic/type_checker.h"
#include "types/conversions.h"
#include "types/type.h"

#include <memory>
#include <string>

static Parser makeParser(const std::string& src) {
    Lexer lexer(src);
    return Parser(lexer.tokenize());
}

// Helper to type-check each statement of a block into checker's current scope
// so subsequent inferType() calls can reference declared variables.
static void checkBlockItemsIntoScope(const CompoundStmt& block, TypeChecker& checker) {
    for (const auto& stmt : block.statements()) {
        REQUIRE(stmt != nullptr);
        CHECK(checker.check(*stmt));
    }
}

// =============================================================================
// DAY 63 INTEGRATION TEST SUITE — Array + Pointer Integration (Phase 7)
// =============================================================================

// -----------------------------------------------------------------------------
// Test Group A: Array-to-pointer decay
// -----------------------------------------------------------------------------
TEST_CASE("ArrayPointerIntegration: Group A - Array-to-pointer decay", "[arrays_pointers][decay]") {
    SECTION("Initialization: int arr[5]; int *p = arr;") {
        Parser parser = makeParser(
            "{\n"
            "    int arr[5];\n"
            "    int *p = arr;\n"
            "}");
        auto block = parser.parseCompoundStatement();
        REQUIRE(block != nullptr);
        CHECK_FALSE(parser.hasError());

        // Scoped block check succeeds
        {
            TypeChecker blockChecker;
            CHECK(blockChecker.check(*block));
            CHECK_FALSE(blockChecker.hasErrors());
        }

        // Top-level item check preserves symbols for inspection
        TypeChecker checker;
        checkBlockItemsIntoScope(*block, checker);
        CHECK_FALSE(checker.hasErrors());

        // Array variable retains its declared ArrayType in the symbol table
        const Symbol* arrSym = checker.symbolTable().lookup("arr");
        REQUIRE(arrSym != nullptr);
        REQUIRE(arrSym->type() != nullptr);
        CHECK(arrSym->type()->isArray());
        CHECK_FALSE(arrSym->type()->isPointer());
        CHECK(arrSym->type()->toString() == "int[5]");

        // Pointer variable has PointerType int*
        const Symbol* ptrSym = checker.symbolTable().lookup("p");
        REQUIRE(ptrSym != nullptr);
        REQUIRE(ptrSym->type() != nullptr);
        CHECK(ptrSym->type()->isPointer());
        CHECK(ptrSym->type()->toString() == "int*");
    }

    SECTION("Assignment: int arr[5]; int *p; p = arr;") {
        SymbolTable table;
        table.insert(Symbol::createVariable("arr", Type::getArray(Type::getInt(), 5)));
        table.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));

        TypeChecker checker(table);
        auto expr = makeParser("p = arr").parseExpression();
        REQUIRE(expr != nullptr);

        auto res = checker.inferType(*expr);
        REQUIRE(res != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(res->isPointer());
        CHECK(res->toString() == "int*");
    }

    SECTION("Decay is contextual: conversions.cpp does not classify array->pointer unconditionally, and &arr yields pointer to array") {
        auto arrType = Type::getArray(Type::getInt(), 5);
        auto intPtrType = Type::getPointer(Type::getInt());
        CHECK(getConversionKind(*arrType, *intPtrType) == ConversionKind::Invalid);
        CHECK(TypeChecker::isAssignable(*arrType, *intPtrType));

        SymbolTable table;
        table.insert(Symbol::createVariable("arr", arrType));
        TypeChecker checker(table);

        // &arr preserves ArrayType under address-of -> int[5]*
        auto addrArr = checker.inferType(*makeParser("&arr").parseExpression());
        REQUIRE(addrArr != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(addrArr->isPointer());
        auto* ptrToArr = dynamic_cast<const PointerType*>(addrArr.get());
        REQUIRE(ptrToArr != nullptr);
        REQUIRE(ptrToArr->pointeeType() != nullptr);
        CHECK(ptrToArr->pointeeType()->isArray());
        CHECK(ptrToArr->pointeeType()->toString() == "int[5]");

        // &arr[0] yields int*
        auto addrElem = checker.inferType(*makeParser("&arr[0]").parseExpression());
        REQUIRE(addrElem != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(addrElem->isPointer());
        CHECK(addrElem->toString() == "int*");
    }
}

// -----------------------------------------------------------------------------
// Test Group B: Indexing and dereferencing
// -----------------------------------------------------------------------------
TEST_CASE("ArrayPointerIntegration: Group B - Indexing and dereferencing", "[arrays_pointers][indexing][dereference]") {
    Parser parser = makeParser(
        "{\n"
        "    int arr[5];\n"
        "    int *p = arr;\n"
        "    int a = arr[0];\n"
        "    int b = p[0];\n"
        "    int c = *p;\n"
        "    int d = *(p + 1);\n"
        "}");
    auto block = parser.parseCompoundStatement();
    REQUIRE(block != nullptr);
    CHECK_FALSE(parser.hasError());

    {
        TypeChecker blockChecker;
        CHECK(blockChecker.check(*block));
        CHECK_FALSE(blockChecker.hasErrors());
    }

    TypeChecker checker;
    checkBlockItemsIntoScope(*block, checker);
    CHECK_FALSE(checker.hasErrors());

    SECTION("Direct expression type inference: arr[0], p[0], *p, *(p + 1), *(arr + 1)") {
        for (const char* exprStr : {"arr[0]", "p[0]", "*p", "*(p + 1)", "*(arr + 1)", "0[arr]"}) {
            DYNAMIC_SECTION("Expression: " << exprStr) {
                auto expr = makeParser(exprStr).parseExpression();
                REQUIRE(expr != nullptr);
                auto ty = checker.inferType(*expr);
                REQUIRE(ty != nullptr);
                CHECK_FALSE(checker.hasErrors());
                CHECK(ty->isInt());
                CHECK(ty->toString() == "int");
            }
        }
    }

    SECTION("Indexed expressions are valid assignment lvalues") {
        auto r1 = checker.inferType(*makeParser("arr[0] = 10").parseExpression());
        REQUIRE(r1 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r1->isInt());

        auto r2 = checker.inferType(*makeParser("p[2] = 20").parseExpression());
        REQUIRE(r2 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r2->isInt());

        auto r3 = checker.inferType(*makeParser("*(p + 1) = 30").parseExpression());
        REQUIRE(r3 != nullptr);
        CHECK_FALSE(checker.hasErrors());
        CHECK(r3->isInt());
    }
}

// -----------------------------------------------------------------------------
// Test Group C: Pointer arithmetic and arrays
// -----------------------------------------------------------------------------
TEST_CASE("ArrayPointerIntegration: Group C - Pointer arithmetic and arrays", "[arrays_pointers][pointer_arith]") {
    Parser parser = makeParser(
        "{\n"
        "    int arr[5];\n"
        "    int i = 2;\n"
        "    int *p = arr;\n"
        "    int *pNext = p + 1;\n"
        "    int *aNext = arr + 1;\n"
        "    int *aComm = 1 + arr;\n"
        "    int *aBack = arr - 1;\n"
        "}");
    auto block = parser.parseCompoundStatement();
    REQUIRE(block != nullptr);
    CHECK_FALSE(parser.hasError());

    {
        TypeChecker blockChecker;
        CHECK(blockChecker.check(*block));
        CHECK_FALSE(blockChecker.hasErrors());
    }

    TypeChecker checker;
    checkBlockItemsIntoScope(*block, checker);
    CHECK_FALSE(checker.hasErrors());

    SECTION("p + 1, arr + 1, 1 + arr, arr + i, arr - 1 infer int*") {
        for (const char* exprStr : {"p + 1", "arr + 1", "1 + arr", "arr + i", "arr - 1"}) {
            DYNAMIC_SECTION("Expression: " << exprStr) {
                auto expr = makeParser(exprStr).parseExpression();
                REQUIRE(expr != nullptr);
                auto ty = checker.inferType(*expr);
                REQUIRE(ty != nullptr);
                CHECK_FALSE(checker.hasErrors());
                CHECK(ty->isPointer());
                CHECK(ty->toString() == "int*");
            }
        }
    }

    SECTION("UndeclaredChecker cleanly validates combined array + pointer program") {
        auto diags = checkUndeclared(*block);
        CHECK(diags.empty());
    }
}

// -----------------------------------------------------------------------------
// Test Group D: Character arrays and strings
// -----------------------------------------------------------------------------
TEST_CASE("ArrayPointerIntegration: Group D - Character arrays and strings", "[arrays_pointers][string_array]") {
    Parser parser = makeParser(
        "{\n"
        "    char name[] = \"Hello\";\n"
        "    char *p = name;\n"
        "    char first = name[0];\n"
        "    char viaPtr = p[0];\n"
        "    char second = *(name + 1);\n"
        "    char *tail = name + 1;\n"
        "}");
    auto block = parser.parseCompoundStatement();
    REQUIRE(block != nullptr);
    CHECK_FALSE(parser.hasError());

    {
        TypeChecker blockChecker;
        CHECK(blockChecker.check(*block));
        CHECK_FALSE(blockChecker.hasErrors());
    }

    TypeChecker checker;
    checkBlockItemsIntoScope(*block, checker);
    CHECK_FALSE(checker.hasErrors());

    // Declared array keeps char[6] type
    const Symbol* nameSym = checker.symbolTable().lookup("name");
    REQUIRE(nameSym != nullptr);
    REQUIRE(nameSym->type() != nullptr);
    CHECK(nameSym->type()->isArray());
    CHECK(nameSym->type()->toString() == "char[6]");

    // Decayed pointer has char* type
    const Symbol* ptrSym = checker.symbolTable().lookup("p");
    REQUIRE(ptrSym != nullptr);
    REQUIRE(ptrSym->type() != nullptr);
    CHECK(ptrSym->type()->isPointer());
    CHECK(ptrSym->type()->toString() == "char*");

    SECTION("String char array expressions infer exact types") {
        auto tIdxName = checker.inferType(*makeParser("name[0]").parseExpression());
        REQUIRE(tIdxName != nullptr);
        CHECK(tIdxName->isChar());

        auto tIdxPtr = checker.inferType(*makeParser("p[0]").parseExpression());
        REQUIRE(tIdxPtr != nullptr);
        CHECK(tIdxPtr->isChar());

        auto tDerefAdd = checker.inferType(*makeParser("*(name + 1)").parseExpression());
        REQUIRE(tDerefAdd != nullptr);
        CHECK(tDerefAdd->isChar());

        auto tAdd = checker.inferType(*makeParser("name + 1").parseExpression());
        REQUIRE(tAdd != nullptr);
        CHECK(tAdd->toString() == "char*");

        CHECK_FALSE(checker.hasErrors());
    }

    SECTION("const char[] decays to const char* and rejects non-const char*") {
        Parser pValid = makeParser(
            "{\n"
            "    const char msg[] = \"Hi!\";\n"
            "    const char *cp = msg;\n"
            "    char ch = msg[0];\n"
            "}");
        auto validBlock = pValid.parseCompoundStatement();
        REQUIRE(validBlock != nullptr);
        TypeChecker cValid;
        CHECK(cValid.check(*validBlock));
        CHECK_FALSE(cValid.hasErrors());

        Parser pInvalid = makeParser(
            "{\n"
            "    const char msg[] = \"Hi!\";\n"
            "    char *bad = msg;\n"
            "}");
        auto invalidBlock = pInvalid.parseCompoundStatement();
        REQUIRE(invalidBlock != nullptr);
        TypeChecker cInvalid;
        CHECK_FALSE(cInvalid.check(*invalidBlock));
        CHECK(cInvalid.hasErrors());
        CHECK(cInvalid.diagnostics()[0].message.find("incompatible types in initialization") != std::string::npos);
    }
}

// -----------------------------------------------------------------------------
// Test Group E: Multidimensional arrays
// -----------------------------------------------------------------------------
TEST_CASE("ArrayPointerIntegration: Group E - Multidimensional arrays", "[arrays_pointers][multidim]") {
    Parser parser = makeParser(
        "{\n"
        "    int matrix[3][4];\n"
        "    int *row = matrix[0];\n"
        "    int cell = matrix[0][1];\n"
        "    int viaRow = row[1];\n"
        "    int viaPtr = *(row + 1);\n"
        "    int viaRowAdd = *(matrix[0] + 1);\n"
        "}");
    auto block = parser.parseCompoundStatement();
    REQUIRE(block != nullptr);
    CHECK_FALSE(parser.hasError());

    {
        TypeChecker blockChecker;
        CHECK(blockChecker.check(*block));
        CHECK_FALSE(blockChecker.hasErrors());
    }

    TypeChecker checker;
    checkBlockItemsIntoScope(*block, checker);
    CHECK_FALSE(checker.hasErrors());

    SECTION("Nested array and decayed types match C rules") {
        // matrix -> int[3][4]
        auto tMatrix = checker.inferType(*makeParser("matrix").parseExpression());
        REQUIRE(tMatrix != nullptr);
        CHECK(tMatrix->isArray());
        CHECK(tMatrix->toString() == "int[3][4]");

        // matrix[0] -> int[4] (inner array, NOT flattened to int*)
        auto tRowExpr = checker.inferType(*makeParser("matrix[0]").parseExpression());
        REQUIRE(tRowExpr != nullptr);
        CHECK(tRowExpr->isArray());
        CHECK(tRowExpr->toString() == "int[4]");

        // matrix + 1 decays outer dimension to pointer-to-inner-array: int[4]*
        auto tMatrixPlus = checker.inferType(*makeParser("matrix + 1").parseExpression());
        REQUIRE(tMatrixPlus != nullptr);
        CHECK(tMatrixPlus->isPointer());
        auto* ptrToRow = dynamic_cast<const PointerType*>(tMatrixPlus.get());
        REQUIRE(ptrToRow != nullptr);
        REQUIRE(ptrToRow->pointeeType() != nullptr);
        CHECK(ptrToRow->pointeeType()->isArray());
        CHECK(ptrToRow->pointeeType()->toString() == "int[4]");

        // *(matrix + 1) -> int[4], which can be indexed
        auto tSubDeref = checker.inferType(*makeParser("(*(matrix + 1))[2]").parseExpression());
        REQUIRE(tSubDeref != nullptr);
        CHECK(tSubDeref->isInt());

        // matrix[0][1], row[1], *(row + 1) -> int
        for (const char* exprStr : {"matrix[0][1]", "row[1]", "*(row + 1)"}) {
            auto ty = checker.inferType(*makeParser(exprStr).parseExpression());
            REQUIRE(ty != nullptr);
            CHECK(ty->isInt());
        }
        CHECK_FALSE(checker.hasErrors());
    }

    SECTION("Multidimensional array element assignment and const safety") {
        auto rOk = checker.inferType(*makeParser("matrix[0][1] = 99").parseExpression());
        REQUIRE(rOk != nullptr);
        CHECK(rOk->isInt());
        CHECK_FALSE(checker.hasErrors());

        Parser pConst = makeParser(
            "{\n"
            "    const int cm[3][4];\n"
            "    const int *crow = cm[0];\n"
            "    int val = cm[0][1];\n"
            "}");
        auto constBlock = pConst.parseCompoundStatement();
        REQUIRE(constBlock != nullptr);
        TypeChecker cConst;
        CHECK(cConst.check(*constBlock));
        CHECK_FALSE(cConst.hasErrors());
    }
}

// -----------------------------------------------------------------------------
// Test Group F: Const-qualified arrays
// -----------------------------------------------------------------------------
TEST_CASE("ArrayPointerIntegration: Group F - Const-qualified arrays", "[arrays_pointers][const]") {
    SECTION("const int arr[5]; const int *p = arr; preserves pointee const") {
        Parser parser = makeParser(
            "{\n"
            "    const int arr[5];\n"
            "    const int *p = arr;\n"
            "    int first = arr[0];\n"
            "    int second = *(p + 1);\n"
            "}");
        auto block = parser.parseCompoundStatement();
        REQUIRE(block != nullptr);
        CHECK_FALSE(parser.hasError());

        {
            TypeChecker blockChecker;
            CHECK(blockChecker.check(*block));
            CHECK_FALSE(blockChecker.hasErrors());
        }

        TypeChecker checker;
        checkBlockItemsIntoScope(*block, checker);
        CHECK_FALSE(checker.hasErrors());

        auto tIdx = checker.inferType(*makeParser("arr[0]").parseExpression());
        REQUIRE(tIdx != nullptr);
        CHECK(tIdx->isInt());
        CHECK(tIdx->isConst());

        auto tArith = checker.inferType(*makeParser("arr + 1").parseExpression());
        REQUIRE(tArith != nullptr);
        CHECK(tArith->toString() == "const int*");
        auto* ptr = dynamic_cast<const PointerType*>(tArith.get());
        REQUIRE(ptr != nullptr);
        CHECK_FALSE(ptr->isConst());
        REQUIRE(ptr->pointeeType() != nullptr);
        CHECK(ptr->pointeeType()->isConst());
    }

    SECTION("Non-const array can initialize const pointer: int arr[5]; const int *p = arr;") {
        Parser parser = makeParser(
            "{\n"
            "    int arr[5];\n"
            "    const int *p = arr;\n"
            "}");
        auto block = parser.parseCompoundStatement();
        REQUIRE(block != nullptr);

        TypeChecker checker;
        CHECK(checker.check(*block));
        CHECK_FALSE(checker.hasErrors());
    }

    SECTION("Assigning through const-decayed pointer or subscript is rejected") {
        SymbolTable table;
        table.insert(Symbol::createVariable("carr", Type::getArray(Type::getInt(true), 5)));
        table.insert(Symbol::createVariable("cp", Type::getPointer(Type::getInt(true))));

        TypeChecker c1(table);
        CHECK(c1.inferType(*makeParser("carr[0] = 5").parseExpression()) == nullptr);
        CHECK(c1.hasErrors());
        CHECK(c1.diagnostics()[0].message.find("const-qualified") != std::string::npos);

        TypeChecker c2(table);
        CHECK(c2.inferType(*makeParser("*(carr + 1) = 5").parseExpression()) == nullptr);
        CHECK(c2.hasErrors());
        CHECK(c2.diagnostics()[0].message.find("const-qualified") != std::string::npos);
    }
}

// -----------------------------------------------------------------------------
// Test Group G: Invalid combinations and diagnostics
// -----------------------------------------------------------------------------
TEST_CASE("ArrayPointerIntegration: Group G - Invalid combinations are rejected", "[arrays_pointers][errors]") {
    SECTION("int arr[5]; float *p = arr; is rejected") {
        Parser parser = makeParser(
            "{\n"
            "    int arr[5];\n"
            "    float *p = arr;\n"
            "}");
        auto block = parser.parseCompoundStatement();
        REQUIRE(block != nullptr);

        TypeChecker checker;
        CHECK_FALSE(checker.check(*block));
        CHECK(checker.hasErrors());
        REQUIRE(checker.errorCount() == 1);
        CHECK(checker.diagnostics()[0].message.find("incompatible types in initialization") != std::string::npos);
    }

    SECTION("int arr[5]; int **p = arr; is rejected") {
        Parser parser = makeParser(
            "{\n"
            "    int arr[5];\n"
            "    int **p = arr;\n"
            "}");
        auto block = parser.parseCompoundStatement();
        REQUIRE(block != nullptr);

        TypeChecker checker;
        CHECK_FALSE(checker.check(*block));
        CHECK(checker.hasErrors());
        REQUIRE(checker.errorCount() == 1);
        CHECK(checker.diagnostics()[0].message.find("incompatible types in initialization") != std::string::npos);
    }

    SECTION("const int arr[5]; int *p = arr; is rejected (const discard)") {
        Parser parser = makeParser(
            "{\n"
            "    const int arr[5];\n"
            "    int *p = arr;\n"
            "}");
        auto block = parser.parseCompoundStatement();
        REQUIRE(block != nullptr);

        TypeChecker checker;
        CHECK_FALSE(checker.check(*block));
        CHECK(checker.hasErrors());
        REQUIRE(checker.errorCount() == 1);
        CHECK(checker.diagnostics()[0].message.find("incompatible types in initialization") != std::string::npos);
    }

    SECTION("const int arr[5]; void *vp = arr; is rejected (const discard)") {
        Parser parser = makeParser(
            "{\n"
            "    const int arr[5];\n"
            "    void *vp = arr;\n"
            "}");
        auto block = parser.parseCompoundStatement();
        REQUIRE(block != nullptr);

        TypeChecker checker;
        CHECK_FALSE(checker.check(*block));
        CHECK(checker.hasErrors());
    }

    SECTION("Multidimensional array cannot decay directly to int*: int matrix[3][4]; int *p = matrix;") {
        Parser parser = makeParser(
            "{\n"
            "    int matrix[3][4];\n"
            "    int *p = matrix;\n"
            "}");
        auto block = parser.parseCompoundStatement();
        REQUIRE(block != nullptr);

        TypeChecker checker;
        CHECK_FALSE(checker.check(*block));
        CHECK(checker.hasErrors());
        CHECK(checker.diagnostics()[0].message.find("incompatible types in initialization") != std::string::npos);
    }

    SECTION("Direct assignment to array or sub-array is rejected") {
        SymbolTable table;
        table.insert(Symbol::createVariable("arr", Type::getArray(Type::getInt(), 5)));
        table.insert(Symbol::createVariable("arr2", Type::getArray(Type::getInt(), 5)));
        table.insert(Symbol::createVariable("matrix", Type::getArray(Type::getArray(Type::getInt(), 4), 3)));
        table.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));

        for (const char* badAssign : {"arr = p", "arr = arr2", "matrix[0] = p"}) {
            DYNAMIC_SECTION("Rejects: " << badAssign) {
                TypeChecker checker(table);
                CHECK(checker.inferType(*makeParser(badAssign).parseExpression()) == nullptr);
                CHECK(checker.hasErrors());
                CHECK(checker.diagnostics()[0].message.find("array type") != std::string::npos);
            }
        }
    }

    SECTION("Invalid subscript and arithmetic operations") {
        SymbolTable table;
        table.insert(Symbol::createVariable("x", Type::getInt()));
        table.insert(Symbol::createVariable("arr", Type::getArray(Type::getInt(), 5)));
        table.insert(Symbol::createVariable("arr2", Type::getArray(Type::getInt(), 5)));
        table.insert(Symbol::createVariable("p", Type::getPointer(Type::getInt())));
        table.insert(Symbol::createVariable("pv", Type::getPointer(Type::getVoid())));

        // Non-array/non-pointer base
        {
            TypeChecker checker(table);
            CHECK(checker.inferType(*makeParser("x[0]").parseExpression()) == nullptr);
            CHECK(checker.hasErrors());
            CHECK(checker.diagnostics()[0].message.find("neither array nor pointer") != std::string::npos);
        }

        // Non-integer index
        for (const char* badIdx : {"arr[1.5]", "arr[p]", "p[p]"}) {
            TypeChecker checker(table);
            CHECK(checker.inferType(*makeParser(badIdx).parseExpression()) == nullptr);
            CHECK(checker.hasErrors());
            CHECK(checker.diagnostics()[0].message.find("not an integer") != std::string::npos);
        }

        // void* subscript
        {
            TypeChecker checker(table);
            CHECK(checker.inferType(*makeParser("pv[0]").parseExpression()) == nullptr);
            CHECK(checker.hasErrors());
            CHECK(checker.diagnostics()[0].message.find("void") != std::string::npos);
        }

        // Invalid binary operations with arrays
        for (const char* badBin : {"arr + arr2", "arr - arr2", "arr + p", "arr - p", "1 - arr", "arr * 2", "arr + 1.5"}) {
            TypeChecker checker(table);
            CHECK(checker.inferType(*makeParser(badBin).parseExpression()) == nullptr);
            CHECK(checker.hasErrors());
        }

        // Undeclared identifier inside subscript suppresses cascading TypeChecker errors
        {
            TypeChecker checker(table);
            CHECK(checker.inferType(*makeParser("missing_arr[0]").parseExpression()) == nullptr);
            CHECK_FALSE(checker.hasErrors());
        }
    }

    SECTION("Function call and return integration with decayed array arguments") {
        SymbolTable table;
        table.insert(Symbol::createFunction(
            "sum",
            Type::getInt(),
            {Type::getPointer(Type::getInt())},
            false,
            ParameterListKind::Typed));
        table.insert(Symbol::createFunction(
            "readStr",
            Type::getVoid(),
            {Type::getPointer(Type::getChar(true))},
            false,
            ParameterListKind::Typed));
        table.insert(Symbol::createVariable("arr", Type::getArray(Type::getInt(), 5)));
        table.insert(Symbol::createVariable("carr", Type::getArray(Type::getInt(true), 5)));
        table.insert(Symbol::createVariable("name", Type::getArray(Type::getChar(), 6)));

        CallChecker callChecker(table);
        CHECK(callChecker.check(*makeParser("sum(arr)").parseExpression()));
        CHECK(callChecker.check(*makeParser("readStr(name)").parseExpression()));
        CHECK_FALSE(callChecker.hasErrors());

        // Passing const int[5] to int* fails
        CallChecker badCall(table);
        CHECK_FALSE(badCall.check(*makeParser("sum(carr)").parseExpression()));
        CHECK(badCall.hasErrors());

        // Return int[5] as int* succeeds; const int[5] as int* fails
        ReturnChecker retChecker(table);
        auto retOk = makeParser("return arr;").parseReturnStatement();
        REQUIRE(retOk != nullptr);
        CHECK(retChecker.checkReturn(*retOk, *Type::getPointer(Type::getInt()), "getPtr"));
        CHECK_FALSE(retChecker.hasErrors());

        ReturnChecker badRet(table);
        auto retConst = makeParser("return carr;").parseReturnStatement();
        REQUIRE(retConst != nullptr);
        CHECK_FALSE(badRet.checkReturn(*retConst, *Type::getPointer(Type::getInt()), "getPtr"));
        CHECK(badRet.hasErrors());
    }
}
