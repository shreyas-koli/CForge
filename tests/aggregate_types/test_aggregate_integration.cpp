#include <catch2/catch.hpp>

#include "ast/ast.h"
#include "ast/compound_stmt.h"
#include "ast/enum_decl.h"
#include "ast/function.h"
#include "ast/index_expr.h"
#include "ast/member_access_expr.h"
#include "ast/printer.h"
#include "ast/program.h"
#include "ast/struct_decl.h"
#include "ast/typedef_decl.h"
#include "ast/unary_expr.h"
#include "ast/union_decl.h"
#include "ast/var_decl.h"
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
#include <vector>

static Parser makeParser(const std::string& src) {
    Lexer lexer(src);
    return Parser(lexer.tokenize());
}

static void checkBlockItemsIntoScope(const CompoundStmt& block, TypeChecker& checker) {
    for (const auto& stmt : block.statements()) {
        REQUIRE(stmt != nullptr);
        CHECK(checker.check(*stmt));
    }
}

static void checkTopLevelIntoScope(const Program& prog, TypeChecker& checker) {
    for (const auto& stmt : prog.statements()) {
        REQUIRE(stmt != nullptr);
        CHECK(checker.check(*stmt));
    }
}

static bool hasDiagContaining(const std::vector<Diagnostic>& diags, const std::string& needle) {
    for (const auto& d : diags) {
        if (d.message.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

static std::unique_ptr<Function> buildFunctionWithBody(const Function& proto, std::unique_ptr<CompoundStmt> body) {
    auto fn = std::make_unique<Function>(
        proto.name(),
        proto.returnTypeShared(),
        proto.location(),
        true,
        proto.parameterListKind(),
        proto.storageClass());
    for (const auto& param : proto.parameters()) {
        if (param) {
            fn->addParameter(std::make_unique<VariableDeclaration>(
                param->name(),
                param->typeShared(),
                nullptr,
                param->location(),
                param->storageClass()));
        }
    }
    fn->addBodyStatement(std::move(body));
    return fn;
}

// =============================================================================
// DAY 69B INTEGRATION TEST SUITE — Phase 8 Aggregate Types & Typedef
// =============================================================================

// -----------------------------------------------------------------------------
// Scenario 1: Typedef + Struct + Dot Member Access (.)
// -----------------------------------------------------------------------------
TEST_CASE("AggregateIntegration: Scenario 1 - Typedef, struct, and dot member access",
          "[day69][day69b][aggregate_types][aggregate_integration][phase8]") {
    const std::string programSrc =
        "struct Student {\n"
        "    int age;\n"
        "    char grade;\n"
        "};\n"
        "typedef struct Student Student;\n"
        "Student classRep;\n";

    Parser progParser = makeParser(programSrc);
    auto program = progParser.parseProgram();
    REQUIRE(program != nullptr);
    CHECK_FALSE(progParser.hasError());
    REQUIRE(program->statements().size() == 3);

    const auto* structDecl = dynamic_cast<const StructDecl*>(program->statements()[0].get());
    const auto* typedefDecl = dynamic_cast<const TypedefDecl*>(program->statements()[1].get());
    const auto* globalVar = dynamic_cast<const VarDecl*>(program->statements()[2].get());
    REQUIRE(structDecl != nullptr);
    REQUIRE(typedefDecl != nullptr);
    REQUIRE(globalVar != nullptr);

    REQUIRE(typedefDecl->aliasedType() != nullptr);
    REQUIRE(globalVar->type() != nullptr);
    CHECK(typedefDecl->aliasName() == "Student");
    CHECK(typedefDecl->aliasedType()->isStruct());
    CHECK(globalVar->name() == "classRep");
    CHECK(globalVar->type()->isStruct());
    CHECK(globalVar->type()->equals(*typedefDecl->aliasedType()));
    CHECK(globalVar->type()->toString() == "struct Student");

    SymbolTable table;
    table.populate(*program);

    const Symbol* aliasSym = table.lookup("Student");
    const Symbol* varSym = table.lookup("classRep");
    REQUIRE(aliasSym != nullptr);
    REQUIRE(varSym != nullptr);
    CHECK(aliasSym->isTypedef());
    CHECK(varSym->isVariable());
    CHECK(aliasSym->type()->equals(*varSym->type()));

    TypeChecker checker(table);

    auto ageExpr = makeParser("classRep.age").parseExpression();
    REQUIRE(ageExpr != nullptr);
    auto ageType = checker.inferType(*ageExpr);
    REQUIRE(ageType != nullptr);
    CHECK(ageType->isInt());

    auto gradeExpr = makeParser("classRep.grade").parseExpression();
    REQUIRE(gradeExpr != nullptr);
    auto gradeType = checker.inferType(*gradeExpr);
    REQUIRE(gradeType != nullptr);
    CHECK(gradeType->isChar());

    auto assignAge = makeParser("classRep.age = 20").parseExpression();
    REQUIRE(assignAge != nullptr);
    auto assignType = checker.inferType(*assignAge);
    REQUIRE(assignType != nullptr);
    CHECK(assignType->isInt());
    CHECK_FALSE(checker.hasErrors());

    SECTION("Unknown member and using typedef name with dot operator are diagnosed") {
        auto badMember = makeParser("classRep.unknownField").parseExpression();
        REQUIRE(badMember != nullptr);
        CHECK(checker.inferType(*badMember) == nullptr);
        CHECK(checker.hasErrors());
        CHECK(hasDiagContaining(checker.diagnostics(), "unknownField"));

        TypeChecker aliasDotChecker(table);
        auto aliasDot = makeParser("Student.age").parseExpression();
        REQUIRE(aliasDot != nullptr);
        CHECK(aliasDotChecker.inferType(*aliasDot) == nullptr);
        CHECK(aliasDotChecker.hasErrors());
        CHECK(hasDiagContaining(aliasDotChecker.diagnostics(), "unexpected type name"));
    }
}

// -----------------------------------------------------------------------------
// Scenario 2: Typedef + Pointer-to-Struct + Arrow Access (->) vs (*p).member
// -----------------------------------------------------------------------------
TEST_CASE("AggregateIntegration: Scenario 2 - Typedef pointer-to-struct and arrow access",
          "[day69][day69b][aggregate_types][aggregate_integration][phase8]") {
    const std::string declSrc =
        "struct Student {\n"
        "    int age;\n"
        "    char grade;\n"
        "};\n"
        "typedef struct Student Student;\n"
        "typedef Student *StudentPtr;\n"
        "Student s;\n"
        "StudentPtr p = &s;\n"
        "Student *q = p;\n";

    Parser parser = makeParser(declSrc);
    auto program = parser.parseProgram();
    REQUIRE(program != nullptr);
    CHECK_FALSE(parser.hasError());
    REQUIRE(program->statements().size() == 6);

    {
        TypeChecker scopedChecker;
        CHECK(scopedChecker.check(*program));
        CHECK_FALSE(scopedChecker.hasErrors());
    }

    TypeChecker checker;
    checkTopLevelIntoScope(*program, checker);
    CHECK_FALSE(checker.hasErrors());

    const Symbol* pSym = checker.symbolTable().lookup("p");
    const Symbol* qSym = checker.symbolTable().lookup("q");
    REQUIRE(pSym != nullptr);
    REQUIRE(qSym != nullptr);
    CHECK(pSym->type()->isPointer());
    CHECK(pSym->type()->equals(*qSym->type()));

    // Verify p->age lowers to (*p).age and matches (*p).age semantically
    auto arrowAge = makeParser("p->age").parseExpression();
    auto derefDotAge = makeParser("(*p).age").parseExpression();
    REQUIRE(arrowAge != nullptr);
    REQUIRE(derefDotAge != nullptr);

    const auto* maArrow = dynamic_cast<const MemberAccessExpr*>(arrowAge.get());
    REQUIRE(maArrow != nullptr);
    CHECK(dynamic_cast<const UnaryExpr*>(maArrow->base()) != nullptr);

    auto arrowAgeType = checker.inferType(*arrowAge);
    auto derefDotType = checker.inferType(*derefDotAge);
    REQUIRE(arrowAgeType != nullptr);
    REQUIRE(derefDotType != nullptr);
    CHECK(arrowAgeType->isInt());
    CHECK(arrowAgeType->equals(*derefDotType));

    auto arrowGrade = makeParser("p->grade").parseExpression();
    REQUIRE(arrowGrade != nullptr);
    auto arrowGradeType = checker.inferType(*arrowGrade);
    REQUIRE(arrowGradeType != nullptr);
    CHECK(arrowGradeType->isChar());

    auto assignViaArrow = makeParser("p->grade = 'A'").parseExpression();
    REQUIRE(assignViaArrow != nullptr);
    auto assignGradeType = checker.inferType(*assignViaArrow);
    REQUIRE(assignGradeType != nullptr);
    CHECK(assignGradeType->isChar());
    CHECK_FALSE(checker.hasErrors());

    SECTION("Invalid arrow/dot combinations are diagnosed cleanly") {
        auto dotOnPtr = makeParser("p.age").parseExpression();
        REQUIRE(dotOnPtr != nullptr);
        CHECK(checker.inferType(*dotOnPtr) == nullptr);
        CHECK(checker.hasErrors());

        TypeChecker arrowOnValChecker(checker.symbolTable());
        auto arrowOnVal = makeParser("s->age").parseExpression();
        REQUIRE(arrowOnVal != nullptr);
        CHECK(arrowOnValChecker.inferType(*arrowOnVal) == nullptr);
        CHECK(arrowOnValChecker.hasErrors());

        TypeChecker missingArrowChecker(checker.symbolTable());
        auto missingArrow = makeParser("p->missing").parseExpression();
        REQUIRE(missingArrow != nullptr);
        CHECK(missingArrowChecker.inferType(*missingArrow) == nullptr);
        CHECK(missingArrowChecker.hasErrors());
    }
}

// -----------------------------------------------------------------------------
// Scenario 3: Nested Struct + Pointer + Array + Member Access Chaining
// -----------------------------------------------------------------------------
TEST_CASE("AggregateIntegration: Scenario 3 - Nested struct, array, and pointer chaining",
          "[day69][day69b][aggregate_types][aggregate_integration][phase8]") {
    const std::string src =
        "struct Date {\n"
        "    int year;\n"
        "    int month;\n"
        "    int day;\n"
        "};\n"
        "typedef struct Date Date;\n"
        "typedef Date *DatePtr;\n"
        "struct Entry {\n"
        "    DatePtr created;\n"
        "    int values[4];\n"
        "    Date *next;\n"
        "};\n"
        "typedef struct Entry Entry;\n"
        "typedef Entry *EntryPtr;\n"
        "typedef int *IntPtr;\n"
        "Entry entry;\n"
        "EntryPtr entries[3];\n"
        "Entry *ep = &entry;\n"
        "IntPtr vp = ep->values;\n";

    Parser parser = makeParser(src);
    auto program = parser.parseProgram();
    REQUIRE(program != nullptr);
    CHECK_FALSE(parser.hasError());
    REQUIRE(program->statements().size() == 11);

    TypeChecker checker;
    checkTopLevelIntoScope(*program, checker);
    CHECK_FALSE(checker.hasErrors());

    const Symbol* entriesSym = checker.symbolTable().lookup("entries");
    const Symbol* epSym = checker.symbolTable().lookup("ep");
    const Symbol* vpSym = checker.symbolTable().lookup("vp");
    REQUIRE(entriesSym != nullptr);
    REQUIRE(epSym != nullptr);
    REQUIRE(vpSym != nullptr);
    CHECK(entriesSym->type()->isArray());
    CHECK(epSym->type()->isPointer());
    CHECK(vpSym->type()->toString() == "int*");

    auto e1 = makeParser("entries[1]->created->year").parseExpression();
    REQUIRE(e1 != nullptr);
    auto t1 = checker.inferType(*e1);
    REQUIRE(t1 != nullptr);
    CHECK(t1->isInt());

    auto e2 = makeParser("entries[0]->values[2]").parseExpression();
    REQUIRE(e2 != nullptr);
    auto t2 = checker.inferType(*e2);
    REQUIRE(t2 != nullptr);
    CHECK(t2->isInt());

    auto e3 = makeParser("ep->next->month").parseExpression();
    REQUIRE(e3 != nullptr);
    auto t3 = checker.inferType(*e3);
    REQUIRE(t3 != nullptr);
    CHECK(t3->isInt());

    auto e4 = makeParser("*(ep->values + 3) = 42").parseExpression();
    REQUIRE(e4 != nullptr);
    auto t4 = checker.inferType(*e4);
    REQUIRE(t4 != nullptr);
    CHECK(t4->isInt());
    CHECK_FALSE(checker.hasErrors());

    auto decayedValues = makeParser("ep->values").parseExpression();
    REQUIRE(decayedValues != nullptr);
    auto decayedType = checker.inferType(*decayedValues);
    REQUIRE(decayedType != nullptr);
    CHECK(decayedType->isArray());
}

// -----------------------------------------------------------------------------
// Scenario 4: Union + Typedef + Dot & Arrow Access + Distinct Tag Identity
// -----------------------------------------------------------------------------
TEST_CASE("AggregateIntegration: Scenario 4 - Union with typedef, member access, and identity",
          "[day69][day69b][aggregate_types][aggregate_integration][phase8]") {
    const std::string src =
        "union Data {\n"
        "    int i;\n"
        "    double d;\n"
        "    char c;\n"
        "};\n"
        "union AltData {\n"
        "    int i;\n"
        "};\n"
        "struct SameShape {\n"
        "    int i;\n"
        "};\n"
        "typedef union Data Data;\n"
        "typedef Data *DataPtr;\n"
        "typedef union AltData AltData;\n"
        "typedef struct SameShape SameShape;\n"
        "union Data u1;\n"
        "Data u2;\n"
        "DataPtr pu1 = &u1;\n"
        "DataPtr pu2 = &u2;\n"
        "union AltData alt;\n"
        "struct SameShape ss;\n";

    Parser parser = makeParser(src);
    auto program = parser.parseProgram();
    REQUIRE(program != nullptr);
    CHECK_FALSE(parser.hasError());

    TypeChecker checker;
    checkTopLevelIntoScope(*program, checker);
    CHECK_FALSE(checker.hasErrors());

    auto dotInt = makeParser("u1.i").parseExpression();
    auto arrowDouble = makeParser("pu2->d").parseExpression();
    auto arrowChar = makeParser("pu2->c = 'Z'").parseExpression();
    auto ptrAssign = makeParser("pu1 = pu2").parseExpression();
    REQUIRE(dotInt != nullptr);
    REQUIRE(arrowDouble != nullptr);
    REQUIRE(arrowChar != nullptr);
    REQUIRE(ptrAssign != nullptr);

    auto ti = checker.inferType(*dotInt);
    auto td = checker.inferType(*arrowDouble);
    auto tc = checker.inferType(*arrowChar);
    auto ta = checker.inferType(*ptrAssign);
    REQUIRE(ti != nullptr);
    REQUIRE(td != nullptr);
    REQUIRE(tc != nullptr);
    REQUIRE(ta != nullptr);
    CHECK(ti->isInt());
    CHECK(td->isDouble());
    CHECK(tc->isChar());
    CHECK(ta->isPointer());
    CHECK_FALSE(checker.hasErrors());

    // Distinct union tag pointer and same-shape struct pointer remain incompatible
    auto assignAltPtr = makeParser("pu1 = &alt").parseExpression();
    REQUIRE(assignAltPtr != nullptr);
    CHECK(checker.inferType(*assignAltPtr) == nullptr);
    CHECK(checker.hasErrors());

    TypeChecker structUnionChecker(checker.symbolTable());
    auto assignStructPtr = makeParser("pu1 = &ss").parseExpression();
    REQUIRE(assignStructPtr != nullptr);
    CHECK(structUnionChecker.inferType(*assignStructPtr) == nullptr);
    CHECK(structUnionChecker.hasErrors());

    // Whole-union value assignment remains rejected (deferred)
    TypeChecker unionValChecker(checker.symbolTable());
    auto assignUnionVal = makeParser("u1 = u2").parseExpression();
    REQUIRE(assignUnionVal != nullptr);
    CHECK(unionValChecker.inferType(*assignUnionVal) == nullptr);
    CHECK(unionValChecker.hasErrors());
}

// -----------------------------------------------------------------------------
// Scenario 5: Combined Cross-Feature Program (Struct + Union + Enum + Typedef)
// -----------------------------------------------------------------------------
TEST_CASE("AggregateIntegration: Scenario 5 - Combined struct, union, enum, typedef program",
          "[day69][day69b][aggregate_types][aggregate_integration][phase8]") {
    const std::string programSrc =
        "enum Kind {\n"
        "    KIND_INT,\n"
        "    KIND_DOUBLE = 5,\n"
        "    KIND_CHAR\n"
        "};\n"
        "typedef enum Kind Kind;\n"
        "struct Point {\n"
        "    int x;\n"
        "    int y;\n"
        "};\n"
        "typedef struct Point Point;\n"
        "typedef Point *PointPtr;\n"
        "union Payload {\n"
        "    int i;\n"
        "    double d;\n"
        "    char c;\n"
        "};\n"
        "typedef union Payload Payload;\n"
        "typedef Payload *PayloadPtr;\n"
        "struct Record {\n"
        "    Kind kind;\n"
        "    PointPtr origin;\n"
        "    PayloadPtr value;\n"
        "    Point *next;\n"
        "};\n"
        "typedef struct Record Record;\n"
        "typedef Record *RecordPtr;\n"
        "Record globalRec;\n";

    Parser progParser = makeParser(programSrc);
    auto program = progParser.parseProgram();
    REQUIRE(program != nullptr);
    CHECK_FALSE(progParser.hasError());
    REQUIRE(program->statements().size() == 12);

    SymbolTable table;
    table.populate(*program);

    const Symbol* kInt = table.lookup("KIND_INT");
    const Symbol* kDbl = table.lookup("KIND_DOUBLE");
    const Symbol* kChr = table.lookup("KIND_CHAR");
    const Symbol* gRec = table.lookup("globalRec");
    REQUIRE(kInt != nullptr);
    REQUIRE(kDbl != nullptr);
    REQUIRE(kChr != nullptr);
    REQUIRE(gRec != nullptr);
    CHECK(kInt->isEnumConstant());
    CHECK(kInt->enumValue() == 0);
    CHECK(kDbl->enumValue() == 5);
    CHECK(kChr->enumValue() == 6);
    CHECK(gRec->isVariable());

    RedeclarationChecker redecl;
    CHECK(redecl.check(*program));
    CHECK_FALSE(redecl.hasErrors());

    TypeChecker checker(table);

    auto eKind = makeParser("globalRec.kind = KIND_CHAR").parseExpression();
    auto eOriginY = makeParser("globalRec.origin->y").parseExpression();
    auto ePayloadD = makeParser("globalRec.value->d").parseExpression();
    auto eNextX = makeParser("globalRec.next->x").parseExpression();
    REQUIRE(eKind != nullptr);
    REQUIRE(eOriginY != nullptr);
    REQUIRE(ePayloadD != nullptr);
    REQUIRE(eNextX != nullptr);

    auto tKind = checker.inferType(*eKind);
    auto tOriginY = checker.inferType(*eOriginY);
    auto tPayloadD = checker.inferType(*ePayloadD);
    auto tNextX = checker.inferType(*eNextX);
    REQUIRE(tKind != nullptr);
    REQUIRE(tOriginY != nullptr);
    REQUIRE(tPayloadD != nullptr);
    REQUIRE(tNextX != nullptr);
    CHECK(tKind->isEnum());
    CHECK(tOriginY->isInt());
    CHECK(tPayloadD->isDouble());
    CHECK(tNextX->isInt());
    CHECK_FALSE(checker.hasErrors());

    ASTPrinter printer;
    std::string printed = printer.print(program.get());
    CHECK(printed.find("EnumDecl: enum Kind") != std::string::npos);
    CHECK(printed.find("StructDecl: struct Point") != std::string::npos);
    CHECK(printed.find("UnionDecl: union Payload") != std::string::npos);
    CHECK(printed.find("StructDecl: struct Record") != std::string::npos);
    CHECK(printed.find("TypedefDecl: RecordPtr") != std::string::npos);
    CHECK(printed.find("VarDecl: struct Record globalRec") != std::string::npos);
}

// -----------------------------------------------------------------------------
// Scenario 6: Enum + Typedef + Struct + Function Signatures & Return Checking
// -----------------------------------------------------------------------------
TEST_CASE("AggregateIntegration: Scenario 6 - Enum, typedef, and function return/call integration",
          "[day69][day69b][aggregate_types][aggregate_integration][phase8]") {
    const std::string src =
        "enum Status {\n"
        "    STATUS_OK = 0,\n"
        "    STATUS_ERR = -1,\n"
        "    STATUS_RETRY\n"
        "};\n"
        "typedef enum Status Status;\n"
        "enum Color { COLOR_RED, COLOR_BLUE };\n"
        "struct Packet {\n"
        "    Status status;\n"
        "    int code;\n"
        "};\n"
        "typedef struct Packet Packet;\n"
        "typedef Packet *PacketPtr;\n"
        "Status checkPacket(PacketPtr p, Status fallback);\n"
        "int readCode(PacketPtr p);\n"
        "Packet globalPkt;\n"
        "{\n"
        "    Packet pkt;\n"
        "    PacketPtr ptr = &pkt;\n"
        "    Status checked = checkPacket(ptr, STATUS_RETRY);\n"
        "    int codeVal = readCode(ptr);\n"
        "}";

    Parser parser = makeParser(src);
    auto edStatus = parser.parseEnumDeclaration();
    auto tdStatus = parser.parseTypedefDeclaration();
    auto edColor = parser.parseEnumDeclaration();
    auto sdPacket = parser.parseStructDeclaration();
    auto tdPacket = parser.parseTypedefDeclaration();
    auto tdPacketPtr = parser.parseTypedefDeclaration();
    auto fnCheck = parser.parseFunctionDeclaration();
    auto fnRead = parser.parseFunctionDeclaration();
    auto gPkt = parser.parseVarDecl();
    auto block = parser.parseCompoundStatement();

    REQUIRE(edStatus != nullptr);
    REQUIRE(tdStatus != nullptr);
    REQUIRE(edColor != nullptr);
    REQUIRE(sdPacket != nullptr);
    REQUIRE(tdPacket != nullptr);
    REQUIRE(tdPacketPtr != nullptr);
    REQUIRE(fnCheck != nullptr);
    REQUIRE(fnRead != nullptr);
    REQUIRE(gPkt != nullptr);
    REQUIRE(block != nullptr);
    CHECK_FALSE(parser.hasError());

    Program program;
    program.addStatement(std::move(edStatus));
    program.addStatement(std::move(tdStatus));
    program.addStatement(std::move(edColor));
    program.addStatement(std::move(sdPacket));
    program.addStatement(std::move(tdPacket));
    program.addStatement(std::move(tdPacketPtr));
    program.addStatement(std::move(fnCheck));
    program.addStatement(std::move(fnRead));
    program.addStatement(std::move(gPkt));

    SymbolTable table;
    table.populate(program);

    const Symbol* retrySym = table.lookup("STATUS_RETRY");
    REQUIRE(retrySym != nullptr);
    CHECK(retrySym->enumValue() == 0);

    const Symbol* checkFn = table.lookup("checkPacket");
    REQUIRE(checkFn != nullptr);
    CHECK(checkFn->isFunction());
    REQUIRE(checkFn->type() != nullptr);
    CHECK(checkFn->type()->isEnum());
    REQUIRE(checkFn->parameterTypes().size() == 2);
    CHECK(checkFn->parameterTypes()[0]->isPointer());
    CHECK(checkFn->parameterTypes()[1]->isEnum());

    {
        TypeChecker checker(table);
        CHECK(checker.check(*block));
        CHECK_FALSE(checker.hasErrors());
    }

    CallChecker callChecker(table);
    CHECK(callChecker.check(*block));
    CHECK_FALSE(callChecker.hasErrors());

    SECTION("ReturnChecker validates enum/typedef return compatibility and rejects mismatches") {
        Parser okRetParser = makeParser("enum Status { STATUS_OK = 0 }; typedef enum Status Status; Status getOkStatus(); return STATUS_OK;");
        auto okEd = okRetParser.parseEnumDeclaration();
        auto okTd = okRetParser.parseTypedefDeclaration();
        auto okProto = okRetParser.parseFunctionDeclaration();
        auto okRet = okRetParser.parseReturnStatement();
        REQUIRE(okEd != nullptr);
        REQUIRE(okTd != nullptr);
        REQUIRE(okProto != nullptr);
        REQUIRE(okRet != nullptr);
        auto okBody = std::make_unique<CompoundStmt>();
        okBody->addStatement(std::move(okRet));
        auto fnOkFull = buildFunctionWithBody(*okProto, std::move(okBody));

        ReturnChecker retOk(table);
        CHECK(retOk.check(*fnOkFull));
        CHECK_FALSE(retOk.hasErrors());

        Parser badRetParser = makeParser("struct Packet { int code; }; typedef struct Packet *PacketPtr; PacketPtr getNullLike(); { int x = 5; } return x;");
        auto badSd = badRetParser.parseStructDeclaration();
        auto badTd = badRetParser.parseTypedefDeclaration();
        auto badProto = badRetParser.parseFunctionDeclaration();
        auto badBody = badRetParser.parseCompoundStatement();
        auto badRet = badRetParser.parseReturnStatement();
        REQUIRE(badSd != nullptr);
        REQUIRE(badTd != nullptr);
        REQUIRE(badProto != nullptr);
        REQUIRE(badBody != nullptr);
        REQUIRE(badRet != nullptr);
        badBody->addStatement(std::move(badRet));
        auto fnBadFull = buildFunctionWithBody(*badProto, std::move(badBody));

        ReturnChecker retBad(table);
        CHECK_FALSE(retBad.check(*fnBadFull));
        CHECK(retBad.hasErrors());
    }

    SECTION("Distinct enum tag pointers are incompatible while enum-int values interoperate") {
        Parser mixedParser = makeParser(
            "enum Status { STATUS_OK = 0 };\n"
            "typedef enum Status Status;\n"
            "enum Color { COLOR_RED };\n"
            "{\n"
            "    enum Color c = COLOR_RED;\n"
            "    int n = c;\n"
            "    enum Color *cp = &c;\n"
            "    Status *sp = cp;\n"
            "}");
        auto b1 = mixedParser.parseEnumDeclaration();
        auto b2 = mixedParser.parseTypedefDeclaration();
        auto b3 = mixedParser.parseEnumDeclaration();
        auto mixedBlock = mixedParser.parseCompoundStatement();
        REQUIRE(b1 != nullptr);
        REQUIRE(b2 != nullptr);
        REQUIRE(b3 != nullptr);
        REQUIRE(mixedBlock != nullptr);
        CHECK_FALSE(mixedParser.hasError());

        TypeChecker mixedChecker(table);
        CHECK_FALSE(mixedChecker.check(*mixedBlock));
        CHECK(mixedChecker.hasErrors());
    }
}

// -----------------------------------------------------------------------------
// Scenario 7: Qualifier, Pointer, Array, and Const Struct Typedef Composition
// -----------------------------------------------------------------------------
TEST_CASE("AggregateIntegration: Scenario 7 - Qualifiers, pointers, arrays, and const aggregates",
          "[day69][day69b][aggregate_types][aggregate_integration][phase8]") {
    const std::string src =
        "struct Vec {\n"
        "    int x;\n"
        "    int y;\n"
        "};\n"
        "typedef struct Vec Vec;\n"
        "typedef int *IntPtr;\n"
        "typedef const int ConstInt;\n"
        "typedef int Row4[4];\n"
        "Vec globalVec;\n"
        "{\n"
        "    int target = 10;\n"
        "    int other = 20;\n"
        "    const IntPtr cp = &target;\n"
        "    ConstInt *pci = &target;\n"
        "    Row4 row;\n"
        "    IntPtr rp = row;\n"
        "    const Vec cv;\n"
        "}";

    Parser parser = makeParser(src);
    auto sdVec = parser.parseStructDeclaration();
    auto tdVec = parser.parseTypedefDeclaration();
    auto tdIntPtr = parser.parseTypedefDeclaration();
    auto tdConstInt = parser.parseTypedefDeclaration();
    auto tdRow4 = parser.parseTypedefDeclaration();
    auto vdGlobalVec = parser.parseVarDecl();
    auto block = parser.parseCompoundStatement();

    REQUIRE(sdVec != nullptr);
    REQUIRE(tdVec != nullptr);
    REQUIRE(tdIntPtr != nullptr);
    REQUIRE(tdConstInt != nullptr);
    REQUIRE(tdRow4 != nullptr);
    REQUIRE(vdGlobalVec != nullptr);
    REQUIRE(block != nullptr);
    CHECK_FALSE(parser.hasError());

    TypeChecker checker;
    CHECK(checker.check(*sdVec));
    CHECK(checker.check(*vdGlobalVec));
    checkBlockItemsIntoScope(*block, checker);
    CHECK_FALSE(checker.hasErrors());

    const Symbol* cpSym = checker.symbolTable().lookup("cp");
    const Symbol* pciSym = checker.symbolTable().lookup("pci");
    const Symbol* rowSym = checker.symbolTable().lookup("row");
    const Symbol* rpSym = checker.symbolTable().lookup("rp");
    const Symbol* cvSym = checker.symbolTable().lookup("cv");
    REQUIRE(cpSym != nullptr);
    REQUIRE(pciSym != nullptr);
    REQUIRE(rowSym != nullptr);
    REQUIRE(rpSym != nullptr);
    REQUIRE(cvSym != nullptr);

    // const IntPtr is 'int* const', NOT 'const int*'
    CHECK(cpSym->type()->isConst());
    const auto* cpPtr = dynamic_cast<const PointerType*>(cpSym->type());
    REQUIRE(cpPtr != nullptr);
    CHECK_FALSE(cpPtr->pointeeType()->isConst());

    // ConstInt* is 'const int*' (non-const pointer to const int)
    CHECK_FALSE(pciSym->type()->isConst());
    const auto* pciPtr = dynamic_cast<const PointerType*>(pciSym->type());
    REQUIRE(pciPtr != nullptr);
    CHECK(pciPtr->pointeeType()->isConst());

    // Row4 is 'int[4]' and decays to IntPtr ('int*')
    CHECK(rowSym->type()->isArray());
    CHECK(rowSym->type()->toString() == "int[4]");
    CHECK(rpSym->type()->toString() == "int*");

    // Mutating through cp succeeds; reassigning cp fails
    auto writePointee = makeParser("*cp = 33").parseExpression();
    REQUIRE(writePointee != nullptr);
    CHECK(checker.inferType(*writePointee) != nullptr);
    CHECK_FALSE(checker.hasErrors());

    auto reassignCp = makeParser("cp = &other").parseExpression();
    REQUIRE(reassignCp != nullptr);
    CHECK(checker.inferType(*reassignCp) == nullptr);
    CHECK(checker.hasErrors());

    // Reassigning pci succeeds; mutating through pci fails
    TypeChecker pciChecker(checker.symbolTable());
    auto reassignPci = makeParser("pci = &other").parseExpression();
    REQUIRE(reassignPci != nullptr);
    CHECK(pciChecker.inferType(*reassignPci) != nullptr);
    CHECK_FALSE(pciChecker.hasErrors());

    auto writePci = makeParser("*pci = 99").parseExpression();
    REQUIRE(writePci != nullptr);
    CHECK(pciChecker.inferType(*writePci) == nullptr);
    CHECK(pciChecker.hasErrors());

    // Reading const struct member yields const int; assigning to it is rejected
    TypeChecker cvChecker(checker.symbolTable());
    auto readCvX = makeParser("cv.x").parseExpression();
    REQUIRE(readCvX != nullptr);
    auto cvXType = cvChecker.inferType(*readCvX);
    REQUIRE(cvXType != nullptr);
    CHECK(cvXType->isInt());
    CHECK(cvXType->isConst());
    CHECK_FALSE(cvChecker.hasErrors());

    auto writeCvX = makeParser("cv.x = 7").parseExpression();
    REQUIRE(writeCvX != nullptr);
    CHECK(cvChecker.inferType(*writeCvX) == nullptr);
    CHECK(cvChecker.hasErrors());
}

// -----------------------------------------------------------------------------
// Scenario 8: Tag vs Ordinary Namespaces and Lexical Scope Shadowing
// -----------------------------------------------------------------------------
TEST_CASE("AggregateIntegration: Scenario 8 - Namespace separation and lexical shadowing",
          "[day69][day69b][aggregate_types][aggregate_integration][phase8]") {
    SECTION("Tag names and ordinary typedef/variable names live in distinct namespaces") {
        const std::string src =
            "struct Node { int value; };\n"
            "union Box { int raw; };\n"
            "enum Mode { MODE_A, MODE_B };\n"
            "typedef struct Node Node;\n"
            "typedef union Box Box;\n"
            "typedef enum Mode Mode;\n"
            "Node n;\n"
            "Box b;\n"
            "Mode m = MODE_A;\n";
        Parser parser = makeParser(src);
        auto program = parser.parseProgram();
        REQUIRE(program != nullptr);
        CHECK_FALSE(parser.hasError());

        TypeChecker checker;
        CHECK(checker.check(*program));
        CHECK_FALSE(checker.hasErrors());
    }

    SECTION("Inner block typedef and variable shadowing preserve outer typedef after block exit") {
        const std::string src =
            "struct S { int id; };\n"
            "typedef int Metric;\n"
            "{\n"
            "    Metric outerVal = 1;\n"
            "    {\n"
            "        typedef struct S Metric;\n"
            "        Metric innerStruct;\n"
            "    }\n"
            "    Metric afterBlock = outerVal;\n"
            "}";
        Parser parser = makeParser(src);
        auto sd = parser.parseStructDeclaration();
        auto td = parser.parseTypedefDeclaration();
        auto block = parser.parseCompoundStatement();
        REQUIRE(sd != nullptr);
        REQUIRE(td != nullptr);
        REQUIRE(block != nullptr);
        CHECK_FALSE(parser.hasError());

        TypeChecker checker;
        CHECK(checker.check(*sd));
        CHECK(checker.check(*td));
        CHECK(checker.check(*block));
        CHECK_FALSE(checker.hasErrors());
    }

    SECTION("Tag collisions and ordinary namespace collisions are diagnosed") {
        // Tag collision: struct Tag then union Tag
        Parser tagParser = makeParser("struct Tag { int x; }; union Tag { int y; };");
        auto tagProg = tagParser.parseProgram();
        CHECK(tagProg == nullptr);
        CHECK(tagParser.hasError());

        // Ordinary namespace collision: enum constant vs typedef
        Parser enumTypedefParser = makeParser("enum Flag { FLAG_ONE }; typedef int FLAG_ONE;");
        auto etProg = enumTypedefParser.parseProgram();
        REQUIRE(etProg != nullptr);
        RedeclarationChecker etRedecl;
        CHECK_FALSE(etRedecl.check(*etProg));
        CHECK(etRedecl.hasErrors());

        // Ordinary namespace collision: typedef vs variable in same scope
        Parser varTypedefParser = makeParser("{\n    typedef int Count;\n    int Count;\n}");
        auto vtBlock = varTypedefParser.parseCompoundStatement();
        REQUIRE(vtBlock != nullptr);
        RedeclarationChecker vtRedecl;
        CHECK_FALSE(vtRedecl.check(*vtBlock));
        CHECK(vtRedecl.hasErrors());
    }
}

// -----------------------------------------------------------------------------
// Scenario 9: Full Semantic Multi-Checker Pipeline Across All Phase 8 Constructs
// -----------------------------------------------------------------------------
TEST_CASE("AggregateIntegration: Scenario 9 - Multi-checker semantic pipeline integration",
          "[day69][day69b][aggregate_types][aggregate_integration][phase8]") {
    const std::string programSrc =
        "enum Role { ROLE_USER, ROLE_ADMIN };\n"
        "typedef enum Role Role;\n"
        "struct Account {\n"
        "    int id;\n"
        "    Role role;\n"
        "};\n"
        "typedef struct Account Account;\n"
        "typedef Account *AccountPtr;\n"
        "int isAdmin(AccountPtr acc);\n";

    const std::string bodyDeclsSrc =
        "{\n"
        "    Account acc;\n"
        "    AccountPtr ptr = &acc;\n"
        "    int res = isAdmin(ptr);\n"
        "}";

    // Parse program and verifyUser() + body on the same Parser so typedefs stay visible
    Parser combinedParser = makeParser(programSrc + "int verifyUser();\n" + bodyDeclsSrc + "\nreturn res;");
    auto edRole = combinedParser.parseEnumDeclaration();
    auto tdRole = combinedParser.parseTypedefDeclaration();
    auto sdAccount = combinedParser.parseStructDeclaration();
    auto tdAccount = combinedParser.parseTypedefDeclaration();
    auto tdAccountPtr = combinedParser.parseTypedefDeclaration();
    auto fnIsAdmin = combinedParser.parseFunctionDeclaration();
    auto fnVerifyProto = combinedParser.parseFunctionDeclaration();
    auto body = combinedParser.parseCompoundStatement();
    auto retStmt = combinedParser.parseReturnStatement();

    REQUIRE(edRole != nullptr);
    REQUIRE(tdRole != nullptr);
    REQUIRE(sdAccount != nullptr);
    REQUIRE(tdAccount != nullptr);
    REQUIRE(tdAccountPtr != nullptr);
    REQUIRE(fnIsAdmin != nullptr);
    REQUIRE(fnVerifyProto != nullptr);
    REQUIRE(body != nullptr);
    REQUIRE(retStmt != nullptr);
    CHECK_FALSE(combinedParser.hasError());
    body->addStatement(std::move(retStmt));

    Program program;
    program.addStatement(std::move(edRole));
    program.addStatement(std::move(tdRole));
    program.addStatement(std::move(sdAccount));
    program.addStatement(std::move(tdAccount));
    program.addStatement(std::move(tdAccountPtr));
    program.addStatement(std::move(fnIsAdmin));

    SymbolTable sharedTable;
    sharedTable.populate(program);

    auto fn = buildFunctionWithBody(*fnVerifyProto, std::move(body));
    REQUIRE(fn != nullptr);

    // All 5 semantic checkers agree on valid Phase 8 code
    RedeclarationChecker progRedecl;
    CHECK(progRedecl.check(program));
    CHECK_FALSE(progRedecl.hasErrors());

    RedeclarationChecker redecl(sharedTable);
    CHECK(redecl.check(*fn));
    CHECK_FALSE(redecl.hasErrors());

    UndeclaredChecker undecl(sharedTable);
    CHECK(undecl.check(*fn));
    CHECK_FALSE(undecl.hasErrors());

    CallChecker callCheck(sharedTable);
    CHECK(callCheck.check(*fn));
    CHECK_FALSE(callCheck.hasErrors());

    ReturnChecker retCheck(sharedTable);
    CHECK(retCheck.check(*fn));
    CHECK_FALSE(retCheck.hasErrors());

    TypeChecker typeCheck(sharedTable);
    CHECK(typeCheck.check(*fn));
    CHECK_FALSE(typeCheck.hasErrors());

    SECTION("Semantic checkers catch undeclared identifiers inside typedef blocks") {
        Parser errParser = makeParser(programSrc +
            "{\n"
            "    Account acc;\n"
            "    int bad = isAdmin(missingPtr);\n"
            "}");
        REQUIRE(errParser.parseEnumDeclaration() != nullptr);
        REQUIRE(errParser.parseTypedefDeclaration() != nullptr);
        REQUIRE(errParser.parseStructDeclaration() != nullptr);
        REQUIRE(errParser.parseTypedefDeclaration() != nullptr);
        REQUIRE(errParser.parseTypedefDeclaration() != nullptr);
        REQUIRE(errParser.parseFunctionDeclaration() != nullptr);
        auto errBody = errParser.parseCompoundStatement();
        REQUIRE(errBody != nullptr);
        CHECK_FALSE(errParser.hasError());

        UndeclaredChecker errUndecl(sharedTable);
        CHECK_FALSE(errUndecl.check(*errBody));
        CHECK(errUndecl.hasErrors());
        CHECK(hasDiagContaining(errUndecl.diagnostics(), "missingPtr"));
    }
}

// -----------------------------------------------------------------------------
// Scenario 10: Negative and Boundary Phase 8 Integration Cases
// -----------------------------------------------------------------------------
TEST_CASE("AggregateIntegration: Scenario 10 - Negative and boundary Phase 8 integration cases",
          "[day69][day69b][aggregate_types][aggregate_integration][phase8]") {
    SECTION("Permitted identical typedef redeclaration vs conflicting redefinition") {
        Parser okParser = makeParser("typedef int Meter; typedef int Meter; Meter dist;");
        auto okProg = okParser.parseProgram();
        REQUIRE(okProg != nullptr);
        CHECK_FALSE(okParser.hasError());
        RedeclarationChecker okRedecl;
        CHECK(okRedecl.check(*okProg));
        CHECK_FALSE(okRedecl.hasErrors());

        Parser badParser = makeParser("struct A { int x; }; struct B { int x; }; typedef struct A Item; typedef struct B Item;");
        auto badProg = badParser.parseProgram();
        CHECK(badProg == nullptr);
        CHECK(badParser.hasError());
    }

    SECTION("Undefined aggregate tags, empty aggregates, duplicate members, and unknown typedef base") {
        Parser undefStruct = makeParser("struct Ghost g;");
        CHECK(undefStruct.parseProgram() == nullptr);
        CHECK(undefStruct.hasError());

        Parser emptyUnion = makeParser("union Empty { };");
        CHECK(emptyUnion.parseProgram() == nullptr);
        CHECK(emptyUnion.hasError());

        Parser dupMember = makeParser("struct Dup { int a; double a; };");
        CHECK(dupMember.parseProgram() == nullptr);
        CHECK(dupMember.hasError());

        Parser unknownTypedef = makeParser("typedef UnknownAlias BadAlias;");
        CHECK(unknownTypedef.parseProgram() == nullptr);
        CHECK(unknownTypedef.hasError());
    }

    SECTION("Typedef names and enum constants cannot be used as lvalues or misused as values") {
        const std::string setupSrc =
            "enum Code { CODE_ONE = 1 };\n"
            "struct Pair { int a; int b; };\n"
            "typedef struct Pair Pair;\n";
        Parser p = makeParser(setupSrc);
        auto prog = p.parseProgram();
        REQUIRE(prog != nullptr);
        CHECK_FALSE(p.hasError());

        SymbolTable table;
        table.populate(*prog);

        for (const std::string& badExprSrc : {
                 std::string("Pair + 1"),
                 std::string("Pair = 5"),
                 std::string("&Pair"),
                 std::string("CODE_ONE = 2"),
                 std::string("&CODE_ONE"),
                 std::string("CODE_ONE.a")
             }) {
            TypeChecker checker(table);
            auto expr = makeParser(badExprSrc).parseExpression();
            REQUIRE(expr != nullptr);
            CHECK(checker.inferType(*expr) == nullptr);
            CHECK(checker.hasErrors());
        }
    }
}
