#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/printer.h"
#include "ast/struct_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/checks/redeclaration.h"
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
// DAY 64 TESTS — Struct Declarations, StructDecl AST & Parser (Phase 8)
// =============================================================================

TEST_CASE("StructDecl: Group B - Mandatory Student struct declaration parsing and AST", "[parser][struct][struct_decl][day64]") {
    const std::string src =
        "struct Student {\n"
        "    int age;\n"
        "    char grade;\n"
        "};";

    SECTION("Direct parseStructDeclaration builds complete StructDecl and StructType") {
        Parser parser = makeParser(src);
        auto decl = parser.parseStructDeclaration();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(parser.isAtEnd());

        CHECK(decl->tag() == "Student");
        CHECK(decl->name() == "Student");
        CHECK(decl->location().line == 1);
        CHECK(decl->location().column == 1);
        CHECK(decl->typeKind() == TypeKind::Struct);

        const StructType* st = decl->structType();
        REQUIRE(st != nullptr);
        CHECK(st->isStruct());
        CHECK(st->tag() == "Student");
        CHECK(st->toString() == "struct Student");
        CHECK_FALSE(st->hasComputedLayout());
        std::size_t bytes = 77;
        CHECK_FALSE(st->trySizeInBytes(bytes));
        CHECK(bytes == 0);
        CHECK(st->size() == 0);

        REQUIRE(decl->memberCount() == 2);
        const StructMember* m0 = decl->member(0);
        const StructMember* m1 = decl->member(1);
        REQUIRE(m0 != nullptr);
        REQUIRE(m1 != nullptr);

        CHECK(m0->name == "age");
        REQUIRE(m0->type != nullptr);
        CHECK(m0->type->isInt());
        CHECK(decl->memberLocation(0).line == 2);

        CHECK(m1->name == "grade");
        REQUIRE(m1->type != nullptr);
        CHECK(m1->type->isChar());
        CHECK(decl->memberLocation(1).line == 3);

        CHECK(decl->toString().find("StructDecl: struct Student") != std::string::npos);
        std::string printed = ASTPrinter().print(decl.get());
        CHECK(printed.find("StructDecl: struct Student") != std::string::npos);
        CHECK(printed.find("int age") != std::string::npos);
        CHECK(printed.find("char grade") != std::string::npos);
    }

    SECTION("Translation unit parseProgram dispatches standalone struct definition") {
        Parser parser = makeParser(src);
        auto program = parser.parseProgram();
        REQUIRE(program != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(parser.isAtEnd());
        REQUIRE(program->statementCount() == 1);

        const auto* sd = dynamic_cast<const StructDecl*>(program->statements()[0].get());
        REQUIRE(sd != nullptr);
        CHECK(sd->tag() == "Student");
        REQUIRE(sd->memberCount() == 2);
        CHECK(sd->member(0)->name == "age");
        CHECK(sd->member(1)->name == "grade");

        // parseDeclaration remains scoped to functions and does not consume 'struct'
        Parser declParser = makeParser(src);
        CHECK(declParser.parseDeclaration() == nullptr);
        CHECK_FALSE(declParser.hasError());
        CHECK(declParser.peek().lexeme == "struct");
    }
}

TEST_CASE("StructDecl: Group C - Additional valid primitive struct definitions", "[parser][struct][struct_decl][day64]") {
    SECTION("struct Point with two ints") {
        Parser parser = makeParser(
            "struct Point {\n"
            "    int x;\n"
            "    int y;\n"
            "};");
        auto decl = parser.parseStructDeclaration();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(decl->tag() == "Point");
        REQUIRE(decl->memberCount() == 2);
        CHECK(decl->member(0)->name == "x");
        CHECK(decl->member(0)->type->isInt());
        CHECK(decl->member(1)->name == "y");
        CHECK(decl->member(1)->type->isInt());
    }

    SECTION("struct Record with all supported scalar member types") {
        Parser parser = makeParser(
            "struct Record {\n"
            "    int id;\n"
            "    float value;\n"
            "    double measurement;\n"
            "    char status;\n"
            "};");
        auto decl = parser.parseStructDeclaration();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(decl->tag() == "Record");
        REQUIRE(decl->memberCount() == 4);
        CHECK(decl->member(0)->name == "id");
        CHECK(decl->member(0)->type->isInt());
        CHECK(decl->member(1)->name == "value");
        CHECK(decl->member(1)->type->isFloat());
        CHECK(decl->member(2)->name == "measurement");
        CHECK(decl->member(2)->type->isDouble());
        CHECK(decl->member(3)->name == "status");
        CHECK(decl->member(3)->type->isChar());
    }

    SECTION("struct Single with one member") {
        Parser parser = makeParser("struct Single { int value; };");
        auto decl = parser.parseStructDeclaration();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(decl->tag() == "Single");
        REQUIRE(decl->memberCount() == 1);
        CHECK(decl->member(0)->name == "value");
        CHECK(decl->member(0)->type->isInt());
    }
}

TEST_CASE("StructDecl: Group D - Multiple struct definitions and namespace isolation", "[parser][struct][struct_decl][day64]") {
    const std::string src =
        "struct A {\n"
        "    int value;\n"
        "};\n"
        "\n"
        "struct B {\n"
        "    int value;\n"
        "};";

    Parser parser = makeParser(src);
    auto program = parser.parseProgram();
    REQUIRE(program != nullptr);
    CHECK_FALSE(parser.hasError());
    CHECK(parser.isAtEnd());
    REQUIRE(program->statementCount() == 2);

    const auto* structA = dynamic_cast<const StructDecl*>(program->statements()[0].get());
    const auto* structB = dynamic_cast<const StructDecl*>(program->statements()[1].get());
    REQUIRE(structA != nullptr);
    REQUIRE(structB != nullptr);

    CHECK(structA->tag() == "A");
    CHECK(structB->tag() == "B");
    REQUIRE(structA->memberCount() == 1);
    REQUIRE(structB->memberCount() == 1);
    CHECK(structA->member(0)->name == "value");
    CHECK(structB->member(0)->name == "value");

    REQUIRE(structA->structType() != nullptr);
    REQUIRE(structB->structType() != nullptr);
    CHECK(*structA->structType() != *structB->structType());

    // Struct tags and members must not pollute ordinary identifier SymbolTable
    SymbolTable table;
    table.populate(*program);
    CHECK(table.empty());
    CHECK(table.lookup("A") == nullptr);
    CHECK(table.lookup("B") == nullptr);
    CHECK(table.lookup("value") == nullptr);

    TypeChecker typeChecker;
    CHECK(typeChecker.check(*program));
    CHECK_FALSE(typeChecker.hasErrors());

    RedeclarationChecker redeclChecker;
    CHECK(redeclChecker.check(*program));
    CHECK_FALSE(redeclChecker.hasErrors());

    SECTION("Struct definition combined with function in same translation unit") {
        Parser mixed = makeParser(
            "struct Point {\n"
            "    int x;\n"
            "    int y;\n"
            "};\n"
            "int main() {\n"
            "    return 0;\n"
            "}");
        auto mixedProg = mixed.parseProgram();
        REQUIRE(mixedProg != nullptr);
        CHECK_FALSE(mixed.hasError());
        REQUIRE(mixedProg->statementCount() == 2);
        CHECK(dynamic_cast<const StructDecl*>(mixedProg->statements()[0].get()) != nullptr);
        CHECK(dynamic_cast<const Function*>(mixedProg->statements()[1].get()) != nullptr);
    }
}

TEST_CASE("StructDecl: Group F - Malformed and unsupported struct declarations are rejected cleanly", "[parser][struct][struct_decl][day64]") {
    struct InvalidCase {
        const char* label;
        const char* src;
        const char* expectedSubstring;
    };

    const InvalidCase cases[] = {
        {"Missing struct tag", "struct { int age; };", "Anonymous struct"},
        {"Missing opening brace", "struct Student int age; };", "Expected '{'"},
        {"Missing closing brace", "struct Student { int age;", "Expected '}'"},
        {"Missing member semicolon", "struct Student { int age char grade; };", "Expected ';'"},
        {"Missing final semicolon", "struct Student { int age; }", "Expected ';'"},
        {"Missing member name", "struct Student { int; };", "Expected member identifier"},
        {"Duplicate member names", "struct Student { int age; char age; };", "Duplicate member 'age'"},
        {"Direct void member", "struct Invalid { void value; };", "void"},
        {"Void array member", "struct Invalid { void values[4]; };", "void"},
        {"Empty struct definition", "struct Empty {};", "Empty struct"},
        {"Member initializer", "struct Student { int age = 20; };", "initializer"},
        {"Storage class in member", "struct Student { static int age; };", "Storage class"},
        {"Unexpected EOF after struct", "struct", "Expected struct tag"},
        {"Unexpected EOF after tag", "struct Student", "Expected '{'"},
        {"Bit-field with unsigned", "struct Student { unsigned flags : 3; };", "Expected type specifier"},
        {"Bit-field with int", "struct Student { int flags : 3; };", "Bit-field"},
        {"Forward declaration", "struct Student;", "forward declarations"},
        {"Struct with variable declarator", "struct Student { int age; } student;", "Struct variable declarators"},
        {"Nested inline struct definition", "struct Outer { struct Inner { int x; } inner; };", "Expected type specifier"},
        {"Multiple declarators in one member", "struct Student { int a, b; };", "Multiple declarators"}
    };

    for (const auto& tc : cases) {
        INFO("Case: " << tc.label << " | Source: " << tc.src);
        Parser parser = makeParser(tc.src);
        auto decl = parser.parseStructDeclaration();
        CHECK(decl == nullptr);
        CHECK(parser.hasError());
        CHECK(parser.errorMessage().find(tc.expectedSubstring) != std::string::npos);

        Parser progParser = makeParser(tc.src);
        CHECK(progParser.parseProgram() == nullptr);
        CHECK(progParser.hasError());
    }
}

TEST_CASE("StructDecl: Group G - Pointer, array, and qualified member composition", "[parser][struct][struct_decl][pointer][array][multidim][day64]") {
    SECTION("Qualified primitive members preserve qualifiers independently of outer struct") {
        Parser parser = makeParser(
            "struct Qualified {\n"
            "    const int id;\n"
            "    volatile int status;\n"
            "};");
        auto decl = parser.parseStructDeclaration();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        REQUIRE(decl->memberCount() == 2);

        CHECK(decl->member(0)->name == "id");
        CHECK(decl->member(0)->type->isInt());
        CHECK(decl->member(0)->type->isConst());
        CHECK_FALSE(decl->member(0)->type->isVolatile());

        CHECK(decl->member(1)->name == "status");
        CHECK(decl->member(1)->type->isInt());
        CHECK(decl->member(1)->type->isVolatile());
        CHECK_FALSE(decl->member(1)->type->isConst());

        CHECK_FALSE(decl->structType()->isConst());
        CHECK_FALSE(decl->structType()->isVolatile());
    }

    SECTION("Pointer members preserve pointer depth, pointee qualification, and void*") {
        Parser parser = makeParser(
            "struct References {\n"
            "    int *value;\n"
            "    const char *name;\n"
            "    int **nested;\n"
            "    void *raw;\n"
            "    int *const fixedPtr;\n"
            "};");
        auto decl = parser.parseStructDeclaration();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        REQUIRE(decl->memberCount() == 5);

        const auto* p0 = dynamic_cast<const PointerType*>(decl->member(0)->type.get());
        REQUIRE(p0 != nullptr);
        CHECK(p0->pointeeType()->isInt());

        const auto* p1 = dynamic_cast<const PointerType*>(decl->member(1)->type.get());
        REQUIRE(p1 != nullptr);
        CHECK(p1->pointeeType()->isChar());
        CHECK(p1->pointeeType()->isConst());
        CHECK_FALSE(p1->isConst());

        const auto* p2 = dynamic_cast<const PointerType*>(decl->member(2)->type.get());
        REQUIRE(p2 != nullptr);
        const auto* p2Inner = dynamic_cast<const PointerType*>(p2->pointeeType());
        REQUIRE(p2Inner != nullptr);
        CHECK(p2Inner->pointeeType()->isInt());

        const auto* p3 = dynamic_cast<const PointerType*>(decl->member(3)->type.get());
        REQUIRE(p3 != nullptr);
        CHECK(p3->pointeeType()->isVoid());

        const auto* p4 = dynamic_cast<const PointerType*>(decl->member(4)->type.get());
        REQUIRE(p4 != nullptr);
        CHECK(p4->isConst());
        CHECK(p4->pointeeType()->isInt());
        CHECK_FALSE(p4->pointeeType()->isConst());
    }

    SECTION("Fixed-size single and multidimensional array members reuse DEF-004 checked sizing") {
        Parser parser = makeParser(
            "struct Buffer {\n"
            "    char name[20];\n"
            "    int values[5];\n"
            "    int matrix[2][3];\n"
            "};");
        auto decl = parser.parseStructDeclaration();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        REQUIRE(decl->memberCount() == 3);

        const auto* a0 = dynamic_cast<const ArrayType*>(decl->member(0)->type.get());
        REQUIRE(a0 != nullptr);
        CHECK(a0->arraySize() == 20);
        CHECK(a0->elementType()->isChar());
        CHECK(a0->hasValidSize());
        CHECK(a0->sizeInBytes() == 20);

        const auto* a1 = dynamic_cast<const ArrayType*>(decl->member(1)->type.get());
        REQUIRE(a1 != nullptr);
        CHECK(a1->arraySize() == 5);
        CHECK(a1->elementType()->isInt());
        CHECK(a1->hasValidSize());
        CHECK(a1->sizeInBytes() == 5 * Type::getInt()->size());

        const auto* a2 = dynamic_cast<const ArrayType*>(decl->member(2)->type.get());
        REQUIRE(a2 != nullptr);
        CHECK(a2->arraySize() == 2);
        const auto* a2Inner = dynamic_cast<const ArrayType*>(a2->elementType());
        REQUIRE(a2Inner != nullptr);
        CHECK(a2Inner->arraySize() == 3);
        CHECK(a2Inner->elementType()->isInt());
        CHECK(a2->hasValidSize());
        CHECK(a2->sizeInBytes() == 2 * 3 * Type::getInt()->size());
    }

    SECTION("Invalid array member dimensions are rejected") {
        const std::size_t maxSize = std::numeric_limits<std::size_t>::max();
        const std::size_t intSize = Type::getInt()->size();
        REQUIRE(intSize > 1);
        const std::string overSrc =
            "struct Invalid { int values[" + std::to_string((maxSize / intSize) + 1) + "]; };";

        for (const std::string& badSrc : {
                std::string("struct Invalid { int values[0]; };"),
                std::string("struct Invalid { int values[-1]; };"),
                std::string("struct Invalid { int values[]; };"),
                overSrc}) {
            INFO("Source: " << badSrc);
            Parser parser = makeParser(badSrc);
            CHECK(parser.parseStructDeclaration() == nullptr);
            CHECK(parser.hasError());
        }
    }
}

TEST_CASE("StructDecl: Group H - Lexer keyword and identifier boundary regression", "[lexer][struct][day64]") {
    CHECK(lookupKeyword("struct") == TokenType::Keyword);
    CHECK(lookupKeyword("structure") == TokenType::Identifier);
    CHECK(lookupKeyword("structName") == TokenType::Identifier);
    CHECK(lookupKeyword("my_struct") == TokenType::Identifier);

    Lexer lexer(
        "struct Student {\n"
        "    int age;\n"
        "    char grade;\n"
        "};");
    auto tokens = lexer.tokenize();
    REQUIRE(tokens.size() == 12);

    CHECK(tokens[0].type == TokenType::Keyword);
    CHECK(tokens[0].lexeme == "struct");
    CHECK(tokens[0].line == 1);
    CHECK(tokens[0].column == 1);

    CHECK(tokens[1].type == TokenType::Identifier);
    CHECK(tokens[1].lexeme == "Student");
    CHECK(tokens[2].type == TokenType::Punctuation);
    CHECK(tokens[2].lexeme == "{");
    CHECK(tokens[3].type == TokenType::Keyword);
    CHECK(tokens[3].lexeme == "int");
    CHECK(tokens[4].type == TokenType::Identifier);
    CHECK(tokens[4].lexeme == "age");
    CHECK(tokens[5].type == TokenType::Punctuation);
    CHECK(tokens[5].lexeme == ";");
    CHECK(tokens[6].type == TokenType::Keyword);
    CHECK(tokens[6].lexeme == "char");
    CHECK(tokens[7].type == TokenType::Identifier);
    CHECK(tokens[7].lexeme == "grade");
    CHECK(tokens[8].type == TokenType::Punctuation);
    CHECK(tokens[8].lexeme == ";");
    CHECK(tokens[9].type == TokenType::Punctuation);
    CHECK(tokens[9].lexeme == "}");
    CHECK(tokens[10].type == TokenType::Punctuation);
    CHECK(tokens[10].lexeme == ";");
    CHECK(tokens[11].type == TokenType::Eof);
}
