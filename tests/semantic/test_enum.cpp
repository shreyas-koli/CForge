#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/enum_decl.h"
#include "ast/program.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/checks/call_check.h"
#include "semantic/checks/redeclaration.h"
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

static std::unique_ptr<Program> parseProgramOrFail(const std::string& tuSrc) {
    Parser parser = makeParser(tuSrc);
    auto prog = parser.parseProgram();
    REQUIRE(prog != nullptr);
    REQUIRE_FALSE(parser.hasError());
    return prog;
}

// =============================================================================
// DAY 68B TESTS — Enumerator Symbols, Non-Lvalue Rules, Integer & Checkers
// =============================================================================

TEST_CASE("EnumSemantic: Group I - EnumConstant SymbolTable integration and namespace rules", "[semantic][enum][enum_constants][undeclared][redeclaration][day68][day68b]") {
    auto prog = parseProgramOrFail(
        "enum Color {\n"
        "    RED,\n"
        "    GREEN,\n"
        "    BLUE\n"
        "};\n"
        "enum Color selected;");

    SymbolTable table;
    table.populate(*prog);

    SECTION("Mandatory RED=0, GREEN=1, BLUE=2 symbols enter ordinary table without leaking tag") {
        CHECK_FALSE(table.contains("Color")); // Tag stays out of variable table
        CHECK(table.contains("selected"));

        const Symbol* sRed = table.lookup("RED");
        const Symbol* sGreen = table.lookup("GREEN");
        const Symbol* sBlue = table.lookup("BLUE");
        const Symbol* sSelected = table.lookup("selected");
        REQUIRE(sRed != nullptr);
        REQUIRE(sGreen != nullptr);
        REQUIRE(sBlue != nullptr);
        REQUIRE(sSelected != nullptr);

        CHECK(sRed->isEnumConstant());
        CHECK_FALSE(sRed->isVariable());
        CHECK(sRed->type()->isInt());
        CHECK(sRed->enumValue() == 0);

        CHECK(sGreen->isEnumConstant());
        CHECK(sGreen->type()->isInt());
        CHECK(sGreen->enumValue() == 1);

        CHECK(sBlue->isEnumConstant());
        CHECK(sBlue->type()->isInt());
        CHECK(sBlue->enumValue() == 2);

        CHECK(sSelected->isVariable());
        CHECK(sSelected->type()->isEnum());
        CHECK(symbolKindToString(SymbolKind::EnumConstant) == std::string("EnumConstant"));
        CHECK(sGreen->toString().find("EnumConstant") != std::string::npos);
        CHECK(sGreen->toString().find("value=1") != std::string::npos);
    }

    SECTION("Ordinary identifier collisions, declaration order, and atomic failure handling") {
        // Two enums sharing an enumerator name collide in ordinary namespace
        {
            auto dupEnum = parseProgramOrFail("enum A { VALUE }; enum B { FRESH, VALUE };");
            RedeclarationChecker rc;
            CHECK_FALSE(rc.check(*dupEnum));
            CHECK(rc.hasErrors());
            REQUIRE(rc.errorCount() == 1);
            CHECK(rc.diagnostics()[0].message.find("VALUE") != std::string::npos);
            // Atomic failure: failed second enum must not register partial FRESH symbol
            CHECK_FALSE(rc.symbolTable().contains("FRESH"));
            CHECK(rc.symbolTable().contains("VALUE"));
        }

        // Enumerator colliding with variable (both orders) and function
        {
            auto enumProg1 = parseProgramOrFail("enum A { VALUE };");
            auto varDecl1 = makeParser("int VALUE;").parseVarDecl();
            REQUIRE(varDecl1 != nullptr);
            RedeclarationChecker rc1;
            CHECK(rc1.check(*enumProg1));
            CHECK_FALSE(rc1.check(*varDecl1));
            CHECK(rc1.errorCount() == 1);

            auto varDecl2 = makeParser("int VALUE;").parseVarDecl();
            auto enumProg2 = parseProgramOrFail("enum A { VALUE };");
            REQUIRE(varDecl2 != nullptr);
            RedeclarationChecker rc2;
            CHECK(rc2.check(*varDecl2));
            CHECK_FALSE(rc2.check(*enumProg2));
            CHECK(rc2.errorCount() == 1);

            auto eThenFn = parseProgramOrFail("enum A { VALUE }; void VALUE(void);");
            RedeclarationChecker rc3;
            CHECK_FALSE(rc3.check(*eThenFn));
            CHECK(rc3.errorCount() == 1);
        }

        // Declaration-order visibility: earlier initializer cannot see later enumerator
        {
            auto earlyVd = makeParser("int early = GREEN;").parseVarDecl();
            auto enumProg = parseProgramOrFail("enum Color { GREEN };");
            REQUIRE(earlyVd != nullptr);
            UndeclaredChecker uc;
            CHECK_FALSE(uc.check(*earlyVd));
            REQUIRE(uc.errorCount() == 1);
            CHECK(uc.diagnostics()[0].message.find("GREEN") != std::string::npos);
            CHECK(uc.check(*enumProg));
        }

        // Same identifier as tag and enumerator is valid in C (distinct namespaces)
        {
            auto sameTagConst = parseProgramOrFail("enum Color { Color }; enum Color item = Color;");
            UndeclaredChecker uc;
            CHECK(uc.check(*sameTagConst));
            CHECK_FALSE(uc.hasErrors());

            TypeChecker tc;
            CHECK(tc.check(*sameTagConst));
            CHECK_FALSE(tc.hasErrors());
            REQUIRE(tc.symbolTable().lookup("Color") != nullptr);
            CHECK(tc.symbolTable().lookup("Color")->isEnumConstant());
            REQUIRE(tc.symbolTable().lookup("item") != nullptr);
            CHECK(tc.symbolTable().lookup("item")->type()->isEnum());
        }
    }
}

