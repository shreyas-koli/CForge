#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/enum_decl.h"
#include "ast/function.h"
#include "ast/printer.h"
#include "ast/struct_decl.h"
#include "ast/typedef_decl.h"
#include "ast/union_decl.h"
#include "ast/var_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "types/type.h"

#include <string>
#include <vector>

static Parser makeParser(const std::string& src) {
    Lexer lexer(src);
    return Parser(lexer.tokenize());
}

// =============================================================================
// DAY 69A TESTS — Typedef Lexing, Parsing, Resolution & Malformed Cases
// =============================================================================

TEST_CASE("TypedefParser: Lexer and Group A mandatory 'typedef int number; number x;'", "[lexer][parser][typedef][typedef_decl][typedef_resolution][day69][day69a]") {
    SECTION("Lexer recognizes typedef keyword while keeping typedefName/typeDefinition identifiers") {
        auto toks = Lexer("typedef typedefName typeDefinition").tokenize();
        REQUIRE(toks.size() == 4);
        CHECK(toks[0].type == TokenType::Keyword);
        CHECK(toks[0].lexeme == "typedef");
        CHECK(toks[1].type == TokenType::Identifier);
        CHECK(toks[1].lexeme == "typedefName");
        CHECK(toks[2].type == TokenType::Identifier);
        CHECK(toks[2].lexeme == "typeDefinition");
        CHECK(toks[3].type == TokenType::Eof);

        // typedef alias names remain Identifiers lexically
        auto declToks = Lexer("typedef int number; number x;").tokenize();
        REQUIRE(declToks.size() == 8);
        CHECK(declToks[0].type == TokenType::Keyword);
        CHECK(declToks[2].type == TokenType::Identifier);
        CHECK(declToks[4].type == TokenType::Identifier);
    }

    SECTION("Mandatory typedef int number; number x; parses cleanly") {
        Parser p = makeParser("typedef int number;\nnumber x;");
        auto prog = p.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(p.hasError());
        CHECK(p.isAtEnd());
        REQUIRE(prog->statementCount() == 2);

        const auto* td = dynamic_cast<const TypedefDecl*>(prog->statements()[0].get());
        const auto* vd = dynamic_cast<const VarDecl*>(prog->statements()[1].get());
        REQUIRE(td != nullptr);
        REQUIRE(vd != nullptr);

        CHECK(td->name() == "number");
        CHECK(td->aliasName() == "number");
        CHECK(td->location().line == 1);
        CHECK(td->nameLocation().line == 1);
        CHECK(td->typeKind() == TypeKind::Int);
        REQUIRE(td->aliasedType() != nullptr);
        CHECK(*td->aliasedType() == *Type::getInt());

        CHECK(vd->name() == "x");
        CHECK(vd->location().line == 2);
        REQUIRE(vd->type() != nullptr);
        CHECK(*vd->type() == *Type::getInt());
        CHECK_FALSE(vd->hasInitializer());

        std::string printed = ASTPrinter().print(prog.get());
        CHECK(printed.find("TypedefDecl: number") != std::string::npos);
        CHECK(printed.find("Aliased type: int") != std::string::npos);
        CHECK(printed.find("VarDecl: int x") != std::string::npos);
    }
}

