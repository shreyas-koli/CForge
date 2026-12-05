#include <catch2/catch.hpp>

#include "ast/ast.h"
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
// DAY 68A TESTS — Union Lexing, UnionDecl AST, Tag Namespace & Declarations
// =============================================================================

TEST_CASE("UnionDecl: Lexer recognizes union keyword while preserving identifiers and operators", "[lexer][union][union_decl][day68][day68a]") {
    auto kwToks = Lexer("union unionValue unionName").tokenize();
    REQUIRE(kwToks.size() == 4);
    CHECK(kwToks[0].type == TokenType::Keyword);
    CHECK(kwToks[0].lexeme == "union");
    CHECK(kwToks[1].type == TokenType::Identifier);
    CHECK(kwToks[1].lexeme == "unionValue");
    CHECK(kwToks[2].type == TokenType::Identifier);
    CHECK(kwToks[2].lexeme == "unionName");
    CHECK(kwToks[3].type == TokenType::Eof);

    auto defToks = Lexer(
        "union Data {\n"
        "    int i;\n"
        "    float f;\n"
        "};").tokenize();
    std::vector<std::string> lexemes;
    for (const auto& t : defToks) {
        if (t.type != TokenType::Eof) lexemes.push_back(t.lexeme);
    }
    CHECK(lexemes == std::vector<std::string>{
        "union", "Data", "{", "int", "i", ";", "float", "f", ";", "}", ";"
    });

    // Preserve struct, dot, arrow, floats, and literal escaping
    auto regToks = Lexer("struct S s; s.a; p->b; 3.14; \"ok\\n\"").tokenize();
    CHECK(regToks[0].type == TokenType::Keyword);
    CHECK(regToks[0].lexeme == "struct");
    CHECK(regToks[5].type == TokenType::Punctuation);
    CHECK(regToks[5].lexeme == ".");
    CHECK(regToks[9].type == TokenType::Operator);
    CHECK(regToks[9].lexeme == "->");
    CHECK(regToks[12].type == TokenType::Float);
}

