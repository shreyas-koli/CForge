#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/program.h"
#include "ast/struct_decl.h"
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
// DAY 67 TESTS — Arrow Semantic Checking, Qualification, Lvalues & Compatibility
// =============================================================================

TEST_CASE("ArrowAccess: Group E, F & M - Mandatory Student inference, unknown members, and deferred layout", "[semantic][struct][arrow_access][pointer_to_struct][type_check][day67]") {
    SymbolTable table;
    auto prog = parseAndPopulate(
        "struct Student {\n"
        "    int age;\n"
        "    char grade;\n"
        "};\n"
        "\n"
        "struct Student *p;",
        table);

    const auto* sd = dynamic_cast<const StructDecl*>(prog->statements()[0].get());
    REQUIRE(sd != nullptr);
    const StructType* structType = sd->structType();
    REQUIRE(structType != nullptr);

    SECTION("Group E: p->age infers int and p->grade infers char equivalently to (*p).age / (*p).grade") {
        TypeChecker tc(table);

        auto tArrowAge = tc.inferType(*makeParser("p->age").parseExpression());
        auto tExplicitAge = tc.inferType(*makeParser("(*p).age").parseExpression());
        REQUIRE(tArrowAge != nullptr);
        REQUIRE(tExplicitAge != nullptr);
        CHECK(tArrowAge->isInt());
        CHECK(*tArrowAge == *tExplicitAge);

        auto tArrowGrade = tc.inferType(*makeParser("p->grade").parseExpression());
        auto tExplicitGrade = tc.inferType(*makeParser("(*p).grade").parseExpression());
        REQUIRE(tArrowGrade != nullptr);
        REQUIRE(tExplicitGrade != nullptr);
        CHECK(tArrowGrade->isChar());
        CHECK(*tArrowGrade == *tExplicitGrade);

        CHECK_FALSE(tc.hasErrors());
    }

    SECTION("Group F: p->unknownField and case-mismatched p->Age reject identically to explicit dereference") {
        for (const char* exprSrc : {"p->unknownField", "p->Age", "(*p).unknownField"}) {
            INFO("Expression: " << exprSrc);
            TypeChecker tc(table);
            auto expr = makeParser(exprSrc).parseExpression();
            REQUIRE(expr != nullptr);
            CHECK(tc.inferType(*expr) == nullptr);
            CHECK(tc.hasErrors());
            REQUIRE(tc.errorCount() == 1);
            CHECK(tc.diagnostics()[0].message.find("struct Student") != std::string::npos);
            CHECK(tc.diagnostics()[0].message.find("no member") != std::string::npos);
        }
    }

    SECTION("Group M: Struct layout remains deferred and p+1/p[0] do not fabricate struct byte size") {
        TypeChecker tc(table);
        CHECK(tc.inferType(*makeParser("p->age").parseExpression()) != nullptr);
        CHECK_FALSE(structType->hasComputedLayout());
        CHECK(structType->size() == 0);
        std::size_t bytes = 99;
        CHECK_FALSE(structType->trySizeInBytes(bytes));
        CHECK(bytes == 0);

        // Abstract type inference for pointer arithmetic does not synthesize nonzero struct size
        auto tAdd = tc.inferType(*makeParser("p + 1").parseExpression());
        auto tIdx = tc.inferType(*makeParser("p[0]").parseExpression());
        REQUIRE(tAdd != nullptr);
        REQUIRE(tIdx != nullptr);
        CHECK(tAdd->toString() == "struct Student*");
        CHECK(tIdx->toString() == "struct Student");
        CHECK(structType->size() == 0);
        CHECK(Type::getArray(sd->structTypeShared(), 2) == nullptr);
    }
}

