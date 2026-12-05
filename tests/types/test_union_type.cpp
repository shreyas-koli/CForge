#include <catch2/catch.hpp>

#include "semantic/type_checker.h"
#include "types/conversions.h"
#include "types/type.h"

#include <cstddef>
#include <limits>
#include <memory>
#include <vector>

// =============================================================================
// DAY 68A TESTS — UnionType Representation & Semantic Boundaries (Phase 8)
// =============================================================================

TEST_CASE("UnionType: Group A - UnionType representation and ordered member metadata", "[types][union][union_type][day68][day68a]") {
    std::vector<UnionMember> members = {
        {"i", Type::getInt()},
        {"f", Type::getFloat()},
        {"c", Type::getChar()}
    };

    auto dataType = Type::getUnion("Data", members);
    REQUIRE(dataType != nullptr);

    // Kind and category queries
    CHECK(dataType->kind() == TypeKind::Union);
    CHECK(dataType->getKind() == TypeKind::Union);
    CHECK(dataType->isUnion());
    CHECK_FALSE(dataType->isStruct());
    CHECK_FALSE(dataType->isPrimitive());
    CHECK_FALSE(dataType->isInteger());
    CHECK_FALSE(dataType->isFloatingPoint());
    CHECK_FALSE(dataType->isArithmetic());
    CHECK_FALSE(dataType->isArray());
    CHECK_FALSE(dataType->isPointer());
    CHECK_FALSE(dataType->isVoid());
    CHECK_FALSE(dataType->isUnknown());
    CHECK_FALSE(dataType->isConst());
    CHECK_FALSE(dataType->isVolatile());

    // Tag, stringification, and ordered member collection
    CHECK(dataType->tag() == "Data");
    CHECK(dataType->toString() == "union Data");
    CHECK(std::string(dataType->name()) == "union Data");
    CHECK(typeKindToString(TypeKind::Union) == "union");
    CHECK_FALSE(isPrimitiveTypeKeyword("union"));

    REQUIRE(dataType->memberCount() == 3);
    REQUIRE(dataType->members().size() == 3);

    const UnionMember* m0 = dataType->member(0);
    const UnionMember* m1 = dataType->member(1);
    const UnionMember* m2 = dataType->member(2);
    REQUIRE(m0 != nullptr);
    REQUIRE(m1 != nullptr);
    REQUIRE(m2 != nullptr);

    CHECK(m0->name == "i");
    REQUIRE(m0->type != nullptr);
    CHECK(m0->type->isInt());

    CHECK(m1->name == "f");
    REQUIRE(m1->type != nullptr);
    CHECK(m1->type->isFloat());

    CHECK(m2->name == "c");
    REQUIRE(m2->type != nullptr);
    CHECK(m2->type->isChar());

    CHECK(dataType->member(3) == nullptr);
    CHECK(dataType->hasMember("i"));
    CHECK(dataType->hasMember("f"));
    CHECK(dataType->hasMember("c"));
    CHECK_FALSE(dataType->hasMember("missing"));
    REQUIRE(dataType->findMember("f") != nullptr);
    CHECK(dataType->findMember("f")->type->isFloat());
    CHECK(dataType->findMember("missing") == nullptr);

    // Deferred ABI layout contract (does not fabricate sum or max member size)
    CHECK_FALSE(dataType->hasComputedLayout());
    std::size_t bytes = 12345;
    CHECK_FALSE(dataType->trySizeInBytes(bytes));
    CHECK(bytes == 0);
    CHECK(dataType->size() == 0);
}

