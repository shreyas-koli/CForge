#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/assign_expr.h"
#include "ast/call_expr.h"
#include "ast/member_access_expr.h"
#include "ast/program.h"
#include "ast/struct_decl.h"
#include "ast/var_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/checks/call_check.h"
#include "semantic/checks/return_check.h"
#include "semantic/checks/undeclared.h"
#include "semantic/symbol_table.h"
#include "semantic/type_checker.h"
#include "types/type.h"

#include <cstddef>
#include <memory>
#include <string>

static Parser makeParser(const std::string& src) {
    Lexer lexer(src);
    return Parser(lexer.tokenize());
}

static std::unique_ptr<Program> parseAndPopulate(const std::string& tuSrc, SymbolTable& table) {
    Parser parser = makeParser(tuSrc);
    auto prog = parser.parseProgram();
    REQUIRE(prog != nullptr);
    REQUIRE_FALSE(parser.hasError());
    table.populate(*prog);
    return prog;
}

// =============================================================================
// DAY 66 TESTS — Semantic Member-Access Checking (Phase 8)
// =============================================================================

TEST_CASE("MemberAccess: Group C, D & L - Mandatory Student inference, unknown member, and deferred layout", "[semantic][struct][member_access][type_check][day66]") {
    SymbolTable table;
    auto prog = parseAndPopulate(
        "struct Student {\n"
        "    int age;\n"
        "    char grade;\n"
        "};\n"
        "\n"
        "struct Student s;",
        table);

    const Symbol* symS = table.lookup("s");
    REQUIRE(symS != nullptr);
    const auto* structType = dynamic_cast<const StructType*>(symS->type());
    REQUIRE(structType != nullptr);

    SECTION("Group C: s.age infers int and s.grade infers char") {
        TypeChecker tc(table);

        auto eAge = makeParser("s.age").parseExpression();
        REQUIRE(eAge != nullptr);
        auto tAge = tc.inferType(*eAge);
        REQUIRE(tAge != nullptr);
        CHECK(tAge->isInt());
        CHECK_FALSE(tAge->isConst());
        CHECK_FALSE(tAge->isVolatile());

        auto eGrade = makeParser("s.grade").parseExpression();
        REQUIRE(eGrade != nullptr);
        auto tGrade = tc.inferType(*eGrade);
        REQUIRE(tGrade != nullptr);
        CHECK(tGrade->isChar());
        CHECK_FALSE(tGrade->isConst());
        CHECK_FALSE(tGrade->isVolatile());

        CHECK_FALSE(tc.hasErrors());
    }

    SECTION("Group D: s.unknownField and case-mismatched s.Age emit meaningful diagnostics") {
        for (const char* badMember : {"s.unknownField", "s.Age"}) {
            INFO("Expression: " << badMember);
            TypeChecker tc(table);
            auto expr = makeParser(badMember).parseExpression();
            REQUIRE(expr != nullptr);
            CHECK(tc.inferType(*expr) == nullptr);
            CHECK(tc.hasErrors());
            REQUIRE(tc.errorCount() == 1);
            CHECK(tc.diagnostics()[0].severity == DiagnosticSeverity::Error);
            CHECK(tc.diagnostics()[0].message.find("struct Student") != std::string::npos);
            CHECK(tc.diagnostics()[0].message.find("no member") != std::string::npos);
            CHECK(tc.diagnostics()[0].location.line == 1);
            CHECK(tc.diagnostics()[0].location.column == 3);
        }
    }

    SECTION("Group L: StructType layout remains deferred after member inference") {
        TypeChecker tc(table);
        CHECK(tc.inferType(*makeParser("s.age").parseExpression()) != nullptr);
        CHECK_FALSE(structType->hasComputedLayout());
        CHECK(structType->size() == 0);
        std::size_t outBytes = 77;
        CHECK_FALSE(structType->trySizeInBytes(outBytes));
        CHECK(outBytes == 0);
        (void)prog;
    }
}

