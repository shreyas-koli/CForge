#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/program.h"
#include "ast/union_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/checks/call_check.h"
#include "semantic/checks/return_check.h"
#include "semantic/checks/undeclared.h"
#include "semantic/symbol_table.h"
#include "semantic/type_checker.h"
#include "types/type.h"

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
// DAY 68A TESTS — Union Semantic Classification, Pointer Rules & Member Access
// =============================================================================

TEST_CASE("UnionSemantic: Group H - Arithmetic exclusion, deferred assignment, and pointer compatibility", "[semantic][union][union_type][pointer][pointer_assign][type_check][day68][day68a]") {
    SymbolTable table;
    auto prog = parseAndPopulate(
        "union Data {\n"
        "    int i;\n"
        "    float f;\n"
        "    char c;\n"
        "};\n"
        "union Other {\n"
        "    int i;\n"
        "};\n"
        "struct DataMirror {\n"
        "    int i;\n"
        "};\n"
        "union Data value;\n"
        "union Data otherValue;\n"
        "union Data *ptr;\n"
        "const union Data *cp;\n"
        "union Other *op;\n"
        "struct DataMirror *sp;",
        table);
    (void)prog;
    table.insert(Symbol::createVariable("vp", Type::getPointer(Type::getVoid())));

    SECTION("Union values reject scalar arithmetic, unary ops, conditions, and aggregate copy") {
        for (const char* badExpr : {"value + 1", "-value", "!value", "value = otherValue"}) {
            INFO("Expression: " << badExpr);
            TypeChecker tc(table);
            auto expr = makeParser(badExpr).parseExpression();
            REQUIRE(expr != nullptr);
            CHECK(tc.inferType(*expr) == nullptr);
            CHECK(tc.hasErrors());
        }

        auto ifStmt = makeParser("if (value) {}").parseIfStatement();
        REQUIRE(ifStmt != nullptr);
        TypeChecker tc(table);
        CHECK_FALSE(tc.check(*ifStmt));
        CHECK(tc.hasErrors());
    }

    SECTION("Union pointer compatibility preserves nominal UnionType identity and qualifier rules") {
        const Symbol* ptrSym = table.lookup("ptr");
        const Symbol* cpSym = table.lookup("cp");
        const Symbol* opSym = table.lookup("op");
        const Symbol* spSym = table.lookup("sp");
        const Symbol* vpSym = table.lookup("vp");
        REQUIRE(ptrSym != nullptr);
        REQUIRE(cpSym != nullptr);
        REQUIRE(opSym != nullptr);
        REQUIRE(spSym != nullptr);
        REQUIRE(vpSym != nullptr);

        CHECK(TypeChecker::isAssignable(*ptrSym->type(), *ptrSym->type()));
        CHECK(TypeChecker::isAssignable(*ptrSym->type(), *cpSym->type()));
        CHECK_FALSE(TypeChecker::isAssignable(*cpSym->type(), *ptrSym->type()));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrSym->type(), *opSym->type()));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrSym->type(), *spSym->type()));
        CHECK_FALSE(TypeChecker::isAssignable(*spSym->type(), *ptrSym->type()));
        CHECK(TypeChecker::isAssignable(*ptrSym->type(), *vpSym->type()));
        CHECK(TypeChecker::isAssignable(*vpSym->type(), *ptrSym->type()));
    }
}

TEST_CASE("UnionSemantic: Group I - Dot and arrow member access composition with UnionType", "[semantic][union][type_check][call_check][return_check][day68][day68a]") {
    SymbolTable table;
    auto prog = parseAndPopulate(
        "union Data {\n"
        "    int i;\n"
        "    float f;\n"
        "    char c;\n"
        "    const int id;\n"
        "    int values[4];\n"
        "};\n"
        "union Data value;\n"
        "const union Data cv;\n"
        "union Data *ptr;\n"
        "const union Data *cp;",
        table);
    const auto* ud = dynamic_cast<const UnionDecl*>(prog->statements()[0].get());
    REQUIRE(ud != nullptr);
    table.insert(Symbol::createFunction(
        "takeInt", Type::getVoid(), {Type::getInt()}, false, ParameterListKind::Typed));

    SECTION("Member lookup through dot and arrow infers member types and preserves qualifiers") {
        TypeChecker tc(table);

        CHECK(tc.inferType(*makeParser("value.i").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("value.f").parseExpression())->isFloat());
        CHECK(tc.inferType(*makeParser("value.c").parseExpression())->isChar());

        CHECK(tc.inferType(*makeParser("ptr->i").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("ptr->f").parseExpression())->isFloat());
        CHECK(tc.inferType(*makeParser("ptr->c").parseExpression())->isChar());

        auto cvI = tc.inferType(*makeParser("cv.i").parseExpression());
        auto cpI = tc.inferType(*makeParser("cp->i").parseExpression());
        REQUIRE(cvI != nullptr);
        REQUIRE(cpI != nullptr);
        CHECK(cvI->toString() == "const int");
        CHECK(cpI->toString() == "const int");

        // Lvalue writes, address-of, and array indexing
        CHECK(tc.inferType(*makeParser("value.i = 10").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("ptr->f = 2.5").parseExpression())->isFloat());
        CHECK(tc.inferType(*makeParser("&value.i").parseExpression())->toString() == "int*");
        CHECK(tc.inferType(*makeParser("&ptr->c").parseExpression())->toString() == "char*");
        CHECK(tc.inferType(*makeParser("value.values[0]").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("ptr->values[0] = 5").parseExpression())->isInt());

        CHECK_FALSE(tc.hasErrors());
        CHECK_FALSE(ud->unionType()->hasComputedLayout());
        CHECK(ud->unionType()->size() == 0);
    }

    SECTION("Unknown members, const writes, non-union bases, and malformed UnionType reject cleanly") {
        for (const char* badMember : {"value.unknownField", "ptr->unknownField", "value.I"}) {
            INFO("Expression: " << badMember);
            TypeChecker tc(table);
            CHECK(tc.inferType(*makeParser(badMember).parseExpression()) == nullptr);
            CHECK(tc.hasErrors());
            REQUIRE(tc.errorCount() == 1);
            CHECK(tc.diagnostics()[0].message.find("union Data") != std::string::npos);
            CHECK(tc.diagnostics()[0].message.find("no member") != std::string::npos);
        }

        for (const char* constWrite : {"cv.i = 1", "cp->i = 1", "value.id = 1"}) {
            TypeChecker tc(table);
            CHECK(tc.inferType(*makeParser(constWrite).parseExpression()) == nullptr);
            CHECK(tc.hasErrors());
        }

        // Undeclared base does not trigger duplicate member diagnostics
        UndeclaredChecker uc(table);
        CHECK_FALSE(uc.check(*makeParser("missing->i").parseExpression()));
        REQUIRE(uc.errorCount() == 1);

        // CallChecker and ReturnChecker integrate cleanly
        CallChecker cc(table);
        CHECK(cc.check(*makeParser("takeInt(value.i)").parseExpression()));
        CHECK(cc.check(*makeParser("takeInt(ptr->i)").parseExpression()));
        CHECK_FALSE(cc.hasErrors());

        auto retOk = makeParser("return ptr->i;").parseReturnStatement();
        REQUIRE(retOk != nullptr);
        ReturnChecker rc(table);
        CHECK(rc.checkReturn(*retOk, *Type::getInt(), "getI"));
        CHECK_FALSE(rc.hasErrors());
    }
}