TEST_CASE("UnionDecl: Group B & C - Mandatory Data union and multiple independent union definitions", "[parser][union][union_decl][day68][day68a]") {
    const std::string src =
        "union Data {\n"
        "    int i;\n"
        "    float f;\n"
        "    char c;\n"
        "};";

    SECTION("Group B: parseUnionDeclaration and parseProgram build authoritative UnionDecl and UnionType") {
        Parser parser = makeParser(src);
        auto decl = parser.parseUnionDeclaration();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(parser.isAtEnd());

        CHECK(decl->tag() == "Data");
        CHECK(decl->name() == "Data");
        CHECK(decl->location().line == 1);
        CHECK(decl->location().column == 1);
        CHECK(decl->typeKind() == TypeKind::Union);

        const UnionType* ut = decl->unionType();
        REQUIRE(ut != nullptr);
        CHECK(ut->isUnion());
        CHECK_FALSE(ut->isStruct());
        CHECK(ut->tag() == "Data");
        CHECK(ut->toString() == "union Data");
        CHECK_FALSE(ut->hasComputedLayout());
        std::size_t outBytes = 99;
        CHECK_FALSE(ut->trySizeInBytes(outBytes));
        CHECK(outBytes == 0);
        CHECK(ut->size() == 0);

        REQUIRE(decl->memberCount() == 3);
        REQUIRE(decl->member(0) != nullptr);
        REQUIRE(decl->member(1) != nullptr);
        REQUIRE(decl->member(2) != nullptr);

        CHECK(decl->member(0)->name == "i");
        CHECK(decl->member(0)->type->isInt());
        CHECK(decl->memberLocation(0).line == 2);

        CHECK(decl->member(1)->name == "f");
        CHECK(decl->member(1)->type->isFloat());
        CHECK(decl->memberLocation(1).line == 3);

        CHECK(decl->member(2)->name == "c");
        CHECK(decl->member(2)->type->isChar());
        CHECK(decl->memberLocation(2).line == 4);

        CHECK(decl->toString().find("UnionDecl: union Data") != std::string::npos);
        std::string printed = ASTPrinter().print(decl.get());
        CHECK(printed.find("UnionDecl: union Data") != std::string::npos);
        CHECK(printed.find("int i") != std::string::npos);
        CHECK(printed.find("float f") != std::string::npos);
        CHECK(printed.find("char c") != std::string::npos);

        // parseProgram dispatches union definitions cleanly
        Parser tuParser = makeParser(src);
        auto prog = tuParser.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(tuParser.hasError());
        REQUIRE(prog->statementCount() == 1);
        const auto* ud = dynamic_cast<const UnionDecl*>(prog->statements()[0].get());
        REQUIRE(ud != nullptr);
        CHECK(ud->tag() == "Data");

        // parseDeclaration remains scoped to functions
        Parser fnParser = makeParser(src);
        CHECK(fnParser.parseDeclaration() == nullptr);
        CHECK_FALSE(fnParser.hasError());
        CHECK(fnParser.peek().lexeme == "union");
    }

    SECTION("Additional valid union definitions parse cleanly") {
        Parser parser = makeParser(
            "union Number {\n"
            "    int integerValue;\n"
            "    double floatingValue;\n"
            "};\n"
            "union Value {\n"
            "    char character;\n"
            "    int integer;\n"
            "};");
        auto prog = parser.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(parser.hasError());
        REQUIRE(prog->statementCount() == 2);

        const auto* n = dynamic_cast<const UnionDecl*>(prog->statements()[0].get());
        const auto* v = dynamic_cast<const UnionDecl*>(prog->statements()[1].get());
        REQUIRE(n != nullptr);
        REQUIRE(v != nullptr);
        CHECK(n->tag() == "Number");
        CHECK(n->member(1)->type->isDouble());
        CHECK(v->tag() == "Value");
        CHECK(n->unionType()->identityId() != v->unionType()->identityId());
    }

    SECTION("Group C: Structurally identical unions receive distinct nominal identities") {
        Parser parser = makeParser(
            "union A {\n"
            "    int value;\n"
            "};\n"
            "union B {\n"
            "    int value;\n"
            "};");
        auto prog = parser.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(parser.hasError());
        REQUIRE(prog->statementCount() == 2);

        const auto* uA = dynamic_cast<const UnionDecl*>(prog->statements()[0].get());
        const auto* uB = dynamic_cast<const UnionDecl*>(prog->statements()[1].get());
        REQUIRE(uA != nullptr);
        REQUIRE(uB != nullptr);
        CHECK(*uA->unionType() != *uB->unionType());
        CHECK(uA->unionType()->identityId() != uB->unionType()->identityId());
    }
}

