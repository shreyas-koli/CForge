#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/printer.h"
#include "ast/struct_decl.h"
#include "ast/var_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/symbol_table.h"
#include "semantic/type_checker.h"
#include "types/type.h"

#include <cstddef>
#include <string>

static Parser makeParser(const std::string& src) {
    Lexer lexer(src);
    return Parser(lexer.tokenize());
}

// =============================================================================
// DAY 65 TESTS — Struct-Typed Variable Declarations (Phase 8)
// =============================================================================

TEST_CASE("StructObject: Group A - Mandatory struct Student object declaration", "[parser][struct][struct_object][day65]") {
    const std::string src =
        "struct Student {\n"
        "    int age;\n"
        "    char grade;\n"
        "};\n"
        "\n"
        "struct Student s;";

    Parser parser = makeParser(src);
    auto program = parser.parseProgram();
    REQUIRE(program != nullptr);
    CHECK_FALSE(parser.hasError());
    CHECK(parser.isAtEnd());
    REQUIRE(program->statementCount() == 2);

    const auto* sd = dynamic_cast<const StructDecl*>(program->statements()[0].get());
    const auto* vd = dynamic_cast<const VarDecl*>(program->statements()[1].get());
    REQUIRE(sd != nullptr);
    REQUIRE(vd != nullptr);

    CHECK(sd->tag() == "Student");
    CHECK(vd->name() == "s");
    CHECK(vd->location().line == 6);
    CHECK(vd->location().column == 1);
    CHECK_FALSE(vd->hasInitializer());
    CHECK(vd->initializer() == nullptr);

    REQUIRE(vd->type() != nullptr);
    CHECK(vd->typeKind() == TypeKind::Struct);
    CHECK(vd->type()->isStruct());
    CHECK(vd->type()->toString() == "struct Student");

    const auto* st = dynamic_cast<const StructType*>(vd->type());
    REQUIRE(st != nullptr);
    CHECK(st->tag() == "Student");
    REQUIRE(st->memberCount() == 2);
    CHECK(st->member(0)->name == "age");
    CHECK(st->member(0)->type->isInt());
    CHECK(st->member(1)->name == "grade");
    CHECK(st->member(1)->type->isChar());
    CHECK(vd->typeShared().get() == sd->structType());

    std::string printed = ASTPrinter().print(program.get());
    CHECK(printed.find("StructDecl: struct Student") != std::string::npos);
    CHECK(printed.find("VarDecl: struct Student s") != std::string::npos);
}

TEST_CASE("StructObject: Group B & C - Shared type identity and distinct struct definitions", "[parser][struct][struct_object][day65]") {
    SECTION("Group B: Multiple variables share the exact same Student StructType identity") {
        Parser parser = makeParser(
            "struct Student {\n"
            "    int age;\n"
            "    char grade;\n"
            "};\n"
            "\n"
            "struct Student s1;\n"
            "struct Student s2;");
        auto program = parser.parseProgram();
        REQUIRE(program != nullptr);
        CHECK_FALSE(parser.hasError());
        REQUIRE(program->statementCount() == 3);

        const auto* sd = dynamic_cast<const StructDecl*>(program->statements()[0].get());
        const auto* v1 = dynamic_cast<const VarDecl*>(program->statements()[1].get());
        const auto* v2 = dynamic_cast<const VarDecl*>(program->statements()[2].get());
        REQUIRE(sd != nullptr);
        REQUIRE(v1 != nullptr);
        REQUIRE(v2 != nullptr);

        CHECK(v1->name() == "s1");
        CHECK(v2->name() == "s2");
        REQUIRE(v1->type() != nullptr);
        REQUIRE(v2->type() != nullptr);

        // Same underlying shared StructType object and identityId (not reconstructed)
        CHECK(v1->typeShared().get() == sd->structType());
        CHECK(v2->typeShared().get() == sd->structType());
        CHECK(v1->typeShared().get() == v2->typeShared().get());
        CHECK(*v1->type() == *v2->type());

        const auto* st1 = dynamic_cast<const StructType*>(v1->type());
        const auto* st2 = dynamic_cast<const StructType*>(v2->type());
        REQUIRE(st1 != nullptr);
        REQUIRE(st2 != nullptr);
        CHECK(st1->identityId() == st2->identityId());
        CHECK(st1->tag() == "Student");
        REQUIRE(st1->memberCount() == 2);
    }

    SECTION("Group C: Distinct struct definitions with identical fields resolve independently") {
        Parser parser = makeParser(
            "struct A {\n"
            "    int value;\n"
            "};\n"
            "\n"
            "struct B {\n"
            "    int value;\n"
            "};\n"
            "\n"
            "struct A a;\n"
            "struct B b;");
        auto program = parser.parseProgram();
        REQUIRE(program != nullptr);
        CHECK_FALSE(parser.hasError());
        REQUIRE(program->statementCount() == 4);

        const auto* declA = dynamic_cast<const StructDecl*>(program->statements()[0].get());
        const auto* declB = dynamic_cast<const StructDecl*>(program->statements()[1].get());
        const auto* varA = dynamic_cast<const VarDecl*>(program->statements()[2].get());
        const auto* varB = dynamic_cast<const VarDecl*>(program->statements()[3].get());
        REQUIRE(declA != nullptr);
        REQUIRE(declB != nullptr);
        REQUIRE(varA != nullptr);
        REQUIRE(varB != nullptr);

        CHECK(varA->name() == "a");
        CHECK(varB->name() == "b");
        CHECK(varA->typeShared().get() == declA->structType());
        CHECK(varB->typeShared().get() == declB->structType());
        CHECK(*varA->type() != *varB->type());

        const auto* stA = dynamic_cast<const StructType*>(varA->type());
        const auto* stB = dynamic_cast<const StructType*>(varB->type());
        REQUIRE(stA != nullptr);
        REQUIRE(stB != nullptr);
        CHECK(stA->identityId() != stB->identityId());
    }
}

