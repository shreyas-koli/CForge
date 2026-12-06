#include <catch2/catch.hpp>

#include "semantic/type_checker.h"
#include "types/conversions.h"
#include "types/type.h"

#include <cstddef>
#include <limits>
#include <memory>
#include <vector>

// =============================================================================
// DAY 69A TESTS — Type Alias Identity, Pointers, Qualifiers & Arrays
// =============================================================================

TEST_CASE("TypeAlias: Group B/C/D - Primitive and aggregate aliases preserve canonical types", "[types][typedef][type_alias][typedef_resolution][day69][day69a]") {
    SECTION("Primitive aliases resolve directly to canonical primitive types") {
        std::shared_ptr<Type> number = Type::getInt();
        std::shared_ptr<Type> count = number;
        std::shared_ptr<Type> idx = count;
        std::shared_ptr<Type> ch = Type::getChar();
        std::shared_ptr<Type> real = Type::getFloat();
        std::shared_ptr<Type> meas = Type::getDouble();

        CHECK(number == Type::getInt());
        CHECK(idx == Type::getInt());
        CHECK(*idx == *Type::getInt());
        CHECK(idx->isInt());
        CHECK(idx->isInteger());
        CHECK(idx->size() == Type::getInt()->size());
        CHECK(getConversionKind(*idx, *Type::getInt()) == ConversionKind::Identity);
        CHECK(ch == Type::getChar());
        CHECK(real == Type::getFloat());
        CHECK(meas == Type::getDouble());
        CHECK_FALSE(isPrimitiveTypeKeyword("typedef"));
    }

    SECTION("Tagged type aliases preserve nominal Struct/Union/Enum identity") {
        auto student = Type::getStruct("Student", {{"age", Type::getInt()}, {"grade", Type::getChar()}});
        auto data = Type::getUnion("Data", {{"i", Type::getInt()}, {"f", Type::getFloat()}});
        auto color = Type::getEnum("Color", {{"RED", 0}, {"GREEN", 1}});
        REQUIRE(student != nullptr);
        REQUIRE(data != nullptr);
        REQUIRE(color != nullptr);

        std::shared_ptr<Type> studentAlias = student;
        std::shared_ptr<Type> dataAlias = data;
        std::shared_ptr<Type> colorAlias = color;

        CHECK(studentAlias.get() == student.get());
        CHECK(static_cast<const StructType*>(studentAlias.get())->identityId() == student->identityId());
        CHECK_FALSE(student->hasComputedLayout());
        CHECK(student->size() == 0);

        CHECK(dataAlias.get() == data.get());
        CHECK(static_cast<const UnionType*>(dataAlias.get())->identityId() == data->identityId());
        CHECK_FALSE(data->hasComputedLayout());
        CHECK(data->size() == 0);

        CHECK(colorAlias.get() == color.get());
        CHECK(static_cast<const EnumType*>(colorAlias.get())->identityId() == color->identityId());
        CHECK(colorAlias->size() == Type::getInt()->size());
    }
}

TEST_CASE("TypeAlias: Group E/F/G - Pointer, qualifier, and array alias composition", "[types][typedef][type_alias][typedef_resolution][day69][day69a]") {
    SECTION("Pointer aliases and const qualification on pointer vs pointee") {
        auto intPtr = Type::getPointer(Type::getInt());
        auto ptrToPtr = Type::getPointer(intPtr);
        REQUIRE(intPtr != nullptr);
        REQUIRE(ptrToPtr != nullptr);

        // const IntPtr -> int* const (not const int*)
        auto constIntPtr = intPtr->withConst(true);
        REQUIRE(constIntPtr != nullptr);
        const auto* topConstPtr = dynamic_cast<const PointerType*>(constIntPtr.get());
        REQUIRE(topConstPtr != nullptr);
        CHECK(topConstPtr->isConst());
        CHECK_FALSE(topConstPtr->isVolatile());
        REQUIRE(topConstPtr->pointeeType() != nullptr);
        CHECK_FALSE(topConstPtr->pointeeType()->isConst());
        CHECK(topConstPtr->toString() == "int* const");

        // volatile IntPtr -> int* volatile
        auto volIntPtr = intPtr->withVolatile(true);
        REQUIRE(volIntPtr != nullptr);
        CHECK(volIntPtr->isVolatile());
        CHECK_FALSE(volIntPtr->isConst());
        CHECK(volIntPtr->toString() == "int* volatile");

        // typedef const int *ConstIntPtr; const ConstIntPtr -> const int* const
        auto ptrToConstInt = Type::getPointer(Type::getInt(true));
        REQUIRE(ptrToConstInt != nullptr);
        CHECK_FALSE(ptrToConstInt->isConst());
        CHECK(ptrToConstInt->pointeeType()->isConst());
        CHECK(ptrToConstInt->toString() == "const int*");
        CHECK(ptrToConstInt->withConst(true)->toString() == "const int* const");
        CHECK_FALSE(*constIntPtr == *ptrToConstInt);

        // Base unmutated
        CHECK_FALSE(intPtr->isConst());
        CHECK(ptrToPtr->toString() == "int**");
    }

    SECTION("Array aliases compose outer dimensions and respect layout/DEF-004/DEF-007 checks") {
        auto row = Type::getArray(Type::getInt(), 5);
        REQUIRE(row != nullptr);
        auto matrix = Type::getArray(row, 3);
        REQUIRE(matrix != nullptr);
        CHECK(matrix->toString() == "int[3][5]");
        CHECK(matrix->arraySize() == 3);
        const auto* elemArr = dynamic_cast<const ArrayType*>(matrix->elementType());
        REQUIRE(elemArr != nullptr);
        CHECK(elemArr->arraySize() == 5);
        CHECK(matrix->sizeInBytes() == 15 * Type::getInt()->size());

        // Qualifying an array type propagates to element type cleanly
        auto constRow = row->withConst(true);
        REQUIRE(constRow != nullptr);
        const auto* constRowArr = dynamic_cast<const ArrayType*>(constRow.get());
        REQUIRE(constRowArr != nullptr);
        CHECK(constRowArr->elementType()->isConst());

        // Invalid dimensions and deferred aggregate element arrays remain rejected
        CHECK(Type::getArray(Type::getInt(), 0) == nullptr);
        CHECK(Type::getArray(Type::getInt(), std::numeric_limits<std::size_t>::max()) == nullptr);
        auto student = Type::getStruct("Student", {{"age", Type::getInt()}});
        auto unionT = Type::getUnion("Data", {{"i", Type::getInt()}});
        CHECK(Type::getArray(student, 4) == nullptr);
        CHECK(Type::getArray(unionT, 4) == nullptr);
        auto studentPtrArr = Type::getArray(Type::getPointer(student), 4);
        REQUIRE(studentPtrArr != nullptr);
        CHECK(studentPtrArr->hasValidSize());
    }
}