TEST_CASE("MemberAccess: Group E & F - Invalid base types and namespace distinction", "[semantic][struct][member_access][type_check][undeclared][day66]") {
    SymbolTable table;
    auto prog = parseAndPopulate(
        "struct A {\n"
        "    int value;\n"
        "};\n"
        "struct B {\n"
        "    char value;\n"
        "};\n"
        "struct A a;\n"
        "struct B b;\n"
        "struct A *pa;",
        table);
    (void)prog;
    table.insert(Symbol::createVariable("i", Type::getInt()));
    table.insert(Symbol::createVariable("f", Type::getFloat()));
    table.insert(Symbol::createVariable("c", Type::getChar()));
    table.insert(Symbol::createVariable("arr", Type::getArray(Type::getInt(), 5)));
    table.insert(Symbol::createVariable("unknownField", Type::getInt()));

    SECTION("Group E: Non-struct bases are rejected cleanly") {
        for (const char* badBaseExpr : {"i.age", "f.value", "c.value", "arr.age", "pa.value", "(10).age", "(3.14).value"}) {
            INFO("Expression: " << badBaseExpr);
            TypeChecker tc(table);
            auto expr = makeParser(badBaseExpr).parseExpression();
            REQUIRE(expr != nullptr);
            CHECK(tc.inferType(*expr) == nullptr);
            CHECK(tc.hasErrors());
            REQUIRE(tc.errorCount() == 1);
            CHECK(tc.diagnostics()[0].message.find("not a structure") != std::string::npos);
        }

        // Malformed direct-constructed StructType does not crash
        auto nullMemberStruct = std::make_shared<StructType>("Bad", std::vector<StructMember>{{"x", nullptr}});
        SymbolTable badTbl;
        badTbl.insert(Symbol::createVariable("bad", nullMemberStruct));
        TypeChecker badTc(badTbl);
        CHECK(badTc.inferType(*makeParser("bad.x").parseExpression()) == nullptr);
        CHECK(badTc.hasErrors());
    }

    SECTION("Group F: Separate member namespaces vs ordinary SymbolTable identifiers") {
        TypeChecker tc(table);
        auto tA = tc.inferType(*makeParser("a.value").parseExpression());
        auto tB = tc.inferType(*makeParser("b.value").parseExpression());
        REQUIRE(tA != nullptr);
        REQUIRE(tB != nullptr);
        CHECK(tA->isInt());
        CHECK(tB->isChar());
        CHECK_FALSE(tc.hasErrors());

        // Ordinary variable 'unknownField' in SymbolTable does not satisfy struct A lookup
        TypeChecker badLookup(table);
        CHECK(badLookup.inferType(*makeParser("a.unknownField").parseExpression()) == nullptr);
        CHECK(badLookup.hasErrors());
        CHECK(badLookup.diagnostics()[0].message.find("unknownField") != std::string::npos);

        // UndeclaredChecker traverses base identifier only and ignores member name
        UndeclaredChecker ucOk(table);
        CHECK(ucOk.check(*makeParser("a.value").parseExpression()));
        CHECK_FALSE(ucOk.hasErrors());

        UndeclaredChecker ucMissing(table);
        CHECK_FALSE(ucMissing.check(*makeParser("missing.value").parseExpression()));
        REQUIRE(ucMissing.errorCount() == 1);
        CHECK(ucMissing.diagnostics()[0].message.find("missing") != std::string::npos);

        // TypeChecker suppresses cascading member error when base is undeclared
        TypeChecker tcMissing(table);
        CHECK(tcMissing.inferType(*makeParser("missing.value").parseExpression()) == nullptr);
        CHECK_FALSE(tcMissing.hasErrors());
    }
}