TEST_CASE("StructObject: Group D & E - Qualified struct objects and namespace separation", "[parser][struct][struct_object][day65]") {
    SECTION("Group D: const, volatile, and const volatile preserve Student identity") {
        Parser parser = makeParser(
            "struct Student {\n"
            "    int age;\n"
            "};\n"
            "\n"
            "const struct Student cs;\n"
            "volatile struct Student vs;\n"
            "const volatile struct Student cvs;\n"
            "struct Student s;");
        auto program = parser.parseProgram();
        REQUIRE(program != nullptr);
        CHECK_FALSE(parser.hasError());
        REQUIRE(program->statementCount() == 5);

        const auto* sd = dynamic_cast<const StructDecl*>(program->statements()[0].get());
        const auto* vcs = dynamic_cast<const VarDecl*>(program->statements()[1].get());
        const auto* vvs = dynamic_cast<const VarDecl*>(program->statements()[2].get());
        const auto* vcvs = dynamic_cast<const VarDecl*>(program->statements()[3].get());
        const auto* vs = dynamic_cast<const VarDecl*>(program->statements()[4].get());
        REQUIRE(sd != nullptr);
        REQUIRE(vcs != nullptr);
        REQUIRE(vvs != nullptr);
        REQUIRE(vcvs != nullptr);
        REQUIRE(vs != nullptr);

        CHECK(vcs->isConst());
        CHECK_FALSE(vcs->isVolatile());
        CHECK(vcs->type()->toString() == "const struct Student");

        CHECK_FALSE(vvs->isConst());
        CHECK(vvs->isVolatile());
        CHECK(vvs->type()->toString() == "volatile struct Student");

        CHECK(vcvs->isConst());
        CHECK(vcvs->isVolatile());
        CHECK(vcvs->type()->toString() == "const volatile struct Student");

        CHECK_FALSE(sd->structType()->isQualified());
        CHECK(vs->typeShared().get() == sd->structType());

        const auto* stCs = dynamic_cast<const StructType*>(vcs->type());
        const auto* stVs = dynamic_cast<const StructType*>(vvs->type());
        const auto* stCvs = dynamic_cast<const StructType*>(vcvs->type());
        REQUIRE(stCs != nullptr);
        REQUIRE(stVs != nullptr);
        REQUIRE(stCvs != nullptr);

        CHECK(stCs->identityId() == sd->structType()->identityId());
        CHECK(stVs->identityId() == sd->structType()->identityId());
        CHECK(stCvs->identityId() == sd->structType()->identityId());

        auto stripped = vcs->type()->withConst(false);
        REQUIRE(stripped != nullptr);
        CHECK(*stripped == *sd->structType());

        auto cvStripped = vcvs->type()->withConst(false)->withVolatile(false);
        REQUIRE(cvStripped != nullptr);
        CHECK(*cvStripped == *sd->structType());
    }

    SECTION("Group E: Struct tag and variable identifier occupy distinct namespaces") {
        Parser parser = makeParser(
            "struct Student {\n"
            "    int age;\n"
            "};\n"
            "\n"
            "struct Student Student;");
        auto program = parser.parseProgram();
        REQUIRE(program != nullptr);
        CHECK_FALSE(parser.hasError());
        REQUIRE(program->statementCount() == 2);

        const auto* sd = dynamic_cast<const StructDecl*>(program->statements()[0].get());
        const auto* vd = dynamic_cast<const VarDecl*>(program->statements()[1].get());
        REQUIRE(sd != nullptr);
        REQUIRE(vd != nullptr);

        CHECK(sd->tag() == "Student");
        CHECK(vd->name() == "Student");
        CHECK(vd->typeShared().get() == sd->structType());

        SymbolTable table;
        table.populate(*program);
        CHECK(table.size() == 1);
        const Symbol* varSym = table.lookup("Student");
        REQUIRE(varSym != nullptr);
        CHECK(varSym->isVariable());
        CHECK(varSym->type() == sd->structType());
        CHECK(table.lookup("age") == nullptr);
    }
}

