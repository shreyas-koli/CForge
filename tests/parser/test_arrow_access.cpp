#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/assign_expr.h"
#include "ast/binary_expr.h"
#include "ast/identifier_expression.h"
#include "ast/index_expr.h"
#include "ast/literal_expression.h"
#include "ast/member_access_expr.h"
#include "ast/printer.h"
#include "ast/program.h"
#include "ast/struct_decl.h"
#include "ast/unary_expr.h"
#include "ast/var_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/type_checker.h"
#include "types/type.h"

#include <string>
#include <vector>

static Parser makeParser(const std::string& src) {
    Lexer lexer(src);
    return Parser(lexer.tokenize());
}

// =============================================================================
// DAY 67 TESTS — Pointer-to-Struct Declarations, Lexing, Desugaring & Syntax
// =============================================================================

TEST_CASE("ArrowAccess: Group A - Pointer-to-struct declarations and address-of initialization", "[parser][struct][arrow_access][pointer_to_struct][day67]") {
    const std::string src =
        "struct Student {\n"
        "    int age;\n"
        "    char grade;\n"
        "};\n"
        "\n"
        "struct Student s;\n"
        "struct Student *p;\n"
        "const struct Student *cp;\n"
        "struct Student *const pc;\n"
        "volatile struct Student *vp;\n"
        "const volatile struct Student *cvp;\n"
        "struct Student *pInit = &s;\n"
        "const struct Student *cpInit = &s;";

    Parser parser = makeParser(src);
    auto prog = parser.parseProgram();
    REQUIRE(prog != nullptr);
    CHECK_FALSE(parser.hasError());
    CHECK(parser.isAtEnd());
    REQUIRE(prog->statementCount() == 9);

    const auto* sd = dynamic_cast<const StructDecl*>(prog->statements()[0].get());
    REQUIRE(sd != nullptr);
    const StructType* origType = sd->structType();
    REQUIRE(origType != nullptr);

    auto getVar = [&](std::size_t idx, const char* expectedName) -> const VarDecl* {
        const auto* vd = dynamic_cast<const VarDecl*>(prog->statements()[idx].get());
        REQUIRE(vd != nullptr);
        CHECK(vd->name() == expectedName);
        return vd;
    };

    const VarDecl* vpDecl = getVar(2, "p");
    const auto* pTy = dynamic_cast<const PointerType*>(vpDecl->type());
    REQUIRE(pTy != nullptr);
    CHECK_FALSE(pTy->isConst());
    CHECK_FALSE(pTy->isVolatile());
    CHECK(pTy->pointeeType() == origType);
    CHECK(pTy->toString() == "struct Student*");

    const VarDecl* vcpDecl = getVar(3, "cp");
    const auto* cpTy = dynamic_cast<const PointerType*>(vcpDecl->type());
    REQUIRE(cpTy != nullptr);
    CHECK_FALSE(cpTy->isConst());
    REQUIRE(cpTy->pointeeType() != nullptr);
    CHECK(cpTy->pointeeType()->isConst());
    const auto* cpStruct = dynamic_cast<const StructType*>(cpTy->pointeeType());
    REQUIRE(cpStruct != nullptr);
    CHECK(cpStruct->identityId() == origType->identityId());
    CHECK(cpTy->toString() == "const struct Student*");

    const VarDecl* vpcDecl = getVar(4, "pc");
    const auto* pcTy = dynamic_cast<const PointerType*>(vpcDecl->type());
    REQUIRE(pcTy != nullptr);
    CHECK(pcTy->isConst());
    REQUIRE(pcTy->pointeeType() != nullptr);
    CHECK_FALSE(pcTy->pointeeType()->isConst());
    CHECK(pcTy->pointeeType() == origType);
    CHECK(pcTy->toString() == "struct Student* const");

    const VarDecl* vvpDecl = getVar(5, "vp");
    const auto* vpTy = dynamic_cast<const PointerType*>(vvpDecl->type());
    REQUIRE(vpTy != nullptr);
    CHECK_FALSE(vpTy->isVolatile());
    CHECK(vpTy->pointeeType()->isVolatile());
    CHECK(vpTy->toString() == "volatile struct Student*");

    const VarDecl* vcvpDecl = getVar(6, "cvp");
    const auto* cvpTy = dynamic_cast<const PointerType*>(vcvpDecl->type());
    REQUIRE(cvpTy != nullptr);
    CHECK(cvpTy->pointeeType()->isConst());
    CHECK(cvpTy->pointeeType()->isVolatile());
    CHECK(cvpTy->toString() == "const volatile struct Student*");

    const VarDecl* pInitDecl = getVar(7, "pInit");
    CHECK(pInitDecl->hasInitializer());
    CHECK(pInitDecl->type()->toString() == "struct Student*");

    const VarDecl* cpInitDecl = getVar(8, "cpInit");
    CHECK(cpInitDecl->hasInitializer());
    CHECK(cpInitDecl->type()->toString() == "const struct Student*");

    TypeChecker tc;
    CHECK(tc.check(*prog));
    CHECK_FALSE(tc.hasErrors());
}

