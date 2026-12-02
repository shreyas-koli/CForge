#include <catch2/catch.hpp>

#include "semantic/type_checker.h"
#include "types/conversions.h"
#include "types/type.h"

#include <cstddef>
#include <limits>
#include <memory>
#include <vector>

// =============================================================================
// DAY 64 TESTS — StructType Representation (Phase 8)
// =============================================================================

TEST_CASE("StructType: Group A - StructType representation and ordered member metadata", "[types][struct][struct_type][day64]") {
    std::vector<StructMember> members = {
        {"age", Type::getInt()},
        {"grade", Type::getChar()}
    };

    auto studentType = Type::getStruct("Student", members);
    REQUIRE(studentType != nullptr);

    // Kind and category queries
    CHECK(studentType->kind() == TypeKind::Struct);
    CHECK(studentType->getKind() == TypeKind::Struct);
    CHECK(studentType->isStruct());
    CHECK_FALSE(studentType->isPrimitive());
    CHECK_FALSE(studentType->isInteger());
    CHECK_FALSE(studentType->isFloatingPoint());
    CHECK_FALSE(studentType->isArithmetic());
    CHECK_FALSE(studentType->isArray());
    CHECK_FALSE(studentType->isPointer());
    CHECK_FALSE(studentType->isVoid());
    CHECK_FALSE(studentType->isUnknown());
    CHECK_FALSE(studentType->isConst());
    CHECK_FALSE(studentType->isVolatile());

    // Tag, stringification, and ordered member collection
    CHECK(studentType->tag() == "Student");
    CHECK(studentType->toString() == "struct Student");
    CHECK(std::string(studentType->name()) == "struct Student");
    CHECK(typeKindToString(TypeKind::Struct) == "struct");

    REQUIRE(studentType->memberCount() == 2);
    REQUIRE(studentType->members().size() == 2);

    const StructMember* m0 = studentType->member(0);
    REQUIRE(m0 != nullptr);
    CHECK(m0->name == "age");
    REQUIRE(m0->type != nullptr);
    CHECK(m0->type->isInt());
    CHECK(*m0->type == *Type::getInt());

    const StructMember* m1 = studentType->member(1);
    REQUIRE(m1 != nullptr);
    CHECK(m1->name == "grade");
    REQUIRE(m1->type != nullptr);
    CHECK(m1->type->isChar());
    CHECK(*m1->type == *Type::getChar());

    CHECK(studentType->member(2) == nullptr);
    CHECK(studentType->hasMember("age"));
    CHECK(studentType->hasMember("grade"));
    CHECK_FALSE(studentType->hasMember("missing"));
    REQUIRE(studentType->findMember("grade") != nullptr);
    CHECK(studentType->findMember("grade")->type->isChar());
    CHECK(studentType->findMember("missing") == nullptr);

    // Layout-not-yet-computed contract (does not fabricate naive sum 5)
    CHECK_FALSE(studentType->hasComputedLayout());
    std::size_t bytes = 12345;
    CHECK_FALSE(studentType->trySizeInBytes(bytes));
    CHECK(bytes == 0);
    CHECK(studentType->size() == 0);
}