TEST_CASE("UnionDecl: Group D & E - Shared C tag namespace and union object declarations", "[parser][union][union_decl][day68][day68a]") {
    SECTION("Group D: Duplicate union and cross-kind struct/union conflicts fail cleanly") {
        // Duplicate union
        {
            Parser p = makeParser("union Data { int i; }; union Data { float f; };");
            CHECK(p.parseProgram() == nullptr);
            CHECK(p.hasError());
            CHECK(p.hasUnionTag("Data")); // Original definition preserved
            CHECK(p.errorMessage().find("Redefinition") != std::string::npos);
        }

        // struct then union with same tag
        {
            Parser p = makeParser("struct Data { int value; }; union Data { float value; };");
            CHECK(p.parseProgram() == nullptr);
            CHECK(p.hasError());
            CHECK(p.hasStructTag("Data"));
            CHECK_FALSE(p.hasUnionTag("Data"));
        }

        // union then struct with same tag
        {
            Parser p = makeParser("union Data { float value; }; struct Data { int value; };");
            CHECK(p.parseProgram() == nullptr);
            CHECK(p.hasError());
            CHECK(p.hasUnionTag("Data"));
            CHECK_FALSE(p.hasStructTag("Data"));
        }

        // Wrong tag category lookup: struct tag cannot satisfy union object, or vice versa
        {
            Parser p = makeParser("struct Data { int value; }; union Data obj;");
            CHECK(p.parseProgram() == nullptr);
            CHECK(p.hasError());
            CHECK(p.errorMessage().find("not 'union'") != std::string::npos);
        }
        {
            Parser p = makeParser("union Data { int value; }; struct Data obj;");
            CHECK(p.parseProgram() == nullptr);
            CHECK(p.hasError());
            CHECK(p.errorMessage().find("not 'struct'") != std::string::npos);
        }
    }

    SECTION("Group D: Tag namespace and ordinary identifiers remain separated") {
        Parser p = makeParser(
            "union Data {\n"
            "    int value;\n"
            "};\n"
            "union Data Data;");
        auto prog = p.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(p.hasError());
        REQUIRE(prog->statementCount() == 2);

        const auto* ud = dynamic_cast<const UnionDecl*>(prog->statements()[0].get());
        const auto* vd = dynamic_cast<const VarDecl*>(prog->statements()[1].get());
        REQUIRE(ud != nullptr);
        REQUIRE(vd != nullptr);
        CHECK(vd->name() == "Data");
        CHECK(vd->typeShared().get() == ud->unionType());

        SymbolTable table;
        table.populate(*prog);
        CHECK(table.contains("Data"));
        CHECK_FALSE(table.contains("value")); // Member names are not global variables
    }

    SECTION("Group E: Union object, qualifier, pointer, and array-of-pointer declarations") {
        Parser p = makeParser(
            "union Data {\n"
            "    int i;\n"
            "    float f;\n"
            "    char c;\n"
            "};\n"
            "\n"
            "union Data value;\n"
            "const union Data cv;\n"
            "volatile union Data vv;\n"
            "union Data *ptr;\n"
            "const union Data *cp;\n"
            "union Data *const pc;\n"
            "union Data *ptrs[4];");
        auto prog = p.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(p.hasError());
        CHECK(p.isAtEnd());
        REQUIRE(prog->statementCount() == 8);

        const auto* ud = dynamic_cast<const UnionDecl*>(prog->statements()[0].get());
        REQUIRE(ud != nullptr);

        auto varAt = [&](std::size_t idx, const char* expectedName) -> const VarDecl* {
            const auto* vd = dynamic_cast<const VarDecl*>(prog->statements()[idx].get());
            REQUIRE(vd != nullptr);
            CHECK(vd->name() == expectedName);
            CHECK_FALSE(vd->hasInitializer());
            return vd;
        };

        const VarDecl* vValue = varAt(1, "value");
        CHECK(vValue->typeKind() == TypeKind::Union);
        CHECK(vValue->typeShared().get() == ud->unionType());
        CHECK(vValue->type()->toString() == "union Data");
        CHECK(vValue->type()->size() == 0);

        const VarDecl* vCv = varAt(2, "cv");
        CHECK(vCv->type()->isUnion());
        CHECK(vCv->type()->isConst());
        CHECK(vCv->type()->toString() == "const union Data");
        CHECK(static_cast<const UnionType*>(vCv->type())->identityId() == ud->unionType()->identityId());

        const VarDecl* vVv = varAt(3, "vv");
        CHECK(vVv->type()->isUnion());
        CHECK(vVv->type()->isVolatile());
        CHECK(vVv->type()->toString() == "volatile union Data");

        const VarDecl* vPtr = varAt(4, "ptr");
        const auto* ptrTy = dynamic_cast<const PointerType*>(vPtr->type());
        REQUIRE(ptrTy != nullptr);
        CHECK(ptrTy->pointeeType() == ud->unionType());
        CHECK(ptrTy->toString() == "union Data*");

        const VarDecl* vCp = varAt(5, "cp");
        const auto* cpTy = dynamic_cast<const PointerType*>(vCp->type());
        REQUIRE(cpTy != nullptr);
        CHECK(cpTy->pointeeType()->isConst());
        CHECK(cpTy->toString() == "const union Data*");

        const VarDecl* vPc = varAt(6, "pc");
        const auto* pcTy = dynamic_cast<const PointerType*>(vPc->type());
        REQUIRE(pcTy != nullptr);
        CHECK(pcTy->isConst());
        CHECK(pcTy->pointeeType() == ud->unionType());

        const VarDecl* vPtrs = varAt(7, "ptrs");
        const auto* arrTy = dynamic_cast<const ArrayType*>(vPtrs->type());
        REQUIRE(arrTy != nullptr);
        CHECK(arrTy->arraySize() == 4);
        CHECK(arrTy->hasValidSize());
        CHECK(arrTy->toString() == "union Data*[4]");

        // TypeChecker validates union variable/pointer declarations cleanly
        TypeChecker tc;
        CHECK(tc.check(*prog));
        CHECK_FALSE(tc.hasErrors());
    }
}