TEST_CASE("MemberAccess: Group G, H & I - Qualifiers, lvalues, pointers, and arrays", "[semantic][struct][member_access][type_check][pointer][array][day66]") {
    SymbolTable table;
    auto prog = parseAndPopulate(
        "struct Quals {\n"
        "    int age;\n"
        "    const int id;\n"
        "    volatile int status;\n"
        "    int *ptr;\n"
        "    int values[5];\n"
        "    char name[20];\n"
        "    int matrix[2][3];\n"
        "};\n"
        "\n"
        "struct Quals s;\n"
        "const struct Quals cs;\n"
        "volatile struct Quals vs;\n"
        "const volatile struct Quals cvs;\n"
        "struct Quals *ps;",
        table);
    (void)prog;

    SECTION("Group G: Container and member qualifiers combine accurately") {
        TypeChecker tc(table);

        CHECK(tc.inferType(*makeParser("s.age").parseExpression())->toString() == "int");
        CHECK(tc.inferType(*makeParser("s.id").parseExpression())->toString() == "const int");
        CHECK(tc.inferType(*makeParser("s.status").parseExpression())->toString() == "volatile int");

        auto tCsAge = tc.inferType(*makeParser("cs.age").parseExpression());
        REQUIRE(tCsAge != nullptr);
        CHECK(tCsAge->isInt());
        CHECK(tCsAge->isConst());
        CHECK_FALSE(tCsAge->isVolatile());

        auto tVsAge = tc.inferType(*makeParser("vs.age").parseExpression());
        REQUIRE(tVsAge != nullptr);
        CHECK(tVsAge->isInt());
        CHECK(tVsAge->isVolatile());
        CHECK_FALSE(tVsAge->isConst());

        auto tCvsAge = tc.inferType(*makeParser("cvs.age").parseExpression());
        REQUIRE(tCvsAge != nullptr);
        CHECK(tCvsAge->isInt());
        CHECK(tCvsAge->isConst());
        CHECK(tCvsAge->isVolatile());

        // Const struct + volatile member preserves both qualifiers
        auto tCsStatus = tc.inferType(*makeParser("cs.status").parseExpression());
        REQUIRE(tCsStatus != nullptr);
        CHECK(tCsStatus->isInt());
        CHECK(tCsStatus->isConst());
        CHECK(tCsStatus->isVolatile());

        // Pointer member through const struct becomes const pointer (int* const), NOT pointer-to-const
        auto tCsPtr = tc.inferType(*makeParser("cs.ptr").parseExpression());
        REQUIRE(tCsPtr != nullptr);
        const auto* ptrTy = dynamic_cast<const PointerType*>(tCsPtr.get());
        REQUIRE(ptrTy != nullptr);
        CHECK(ptrTy->isConst());
        CHECK_FALSE(ptrTy->pointeeType()->isConst());
        CHECK(ptrTy->toString() == "int* const");

        // Array member through const struct preserves element constness
        auto tCsArr = tc.inferType(*makeParser("cs.values").parseExpression());
        REQUIRE(tCsArr != nullptr);
        const auto* arrTy = dynamic_cast<const ArrayType*>(tCsArr.get());
        REQUIRE(arrTy != nullptr);
        CHECK(arrTy->isConst());
        CHECK(arrTy->elementType()->isConst());
        CHECK(arrTy->arraySize() == 5);

        CHECK_FALSE(tc.hasErrors());
    }

    SECTION("Group H: Lvalue assignment, address-of, const protection, and non-lvalue base") {
        TypeChecker tc(table);

        CHECK(tc.inferType(*makeParser("s.age = 20").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("s.age += 1").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("s.values[0] = 10").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("(*ps).age = 5").parseExpression())->isInt());

        auto addrAge = tc.inferType(*makeParser("&s.age").parseExpression());
        REQUIRE(addrAge != nullptr);
        CHECK(addrAge->toString() == "int*");

        auto addrConstAge = tc.inferType(*makeParser("&cs.age").parseExpression());
        REQUIRE(addrConstAge != nullptr);
        CHECK(addrConstAge->toString() == "const int*");
        CHECK_FALSE(tc.hasErrors());

        // Const members and arrays cannot be assigned directly
        for (const char* badAssign : {"s.id = 10", "cs.age = 20", "cs.age += 1", "s.values = s.values"}) {
            INFO("Assignment: " << badAssign);
            TypeChecker badTc(table);
            CHECK(badTc.inferType(*makeParser(badAssign).parseExpression()) == nullptr);
            CHECK(badTc.hasErrors());
        }

        // MemberAccessExpr on non-lvalue struct base does not become an lvalue
        SymbolTable rvalTbl = table;
        const auto* stSym = rvalTbl.lookup("s");
        REQUIRE(stSym != nullptr);
        rvalTbl.insert(Symbol::createFunction(
            "makeQuals", stSym->typeShared(), {}, false, ParameterListKind::Void));

        std::vector<std::unique_ptr<Expression>> emptyArgs;
        auto callRval = std::make_unique<CallExpr>("makeQuals", std::move(emptyArgs), SourceLocation{1, 1});
        auto nonLvalMemberForAddr = std::make_unique<MemberAccessExpr>(
            std::move(callRval), "age", SourceLocation{1, 1});
        UnaryExpr addrNonLval("&", std::move(nonLvalMemberForAddr), SourceLocation{1, 1});
        TypeChecker rvalAddrTc(rvalTbl);
        CHECK(rvalAddrTc.inferType(addrNonLval) == nullptr);
        CHECK(rvalAddrTc.hasErrors());
        REQUIRE(rvalAddrTc.errorCount() == 1);
        CHECK(rvalAddrTc.diagnostics()[0].message.find("lvalue required") != std::string::npos);

        std::vector<std::unique_ptr<Expression>> emptyArgs2;
        auto callRval2 = std::make_unique<CallExpr>("makeQuals", std::move(emptyArgs2), SourceLocation{1, 1});
        auto nonLvalMemberForAssign = std::make_unique<MemberAccessExpr>(
            std::move(callRval2), "age", SourceLocation{1, 1});
        AssignExpr assignNonLval(
            "=", std::move(nonLvalMemberForAssign),
            std::make_unique<LiteralExpression>(LiteralKind::Integer, "10"),
            SourceLocation{1, 1});
        TypeChecker rvalAssignTc(rvalTbl);
        CHECK(rvalAssignTc.inferType(assignNonLval) == nullptr);
        CHECK(rvalAssignTc.hasErrors());
        REQUIRE(rvalAssignTc.errorCount() == 1);
        CHECK(rvalAssignTc.diagnostics()[0].message.find("expression is not assignable") != std::string::npos);
    }

    SECTION("Group I: Pointer, array, multidimensional array, and (*p).age composition") {
        TypeChecker tc(table);

        CHECK(tc.inferType(*makeParser("s.ptr").parseExpression())->toString() == "int*");
        CHECK(tc.inferType(*makeParser("*s.ptr").parseExpression())->toString() == "int");
        CHECK(tc.inferType(*makeParser("s.ptr + 1").parseExpression())->toString() == "int*");

        CHECK(tc.inferType(*makeParser("s.values").parseExpression())->toString() == "int[5]");
        CHECK(tc.inferType(*makeParser("s.values[0]").parseExpression())->toString() == "int");
        CHECK(tc.inferType(*makeParser("s.name").parseExpression())->toString() == "char[20]");
        CHECK(tc.inferType(*makeParser("s.name[1]").parseExpression())->toString() == "char");

        CHECK(tc.inferType(*makeParser("s.matrix").parseExpression())->toString() == "int[2][3]");
        CHECK(tc.inferType(*makeParser("s.matrix[0]").parseExpression())->toString() == "int[3]");
        CHECK(tc.inferType(*makeParser("s.matrix[0][1]").parseExpression())->toString() == "int");

        CHECK(tc.inferType(*makeParser("(*ps).age").parseExpression())->toString() == "int");
        CHECK_FALSE(tc.hasErrors());
    }
}