TEST_CASE("StructObject: Group F & G - Error handling and tag environment lifecycle", "[parser][struct][struct_object][day65]") {
    SECTION("Group F: Undefined tags, malformed declarators, duplicate definitions, and unsupported initializers fail cleanly") {
        struct NegativeCase {
            const char* label;
            const char* src;
            const char* expectedSubstring;
        };

        const NegativeCase cases[] = {
            {"Undefined struct tag", "struct Missing s;", "Undefined struct"},
            {"Qualified undefined struct tag", "const struct Missing s;", "Undefined struct"},
            {"Missing semicolon on struct variable", "struct Student { int age; }; struct Student s", "Expected ';'"},
            {"Duplicate same-scope struct definition", "struct Student { int age; }; struct Student { char grade; };", "Redefinition"},
            {"Use before definition", "struct Student s; struct Student { int age; };", "Undefined struct"},
            {"Invalid numeric tag in object decl", "struct 123 s;", "Expected struct tag identifier"},
            {"Invalid keyword tag in object decl", "struct int s;", "Expected struct tag identifier"},
            {"Unsupported forward decl with unknown tag", "struct Student;", "forward declarations"},
            {"Unsupported forward decl after definition", "struct Student { int age; }; struct Student;", "forward declarations"},
            {"Unsupported aggregate initializer", "struct Student { int age; }; struct Student s = {20};", "Struct initialization"},
            {"Unsupported object-copy initializer", "struct Student { int age; }; struct Student a; struct Student b = a;", "Struct initialization"},
            {"Combine int then struct", "struct Student { int age; }; int struct Student s;", ""},
            {"Combine struct then int", "struct Student { int age; }; struct Student int s;", "Cannot combine"}
        };

        for (const auto& tc : cases) {
            INFO("Case: " << tc.label << " | Source: " << tc.src);
            Parser parser = makeParser(tc.src);
            auto program = parser.parseProgram();
            CHECK(program == nullptr);
            CHECK(parser.hasError());
            CHECK_FALSE(parser.errorMessage().empty());
            if (tc.expectedSubstring[0] != '\0') {
                CHECK(parser.errorMessage().find(tc.expectedSubstring) != std::string::npos);
            }
        }
    }

    SECTION("Group G: Tag environment isolates failed definitions, duplicates, and separate parser instances") {
        // 1. Failed definition does not register tag
        Parser failedParser = makeParser("struct Broken { int age };");
        CHECK(failedParser.parseStructDeclaration() == nullptr);
        CHECK(failedParser.hasError());
        CHECK_FALSE(failedParser.hasStructTag("Broken"));
        CHECK(failedParser.lookupStructTag("Broken") == nullptr);

        // 2. Duplicate definition does not overwrite first type
        Parser dupParser = makeParser(
            "struct Student { int age; };\n"
            "struct Student { char grade; };");
        CHECK(dupParser.parseProgram() == nullptr);
        CHECK(dupParser.hasError());
        auto preserved = dupParser.lookupStructTag("Student");
        REQUIRE(preserved != nullptr);
        REQUIRE(preserved->memberCount() == 1);
        CHECK(preserved->member(0)->name == "age");

        // 3. Separate parser instances remain isolated
        Parser parserOne = makeParser("struct Student { int age; };");
        auto progOne = parserOne.parseProgram();
        REQUIRE(progOne != nullptr);
        CHECK(parserOne.hasStructTag("Student"));

        Parser parserTwo = makeParser("struct Student s;");
        CHECK_FALSE(parserTwo.hasStructTag("Student"));
        CHECK(parserTwo.parseProgram() == nullptr);
        CHECK(parserTwo.hasError());
        CHECK(parserTwo.errorMessage().find("Undefined struct") != std::string::npos);
    }
}