TEST_CASE("StructType: Group E - Identity, equality, qualifiers, and semantic/layout boundaries", "[types][struct][struct_type][conversions][day64]") {
    auto student1 = Type::getStruct("Student", {
        {"age", Type::getInt()},
        {"grade", Type::getChar()}
    });
    auto student2 = Type::getStruct("Student", {
        {"age", Type::getInt()},
        {"grade", Type::getChar()}
    });
    auto employee = Type::getStruct("Employee", {
        {"age", Type::getInt()},
        {"grade", Type::getChar()}
    });

    REQUIRE(student1 != nullptr);
    REQUIRE(student2 != nullptr);
    REQUIRE(employee != nullptr);

    SECTION("Nominal per-definition identity and inequality with unrelated types") {
        CHECK(*student1 == *student1);
        CHECK(*student1 != *employee);
        CHECK(*student1 != *student2);
        CHECK(student1->identityId() != employee->identityId());
        CHECK(student1->identityId() != student2->identityId());

        CHECK(*student1 != *Type::getInt());
        CHECK(*student1 != *Type::getChar());
        CHECK(*student1 != *Type::getVoid());
        CHECK(*student1 != *Type::getPointer(student1));
        CHECK(*student1 != *Type::getArray(Type::getInt(), 2));
    }

    SECTION("Qualifier transformations preserve struct identity and stringification") {
        auto constStudent = student1->withConst(true);
        auto volStudent = student1->withVolatile(true);
        auto cvStudent = constStudent->withVolatile(true);

        REQUIRE(constStudent != nullptr);
        REQUIRE(volStudent != nullptr);
        REQUIRE(cvStudent != nullptr);

        CHECK(constStudent->isStruct());
        CHECK(constStudent->isConst());
        CHECK_FALSE(constStudent->isVolatile());
        CHECK(constStudent->toString() == "const struct Student");

        CHECK(volStudent->isStruct());
        CHECK_FALSE(volStudent->isConst());
        CHECK(volStudent->isVolatile());
        CHECK(volStudent->toString() == "volatile struct Student");

        CHECK(cvStudent->isStruct());
        CHECK(cvStudent->isConst());
        CHECK(cvStudent->isVolatile());
        CHECK(cvStudent->toString() == "const volatile struct Student");

        CHECK(*constStudent != *student1);
        auto stripped = constStudent->withConst(false);
        REQUIRE(stripped != nullptr);
        CHECK(*stripped == *student1);

        auto cvStripped = cvStudent->withConst(false)->withVolatile(false);
        REQUIRE(cvStripped != nullptr);
        CHECK(*cvStripped == *student1);
    }

    SECTION("Struct types do not trigger numeric, array, or value-assignment conversions") {
        CHECK(getConversionKind(*student1, *student1) == ConversionKind::Invalid);
        CHECK(getConversionKind(*student1, *student2) == ConversionKind::Invalid);
        CHECK(getConversionKind(*student1, *employee) == ConversionKind::Invalid);
        CHECK(getConversionKind(*student1, *Type::getInt()) == ConversionKind::Invalid);
        CHECK(getConversionKind(*Type::getInt(), *student1) == ConversionKind::Invalid);

        CHECK_FALSE(TypeChecker::isAssignable(*student1, *student1));
        CHECK_FALSE(TypeChecker::isAssignable(*student1, *employee));
        CHECK_FALSE(TypeChecker::isAssignable(*student1, *Type::getInt()));
        CHECK_FALSE(TypeChecker::isAssignable(*student1, *Type::getPointer(student1)));
        CHECK_FALSE(TypeChecker::isAssignable(*student1, *Type::getPointer(Type::getVoid())));
    }

    SECTION("Pointers and arrays involving StructType respect DEF-004 and DEF-007 contracts") {
        auto pStudent1 = Type::getPointer(student1);
        auto pConstStudent1 = Type::getPointer(student1->withConst(true));
        auto pEmployee = Type::getPointer(employee);
        auto pVoid = Type::getPointer(Type::getVoid());

        CHECK(TypeChecker::isAssignable(*pStudent1, *pStudent1));
        CHECK(TypeChecker::isAssignable(*pStudent1, *pConstStudent1));
        CHECK_FALSE(TypeChecker::isAssignable(*pConstStudent1, *pStudent1));
        CHECK_FALSE(TypeChecker::isAssignable(*pStudent1, *pEmployee));
        CHECK(TypeChecker::isAssignable(*pStudent1, *pVoid));
        CHECK(TypeChecker::isAssignable(*pVoid, *pStudent1));

        // Direct construction of malformed empty StructType cannot bypass pointer checks
        auto malformedStruct = std::make_shared<StructType>("", std::vector<StructMember>{});
        auto pMalformed = Type::getPointer(malformedStruct);
        CHECK_FALSE(TypeChecker::isAssignable(*pMalformed, *pMalformed));
        CHECK_FALSE(TypeChecker::isAssignable(*pMalformed, *pVoid));

        // Uncomputed struct layout prevents arrays of StructType (preserving DEF-004 & DEF-007)
        CHECK(Type::getArray(student1, 4) == nullptr);
        auto invalidStructArray = std::make_shared<ArrayType>(student1, 4);
        CHECK_FALSE(invalidStructArray->hasValidSize());
        CHECK(invalidStructArray->sizeInBytes() == 0);
        CHECK_FALSE(TypeChecker::isAssignable(*invalidStructArray, *pStudent1));
        CHECK_FALSE(TypeChecker::isAssignable(*Type::getPointer(invalidStructArray), *pVoid));

        // Array of pointers to StructType has known pointer element size and remains valid
        auto ptrArray = Type::getArray(pStudent1, 3);
        REQUIRE(ptrArray != nullptr);
        CHECK(ptrArray->hasValidSize());
        CHECK(ptrArray->sizeInBytes() == 3 * sizeof(void*));
    }

    SECTION("Type::getStruct validates tag, members, uniqueness, and member types") {
        const std::size_t maxSize = std::numeric_limits<std::size_t>::max();
        const std::size_t intSize = Type::getInt()->size();
        REQUIRE(intSize > 1);

        CHECK(Type::getStruct("", {{"a", Type::getInt()}}) == nullptr);
        CHECK(Type::getStruct("Empty", {}) == nullptr);
        CHECK(Type::getStruct("BadName", {{"", Type::getInt()}}) == nullptr);
        CHECK(Type::getStruct("NullMember", {{"a", nullptr}}) == nullptr);
        CHECK(Type::getStruct("VoidMember", {{"v", Type::getVoid()}}) == nullptr);
        CHECK(Type::getStruct("UnknownMember", {{"u", std::make_shared<Type>(TypeKind::Unknown)}}) == nullptr);
        CHECK(Type::getStruct("Dup", {{"x", Type::getInt()}, {"x", Type::getChar()}}) == nullptr);
        CHECK(Type::getStruct("NestedStruct", {{"s", student1}}) == nullptr);
        CHECK(Type::getStruct("ZeroArr", {{"arr", std::make_shared<ArrayType>(Type::getInt(), 0)}}) == nullptr);
        CHECK(Type::getStruct("OverArr", {{"arr", std::make_shared<ArrayType>(Type::getInt(), (maxSize / intSize) + 1)}}) == nullptr);

        // Pointer to void IS allowed as a struct member
        auto withVoidPtr = Type::getStruct("Handle", {{"ptr", Type::getPointer(Type::getVoid())}});
        REQUIRE(withVoidPtr != nullptr);
        CHECK(withVoidPtr->member(0)->type->isPointer());
    }
}