TEST_CASE("MemberAccess: Group K - Diagnostic propagation across CallChecker, ReturnChecker, and VarDecl", "[semantic][struct][member_access][call_check][return_check][day66]") {
    SymbolTable table;
    auto prog = parseAndPopulate(
        "struct Student {\n"
        "    int age;\n"
        "    char grade;\n"
        "};\n"
        "\n"
        "struct Student s;",
        table);
    (void)prog;
    table.insert(Symbol::createFunction(
        "takeInt", Type::getVoid(), {Type::getInt()}, false, ParameterListKind::Typed));

    SECTION("CallChecker accepts s.age and propagates s.unknownField without cascading mismatch") {
        CallChecker okCC(table);
        CHECK(okCC.check(*makeParser("takeInt(s.age)").parseExpression()));
        CHECK_FALSE(okCC.hasErrors());

        CallChecker badCC(table);
        CHECK_FALSE(badCC.check(*makeParser("takeInt(s.unknownField)").parseExpression()));
        CHECK(badCC.hasErrors());
        REQUIRE(badCC.errorCount() == 1);
        CHECK(badCC.diagnostics()[0].message.find("unknownField") != std::string::npos);

        // Alternating valid call on fresh checker does not carry stale errors
        okCC.check(*makeParser("takeInt(s.age)").parseExpression());
        CHECK_FALSE(okCC.hasErrors());
    }

    SECTION("ReturnChecker accepts return s.age; and propagates return s.unknownField;") {
        auto retOk = makeParser("return s.age;").parseReturnStatement();
        REQUIRE(retOk != nullptr);
        ReturnChecker okRC(table);
        CHECK(okRC.checkReturn(*retOk, *Type::getInt(), "getAge"));
        CHECK_FALSE(okRC.hasErrors());

        auto retBad = makeParser("return s.unknownField;").parseReturnStatement();
        REQUIRE(retBad != nullptr);
        ReturnChecker badRC(table);
        CHECK_FALSE(badRC.checkReturn(*retBad, *Type::getInt(), "getAge"));
        REQUIRE(badRC.errorCount() == 1);
        CHECK(badRC.diagnostics()[0].message.find("unknownField") != std::string::npos);
    }

    SECTION("Primitive VarDecl initializers accept s.age/s.grade and reject s.unknownField") {
        auto vdAge = makeParser("int age = s.age;").parseVarDecl();
        auto vdGrade = makeParser("char grade = s.grade;").parseVarDecl();
        auto vdBad = makeParser("int value = s.unknownField;").parseVarDecl();
        REQUIRE(vdAge != nullptr);
        REQUIRE(vdGrade != nullptr);
        REQUIRE(vdBad != nullptr);

        TypeChecker okTC(table);
        CHECK(okTC.check(*vdAge));
        CHECK(okTC.check(*vdGrade));
        CHECK_FALSE(okTC.hasErrors());

        TypeChecker badTC(table);
        CHECK_FALSE(badTC.check(*vdBad));
        REQUIRE(badTC.errorCount() == 1);
        CHECK(badTC.diagnostics()[0].message.find("unknownField") != std::string::npos);
    }
}
