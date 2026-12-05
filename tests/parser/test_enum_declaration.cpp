#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/enum_decl.h"
#include "ast/printer.h"
#include "ast/struct_decl.h"
#include "ast/union_decl.h"
#include "ast/var_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/symbol_table.h"
#include "semantic/type_checker.h"
#include "types/type.h"

#include <cstddef>
#include <limits>
#include <string>
#include <vector>

static Parser makeParser(const std::string& src) {
    Lexer lexer(src);
    return Parser(lexer.tokenize());
}

// =============================================================================
// DAY 68B TESTS — Enum Lexing, EnumDecl AST, Value Rules, Tags & Objects
// =============================================================================

TEST_CASE("EnumDecl: Lexer recognizes enum keyword and preserves identifiers", "[lexer][enum][enum_decl][day68][day68b]") {
    auto toks = Lexer("enum enumerator enumValue").tokenize();
    REQUIRE(toks.size() == 4);
    CHECK(toks[0].type == TokenType::Keyword);
    CHECK(toks[0].lexeme == "enum");
    CHECK(toks[1].type == TokenType::Identifier);
    CHECK(toks[1].lexeme == "enumerator");
    CHECK(toks[2].type == TokenType::Identifier);
    CHECK(toks[2].lexeme == "enumValue");
    CHECK(toks[3].type == TokenType::Eof);

    // Preserve struct, union, dot, arrow, signed integers, floats, and escapes
    auto mix = Lexer("struct S; union U; enum Color { FAILURE = -1 }; a.b; p->c; 3.14; \"\\n\"").tokenize();
    CHECK(mix[0].type == TokenType::Keyword);
    CHECK(mix[3].type == TokenType::Keyword);
    CHECK(mix[6].type == TokenType::Keyword);
}

TEST_CASE("EnumDecl: Group B & C - Mandatory Color enum definition and automatic values", "[parser][enum][enum_decl][day68][day68b]") {
    const std::string src =
        "enum Color {\n"
        "    RED,\n"
        "    GREEN,\n"
        "    BLUE\n"
        "};";

    SECTION("parseEnumDeclaration builds authoritative EnumDecl and EnumType") {
        Parser parser = makeParser(src);
        auto decl = parser.parseEnumDeclaration();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(parser.isAtEnd());

        CHECK(decl->tag() == "Color");
        CHECK(decl->name() == "Color");
        CHECK(decl->location().line == 1);
        CHECK(decl->location().column == 1);
        CHECK(decl->typeKind() == TypeKind::Enum);

        const EnumType* et = decl->enumType();
        REQUIRE(et != nullptr);
        CHECK(et->isEnum());
        CHECK(et->tag() == "Color");
        CHECK(et->toString() == "enum Color");
        CHECK(et->size() == Type::getInt()->size());

        REQUIRE(decl->enumeratorCount() == 3);
        CHECK(decl->enumerator(0)->name == "RED");
        CHECK(decl->enumerator(0)->value == 0);
        CHECK(decl->enumeratorLocation(0).line == 2);

        CHECK(decl->enumerator(1)->name == "GREEN");
        CHECK(decl->enumerator(1)->value == 1);
        CHECK(decl->enumeratorLocation(1).line == 3);

        CHECK(decl->enumerator(2)->name == "BLUE");
        CHECK(decl->enumerator(2)->value == 2);
        CHECK(decl->enumeratorLocation(2).line == 4);

        CHECK(decl->toString() == "EnumDecl: enum Color { RED = 0, GREEN = 1, BLUE = 2 }");
        std::string printed = ASTPrinter().print(decl.get());
        CHECK(printed.find("EnumDecl: enum Color") != std::string::npos);
        CHECK(printed.find("RED = 0") != std::string::npos);
        CHECK(printed.find("GREEN = 1") != std::string::npos);
        CHECK(printed.find("BLUE = 2") != std::string::npos);
    }

    SECTION("parseProgram dispatches enum definitions and parseDeclaration skips enum") {
        Parser p = makeParser(src);
        auto prog = p.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(p.hasError());
        REQUIRE(prog->statementCount() == 1);
        const auto* ed = dynamic_cast<const EnumDecl*>(prog->statements()[0].get());
        REQUIRE(ed != nullptr);
        CHECK(ed->tag() == "Color");

        Parser fnParser = makeParser(src);
        CHECK(fnParser.parseDeclaration() == nullptr);
        CHECK_FALSE(fnParser.hasError());
        CHECK(fnParser.peek().lexeme == "enum");
    }
}