TEST_CASE("UnionType: Group A/C/H - Identity, qualifiers, validation, and layout boundaries", "[types][union][union_type][conversions][day68][day68a]") {
    auto uA = Type::getUnion("A", {{"value", Type::getInt()}});
    auto uA2 = Type::getUnion("A", {{"value", Type::getInt()}});
    auto uB = Type::getUnion("B", {{"value", Type::getInt()}});
    auto sA = Type::getStruct("A", {{"value", Type::getInt()}});

    REQUIRE(uA != nullptr);
    REQUIRE(uA2 != nullptr);
    REQUIRE(uB != nullptr);
    REQUIRE(sA != nullptr);

    SECTION("Nominal per-definition identity and inequality with structurally matching types") {
        CHECK(*uA == *uA);
        CHECK(*uA != *uA2);
        CHECK(*uA != *uB);
        CHECK(*uA != *sA);
        CHECK(uA->identityId() != uA2->identityId());
        CHECK(uA->identityId() != uB->identityId());
        CHECK(uA->identityId() != sA->identityId());

        CHECK(*uA != *Type::getInt());
        CHECK(*uA != *Type::getVoid());
        CHECK(*uA != *Type::getPointer(uA));
        CHECK(*uA != *Type::getArray(Type::getInt(), 1));
    }

    SECTION("Qualifier transformations preserve identity, immutability, and restoration") {
        auto constU = uA->withConst(true);
        auto volU = uA->withVolatile(true);
        auto cvU = constU->withVolatile(true);

        REQUIRE(constU != nullptr);
        REQUIRE(volU != nullptr);
        REQUIRE(cvU != nullptr);

        // Original type remains unmutated
        CHECK_FALSE(uA->isConst());
        CHECK_FALSE(uA->isVolatile());

        CHECK(constU->isUnion());
        CHECK(constU->isConst());
        CHECK_FALSE(constU->isVolatile());
        CHECK(constU->toString() == "const union A");

        CHECK(volU->isUnion());
        CHECK_FALSE(volU->isConst());
        CHECK(volU->isVolatile());
        CHECK(volU->toString() == "volatile union A");

        CHECK(cvU->isConst());
        CHECK(cvU->isVolatile());
        CHECK(cvU->toString() == "const volatile union A");

        const auto* cvRaw = dynamic_cast<const UnionType*>(cvU.get());
        REQUIRE(cvRaw != nullptr);
        CHECK(cvRaw->identityId() == uA->identityId());
        CHECK(*constU != *uA);

        auto stripped = cvU->withConst(false)->withVolatile(false);
        REQUIRE(stripped != nullptr);
        CHECK(*stripped == *uA);
    }

    SECTION("Type::getUnion validation, array-of-union rejection, and conversion boundaries") {
        CHECK(Type::getUnion("", {{"i", Type::getInt()}}) == nullptr);
        CHECK(Type::getUnion("Empty", {}) == nullptr);
        CHECK(Type::getUnion("BadName", {{"", Type::getInt()}}) == nullptr);
        CHECK(Type::getUnion("Dup", {{"x", Type::getInt()}, {"x", Type::getFloat()}}) == nullptr);
        CHECK(Type::getUnion("VoidMem", {{"v", Type::getVoid()}}) == nullptr);
        CHECK(Type::getUnion("NullMem", {{"x", nullptr}}) == nullptr);
        CHECK(Type::getUnion("UnknownMem", {{"x", std::make_shared<Type>(TypeKind::Unknown)}}) == nullptr);
        CHECK(Type::getUnion("NestedStruct", {{"s", sA}}) == nullptr);
        CHECK(Type::getUnion("NestedUnion", {{"u", uA}}) == nullptr);

        auto voidPtrUnion = Type::getUnion("Raw", {{"raw", Type::getPointer(Type::getVoid())}});
        REQUIRE(voidPtrUnion != nullptr);
        CHECK(voidPtrUnion->member(0)->type->toString() == "void*");

        // Arrays of union objects cannot bypass deferred layout (DEF-004 / DEF-007)
        CHECK(Type::getArray(uA, 4) == nullptr);
        auto badUncheckedArr = std::make_shared<ArrayType>(uA, 2);
        CHECK_FALSE(badUncheckedArr->hasValidSize());
        CHECK(badUncheckedArr->size() == 0);

        // Pointer to union has normal pointer size, so array of pointers to union succeeds
        auto ptrUnion = Type::getPointer(uA);
        REQUIRE(ptrUnion != nullptr);
        CHECK(ptrUnion->size() == sizeof(void*));
        auto ptrArr = Type::getArray(ptrUnion, 3);
        REQUIRE(ptrArr != nullptr);
        CHECK(ptrArr->hasValidSize());

        // Conversions reject union aggregate values
        CHECK(getConversionKind(*uA, *uA) == ConversionKind::Invalid);
        CHECK(getConversionKind(*uA, *Type::getInt()) == ConversionKind::Invalid);
        CHECK(getConversionKind(*uA, *sA) == ConversionKind::Invalid);
        CHECK_FALSE(isImplicitlyConvertible(*uA, *uA));
        CHECK_FALSE(TypeChecker::isAssignable(*uA, *uA));
    }
}