TEST_CASE("ArrowAccess: Group B - Lexer arrow operator and regression boundaries", "[lexer][struct][arrow_access][day67]") {
    for (const char* arrowForm : {"p->age", "p -> age", "p-> age", "p ->age"}) {
        INFO("Source: " << arrowForm);
        auto toks = Lexer(arrowForm).tokenize();
        REQUIRE(toks.size() == 4);
        CHECK(toks[0].type == TokenType::Identifier);
        CHECK(toks[0].lexeme == "p");
        CHECK(toks[1].type == TokenType::Operator);
        CHECK(toks[1].lexeme == "->");
        CHECK(toks[2].type == TokenType::Identifier);
        CHECK(toks[2].lexeme == "age");
        CHECK(toks[3].type == TokenType::Eof);
    }

    SECTION("Whitespace or comment between '-' and '>' prevents merging into '->'") {
        auto spaced = Lexer("p - > age").tokenize();
        REQUIRE(spaced.size() == 5);
        CHECK(spaced[1].type == TokenType::Operator);
        CHECK(spaced[1].lexeme == "-");
        CHECK(spaced[2].type == TokenType::Operator);
        CHECK(spaced[2].lexeme == ">");

        auto commented = Lexer("p-/*comment*/>age").tokenize();
        REQUIRE(commented.size() == 5);
        CHECK(commented[1].type == TokenType::Operator);
        CHECK(commented[1].lexeme == "-");
        CHECK(commented[2].type == TokenType::Operator);
        CHECK(commented[2].lexeme == ">");
    }

    SECTION("Existing minus, greater-than, shift, float, and dot operators remain unchanged") {
        auto toks = Lexer("a-- - b -= c > d >= e >> 1 + 3.14").tokenize();
        std::vector<std::string> lexemes;
        for (const auto& t : toks) {
            if (t.type != TokenType::Eof) lexemes.push_back(t.lexeme);
        }
        CHECK(lexemes == std::vector<std::string>{
            "a", "--", "-", "b", "-=", "c", ">", "d", ">=", "e", ">>", "1", "+", "3.14"
        });
    }
}

TEST_CASE("ArrowAccess: Group C - AST desugaring equivalence with (*p).member", "[parser][struct][arrow_access][day67]") {
    Parser pArrow = makeParser("p->age");
    auto eArrow = pArrow.parseExpression();
    REQUIRE(eArrow != nullptr);
    CHECK_FALSE(pArrow.hasError());
    CHECK(pArrow.isAtEnd());

    Parser pExplicit = makeParser("(*p).age");
    auto eExplicit = pExplicit.parseExpression();
    REQUIRE(eExplicit != nullptr);
    CHECK_FALSE(pExplicit.hasError());
    CHECK(pExplicit.isAtEnd());

    const auto* maArrow = dynamic_cast<const MemberAccessExpr*>(eArrow.get());
    const auto* maExplicit = dynamic_cast<const MemberAccessExpr*>(eExplicit.get());
    REQUIRE(maArrow != nullptr);
    REQUIRE(maExplicit != nullptr);

    CHECK(maArrow->memberName() == "age");
    CHECK(maExplicit->memberName() == "age");
    CHECK(maArrow->location().line == 1);
    CHECK(maArrow->location().column == 1);
    CHECK(maArrow->memberLocation().line == 1);
    CHECK(maArrow->memberLocation().column == 4);

    const auto* derefArrow = dynamic_cast<const UnaryExpr*>(maArrow->base());
    const auto* derefExplicit = dynamic_cast<const UnaryExpr*>(maExplicit->base());
    REQUIRE(derefArrow != nullptr);
    REQUIRE(derefExplicit != nullptr);
    CHECK(derefArrow->op() == "*");
    CHECK(derefExplicit->op() == "*");
    CHECK(derefArrow->location().column == 2); // column of '->'

    const auto* idArrow = dynamic_cast<const IdentifierExpression*>(derefArrow->operand());
    const auto* idExplicit = dynamic_cast<const IdentifierExpression*>(derefExplicit->operand());
    REQUIRE(idArrow != nullptr);
    REQUIRE(idExplicit != nullptr);
    CHECK(idArrow->name() == "p");
    CHECK(idExplicit->name() == "p");

    CHECK(eArrow->toString() == eExplicit->toString());
    CHECK(ASTPrinter().print(eArrow.get()) == ASTPrinter().print(eExplicit.get()));
}