TEST_CASE("EnumDecl: Group D & E - Explicit values, negative resets, trailing commas, and boundaries", "[parser][enum][enum_decl][day68][day68b]") {
    SECTION("Group D: Positive resets, negative resets, duplicate values, and trailing comma") {
        Parser p1 = makeParser(
            "enum Status {\n"
            "    SUCCESS = 0,\n"
            "    WARNING = 5,\n"
            "    ERROR,\n"
            "    FATAL = 100,\n"
            "    UNKNOWN\n"
            "};");
        auto d1 = p1.parseEnumDeclaration();
        REQUIRE(d1 != nullptr);
        REQUIRE(d1->enumeratorCount() == 5);
        CHECK(d1->enumerator(0)->value == 0);
        CHECK(d1->enumerator(1)->value == 5);
        CHECK(d1->enumerator(2)->value == 6);
        CHECK(d1->enumerator(3)->value == 100);
        CHECK(d1->enumerator(4)->value == 101);

        Parser p2 = makeParser(
            "enum Result {\n"
            "    FAILURE = -1,\n"
            "    OK,\n"
            "    RETRY,\n"
            "    EXPLICIT_POS = +7,\n"
            "    HEX_VAL = 0x10,\n"
            "    DUP_OK = 0,\n"
            "};");
        auto d2 = p2.parseEnumDeclaration();
        REQUIRE(d2 != nullptr);
        CHECK_FALSE(p2.hasError());
        REQUIRE(d2->enumeratorCount() == 6);
        CHECK(d2->enumerator(0)->value == -1);
        CHECK(d2->enumerator(1)->value == 0);
        CHECK(d2->enumerator(2)->value == 1);
        CHECK(d2->enumerator(3)->value == 7);
        CHECK(d2->enumerator(4)->value == 16);
        CHECK(d2->enumerator(5)->value == 0);
    }

    SECTION("Group E: Integer boundary maximum, minimum, reset, and overflow rejection") {
        // Valid maximum final enumerator does not falsely overflow
        {
            Parser p = makeParser("enum Maximum { MAXIMUM = 2147483647 };");
            auto decl = p.parseEnumDeclaration();
            REQUIRE(decl != nullptr);
            CHECK_FALSE(p.hasError());
            CHECK(decl->enumerator(0)->value == std::numeric_limits<int>::max());
        }

        // Valid reset after maximum succeeds
        {
            Parser p = makeParser("enum Reset { MAXIMUM = 2147483647, ZERO = 0, ONE };");
            auto decl = p.parseEnumDeclaration();
            REQUIRE(decl != nullptr);
            CHECK_FALSE(p.hasError());
            REQUIRE(decl->enumeratorCount() == 3);
            CHECK(decl->enumerator(0)->value == std::numeric_limits<int>::max());
            CHECK(decl->enumerator(1)->value == 0);
            CHECK(decl->enumerator(2)->value == 1);
        }

        // Minimum signed 32-bit value without intermediate positive overflow + increment
        {
            Parser p = makeParser("enum Minimum { MINIMUM = -2147483648, NEXT };");
            auto decl = p.parseEnumDeclaration();
            REQUIRE(decl != nullptr);
            CHECK_FALSE(p.hasError());
            REQUIRE(decl->enumeratorCount() == 2);
            CHECK(decl->enumerator(0)->value == std::numeric_limits<int>::min());
            CHECK(decl->enumerator(1)->value == std::numeric_limits<int>::min() + 1);
        }

        // Implicit increment overflow past INT_MAX rejected
        {
            Parser p = makeParser("enum Overflow { MAXIMUM = 2147483647, NEXT };");
            CHECK(p.parseEnumDeclaration() == nullptr);
            CHECK(p.hasError());
            CHECK(p.errorMessage().find("overflow") != std::string::npos);
            CHECK_FALSE(p.hasEnumTag("Overflow"));
        }

        // Explicit out-of-range constants and huge numbers rejected
        for (const char* badBound : {
                "enum InvalidPos { X = 2147483648 };",
                "enum InvalidNeg { X = -2147483649 };",
                "enum InvalidHuge { X = 99999999999999999999999 };",
                "enum InvalidNegHuge { X = -99999999999999999999999 };"}) {
            INFO("Source: " << badBound);
            Parser p = makeParser(badBound);
            CHECK(p.parseProgram() == nullptr);
            CHECK(p.hasError());
            CHECK(p.errorMessage().find("out of 'int' range") != std::string::npos);
        }
    }
}

