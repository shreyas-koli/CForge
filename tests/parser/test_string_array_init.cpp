#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/compound_stmt.h"
#include "ast/literal_expression.h"
#include "ast/var_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/type_checker.h"
#include "types/type.h"

static Parser makeParser(const std::string& src) {
    Lexer lexer(src);
    return Parser(lexer.tokenize());
}

// =============================================================================
// DAY 62 TESTS — C Strings & Character Arrays
// =============================================================================

TEST_CASE("StringArray: Unsized char[] initialization infers size with null terminator", "[parser][decl][array][string_array]") {
    SECTION("char name[] = \"Hello\"; -> char[6]") {
        Parser parser = makeParser("char name[] = \"Hello\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(parser.isAtEnd());

        CHECK(decl->name() == "name");
        CHECK(decl->hasInitializer());
        REQUIRE(decl->type() != nullptr);
        CHECK(decl->type()->isArray());
        CHECK(decl->type()->toString() == "char[6]");

        auto* arr = dynamic_cast<const ArrayType*>(decl->type());
        REQUIRE(arr != nullptr);
        CHECK(arr->arraySize() == 6);
        CHECK(arr->sizeInBytes() == 6);
        REQUIRE(arr->elementType() != nullptr);
        CHECK(arr->elementType()->isChar());

        auto* lit = dynamic_cast<const LiteralExpression*>(decl->initializer());
        REQUIRE(lit != nullptr);
        CHECK(lit->kind() == LiteralKind::String);
        CHECK(lit->decodedString() == "Hello");
    }

    SECTION("char word[] = \"CForge\"; -> char[7]") {
        Parser parser = makeParser("char word[] = \"CForge\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());

        auto* arr = dynamic_cast<const ArrayType*>(decl->type());
        REQUIRE(arr != nullptr);
        CHECK(arr->arraySize() == 7);
        CHECK(arr->elementType()->isChar());
        CHECK(arr->toString() == "char[7]");
    }

    SECTION("char empty[] = \"\"; -> char[1]") {
        Parser parser = makeParser("char empty[] = \"\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());

        auto* arr = dynamic_cast<const ArrayType*>(decl->type());
        REQUIRE(arr != nullptr);
        CHECK(arr->arraySize() == 1);
        CHECK(arr->sizeInBytes() == 1);
        CHECK(arr->elementType()->isChar());
        CHECK(arr->toString() == "char[1]");
    }

    SECTION("char single[] = \"A\"; -> char[2] and char greeting[] = \"Hi!\"; -> char[4]") {
        Parser p1 = makeParser("char single[] = \"A\";");
        auto d1 = p1.parseVarDecl();
        REQUIRE(d1 != nullptr);
        CHECK_FALSE(p1.hasError());
        CHECK(d1->type()->toString() == "char[2]");

        Parser p2 = makeParser("char greeting[] = \"Hi!\";");
        auto d2 = p2.parseVarDecl();
        REQUIRE(d2 != nullptr);
        CHECK_FALSE(p2.hasError());
        CHECK(d2->type()->toString() == "char[4]");
    }

    SECTION("const char msg[] = \"Hi!\"; preserves const element qualifier") {
        Parser parser = makeParser("const char msg[] = \"Hi!\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());
        CHECK(decl->isConst());
        CHECK(decl->type()->toString() == "const char[4]");

        auto* arr = dynamic_cast<const ArrayType*>(decl->type());
        REQUIRE(arr != nullptr);
        CHECK(arr->arraySize() == 4);
        CHECK(arr->elementType()->isChar());
        CHECK(arr->elementType()->isConst());
    }
}

TEST_CASE("StringArray: Escape sequences and embedded null sizing", "[parser][decl][array][string_array]") {
    SECTION("char d[] = \"A\\nB\"; decodes \\n as 1 character -> char[4]") {
        Parser parser = makeParser("char d[] = \"A\\nB\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());

        auto* arr = dynamic_cast<const ArrayType*>(decl->type());
        REQUIRE(arr != nullptr);
        CHECK(arr->arraySize() == 4);
        CHECK(arr->toString() == "char[4]");

        auto* lit = dynamic_cast<const LiteralExpression*>(decl->initializer());
        REQUIRE(lit != nullptr);
        CHECK(lit->decodedString() == "A\nB");
        CHECK(lit->decodedString().size() == 3);
    }

    SECTION("char e[] = \"A\\tB\"; decodes \\t as 1 character -> char[4]") {
        Parser parser = makeParser("char e[] = \"A\\tB\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());

        auto* arr = dynamic_cast<const ArrayType*>(decl->type());
        REQUIRE(arr != nullptr);
        CHECK(arr->arraySize() == 4);
        CHECK(arr->toString() == "char[4]");
    }

    SECTION("Escaped backslash and quote: \"\\\\\\\"\" -> char[3]") {
        Parser parser = makeParser("char esc[] = \"\\\\\\\"\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());

        auto* arr = dynamic_cast<const ArrayType*>(decl->type());
        REQUIRE(arr != nullptr);
        CHECK(arr->arraySize() == 3);
        auto* lit = dynamic_cast<const LiteralExpression*>(decl->initializer());
        REQUIRE(lit != nullptr);
        CHECK(lit->decodedString() == "\\\"");
    }

    SECTION("Embedded null character: \"A\\0B\" counts 3 decoded bytes + trailing null -> char[4]") {
        Parser parser = makeParser("char z[] = \"A\\0B\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());

        auto* arr = dynamic_cast<const ArrayType*>(decl->type());
        REQUIRE(arr != nullptr);
        CHECK(arr->arraySize() == 4);
        auto* lit = dynamic_cast<const LiteralExpression*>(decl->initializer());
        REQUIRE(lit != nullptr);
        CHECK(lit->decodedString().size() == 3);
        CHECK(lit->decodedString()[1] == '\0');
    }
}

TEST_CASE("StringArray: Explicit-size char[N] initialization", "[parser][decl][array][string_array]") {
    SECTION("Exact size including null terminator: char name[6] = \"Hello\";") {
        Parser parser = makeParser("char name[6] = \"Hello\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());

        auto* arr = dynamic_cast<const ArrayType*>(decl->type());
        REQUIRE(arr != nullptr);
        CHECK(arr->arraySize() == 6);
        CHECK(arr->toString() == "char[6]");
    }

    SECTION("Larger explicit size (zero-padded remainder): char name[7] = \"Hello\";") {
        Parser parser = makeParser("char name[7] = \"Hello\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());

        auto* arr = dynamic_cast<const ArrayType*>(decl->type());
        REQUIRE(arr != nullptr);
        CHECK(arr->arraySize() == 7);
        CHECK(arr->toString() == "char[7]");
    }

    SECTION("Exact character count omitting null terminator: char name[5] = \"Hello\";") {
        Parser parser = makeParser("char name[5] = \"Hello\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());

        auto* arr = dynamic_cast<const ArrayType*>(decl->type());
        REQUIRE(arr != nullptr);
        CHECK(arr->arraySize() == 5);
        CHECK(arr->toString() == "char[5]");
    }

    SECTION("Too-small explicit size rejected: char name[3] = \"Hello\";") {
        Parser parser = makeParser("char name[3] = \"Hello\";");
        auto decl = parser.parseVarDecl();
        CHECK(decl == nullptr);
        CHECK(parser.hasError());
        CHECK(parser.errorMessage().find("too long") != std::string::npos);
    }
}

TEST_CASE("StringArray: Semantic type checking for string initializers", "[semantic][type_check][string_array]") {
    SECTION("Valid char[] and char[N] declarations pass TypeChecker") {
        Parser parser = makeParser(
            "{\n"
            "    char name[] = \"Hello\";\n"
            "    char exact[5] = \"Hello\";\n"
            "    char larger[10] = \"Hello\";\n"
            "    char empty[] = \"\";\n"
            "}");
        auto block = parser.parseCompoundStatement();
        REQUIRE(block != nullptr);
        CHECK_FALSE(parser.hasError());

        TypeChecker checker;
        CHECK(checker.check(*block));
        CHECK_FALSE(checker.hasErrors());
    }

    SECTION("Incompatible array element type int[] = \"Hello\" rejected in parser") {
        Parser parser = makeParser("int numbers[] = \"Hello\";");
        auto decl = parser.parseVarDecl();
        CHECK(decl == nullptr);
        CHECK(parser.hasError());
        CHECK(parser.errorMessage().find("character arrays") != std::string::npos);
    }

    SECTION("Incompatible array element type int[6] = \"Hello\" rejected in TypeChecker") {
        Parser parser = makeParser("int numbers[6] = \"Hello\";");
        auto decl = parser.parseVarDecl();
        REQUIRE(decl != nullptr);
        CHECK_FALSE(parser.hasError());

        TypeChecker checker;
        CHECK_FALSE(checker.check(*decl));
        CHECK(checker.hasErrors());
        REQUIRE(checker.errorCount() == 1);
        CHECK(checker.diagnostics()[0].message.find("incompatible types in initialization") != std::string::npos);
    }

    SECTION("String literal cannot initialize scalar or char* in Day 62") {
        Parser p1 = makeParser("int x = \"Hello\";");
        auto d1 = p1.parseVarDecl();
        REQUIRE(d1 != nullptr);
        TypeChecker c1;
        CHECK_FALSE(c1.check(*d1));
        CHECK(c1.hasErrors());
        CHECK(c1.diagnostics()[0].message.find("incompatible types in initialization") != std::string::npos);

        Parser p2 = makeParser("char *s = \"Hello\";");
        auto d2 = p2.parseVarDecl();
        REQUIRE(d2 != nullptr);
        TypeChecker c2;
        CHECK_FALSE(c2.check(*d2));
        CHECK(c2.hasErrors());
        CHECK(c2.diagnostics()[0].message.find("incompatible types in initialization") != std::string::npos);
    }

    SECTION("TypeChecker independently rejects too-small VarDecl char[3] = \"Hello\"") {
        auto tooSmall = std::make_unique<VarDecl>(
            Type::getArray(Type::getChar(), 3),
            "name",
            std::make_unique<LiteralExpression>(LiteralKind::String, "\"Hello\""));

        TypeChecker checker;
        CHECK_FALSE(checker.check(*tooSmall));
        CHECK(checker.hasErrors());
        CHECK(checker.diagnostics()[0].message.find("too long") != std::string::npos);
    }
}