TEST_CASE("UnionDecl: Group F & G - Malformed syntax, unsupported forms, and valid member kinds", "[parser][union][union_decl][day68][day68a]") {
    SECTION("Group G: Qualified, pointer, void*, and fixed-size array union members") {
        Parser p = makeParser(
            "union Composite {\n"
            "    const int id;\n"
            "    volatile int status;\n"
            "    int *ip;\n"
            "    char *cp;\n"
            "    void *raw;\n"
            "    char bytes[16];\n"
            "    int values[4];\n"
            "    int matrix[2][3];\n"
            "};");
        auto decl = p.parseUnionDeclaration();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(p.hasError());
        REQUIRE(decl->memberCount() == 8);
        CHECK(decl->member(0)->type->toString() == "const int");
        CHECK(decl->member(1)->type->toString() == "volatile int");
        CHECK(decl->member(2)->type->toString() == "int*");
        CHECK(decl->member(3)->type->toString() == "char*");
        CHECK(decl->member(4)->type->toString() == "void*");
        CHECK(decl->member(5)->type->toString() == "char[16]");
        CHECK(decl->member(6)->type->toString() == "int[4]");
        CHECK(decl->member(7)->type->toString() == "int[2][3]");
    }

    SECTION("Group F: Malformed definitions fail with diagnostics and do not register broken tags") {
        const std::vector<const char*> badCases = {
            "union { int value; };",
            "union Data int value; };",
            "union Data { int value;",
            "union Data { int value };",
            "union Data { int value; }",
            "union Data { int; };",
            "union Data { int value; float value; };",
            "union Data { void value; };",
            "union Empty {};",
            "union Data { int value = 10; };",
            "union Missing value;",
            "union Data { int values[0]; };",
            "union Data { int huge[99999999999999999999]; };",
            "union Data;",
            "union Data { int value; } obj;"
        };

        for (const char* src : badCases) {
            INFO("Source: " << src);
            Parser p = makeParser(src);
            auto prog = p.parseProgram();
            CHECK(prog == nullptr);
            CHECK(p.hasError());
            CHECK_FALSE(p.errorMessage().empty());
            CHECK_FALSE(p.hasUnionTag("Data"));
            CHECK_FALSE(p.hasUnionTag("Empty"));
        }

        // Unsupported union array declaration and union value initialization
        {
            Parser p = makeParser("union Data { int i; }; union Data arr[2];");
            CHECK(p.parseProgram() == nullptr);
            CHECK(p.hasError());
            CHECK(p.errorMessage().find("without computed layout") != std::string::npos);
        }
        {
            Parser p = makeParser("union Data { int i; }; union Data u = 0;");
            CHECK(p.parseProgram() == nullptr);
            CHECK(p.hasError());
            CHECK(p.errorMessage().find("Union initialization") != std::string::npos);
        }
    }
}