TEST_CASE("EnumSemantic: Group J & K - Non-lvalue constants, integer semantics, and pointer rules", "[semantic][enum][enum_constants][pointer][pointer_assign][type_check][day68][day68b]") {
    auto prog = parseProgramOrFail(
        "enum Color {\n"
        "    RED,\n"
        "    GREEN,\n"
        "    BLUE\n"
        "};\n"
        "enum Other {\n"
        "    OTHER_ZERO\n"
        "};\n"
        "enum Color selected;\n"
        "const enum Color csel;\n"
        "enum Color *ptr;\n"
        "const enum Color *cp;\n"
        "enum Other *op;");

    SymbolTable table;
    table.populate(*prog);
    table.insert(Symbol::createVariable("arr", Type::getArray(Type::getInt(), 4)));
    table.insert(Symbol::createVariable("x", Type::getInt()));
    table.insert(Symbol::createVariable("ip", Type::getPointer(Type::getInt())));
    table.insert(Symbol::createVariable("chp", Type::getPointer(Type::getChar())));
    table.insert(Symbol::createVariable("vp", Type::getPointer(Type::getVoid())));

    SECTION("Group J: Enumeration constants are non-modifiable, non-addressable rvalues") {
        for (const char* badExpr : {
                "GREEN = 5", "GREEN += 1", "++GREEN", "--GREEN",
                "GREEN++", "GREEN--", "&GREEN"}) {
            INFO("Expression: " << badExpr);
            TypeChecker tc(table);
            auto e = makeParser(badExpr).parseExpression();
            REQUIRE(e != nullptr);
            CHECK(tc.inferType(*e) == nullptr);
            CHECK(tc.hasErrors());
            REQUIRE(tc.errorCount() == 1);
        }

        // Corresponding operations on enum object variable remain valid
        TypeChecker okTc(table);
        CHECK(okTc.inferType(*makeParser("selected = GREEN").parseExpression())->isEnum());
        CHECK(okTc.inferType(*makeParser("selected = 42").parseExpression())->isEnum());
        auto addrSel = okTc.inferType(*makeParser("&selected").parseExpression());
        REQUIRE(addrSel != nullptr);
        CHECK(addrSel->toString() == "enum Color*");
        CHECK(okTc.inferType(*makeParser("++selected").parseExpression())->toString() == "enum Color");
        CHECK(okTc.inferType(*makeParser("selected++").parseExpression())->toString() == "enum Color");
        CHECK(okTc.inferType(*makeParser("x = GREEN").parseExpression())->isInt());
        CHECK_FALSE(okTc.hasErrors());

        // Const enum object remains non-modifiable
        TypeChecker constTc(table);
        CHECK(constTc.inferType(*makeParser("csel = RED").parseExpression()) == nullptr);
        CHECK(constTc.hasErrors());
    }

    SECTION("Group K: Enumerator and enum object arithmetic, conditions, subscripts, and pointer rules") {
        TypeChecker tc(table);

        CHECK(tc.inferType(*makeParser("RED").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("GREEN + 1").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("BLUE * 2").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("RED == GREEN").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("selected + 1").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("selected == GREEN").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("arr[GREEN]").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("arr[selected]").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("GREEN + 2.5").parseExpression())->isDouble());

        auto ifEnum = makeParser("if (selected) {}").parseIfStatement();
        REQUIRE(ifEnum != nullptr);
        CHECK(tc.check(*ifEnum));
        CHECK_FALSE(tc.hasErrors());

        // Variable initializers (int from enumerator, enum from enumerator and scalar int)
        auto vdInt = makeParser("int val = GREEN;").parseVarDecl();
        REQUIRE(vdInt != nullptr);
        CHECK(tc.check(*vdInt));
        CHECK_FALSE(tc.hasErrors());

        auto enumInitProg = parseProgramOrFail(
            "enum Color { RED, GREEN, BLUE };\n"
            "enum Color c = GREEN;\n"
            "enum Color other = 42;");
        TypeChecker initTc;
        CHECK(initTc.check(*enumInitProg));
        CHECK_FALSE(initTc.hasErrors());

        // Pointer compatibility rules
        const Type* ptrTy = table.lookup("ptr")->type();
        const Type* cpTy = table.lookup("cp")->type();
        const Type* opTy = table.lookup("op")->type();
        const Type* ipTy = table.lookup("ip")->type();
        const Type* chpTy = table.lookup("chp")->type();
        const Type* vpTy = table.lookup("vp")->type();

        CHECK(TypeChecker::isAssignable(*ptrTy, *ptrTy));
        CHECK(TypeChecker::isAssignable(*ptrTy, *cpTy));
        CHECK_FALSE(TypeChecker::isAssignable(*cpTy, *ptrTy));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrTy, *opTy));
        CHECK_FALSE(TypeChecker::isAssignable(*opTy, *ptrTy));
        CHECK_FALSE(TypeChecker::isAssignable(*ptrTy, *chpTy));
        CHECK(TypeChecker::isAssignable(*ptrTy, *vpTy));
        CHECK(TypeChecker::isAssignable(*vpTy, *ptrTy));
        // CForge models enum as int-compatible while keeping distinct enum tags incompatible
        CHECK(TypeChecker::isAssignable(*ptrTy, *ipTy));
        CHECK(TypeChecker::isAssignable(*ipTy, *ptrTy));
    }
}