TEST_CASE("ArrowAccess: Group D & K - Postfix precedence and malformed syntax errors", "[parser][struct][arrow_access][day67]") {
    SECTION("Group D: Arrow binds at postfix precedence across operators") {
        // p->age + 1
        {
            auto e = makeParser("p->age + 1").parseExpression();
            const auto* bin = dynamic_cast<const BinaryExpr*>(e.get());
            REQUIRE(bin != nullptr);
            CHECK(bin->op() == "+");
            const auto* ma = dynamic_cast<const MemberAccessExpr*>(bin->left());
            REQUIRE(ma != nullptr);
            CHECK(ma->memberName() == "age");
            CHECK(dynamic_cast<const UnaryExpr*>(ma->base()) != nullptr);
        }
        // -p->age and &p->age
        for (const char* opStr : {"-", "&"}) {
            std::string src = std::string(opStr) + "p->age";
            auto e = makeParser(src).parseExpression();
            const auto* un = dynamic_cast<const UnaryExpr*>(e.get());
            REQUIRE(un != nullptr);
            CHECK(un->op() == opStr);
            const auto* ma = dynamic_cast<const MemberAccessExpr*>(un->operand());
            REQUIRE(ma != nullptr);
            CHECK(ma->memberName() == "age");
            CHECK(dynamic_cast<const UnaryExpr*>(ma->base()) != nullptr);
        }
        // p->age = 20
        {
            auto e = makeParser("p->age = 20").parseExpression();
            const auto* assign = dynamic_cast<const AssignExpr*>(e.get());
            REQUIRE(assign != nullptr);
            CHECK(assign->op() == "=");
            const auto* ma = dynamic_cast<const MemberAccessExpr*>(assign->left());
            REQUIRE(ma != nullptr);
            CHECK(ma->memberName() == "age");
        }
        // p->values[0]
        {
            auto e = makeParser("p->values[0]").parseExpression();
            const auto* idx = dynamic_cast<const IndexExpr*>(e.get());
            REQUIRE(idx != nullptr);
            const auto* ma = dynamic_cast<const MemberAccessExpr*>(idx->base());
            REQUIRE(ma != nullptr);
            CHECK(ma->memberName() == "values");
        }
        // *p->ptr
        {
            auto e = makeParser("*p->ptr").parseExpression();
            const auto* outerDeref = dynamic_cast<const UnaryExpr*>(e.get());
            REQUIRE(outerDeref != nullptr);
            CHECK(outerDeref->op() == "*");
            const auto* ma = dynamic_cast<const MemberAccessExpr*>(outerDeref->operand());
            REQUIRE(ma != nullptr);
            CHECK(ma->memberName() == "ptr");
        }
        // ptrs[0]->age
        {
            auto e = makeParser("ptrs[0]->age").parseExpression();
            const auto* ma = dynamic_cast<const MemberAccessExpr*>(e.get());
            REQUIRE(ma != nullptr);
            CHECK(ma->memberName() == "age");
            const auto* deref = dynamic_cast<const UnaryExpr*>(ma->base());
            REQUIRE(deref != nullptr);
            CHECK(deref->op() == "*");
            CHECK(dynamic_cast<const IndexExpr*>(deref->operand()) != nullptr);
        }
        // (*pp)->age
        {
            auto e = makeParser("(*pp)->age").parseExpression();
            const auto* ma = dynamic_cast<const MemberAccessExpr*>(e.get());
            REQUIRE(ma != nullptr);
            CHECK(ma->memberName() == "age");
            const auto* outerDeref = dynamic_cast<const UnaryExpr*>(ma->base());
            REQUIRE(outerDeref != nullptr);
            CHECK(outerDeref->op() == "*");
            const auto* innerDeref = dynamic_cast<const UnaryExpr*>(outerDeref->operand());
            REQUIRE(innerDeref != nullptr);
            CHECK(innerDeref->op() == "*");
        }
        // Mixed chains p->a.b and p->a->b
        {
            auto e1 = makeParser("p->a.b").parseExpression();
            const auto* outer1 = dynamic_cast<const MemberAccessExpr*>(e1.get());
            REQUIRE(outer1 != nullptr);
            CHECK(outer1->memberName() == "b");
            const auto* inner1 = dynamic_cast<const MemberAccessExpr*>(outer1->base());
            REQUIRE(inner1 != nullptr);
            CHECK(inner1->memberName() == "a");
            CHECK(dynamic_cast<const UnaryExpr*>(inner1->base()) != nullptr);

            auto e2 = makeParser("p->a->b").parseExpression();
            const auto* outer2 = dynamic_cast<const MemberAccessExpr*>(e2.get());
            REQUIRE(outer2 != nullptr);
            CHECK(outer2->memberName() == "b");
            const auto* deref2 = dynamic_cast<const UnaryExpr*>(outer2->base());
            REQUIRE(deref2 != nullptr);
            const auto* inner2 = dynamic_cast<const MemberAccessExpr*>(deref2->operand());
            REQUIRE(inner2 != nullptr);
            CHECK(inner2->memberName() == "a");
        }
    }

    SECTION("Group K: Malformed arrow syntax and separated '-' '>' fail cleanly") {
        for (const char* badSrc : {
                "p->", "p->123", "p->int", "p->+", "p->.", "p->(",
                "->age", "p->->age", "p - > age", "p-/*comment*/>age",
                "s.", "s.123", "s..age"}) {
            INFO("Source: " << badSrc);
            Parser p = makeParser(badSrc);
            auto expr = p.parseExpression();
            const bool rejected = (expr == nullptr) || p.hasError() || !p.isAtEnd();
            CHECK(rejected);
        }
    }
}