TEST_CASE("StructObject: Group H & I - Deferred layout contract, pointer declarators, and primitive regressions", "[parser][struct][struct_object][day65]") {
    SECTION("Group H: Deferred layout remains uncomputed and array-of-struct stays rejected") {
        Parser parser = makeParser(
            "struct Student {\n"
            "    int age;\n"
            "    char grade;\n"
            "};\n"
            "\n"
            "struct Student s;");
        auto program = parser.parseProgram();
        REQUIRE(program != nullptr);
        const auto* vd = dynamic_cast<const VarDecl*>(program->statements()[1].get());
        REQUIRE(vd != nullptr);
        const auto* st = dynamic_cast<const StructType*>(vd->type());
        REQUIRE(st != nullptr);

        CHECK_FALSE(st->hasComputedLayout());
        std::size_t outBytes = 42;
        CHECK_FALSE(st->trySizeInBytes(outBytes));
        CHECK(outBytes == 0);
        CHECK(st->size() == 0);

        // Array of structs without computed layout is rejected
        Parser arrParser = makeParser(
            "struct Student { int age; };\n"
            "struct Student arr[5];");
        CHECK(arrParser.parseProgram() == nullptr);
        CHECK(arrParser.hasError());
        CHECK(arrParser.errorMessage().find("without computed layout") != std::string::npos);

        // Pointer to struct and array of struct pointers compose cleanly
        Parser ptrParser = makeParser(
            "struct Student { int age; };\n"
            "struct Student *p;\n"
            "const struct Student *cp;\n"
            "struct Student *ptrs[4];");
        auto ptrProg = ptrParser.parseProgram();
        REQUIRE(ptrProg != nullptr);
        CHECK_FALSE(ptrParser.hasError());
        REQUIRE(ptrProg->statementCount() == 4);

        const auto* vp = dynamic_cast<const VarDecl*>(ptrProg->statements()[1].get());
        const auto* vcp = dynamic_cast<const VarDecl*>(ptrProg->statements()[2].get());
        const auto* vptrs = dynamic_cast<const VarDecl*>(ptrProg->statements()[3].get());
        REQUIRE(vp != nullptr);
        REQUIRE(vcp != nullptr);
        REQUIRE(vptrs != nullptr);
        CHECK(vp->type()->toString() == "struct Student*");
        CHECK(vcp->type()->toString() == "const struct Student*");
        CHECK(vptrs->type()->toString() == "struct Student*[4]");
        CHECK(vptrs->type()->size() == 4 * sizeof(void*));
        CHECK(TypeChecker::isAssignable(*vp->type(), *vcp->type()));
        CHECK_FALSE(TypeChecker::isAssignable(*vcp->type(), *vp->type()));

        // TypeChecker accepts uninitialized struct VarDecl and rejects struct assignment
        TypeChecker tc;
        CHECK(tc.check(*program));
        CHECK_FALSE(tc.hasErrors());
        CHECK_FALSE(TypeChecker::isAssignable(*st, *st));
    }

    SECTION("Group I: Existing primitive, pointer, array, and string declarations remain intact") {
        struct RegCase {
            const char* src;
            const char* expectedType;
        };
        const RegCase cases[] = {
            {"int x;", "int"},
            {"const int value = 10;", "const int"},
            {"int *p;", "int*"},
            {"int arr[5];", "int[5]"},
            {"int matrix[2][3];", "int[2][3]"},
            {"char name[] = \"Hello\";", "char[6]"}
        };

        for (const auto& tc : cases) {
            INFO("Declaration: " << tc.src);
            Parser p = makeParser(tc.src);
            auto vd = p.parseVarDecl();
            REQUIRE(vd != nullptr);
            CHECK_FALSE(p.hasError());
            CHECK(p.isAtEnd());
            REQUIRE(vd->type() != nullptr);
            CHECK(vd->type()->toString() == tc.expectedType);

            TypeChecker checker;
            CHECK(checker.check(*vd));
            CHECK_FALSE(checker.hasErrors());
        }

        // parseDeclaration continues rejecting non-function variable declarations cleanly
        Parser fnCheck = makeParser("int x;");
        CHECK(fnCheck.parseDeclaration() == nullptr);
        CHECK_FALSE(fnCheck.hasError());
        CHECK(fnCheck.peek().lexeme == "int");
    }
}
