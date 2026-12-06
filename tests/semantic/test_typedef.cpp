#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/program.h"
#include "ast/typedef_decl.h"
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
// DAY 69A TESTS — Typedef Symbols, Namespace Collisions & Value Restrictions
// =============================================================================

TEST_CASE("TypedefSemantic: Group H & J - SymbolKind::Typedef and ordinary namespace conflicts", "[semantic][typedef][typedef_resolution][redeclaration][undeclared][day69][day69a]") {
    SECTION("Group J: Typedef registers SymbolKind::Typedef without creating runtime variable") {
        auto prog = parseProgramOrFail(
            "typedef int Number;\n"
            "Number x;");

        SymbolTable table;
        table.populate(*prog);

        const Symbol* sNum = table.lookup("Number");
        const Symbol* sX = table.lookup("x");
        REQUIRE(sNum != nullptr);
        REQUIRE(sX != nullptr);

        CHECK(sNum->isTypedef());
        CHECK_FALSE(sNum->isVariable());
        CHECK_FALSE(sNum->isFunction());
        CHECK_FALSE(sNum->isEnumConstant());
        CHECK(*sNum->type() == *Type::getInt());
        CHECK(symbolKindToString(SymbolKind::Typedef) == std::string("Typedef"));
        CHECK(sNum->toString().find("Typedef") != std::string::npos);

        CHECK(sX->isVariable());
        CHECK(*sX->type() == *Type::getInt());
    }

    SECTION("Group H: Same-scope conflicts with variables, functions, enum constants, and conflicting typedefs") {
        // Typedef vs Variable (both orders)
        {
            auto td = parseProgramOrFail("typedef int Number;");
            auto vd = makeParser("int Number;").parseVarDecl();
            REQUIRE(vd != nullptr);
            RedeclarationChecker rc;
            CHECK(rc.check(*td));
            CHECK_FALSE(rc.check(*vd));
            CHECK(rc.errorCount() == 1);

            auto vd2 = makeParser("int Number;").parseVarDecl();
            auto td2 = parseProgramOrFail("typedef int Number;");
            REQUIRE(vd2 != nullptr);
            RedeclarationChecker rc2;
            CHECK(rc2.check(*vd2));
            CHECK_FALSE(rc2.check(*td2));
            CHECK(rc2.errorCount() == 1);
            CHECK(rc2.symbolTable().lookup("Number")->isVariable()); // Not overwritten
        }

        // Typedef vs Function (both orders)
        {
            auto p1 = parseProgramOrFail("typedef int calculate; int calculate();");
            RedeclarationChecker rc1;
            CHECK_FALSE(rc1.check(*p1));
            CHECK(rc1.errorCount() == 1);

            auto p2 = parseProgramOrFail("int calculate(); typedef int calculate;");
            RedeclarationChecker rc2;
            CHECK_FALSE(rc2.check(*p2));
            CHECK(rc2.errorCount() == 1);
        }

        // Typedef vs EnumConstant (both orders)
        {
            auto p1 = parseProgramOrFail("enum Color { RED, GREEN }; typedef int RED;");
            RedeclarationChecker rc1;
            CHECK_FALSE(rc1.check(*p1));
            CHECK(rc1.errorCount() == 1);

            auto p2 = parseProgramOrFail("typedef int RED; enum Color { RED, GREEN };");
            RedeclarationChecker rc2;
            CHECK_FALSE(rc2.check(*p2));
            CHECK(rc2.errorCount() == 1);
        }

        // Permitted equivalent typedef vs conflicting separate-parsed typedef
        {
            auto pSame = parseProgramOrFail("typedef int Number; typedef int Number;");
            RedeclarationChecker rcOk;
            CHECK(rcOk.check(*pSame));
            CHECK_FALSE(rcOk.hasErrors());

            auto tdInt = makeParser("typedef int Number;").parseTypedefDeclaration();
            auto tdFlt = makeParser("typedef float Number;").parseTypedefDeclaration();
            REQUIRE(tdInt != nullptr);
            REQUIRE(tdFlt != nullptr);
            RedeclarationChecker rcDiff;
            CHECK(rcDiff.check(*tdInt));
            CHECK_FALSE(rcDiff.check(*tdFlt));
            CHECK(rcDiff.errorCount() == 1);
        }

        // Valid tag/typedef name coexistence
        {
            auto pTagReuse = parseProgramOrFail(
                "struct Student { int age; };\n"
                "typedef struct Student Student;\n"
                "union Data { int i; };\n"
                "typedef union Data Data;\n"
                "enum Color { RED, GREEN };\n"
                "typedef enum Color Color;\n"
                "Student s; Data d; Color selected;");
            RedeclarationChecker rc;
            CHECK(rc.check(*pTagReuse));
            CHECK_FALSE(rc.hasErrors());
        }
    }
}