TEST_CASE("TypedefParser: Group B/C/D/E/F/G - Primitives, chaining, tags, pointers, qualifiers, and arrays", "[parser][typedef][typedef_decl][typedef_resolution][day69][day69a]") {
    SECTION("Group B & C: Primitive aliases and alias chaining resolve to canonical primitives") {
        Parser p = makeParser(
            "typedef int Number;\n"
            "typedef char Character;\n"
            "typedef float Real;\n"
            "typedef double Measurement;\n"
            "typedef Number Count;\n"
            "typedef Count Index;\n"
            "Character c;\n"
            "Real r;\n"
            "Measurement m;\n"
            "Index idx;");
        auto prog = p.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(p.hasError());
        REQUIRE(prog->statementCount() == 10);

        const auto* vC = dynamic_cast<const VarDecl*>(prog->statements()[6].get());
        const auto* vR = dynamic_cast<const VarDecl*>(prog->statements()[7].get());
        const auto* vM = dynamic_cast<const VarDecl*>(prog->statements()[8].get());
        const auto* vI = dynamic_cast<const VarDecl*>(prog->statements()[9].get());
        REQUIRE(vC != nullptr);
        REQUIRE(vR != nullptr);
        REQUIRE(vM != nullptr);
        REQUIRE(vI != nullptr);
        CHECK(vC->type()->isChar());
        CHECK(vR->type()->isFloat());
        CHECK(vM->type()->isDouble());
        CHECK(*vI->type() == *Type::getInt());
    }

    SECTION("Group D: Tagged typedef aliases preserve original Struct, Union, and Enum identities") {
        Parser p = makeParser(
            "struct Student { int age; char grade; };\n"
            "union Data { int i; float f; };\n"
            "enum Color { RED, GREEN, BLUE };\n"
            "typedef struct Student Student;\n"
            "typedef union Data Data;\n"
            "typedef enum Color Color;\n"
            "Student s;\n"
            "struct Student origS;\n"
            "Data d;\n"
            "Color selected;");
        auto prog = p.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(p.hasError());
        REQUIRE(prog->statementCount() == 10);

        const auto* sd = dynamic_cast<const StructDecl*>(prog->statements()[0].get());
        const auto* ud = dynamic_cast<const UnionDecl*>(prog->statements()[1].get());
        const auto* ed = dynamic_cast<const EnumDecl*>(prog->statements()[2].get());
        const auto* vS = dynamic_cast<const VarDecl*>(prog->statements()[6].get());
        const auto* vOrig = dynamic_cast<const VarDecl*>(prog->statements()[7].get());
        const auto* vD = dynamic_cast<const VarDecl*>(prog->statements()[8].get());
        const auto* vC = dynamic_cast<const VarDecl*>(prog->statements()[9].get());
        REQUIRE(sd != nullptr);
        REQUIRE(ud != nullptr);
        REQUIRE(ed != nullptr);
        REQUIRE(vS != nullptr);
        REQUIRE(vOrig != nullptr);
        REQUIRE(vD != nullptr);
        REQUIRE(vC != nullptr);

        CHECK(vS->typeShared().get() == sd->structType());
        CHECK(vOrig->typeShared().get() == sd->structType());
        CHECK(vD->typeShared().get() == ud->unionType());
        CHECK(vC->typeShared().get() == ed->enumType());
    }

    SECTION("Group E, F & G: Pointer aliases, qualifier composition, and array aliases") {
        Parser p = makeParser(
            "struct Student { int age; };\n"
            "typedef int Number;\n"
            "typedef int *IntPtr;\n"
            "typedef const int *ConstIntPtr;\n"
            "typedef struct Student *StudentPtr;\n"
            "typedef int Row[5];\n"
            "typedef struct Student Student;\n"
            "const Number cv = 5;\n"
            "IntPtr p;\n"
            "IntPtr *pp;\n"
            "const IntPtr fixedPtr;\n"
            "ConstIntPtr cp;\n"
            "const Student *csPtr;\n"
            "StudentPtr spArr[4];\n"
            "Row r;\n"
            "Row matrix[3];");
        auto prog = p.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(p.hasError());
        REQUIRE(prog->statementCount() == 16);

        const auto* sd = dynamic_cast<const StructDecl*>(prog->statements()[0].get());
        REQUIRE(sd != nullptr);

        auto varAt = [&](std::size_t i) -> const VarDecl* {
            const auto* vd = dynamic_cast<const VarDecl*>(prog->statements()[i].get());
            REQUIRE(vd != nullptr);
            return vd;
        };

        CHECK(varAt(7)->type()->isConst());
        CHECK(varAt(7)->type()->isInt());
        CHECK(varAt(8)->type()->toString() == "int*");
        CHECK(varAt(9)->type()->toString() == "int**");

        const auto* fixedTy = dynamic_cast<const PointerType*>(varAt(10)->type());
        REQUIRE(fixedTy != nullptr);
        CHECK(fixedTy->isConst());
        CHECK_FALSE(fixedTy->pointeeType()->isConst());
        CHECK(fixedTy->toString() == "int* const");

        const auto* cpTy = dynamic_cast<const PointerType*>(varAt(11)->type());
        REQUIRE(cpTy != nullptr);
        CHECK_FALSE(cpTy->isConst());
        CHECK(cpTy->pointeeType()->isConst());
        CHECK(cpTy->toString() == "const int*");

        const auto* csTy = dynamic_cast<const PointerType*>(varAt(12)->type());
        REQUIRE(csTy != nullptr);
        CHECK(csTy->pointeeType()->isConst());
        CHECK(static_cast<const StructType*>(csTy->pointeeType())->identityId() == sd->structType()->identityId());

        CHECK(varAt(13)->type()->toString() == "struct Student*[4]");
        CHECK(varAt(14)->type()->toString() == "int[5]");
        CHECK(varAt(15)->type()->toString() == "int[3][5]");
    }
}