TEST_CASE("ArrowAccess: Group G & J - Invalid base types and struct-pointer compatibility", "[semantic][struct][arrow_access][pointer_to_struct][type_check][pointer_assign][undeclared][day67]") {
    SymbolTable table;
    auto prog = parseAndPopulate(
        "struct Student {\n"
        "    int age;\n"
        "    char grade;\n"
        "};\n"
        "struct Employee {\n"
        "    int age;\n"
        "};\n"
        "struct Student s;\n"
        "struct Student *sp;\n"
        "const struct Student *cp;\n"
        "struct Student **pp;\n"
        "struct Student *ptrs[4];\n"
        "struct Employee *ep;",
        table);
    (void)prog;
    table.insert(Symbol::createVariable("x", Type::getInt()));
    table.insert(Symbol::createVariable("ip", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("vp", Type::getPointer(Type::getVoid())));

    SECTION("Group G: Non-pointer, primitive-pointer, void*, and double-pointer bases reject cleanly") {
        for (const char* badBase : {"s->age", "x->age", "ip->age", "vp->age", "pp->age"}) {
            INFO("Expression: " << badBase);
            TypeChecker tc(table);
            CHECK(tc.inferType(*makeParser(badBase).parseExpression()) == nullptr);
            CHECK(tc.hasErrors());
            REQUIRE(tc.errorCount() == 1);
        }

        // Valid double-pointer and array-of-pointer dereferences succeed
        TypeChecker okTc(table);
        auto tDerefPP = okTc.inferType(*makeParser("(*pp)->age").parseExpression());
        auto tArrPtr = okTc.inferType(*makeParser("ptrs[0]->age").parseExpression());
        REQUIRE(tDerefPP != nullptr);
        REQUIRE(tArrPtr != nullptr);
        CHECK(tDerefPP->isInt());
        CHECK(tArrPtr->isInt());
        CHECK_FALSE(okTc.hasErrors());

        // Undeclared base owns the diagnostic without cascading member errors
        UndeclaredChecker uc(table);
        CHECK_FALSE(uc.check(*makeParser("missing->age").parseExpression()));
        REQUIRE(uc.errorCount() == 1);
        CHECK(uc.diagnostics()[0].message.find("missing") != std::string::npos);

        TypeChecker tcMissing(table);
        CHECK(tcMissing.inferType(*makeParser("missing->age").parseExpression()) == nullptr);
        CHECK_FALSE(tcMissing.hasErrors());

        // Malformed internal pointee types never crash
        SymbolTable badTbl;
        badTbl.insert(Symbol::createVariable("pUnk", Type::getPointer(std::make_shared<Type>(TypeKind::Unknown))));
        badTbl.insert(Symbol::createVariable("pNullMem", Type::getPointer(
            std::make_shared<StructType>("Bad", std::vector<StructMember>{{"x", nullptr}}))));
        for (const char* badVar : {"pUnk->x", "pNullMem->x"}) {
            TypeChecker badTc(badTbl);
            CHECK(badTc.inferType(*makeParser(badVar).parseExpression()) == nullptr);
            CHECK(badTc.hasErrors());
        }
    }

    SECTION("Group J: Pointer-to-struct compatibility preserves nominal StructType identity") {
        const Symbol* spSym = table.lookup("sp");
        const Symbol* cpSym = table.lookup("cp");
        const Symbol* epSym = table.lookup("ep");
        REQUIRE(spSym != nullptr);
        REQUIRE(cpSym != nullptr);
        REQUIRE(epSym != nullptr);
        auto voidPtr = Type::getPointer(Type::getVoid());

        CHECK(TypeChecker::isAssignable(*spSym->type(), *spSym->type()));
        CHECK(TypeChecker::isAssignable(*spSym->type(), *cpSym->type()));
        CHECK_FALSE(TypeChecker::isAssignable(*cpSym->type(), *spSym->type()));
        CHECK_FALSE(TypeChecker::isAssignable(*spSym->type(), *epSym->type()));
        CHECK_FALSE(TypeChecker::isAssignable(*epSym->type(), *spSym->type()));
        CHECK(TypeChecker::isAssignable(*spSym->type(), *voidPtr));
        CHECK(TypeChecker::isAssignable(*voidPtr, *spSym->type()));
    }
}

TEST_CASE("ArrowAccess: Group H & I - Qualification, lvalues, array members, and increment boundary", "[semantic][struct][arrow_access][type_check][pointer][array][day67]") {
    SymbolTable table;
    auto prog = parseAndPopulate(
        "struct Holder {\n"
        "    int age;\n"
        "    char grade;\n"
        "    const int id;\n"
        "    volatile int status;\n"
        "    int *ptr;\n"
        "    int values[5];\n"
        "};\n"
        "\n"
        "struct Holder *p;\n"
        "const struct Holder *cp;\n"
        "volatile struct Holder *vp;\n"
        "const volatile struct Holder *cvp;\n"
        "struct Holder *const pc;",
        table);
    (void)prog;

    SECTION("Group H: Pointer vs pointee qualifiers combine cleanly on arrow member access") {
        TypeChecker tc(table);

        CHECK(tc.inferType(*makeParser("p->age").parseExpression())->toString() == "int");
        CHECK(tc.inferType(*makeParser("p->id").parseExpression())->toString() == "const int");
        CHECK(tc.inferType(*makeParser("p->status").parseExpression())->toString() == "volatile int");

        CHECK(tc.inferType(*makeParser("cp->age").parseExpression())->toString() == "const int");
        CHECK(tc.inferType(*makeParser("cp->status").parseExpression())->toString() == "const volatile int");
        CHECK(tc.inferType(*makeParser("vp->age").parseExpression())->toString() == "volatile int");
        CHECK(tc.inferType(*makeParser("cvp->age").parseExpression())->toString() == "const volatile int");

        // const pointer to non-const struct allows mutable member access
        auto tPcAge = tc.inferType(*makeParser("pc->age").parseExpression());
        REQUIRE(tPcAge != nullptr);
        CHECK(tPcAge->isInt());
        CHECK_FALSE(tPcAge->isConst());

        // pointer member through pointer-to-const struct yields int* const (not const int*)
        auto tCpPtr = tc.inferType(*makeParser("cp->ptr").parseExpression());
        REQUIRE(tCpPtr != nullptr);
        const auto* ptrTy = dynamic_cast<const PointerType*>(tCpPtr.get());
        REQUIRE(ptrTy != nullptr);
        CHECK(ptrTy->isConst());
        CHECK_FALSE(ptrTy->pointeeType()->isConst());
        CHECK(ptrTy->toString() == "int* const");

        // array member through pointer-to-const struct qualifies element type
        auto tCpArr = tc.inferType(*makeParser("cp->values").parseExpression());
        REQUIRE(tCpArr != nullptr);
        const auto* arrTy = dynamic_cast<const ArrayType*>(tCpArr.get());
        REQUIRE(arrTy != nullptr);
        CHECK(arrTy->isConst());
        CHECK(arrTy->elementType()->isConst());
        CHECK(arrTy->arraySize() == 5);

        CHECK_FALSE(tc.hasErrors());
    }

    SECTION("Group I: Lvalue writes, address-of, array composition, and const/increment restrictions") {
        TypeChecker tc(table);

        CHECK(tc.inferType(*makeParser("p->age = 20").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("p->grade = 'A'").parseExpression())->isChar());
        CHECK(tc.inferType(*makeParser("p->age += 1").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("pc->age = 20").parseExpression())->isInt());

        auto addrAge = tc.inferType(*makeParser("&p->age").parseExpression());
        REQUIRE(addrAge != nullptr);
        CHECK(addrAge->toString() == "int*");

        auto addrConstAge = tc.inferType(*makeParser("&cp->age").parseExpression());
        REQUIRE(addrConstAge != nullptr);
        CHECK(addrConstAge->toString() == "const int*");

        CHECK(tc.inferType(*makeParser("p->values").parseExpression())->toString() == "int[5]");
        CHECK(tc.inferType(*makeParser("p->values[0]").parseExpression())->toString() == "int");
        CHECK(tc.inferType(*makeParser("p->values[0] = 10").parseExpression())->isInt());
        CHECK_FALSE(tc.hasErrors());

        for (const char* badAssign : {"cp->age = 20", "cp->age += 1", "p->id = 10", "p->values = p->values"}) {
            INFO("Assignment: " << badAssign);
            TypeChecker badTc(table);
            CHECK(badTc.inferType(*makeParser(badAssign).parseExpression()) == nullptr);
            CHECK(badTc.hasErrors());
        }

        // Documented existing unary ++/-- limitation on non-IdentifierExpression operands
        for (const char* incExpr : {"++p->age", "p->age++"}) {
            INFO("Increment: " << incExpr);
            TypeChecker incTc(table);
            CHECK(incTc.inferType(*makeParser(incExpr).parseExpression()) == nullptr);
            CHECK(incTc.hasErrors());
            CHECK(incTc.diagnostics()[0].message.find("not assignable") != std::string::npos);
        }
    }
}

TEST_CASE("ArrowAccess: Group L - Diagnostic propagation through CallChecker, ReturnChecker, and VarDecl", "[semantic][struct][arrow_access][call_check][return_check][day67]") {
    SymbolTable table;
    auto prog = parseAndPopulate(
        "struct Student {\n"
        "    int age;\n"
        "    char grade;\n"
        "};\n"
        "\n"
        "struct Student *p;",
        table);
    (void)prog;
    table.insert(Symbol::createFunction(
        "takeInt", Type::getVoid(), {Type::getInt()}, false, ParameterListKind::Typed));

    SECTION("CallChecker accepts p->age and propagates p->unknownField without cascading mismatch") {
        CallChecker ccOk(table);
        CHECK(ccOk.check(*makeParser("takeInt(p->age)").parseExpression()));
        CHECK_FALSE(ccOk.hasErrors());

        CallChecker ccBad(table);
        CHECK_FALSE(ccBad.check(*makeParser("takeInt(p->unknownField)").parseExpression()));
        REQUIRE(ccBad.errorCount() == 1);
        CHECK(ccBad.diagnostics()[0].message.find("unknownField") != std::string::npos);
    }

    SECTION("ReturnChecker accepts return p->age; and propagates return p->unknownField;") {
        auto retOk = makeParser("return p->age;").parseReturnStatement();
        REQUIRE(retOk != nullptr);
        ReturnChecker rcOk(table);
        CHECK(rcOk.checkReturn(*retOk, *Type::getInt(), "getAge"));
        CHECK_FALSE(rcOk.hasErrors());

        auto retBad = makeParser("return p->unknownField;").parseReturnStatement();
        REQUIRE(retBad != nullptr);
        ReturnChecker rcBad(table);
        CHECK_FALSE(rcBad.checkReturn(*retBad, *Type::getInt(), "getAge"));
        REQUIRE(rcBad.errorCount() == 1);
        CHECK(rcBad.diagnostics()[0].message.find("unknownField") != std::string::npos);
    }

    SECTION("Primitive VarDecl initializers accept p->age/p->grade and reject p->unknownField") {
        auto vdAge = makeParser("int age = p->age;").parseVarDecl();
        auto vdGrade = makeParser("char grade = p->grade;").parseVarDecl();
        auto vdBad = makeParser("int bad = p->unknownField;").parseVarDecl();
        REQUIRE(vdAge != nullptr);
        REQUIRE(vdGrade != nullptr);
        REQUIRE(vdBad != nullptr);

        TypeChecker okTc(table);
        CHECK(okTc.check(*vdAge));
        CHECK(okTc.check(*vdGrade));
        CHECK_FALSE(okTc.hasErrors());

        TypeChecker badTc(table);
        CHECK_FALSE(badTc.check(*vdBad));
        REQUIRE(badTc.errorCount() == 1);
        CHECK(badTc.diagnostics()[0].message.find("unknownField") != std::string::npos);
    }
}