TEST_CASE("TypedefSemantic: Group K & L - Value-expression rejection and valid alias behavior", "[semantic][typedef][type_check][call_check][return_check][day69][day69a]") {
    auto prog = parseProgramOrFail(
        "typedef int Number;\n"
        "struct Student { int age; char grade; };\n"
        "union Data { int i; float f; };\n"
        "enum Color { RED, GREEN, BLUE };\n"
        "typedef struct Student Student;\n"
        "typedef union Data Data;\n"
        "typedef enum Color Color;\n"
        "Number x = 10;\n"
        "Student s;\n"
        "Student *sp;\n"
        "const Student *cp;\n"
        "Data d;\n"
        "Data *dp;\n"
        "Color selected;");

    TypeChecker declTc;
    CHECK(declTc.check(*prog));
    CHECK_FALSE(declTc.hasErrors());

    SymbolTable& table = declTc.symbolTable();
    table.insert(Symbol::createFunction(
        "takeInt", Type::getVoid(), {Type::getInt()}, false, ParameterListKind::Typed));

    SECTION("Group K: Typedef names are rejected in every runtime value-expression context") {
        for (const char* badExpr : {
                "Number + 1", "Number = 5", "Number += 1", "++Number", "--Number",
                "Number++", "Number--", "&Number", "Student + 1", "Data + 1", "Color + 1"}) {
            INFO("Expression: " << badExpr);
            TypeChecker tc(table);
            auto e = makeParser(badExpr).parseExpression();
            REQUIRE(e != nullptr);
            CHECK(tc.inferType(*e) == nullptr);
            CHECK(tc.hasErrors());
            REQUIRE(tc.errorCount() == 1);
        }

        // DEF-002 CallChecker propagation
        CallChecker cc(table);
        CHECK_FALSE(cc.check(*makeParser("takeInt(Number)").parseExpression()));
        REQUIRE(cc.errorCount() == 1);
        CHECK(cc.diagnostics()[0].message.find("unexpected type name 'Number'") != std::string::npos);

        // DEF-002B ReturnChecker propagation
        auto retBad = makeParser("return Number;").parseReturnStatement();
        REQUIRE(retBad != nullptr);
        ReturnChecker rc(table);
        CHECK_FALSE(rc.checkReturn(*retBad, *Type::getInt(), "f"));
        REQUIRE(rc.errorCount() == 1);
        CHECK(rc.diagnostics()[0].message.find("unexpected type name 'Number'") != std::string::npos);
    }

    SECTION("Group L: Variables declared via typedef aliases retain full expression and aggregate semantics") {
        TypeChecker tc(table);

        CHECK(tc.inferType(*makeParser("x + 1").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("x = 10").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("&x").parseExpression())->toString() == "int*");
        CHECK(tc.inferType(*makeParser("++x").parseExpression())->isInt());

        CHECK(tc.inferType(*makeParser("s.age").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("s.grade").parseExpression())->isChar());
        CHECK(tc.inferType(*makeParser("sp->age").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("(*sp).grade").parseExpression())->isChar());
        CHECK(tc.inferType(*makeParser("s.age = 20").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("sp->age += 1").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("&s.age").parseExpression())->toString() == "int*");
        CHECK(tc.inferType(*makeParser("&sp->age").parseExpression())->toString() == "int*");
        CHECK(tc.inferType(*makeParser("cp->age").parseExpression())->toString() == "const int");

        CHECK(tc.inferType(*makeParser("d.i").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("dp->f").parseExpression())->isFloat());

        CHECK(tc.inferType(*makeParser("selected").parseExpression())->isEnum());
        CHECK(tc.inferType(*makeParser("GREEN").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("selected + 1").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("selected == GREEN").parseExpression())->isInt());
        CHECK(tc.inferType(*makeParser("selected = GREEN").parseExpression())->isEnum());

        CHECK_FALSE(tc.hasErrors());

        CallChecker ccOk(table);
        CHECK(ccOk.check(*makeParser("takeInt(x)").parseExpression()));
        CHECK(ccOk.check(*makeParser("takeInt(s.age)").parseExpression()));
        CHECK_FALSE(ccOk.hasErrors());

        auto retOk = makeParser("return x;").parseReturnStatement();
        REQUIRE(retOk != nullptr);
        ReturnChecker rcOk(table);
        CHECK(rcOk.checkReturn(*retOk, *Type::getInt(), "f"));
        CHECK_FALSE(rcOk.hasErrors());
    }
}
