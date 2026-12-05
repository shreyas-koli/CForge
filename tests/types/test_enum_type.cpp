#include <catch2/catch.hpp>

#include "semantic/type_checker.h"
#include "types/conversions.h"
#include "types/type.h"

#include <cstddef>
#include <limits>
#include <memory>
#include <vector>

// =============================================================================
// DAY 68B TESTS — EnumType Representation, Identity, Size & Conversions
// =============================================================================

TEST_CASE("EnumType: Group A - EnumType representation, metadata, and integer size", "[types][enum][enum_type][day68][day68b]") {
    std::vector<Enumerator> enumerators = {
        {"RED", 0},
        {"GREEN", 1},
        {"BLUE", 2}
    };

    auto colorType = Type::getEnum("Color", enumerators);
    REQUIRE(colorType != nullptr);

    // Kind and category queries (enum is an integer/arithmetic type, not primitive or aggregate)
    CHECK(colorType->kind() == TypeKind::Enum);
    CHECK(colorType->getKind() == TypeKind::Enum);
    CHECK(colorType->isEnum());
    CHECK(colorType->isInteger());
    CHECK(colorType->isArithmetic());
    CHECK_FALSE(colorType->isPrimitive());
    CHECK_FALSE(colorType->isFloatingPoint());
    CHECK_FALSE(colorType->isStruct());
    CHECK_FALSE(colorType->isUnion());
    CHECK_FALSE(colorType->isArray());
    CHECK_FALSE(colorType->isPointer());
    CHECK_FALSE(colorType->isVoid());
    CHECK_FALSE(colorType->isUnknown());
    CHECK_FALSE(colorType->isConst());
    CHECK_FALSE(colorType->isVolatile());

    // Tag, stringification, and keyword helpers
    CHECK(colorType->tag() == "Color");
    CHECK(colorType->toString() == "enum Color");
    CHECK(std::string(colorType->name()) == "enum Color");
    CHECK(typeKindToString(TypeKind::Enum) == "enum");
    CHECK_FALSE(isPrimitiveTypeKeyword("enum"));

    // Size follows documented int representation (never hardcoded magic constant)
    REQUIRE(Type::getInt() != nullptr);
    CHECK(colorType->size() == Type::getInt()->size());
    CHECK(colorType->size() > 0);

    // Ordered enumerators
    REQUIRE(colorType->enumeratorCount() == 3);
    REQUIRE(colorType->enumerators().size() == 3);

    const Enumerator* e0 = colorType->enumerator(0);
    const Enumerator* e1 = colorType->enumerator(1);
    const Enumerator* e2 = colorType->enumerator(2);
    REQUIRE(e0 != nullptr);
    REQUIRE(e1 != nullptr);
    REQUIRE(e2 != nullptr);

    CHECK(e0->name == "RED");
    CHECK(e0->value == 0);
    CHECK(e1->name == "GREEN");
    CHECK(e1->value == 1);
    CHECK(e2->name == "BLUE");
    CHECK(e2->value == 2);
    CHECK(colorType->enumerator(3) == nullptr);

    CHECK(colorType->hasEnumerator("RED"));
    CHECK(colorType->hasEnumerator("GREEN"));
    CHECK(colorType->hasEnumerator("BLUE"));
    CHECK_FALSE(colorType->hasEnumerator("YELLOW"));
    REQUIRE(colorType->findEnumerator("GREEN") != nullptr);
    CHECK(colorType->findEnumerator("GREEN")->value == 1);
    CHECK(colorType->findEnumerator("YELLOW") == nullptr);
}