TEST_CASE("TypedefParser: Group H, I & M - Scope/visibility, permitted redecl, and malformed inputs", "[parser][typedef][typedef_decl][day69][day69a]") {
    SECTION("Group H/I: Permitted equivalent typedef, declarator same spelling, inner shadowing, and function use") {
        Parser pSame = makeParser("typedef int Number; typedef int Number; Number x;");
        auto progSame = pSame.parseProgram();
        REQUIRE(progSame != nullptr);
        CHECK_FALSE(pSame.hasError());
        REQUIRE(progSame->statementCount() == 3);

        // Declarator identifier with same spelling as typedef is not misconsumed as type specifier
        Parser pDeclSame = makeParser("typedef int calculate; int calculate();");
        auto progDeclSame = pDeclSame.parseProgram();
        REQUIRE(progDeclSame != nullptr);
        CHECK_FALSE(pDeclSame.hasError());
        REQUIRE(progDeclSame->statementCount() == 2);
        CHECK(dynamic_cast<const Function*>(progDeclSame->statements()[1].get()) != nullptr);

        // Inner block ordinary variable hides outer typedef name
        Parser pScope = makeParser("typedef int Number; { int Number; if (Number + 1) {} } Number outerVar;");
        auto td = pScope.parseTypedefDeclaration();
        auto blk = pScope.parseCompoundStatement();
        auto outerVar = pScope.parseVarDecl();
        REQUIRE(td != nullptr);
        REQUIRE(blk != nullptr);
        REQUIRE(outerVar != nullptr);
        CHECK_FALSE(pScope.hasError());
        CHECK(pScope.isTypedefName("Number"));
        CHECK(outerVar->type()->isInt());

        // Separate parser instances never share typedef aliases
        Parser pIsolated = makeParser("Number x;");
        CHECK(pIsolated.parseProgram() == nullptr);
        CHECK(pIsolated.hasError());

        // Later typedef cannot retroactively make earlier declaration valid
        Parser pOrder = makeParser("Number x; typedef int Number;");
        CHECK(pOrder.parseProgram() == nullptr);
        CHECK(pOrder.hasError());
    }

    SECTION("Group M: Malformed and deferred typedef inputs reject cleanly without leaking aliases") {
        const std::vector<const char*> badCases = {
            "typedef ;",
            "typedef int;",
            "typedef int Broken",
            "typedef Unknown Broken;",
            "typedef int Broken = 10;",
            "typedef static int Broken;",
            "static typedef int Broken;",
            "typedef int Broken; typedef float Broken;",
            "struct Data { int value; }; typedef union Data Alias;",
            "typedef struct Missing Missing;",
            "typedef int Invalid[0];",
            "typedef int (*FunctionPtr)(int);",
            "typedef struct Student { int age; } Broken;",
            "typedef struct { int age; } Broken;",
            "typedef int Broken, Second;",
            "struct Student { int age; }; typedef struct Student Broken; Broken vals[5];"
        };

        for (const char* src : badCases) {
            INFO("Source: " << src);
            Parser p = makeParser(src);
            CHECK(p.parseProgram() == nullptr);
            CHECK(p.hasError());
            CHECK_FALSE(p.errorMessage().empty());
        }

        // Failed definition specifically does not register Broken
        Parser pBroken = makeParser("typedef int Broken");
        CHECK(pBroken.parseProgram() == nullptr);
        CHECK_FALSE(pBroken.isTypedefName("Broken"));

        // Ordinary variable cannot be used as a declaration specifier
        Parser pOrdVar = makeParser("{ int value; value x; }");
        CHECK(pOrdVar.parseCompoundStatement() == nullptr);
        CHECK(pOrdVar.hasError());
    }
}