TEST_CASE("EnumSemantic: Group L - CallChecker, ReturnChecker, UndeclaredChecker & initializer propagation", "[semantic][enum][enum_constants][call_check][return_check][undeclared][day68][day68b]") {
    auto prog = parseProgramOrFail(
        "enum Color {\n"
        "    RED,\n"
        "    GREEN,\n"
        "    BLUE\n"
        "};\n"
        "enum Color selected = GREEN;");
    auto plainVd = makeParser("int plain = RED;").parseVarDecl();
    REQUIRE(plainVd != nullptr);

    UndeclaredChecker uc;
    CHECK(uc.check(*prog));
    CHECK(uc.check(*plainVd));
    CHECK_FALSE(uc.hasErrors());

    TypeChecker declTc;
    CHECK(declTc.check(*prog));
    CHECK(declTc.check(*plainVd));
    CHECK_FALSE(declTc.hasErrors());

    SymbolTable& table = declTc.symbolTable();
    table.insert(Symbol::createFunction(
        "takeInt", Type::getVoid(), {Type::getInt()}, false, ParameterListKind::Typed));

    // CallChecker: valid enumerator and enum object args; propagated non-lvalue diagnostics (DEF-002)
    {
        CallChecker ccOk(table);
        CHECK(ccOk.check(*makeParser("takeInt(GREEN)").parseExpression()));
        CHECK(ccOk.check(*makeParser("takeInt(selected)").parseExpression()));
        CHECK_FALSE(ccOk.hasErrors());

        CallChecker ccNonFn(table);
        CHECK_FALSE(ccNonFn.check(*makeParser("GREEN()").parseExpression()));
        CHECK(ccNonFn.errorCount() == 1);

        CallChecker ccBadArg(table);
        CHECK_FALSE(ccBadArg.check(*makeParser("takeInt(&GREEN)").parseExpression()));
        REQUIRE(ccBadArg.errorCount() == 1);
        CHECK(ccBadArg.diagnostics()[0].message.find("lvalue required") != std::string::npos);
    }

    // ReturnChecker: valid enumerator/enum object return; propagated diagnostic (DEF-002B)
    {
        auto retConst = makeParser("return GREEN;").parseReturnStatement();
        auto retObj = makeParser("return selected;").parseReturnStatement();
        auto retBad = makeParser("return (GREEN = 3);").parseReturnStatement();
        REQUIRE(retConst != nullptr);
        REQUIRE(retObj != nullptr);
        REQUIRE(retBad != nullptr);

        ReturnChecker rcOk(table);
        CHECK(rcOk.checkReturn(*retConst, *Type::getInt(), "getColor"));
        CHECK(rcOk.checkReturn(*retObj, *Type::getInt(), "getColor"));
        CHECK_FALSE(rcOk.hasErrors());

        ReturnChecker rcBad(table);
        CHECK_FALSE(rcBad.checkReturn(*retBad, *Type::getInt(), "getColor"));
        REQUIRE(rcBad.errorCount() == 1);
        CHECK(rcBad.diagnostics()[0].message.find("not assignable") != std::string::npos);
    }
}