TEST_CASE("EnumType: Group A/K - Identity, qualifiers, factory validation, and conversions", "[types][enum][enum_type][conversions][day68][day68b]") {
    auto enumA = Type::getEnum("A", {{"A_ZERO", 0}});
    auto enumA2 = Type::getEnum("A", {{"A_ZERO", 0}});
    auto enumB = Type::getEnum("B", {{"B_ZERO", 0}});
    auto structA = Type::getStruct("A", {{"v", Type::getInt()}});
    auto unionA = Type::getUnion("A", {{"v", Type::getInt()}});

    REQUIRE(enumA != nullptr);
    REQUIRE(enumA2 != nullptr);
    REQUIRE(enumB != nullptr);
    REQUIRE(structA != nullptr);
    REQUIRE(unionA != nullptr);

    SECTION("Nominal identity distinguishes separate enum defs and primitive int") {
        CHECK(*enumA == *enumA);
        CHECK(*enumA != *enumA2);
        CHECK(*enumA != *enumB);
        CHECK(*enumA != *Type::getInt());
        CHECK(*enumA != *structA);
        CHECK(*enumA != *unionA);
        CHECK(enumA->identityId() != enumA2->identityId());
        CHECK(enumA->identityId() != enumB->identityId());
    }

    SECTION("Qualifier transformations preserve identity, immutability, and equality on strip") {
        auto constEnum = enumA->withConst(true);
        auto volEnum = enumA->withVolatile(true);
        auto cvEnum = constEnum->withVolatile(true);

        REQUIRE(constEnum != nullptr);
        REQUIRE(volEnum != nullptr);
        REQUIRE(cvEnum != nullptr);

        // Shared base remains unmutated
        CHECK_FALSE(enumA->isConst());
        CHECK_FALSE(enumA->isVolatile());

        CHECK(constEnum->isEnum());
        CHECK(constEnum->isConst());
        CHECK_FALSE(constEnum->isVolatile());
        CHECK(constEnum->toString() == "const enum A");

        CHECK(volEnum->isEnum());
        CHECK_FALSE(volEnum->isConst());
        CHECK(volEnum->isVolatile());
        CHECK(volEnum->toString() == "volatile enum A");

        CHECK(cvEnum->isConst());
        CHECK(cvEnum->isVolatile());
        CHECK(cvEnum->toString() == "const volatile enum A");

        const auto* cvRaw = dynamic_cast<const EnumType*>(cvEnum.get());
        REQUIRE(cvRaw != nullptr);
        CHECK(cvRaw->identityId() == enumA->identityId());
        CHECK(*constEnum != *enumA);

        auto restored = cvEnum->withConst(false)->withVolatile(false);
        REQUIRE(restored != nullptr);
        CHECK(*restored == *enumA);
    }

    SECTION("Type::getEnum validation, checked arrays, and C integer conversions") {
        CHECK(Type::getEnum("", {{"A", 0}}) == nullptr);
        CHECK(Type::getEnum("Empty", {}) == nullptr);
        CHECK(Type::getEnum("BadName", {{"", 0}}) == nullptr);
        CHECK(Type::getEnum("DupName", {{"X", 0}, {"X", 1}}) == nullptr);

        // Duplicate numeric values are valid in C enums
        auto dupVal = Type::getEnum("Status", {{"SUCCESS", 0}, {"OK", 0}});
        REQUIRE(dupVal != nullptr);
        CHECK(dupVal->enumerator(0)->value == 0);
        CHECK(dupVal->enumerator(1)->value == 0);

        // Checked enum arrays and pointers succeed
        auto arr = Type::getArray(enumA, 5);
        REQUIRE(arr != nullptr);
        CHECK(arr->hasValidSize());
        CHECK(arr->sizeInBytes() == 5 * Type::getInt()->size());

        auto ptr = Type::getPointer(enumA);
        REQUIRE(ptr != nullptr);
        CHECK(ptr->toString() == "enum A*");

        // C integer conversion classifications
        auto constA = enumA->withConst(true);
        CHECK(getConversionKind(*enumA, *enumA) == ConversionKind::Identity);
        CHECK(getConversionKind(*enumA, *constA) == ConversionKind::Identity);
        CHECK(getConversionKind(*enumA, *enumB) == ConversionKind::Implicit);
        CHECK(getConversionKind(*enumA, *Type::getInt()) == ConversionKind::Implicit);
        CHECK(getConversionKind(*Type::getInt(), *enumA) == ConversionKind::Implicit);
        CHECK(getConversionKind(*enumA, *Type::getChar()) == ConversionKind::Implicit);
        CHECK(getConversionKind(*enumA, *Type::getDouble()) == ConversionKind::Implicit);
        CHECK(isIntegerPromotion(*enumA, *Type::getInt()));
        CHECK(isLossyConversion(*Type::getDouble(), *enumA));
        CHECK(isLossyConversion(*enumA, *Type::getChar()));
        CHECK(isLossyConversion(*enumA, *Type::getFloat()));

        CHECK(getConversionKind(*enumA, *Type::getVoid()) == ConversionKind::Invalid);
        CHECK(getConversionKind(*enumA, *structA) == ConversionKind::Invalid);
        CHECK(getConversionKind(*enumA, *unionA) == ConversionKind::Invalid);
        CHECK(getConversionKind(*enumA, *arr) == ConversionKind::Invalid);
    }
}