TEST_CASE("EnumDecl: Group F, G & H - Malformed inputs, unified tags, and enum object declarations", "[parser][enum][enum_decl][day68][day68b]") {
    SECTION("Group F: Malformed enum syntax and unsupported constant expressions fail cleanly") {
        const std::vector<const char*> badCases = {
            "enum Empty {};",
            "enum { A, B };",
            "enum Broken { 123 };",
            "enum Broken { A B };",
            "enum Broken { A = };",
            "enum Broken { A = 1.5 };",
            "enum Broken { A, A };",
            "enum Broken { A, B",
            "enum Broken { A, B }",
            "enum Broken { A,, B };",
            "enum Missing selected;",
            "enum Broken { A = +foo };",
            "enum Values { A = 1 + 2 };",
            "enum Flags { READ = 1 << 0, WRITE = 1 << 1 };",
            "enum Color;",
            "enum Color { RED, GREEN } selected;"
        };

        for (const char* src : badCases) {
            INFO("Source: " << src);
            Parser p = makeParser(src);
            CHECK(p.parseProgram() == nullptr);
            CHECK(p.hasError());
            CHECK_FALSE(p.errorMessage().empty());
            CHECK_FALSE(p.hasEnumTag("Broken"));
            CHECK_FALSE(p.hasEnumTag("Values"));
            CHECK_FALSE(p.hasEnumTag("Flags"));
            CHECK_FALSE(p.hasEnumTag("Color"));
        }
    }

    SECTION("Group G: Unified struct/union/enum tag namespace and parser isolation") {
        const char* crossConflicts[] = {
            "struct Data { int x; }; enum Data { VALUE };",
            "enum Data { VALUE }; struct Data { int x; };",
            "union Data { int x; }; enum Data { VALUE };",
            "enum Data { VALUE }; union Data { int x; };",
            "enum Color { RED }; enum Color { BLUE };",
            "struct Data { int x; }; enum Data obj;",
            "union Data { int x; }; enum Data obj;",
            "enum Data { VALUE }; struct Data obj;",
            "enum Data { VALUE }; union Data obj;"
        };

        for (const char* src : crossConflicts) {
            INFO("Conflict source: " << src);
            Parser p = makeParser(src);
            CHECK(p.parseProgram() == nullptr);
            CHECK(p.hasError());
        }

        // Separate parser instances do not leak tags
        Parser pDef = makeParser("enum Color { RED };");
        REQUIRE(pDef.parseProgram() != nullptr);
        CHECK(pDef.hasEnumTag("Color"));

        Parser pOther = makeParser("enum Color selected;");
        CHECK(pOther.parseProgram() == nullptr);
        CHECK(pOther.hasError());
    }

    SECTION("Group H: Mandatory Color selected, qualifiers, pointers, arrays, and initializer") {
        Parser p = makeParser(
            "enum Color {\n"
            "    RED,\n"
            "    GREEN,\n"
            "    BLUE\n"
            "};\n"
            "enum Color selected;\n"
            "const enum Color cc;\n"
            "volatile enum Color vc;\n"
            "enum Color *ptr;\n"
            "const enum Color *cp;\n"
            "enum Color values[5];\n"
            "enum Color chosen = GREEN;");
        auto prog = p.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(p.hasError());
        CHECK(p.isAtEnd());
        REQUIRE(prog->statementCount() == 8);

        const auto* ed = dynamic_cast<const EnumDecl*>(prog->statements()[0].get());
        REQUIRE(ed != nullptr);

        auto varAt = [&](std::size_t idx, const char* name) -> const VarDecl* {
            const auto* vd = dynamic_cast<const VarDecl*>(prog->statements()[idx].get());
            REQUIRE(vd != nullptr);
            CHECK(vd->name() == name);
            return vd;
        };

        const VarDecl* vSel = varAt(1, "selected");
        CHECK(vSel->typeKind() == TypeKind::Enum);
        CHECK(vSel->typeShared().get() == ed->enumType());
        CHECK_FALSE(vSel->hasInitializer());
        CHECK(vSel->type()->toString() == "enum Color");

        const VarDecl* vCc = varAt(2, "cc");
        CHECK(vCc->type()->isEnum());
        CHECK(vCc->type()->isConst());
        CHECK(vCc->type()->toString() == "const enum Color");
        CHECK(static_cast<const EnumType*>(vCc->type())->identityId() == ed->enumType()->identityId());

        const VarDecl* vVc = varAt(3, "vc");
        CHECK(vVc->type()->isEnum());
        CHECK(vVc->type()->isVolatile());

        const VarDecl* vPtr = varAt(4, "ptr");
        const auto* ptrTy = dynamic_cast<const PointerType*>(vPtr->type());
        REQUIRE(ptrTy != nullptr);
        CHECK(ptrTy->pointeeType() == ed->enumType());

        const VarDecl* vCp = varAt(5, "cp");
        const auto* cpTy = dynamic_cast<const PointerType*>(vCp->type());
        REQUIRE(cpTy != nullptr);
        CHECK(cpTy->pointeeType()->isConst());
        CHECK(cpTy->toString() == "const enum Color*");

        const VarDecl* vArr = varAt(6, "values");
        const auto* arrTy = dynamic_cast<const ArrayType*>(vArr->type());
        REQUIRE(arrTy != nullptr);
        CHECK(arrTy->arraySize() == 5);
        CHECK(arrTy->hasValidSize());
        CHECK(arrTy->elementType() == ed->enumType());

        const VarDecl* vChosen = varAt(7, "chosen");
        CHECK(vChosen->hasInitializer());
        CHECK(vChosen->typeShared().get() == ed->enumType());
    }
}
