#include <catch2/catch.hpp>

#include "ast/literal_expression.h"
#include "ast/var_decl.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/symbol_table.h"
#include "semantic/type_checker.h"
#include "types/type.h"

#include <cstddef>
#include <limits>
#include <memory>
#include <string>

// =============================================================================
// DAY 54 TESTS — C Fixed-Size Array Types
// =============================================================================

TEST_CASE("ArrayType: Construction, identification, and category queries", "[types][array]") {
    SECTION("Construct via ArrayType direct constructor") {
        auto intType = Type::getInt();
        auto arr = std::make_shared<ArrayType>(intType, 10);
        REQUIRE(arr != nullptr);

        // Kind queries
        CHECK(arr->kind() == TypeKind::Array);
        CHECK(arr->getKind() == TypeKind::Array);
        CHECK(arr->isArray());

        // Category queries
        CHECK_FALSE(arr->isPrimitive());
        CHECK_FALSE(arr->isInteger());
        CHECK_FALSE(arr->isFloatingPoint());
        CHECK_FALSE(arr->isArithmetic());
        CHECK_FALSE(arr->isVoid());
        CHECK_FALSE(arr->isChar());
        CHECK_FALSE(arr->isInt());
        CHECK_FALSE(arr->isFloat());
        CHECK_FALSE(arr->isDouble());
        CHECK_FALSE(arr->isUnknown());
    }

    SECTION("Construct via Type::getArray factory") {
        auto arr = Type::getArray(Type::getFloat(), 5);
        REQUIRE(arr != nullptr);

        CHECK(arr->kind() == TypeKind::Array);
        CHECK(arr->isArray());
        CHECK_FALSE(arr->isPrimitive());
    }
}

TEST_CASE("ArrayType: Element type retrieval", "[types][array]") {
    SECTION("Integer element type") {
        auto arr = Type::getArray(Type::getInt(), 10);
        REQUIRE(arr->elementType() != nullptr);
        CHECK(arr->elementType()->kind() == TypeKind::Int);
        CHECK(arr->elementType()->isInt());
        CHECK(arr->elementTypeShared() == Type::getInt());
        CHECK(arr->getElementType() == Type::getInt());
    }

    SECTION("Float element type") {
        auto arr = Type::getArray(Type::getFloat(), 5);
        REQUIRE(arr->elementType() != nullptr);
        CHECK(arr->elementType()->kind() == TypeKind::Float);
        CHECK(arr->elementType()->isFloat());
        CHECK(arr->elementTypeShared() == Type::getFloat());
    }

    SECTION("Char element type") {
        auto arr = Type::getArray(Type::getChar(), 20);
        REQUIRE(arr->elementType() != nullptr);
        CHECK(arr->elementType()->kind() == TypeKind::Char);
        CHECK(arr->elementType()->isChar());
        CHECK(arr->elementTypeShared() == Type::getChar());
    }

    SECTION("Double element type") {
        auto arr = Type::getArray(Type::getDouble(), 50);
        REQUIRE(arr->elementType() != nullptr);
        CHECK(arr->elementType()->kind() == TypeKind::Double);
        CHECK(arr->elementType()->isDouble());
        CHECK(arr->elementTypeShared() == Type::getDouble());
    }

    SECTION("Const-qualified element type preserves constness") {
        auto constInt = Type::getInt(true);
        auto arr = Type::getArray(constInt, 8);
        REQUIRE(arr->elementType() != nullptr);
        CHECK(arr->elementType()->kind() == TypeKind::Int);
        CHECK(arr->elementType()->isConst());
        CHECK(arr->isConst());
        CHECK(arr->isQualified());
    }
}

TEST_CASE("ArrayType: Array size and dimension retrieval", "[types][array]") {
    SECTION("Array dimension accessors") {
        auto arr = Type::getArray(Type::getInt(), 10);
        CHECK(arr->arraySize() == 10);
        CHECK(arr->getArraySize() == 10);
        CHECK(arr->elementCount() == 10);
        CHECK(arr->getElementCount() == 10);
        CHECK(arr->numElements() == 10);
        CHECK(arr->length() == 10);
    }

    SECTION("Size in bytes for primitive elements") {
        // int: 4 bytes each -> 10 * 4 = 40 bytes
        auto arrInt = Type::getArray(Type::getInt(), 10);
        CHECK(arrInt->sizeInBytes() == 40);
        CHECK(arrInt->size() == 40);

        // char: 1 byte each -> 20 * 1 = 20 bytes
        auto arrChar = Type::getArray(Type::getChar(), 20);
        CHECK(arrChar->sizeInBytes() == 20);
        CHECK(arrChar->size() == 20);

        // float: 4 bytes each -> 5 * 4 = 20 bytes
        auto arrFloat = Type::getArray(Type::getFloat(), 5);
        CHECK(arrFloat->sizeInBytes() == 20);
        CHECK(arrFloat->size() == 20);

        // double: 8 bytes each -> 8 * 8 = 64 bytes
        auto arrDouble = Type::getArray(Type::getDouble(), 8);
        CHECK(arrDouble->sizeInBytes() == 64);
        CHECK(arrDouble->size() == 64);
    }

    SECTION("Single-element array") {
        auto arrOne = Type::getArray(Type::getInt(), 1);
        CHECK(arrOne->arraySize() == 1);
        CHECK(arrOne->sizeInBytes() == 4);
        CHECK(arrOne->size() == 4);
    }
}

TEST_CASE("ArrayType: Type string formatting", "[types][array]") {
    SECTION("Primitive element types") {
        CHECK(Type::getArray(Type::getInt(), 10)->toString() == "int[10]");
        CHECK(std::string(Type::getArray(Type::getInt(), 10)->name()) == "int[10]");

        CHECK(Type::getArray(Type::getFloat(), 5)->toString() == "float[5]");
        CHECK(std::string(Type::getArray(Type::getFloat(), 5)->name()) == "float[5]");

        CHECK(Type::getArray(Type::getChar(), 20)->toString() == "char[20]");
        CHECK(std::string(Type::getArray(Type::getChar(), 20)->name()) == "char[20]");

        CHECK(Type::getArray(Type::getDouble(), 100)->toString() == "double[100]");
        CHECK(std::string(Type::getArray(Type::getDouble(), 100)->name()) == "double[100]");
    }

    SECTION("Qualified element types") {
        auto constInt = Type::getInt(true);
        CHECK(Type::getArray(constInt, 8)->toString() == "const int[8]");
        CHECK(std::string(Type::getArray(constInt, 8)->name()) == "const int[8]");

        auto volChar = Type::getChar(false, true);
        CHECK(Type::getArray(volChar, 16)->toString() == "volatile char[16]");

        auto constVolDouble = Type::getDouble(true, true);
        CHECK(Type::getArray(constVolDouble, 4)->toString() == "const volatile double[4]");
    }
}

TEST_CASE("ArrayType: Structural equality and inequality", "[types][array]") {
    auto int10_a = Type::getArray(Type::getInt(), 10);
    auto int10_b = Type::getArray(Type::getInt(), 10);
    auto int5    = Type::getArray(Type::getInt(), 5);
    auto float10 = Type::getArray(Type::getFloat(), 10);
    auto char10  = Type::getArray(Type::getChar(), 10);
    auto constInt10 = Type::getArray(Type::getInt(true), 10);

    SECTION("Identical element type and identical size are equal") {
        CHECK(*int10_a == *int10_b);
        CHECK_FALSE(*int10_a != *int10_b);
        CHECK(int10_a->equals(*int10_b));
    }

    SECTION("Different sizes with same element type are unequal") {
        CHECK(*int10_a != *int5);
        CHECK_FALSE(*int10_a == *int5);
        CHECK_FALSE(int10_a->equals(*int5));
    }

    SECTION("Different element types with identical size are unequal") {
        CHECK(*int10_a != *float10);
        CHECK(*int10_a != *char10);
        CHECK_FALSE(*int10_a == *float10);
        CHECK_FALSE(*int10_a == *char10);
    }

    SECTION("Const-qualified element vs unqualified element are unequal") {
        CHECK(*int10_a != *constInt10);
        CHECK_FALSE(*int10_a == *constInt10);
    }

    SECTION("Array type compared with primitive type is unequal") {
        CHECK(*int10_a != *Type::getInt());
        CHECK(*int10_a != *Type::getFloat());
        CHECK_FALSE(*int10_a == *Type::getInt());
    }
}

TEST_CASE("ArrayType: Qualifier transformations", "[types][array]") {
    auto arr = Type::getArray(Type::getInt(), 10);

    SECTION("withConst produces array with const element type") {
        auto constArr = arr->withConst(true);
        REQUIRE(constArr != nullptr);
        CHECK(constArr->isArray());
        CHECK(constArr->isConst());
        CHECK(constArr->toString() == "const int[10]");

        auto* concrete = dynamic_cast<const ArrayType*>(constArr.get());
        REQUIRE(concrete != nullptr);
        REQUIRE(concrete->elementType() != nullptr);
        CHECK(concrete->elementType()->isConst());
    }

    SECTION("withVolatile produces array with volatile element type") {
        auto volArr = arr->withVolatile(true);
        REQUIRE(volArr != nullptr);
        CHECK(volArr->isArray());
        CHECK(volArr->isVolatile());
        CHECK(volArr->toString() == "volatile int[10]");
    }
}

// =============================================================================
// DEF-004 REGRESSION TESTS — Array Dimension & Byte-Size Overflow Safety
// =============================================================================

static std::string incrementDecimalString(std::string digits) {
    int carry = 1;
    for (int i = static_cast<int>(digits.size()) - 1; i >= 0 && carry > 0; --i) {
        int val = (digits[static_cast<std::size_t>(i)] - '0') + carry;
        digits[static_cast<std::size_t>(i)] = static_cast<char>('0' + (val % 10));
        carry = val / 10;
    }
    if (carry > 0) {
        digits.insert(digits.begin(), static_cast<char>('0' + carry));
    }
    return digits;
}

TEST_CASE("ArrayType: DEF-004 overflow-safe dimension parsing and byte-size calculation", "[types][array][def004]") {
    const auto makeParser = [](const std::string& src) {
        Lexer lexer(src);
        return Parser(lexer.tokenize());
    };

    const std::size_t maxSizeT = std::numeric_limits<std::size_t>::max();
    const std::size_t ptrSize = Type::getPointer(Type::getInt())->size();
    const std::size_t charSize = Type::getChar()->size();
    const std::size_t intSize = Type::getInt()->size();
    const std::size_t floatSize = Type::getFloat()->size();
    const std::size_t doubleSize = Type::getDouble()->size();

    SECTION("Group A: Ordinary valid arrays compute exact dimensions and byte sizes") {
        struct OrdinaryCase {
            const char* src;
            std::size_t expectedDim;
            std::size_t expectedBytes;
        };
        const OrdinaryCase cases[] = {
            {"char a[10];", 10, 10 * charSize},
            {"int b[5];", 5, 5 * intSize},
            {"float c[3];", 3, 3 * floatSize},
            {"double d[2];", 2, 2 * doubleSize},
            {"int matrix[3][4];", 3, 3 * 4 * intSize},
            {"int cube[2][3][4];", 2, 2 * 3 * 4 * intSize},
            {"int *pointers[5];", 5, 5 * ptrSize},
        };

        for (const auto& tc : cases) {
            INFO("Declaration: " << tc.src);
            Parser p = makeParser(tc.src);
            auto decl = p.parseVarDecl();
            REQUIRE(decl != nullptr);
            CHECK_FALSE(p.hasError());
            REQUIRE(decl->type() != nullptr);
            const auto* arr = dynamic_cast<const ArrayType*>(decl->type());
            REQUIRE(arr != nullptr);
            CHECK(arr->arraySize() == tc.expectedDim);
            CHECK(arr->hasValidSize());
            std::size_t checkedBytes = 0;
            CHECK(arr->trySizeInBytes(checkedBytes));
            CHECK(checkedBytes == tc.expectedBytes);
            CHECK(arr->sizeInBytes() == tc.expectedBytes);
            CHECK(arr->size() == tc.expectedBytes);
        }
    }

    SECTION("Group B: Dimension conversion overflow cannot silently truncate") {
        // 1. Just above std::size_t::max()
        const std::string overSizeTStr = incrementDecimalString(std::to_string(maxSizeT));
        {
            Parser p = makeParser("char overSizeT[" + overSizeTStr + "];");
            auto decl = p.parseVarDecl();
            CHECK(decl == nullptr);
            CHECK(p.hasError());
            CHECK_FALSE(p.errorMessage().empty());
        }

        // 2. Just above unsigned long long::max() (strtoull ERANGE)
        const std::string overUllStr =
            incrementDecimalString(std::to_string(std::numeric_limits<unsigned long long>::max()));
        {
            Parser p = makeParser("char overULL[" + overUllStr + "];");
            auto decl = p.parseVarDecl();
            CHECK(decl == nullptr);
            CHECK(p.hasError());
            CHECK_FALSE(p.errorMessage().empty());
        }

        // 3. Explicit hexadecimal ULL overflow (matches 0x1_0000_0000_0000_0000)
        {
            Parser p = makeParser("char hexOverULL[0x10000000000000000];");
            auto decl = p.parseVarDecl();
            CHECK(decl == nullptr);
            CHECK(p.hasError());
        }

        // 4. Host-portable 2^32 check (4294967296)
        {
            Parser p = makeParser("char edge32[4294967296];");
            auto decl = p.parseVarDecl();
            if (maxSizeT < 4294967296ULL) {
                CHECK(decl == nullptr);
                CHECK(p.hasError());
            } else {
                REQUIRE(decl != nullptr);
                CHECK_FALSE(p.hasError());
                const auto* arr = dynamic_cast<const ArrayType*>(decl->type());
                REQUIRE(arr != nullptr);
                CHECK(arr->arraySize() == static_cast<std::size_t>(4294967296ULL));
                CHECK(arr->hasValidSize());
            }
        }

        // 5. Original 32-bit audit reproduction: int huge[2000000000];
        {
            Parser p = makeParser("int huge[2000000000];");
            auto decl = p.parseVarDecl();
            if ((maxSizeT / intSize) < static_cast<std::size_t>(2000000000ULL)) {
                CHECK(decl == nullptr);
                CHECK(p.hasError());
                CHECK_FALSE(p.errorMessage().empty());
            } else {
                REQUIRE(decl != nullptr);
                CHECK_FALSE(p.hasError());
                const auto* arr = dynamic_cast<const ArrayType*>(decl->type());
                REQUIRE(arr != nullptr);
                CHECK(arr->sizeInBytes() == static_cast<std::size_t>(2000000000ULL) * intSize);
            }
        }
    }

    SECTION("Group C: Maximum representable byte-size boundaries") {
        struct BoundaryTypeCase {
            const char* declPrefix;
            std::shared_ptr<Type> elemType;
        };
        const BoundaryTypeCase cases[] = {
            {"char", Type::getChar()},
            {"int", Type::getInt()},
            {"float", Type::getFloat()},
            {"double", Type::getDouble()},
            {"int *", Type::getPointer(Type::getInt())},
        };

        for (const auto& tc : cases) {
            const std::size_t elemSize = tc.elemType->size();
            REQUIRE(elemSize > 0);
            const std::size_t maxCount = maxSizeT / elemSize;
            REQUIRE(maxCount >= 2);
            INFO("Element type: " << tc.elemType->toString() << ", maxCount=" << maxCount);

            // Below maxCount
            auto belowArr = Type::getArray(tc.elemType, maxCount - 1);
            REQUIRE(belowArr != nullptr);
            CHECK(belowArr->hasValidSize());
            std::size_t belowBytes = 0;
            CHECK(belowArr->trySizeInBytes(belowBytes));
            CHECK(belowBytes == (maxCount - 1) * elemSize);
            CHECK(belowArr->sizeInBytes() == belowBytes);

            // Exact maxCount
            auto exactArr = Type::getArray(tc.elemType, maxCount);
            REQUIRE(exactArr != nullptr);
            CHECK(exactArr->hasValidSize());
            std::size_t exactBytes = 0;
            CHECK(exactArr->trySizeInBytes(exactBytes));
            CHECK(exactBytes == maxCount * elemSize);
            CHECK(exactArr->sizeInBytes() == exactBytes);

            // Parse exact maxCount declaration
            {
                Parser p = makeParser(std::string(tc.declPrefix) + " okMax[" + std::to_string(maxCount) + "];");
                auto decl = p.parseVarDecl();
                REQUIRE(decl != nullptr);
                CHECK_FALSE(p.hasError());
                const auto* parsedArr = dynamic_cast<const ArrayType*>(decl->type());
                REQUIRE(parsedArr != nullptr);
                CHECK(parsedArr->hasValidSize());
                CHECK(parsedArr->sizeInBytes() == exactBytes);
            }

            // Next count causing overflow (if maxCount + 1 fits in size_t) or dimension overflow otherwise
            const std::string overCountStr = incrementDecimalString(std::to_string(maxCount));
            {
                Parser p = makeParser(std::string(tc.declPrefix) + " tooBig[" + overCountStr + "];");
                auto decl = p.parseVarDecl();
                CHECK(decl == nullptr);
                CHECK(p.hasError());
                CHECK_FALSE(p.errorMessage().empty());
            }

            if (maxCount < maxSizeT) {
                const std::size_t overCount = maxCount + 1;
                CHECK(Type::getArray(tc.elemType, overCount) == nullptr);

                auto directOver = std::make_shared<ArrayType>(tc.elemType, overCount);
                CHECK_FALSE(directOver->hasValidSize());
                std::size_t outBytes = 123;
                CHECK_FALSE(directOver->trySizeInBytes(outBytes));
                CHECK(outBytes == 0);
                CHECK(directOver->sizeInBytes() == 0);
                CHECK(directOver->size() == 0);
            }
        }
    }

    SECTION("Group D: Multidimensional array overflow and propagation") {
        // Outer multiplication overflow where inner array is valid
        const std::size_t maxHalfIntCount = maxSizeT / (2 * intSize);
        const std::size_t outerOverflowInnerCount = maxHalfIntCount + 1;
        auto validInner = Type::getArray(Type::getInt(), outerOverflowInnerCount);
        REQUIRE(validInner != nullptr);
        CHECK(validInner->hasValidSize());
        CHECK(validInner->sizeInBytes() == outerOverflowInnerCount * intSize);

        CHECK(Type::getArray(validInner, 2) == nullptr);
        {
            Parser p = makeParser("int outerOver[2][" + std::to_string(outerOverflowInnerCount) + "];");
            auto decl = p.parseVarDecl();
            CHECK(decl == nullptr);
            CHECK(p.hasError());
            CHECK_FALSE(p.errorMessage().empty());
        }

        // Direct outer array wrapping valid-but-too-large inner fails safely
        auto directOuterOver = std::make_shared<ArrayType>(validInner, 2);
        CHECK_FALSE(directOuterOver->hasValidSize());
        std::size_t outBytes = 999;
        CHECK_FALSE(directOuterOver->trySizeInBytes(outBytes));
        CHECK(outBytes == 0);
        CHECK(directOuterOver->sizeInBytes() == 0);

        // Overflowing inner array propagates failure to outer array (must not multiply by 0 -> valid)
        const std::size_t innerOverflowCount = (maxSizeT / intSize) + 1;
        auto badInner = std::make_shared<ArrayType>(Type::getInt(), innerOverflowCount);
        CHECK_FALSE(badInner->hasValidSize());
        CHECK(Type::getArray(badInner, 2) == nullptr);

        auto directBadOuter = std::make_shared<ArrayType>(badInner, 2);
        CHECK_FALSE(directBadOuter->hasValidSize());
        CHECK_FALSE(directBadOuter->trySizeInBytes(outBytes));
        CHECK(outBytes == 0);
        CHECK(directBadOuter->sizeInBytes() == 0);

        {
            Parser p = makeParser("int innerOver[2][" + std::to_string(innerOverflowCount) + "];");
            auto decl = p.parseVarDecl();
            CHECK(decl == nullptr);
            CHECK(p.hasError());
        }

        // Valid boundary 2D array
        auto boundInner = Type::getArray(Type::getInt(), maxHalfIntCount);
        REQUIRE(boundInner != nullptr);
        auto boundOuter = Type::getArray(boundInner, 2);
        REQUIRE(boundOuter != nullptr);
        CHECK(boundOuter->hasValidSize());
        CHECK(boundOuter->sizeInBytes() == 2 * maxHalfIntCount * intSize);
    }

    SECTION("Group E: Programmatic ArrayType construction safety") {
        // Valid direct construction
        auto directOk = std::make_shared<ArrayType>(Type::getInt(), 5);
        CHECK(directOk->hasValidSize());
        CHECK(directOk->sizeInBytes() == 5 * intSize);

        // Zero-sized arrays
        CHECK(Type::getArray(Type::getInt(), 0) == nullptr);
        auto directZero = std::make_shared<ArrayType>(Type::getInt(), 0);
        CHECK_FALSE(directZero->hasValidSize());
        CHECK(directZero->sizeInBytes() == 0);

        // Null element type
        CHECK(Type::getArray(nullptr, 4) == nullptr);
        auto directNull = std::make_shared<ArrayType>(nullptr, 4);
        CHECK_FALSE(directNull->hasValidSize());
        CHECK(directNull->sizeInBytes() == 0);

        // Incomplete / Unknown element types
        CHECK(Type::getArray(Type::getVoid(), 4) == nullptr);
        auto directVoid = std::make_shared<ArrayType>(Type::getVoid(), 4);
        CHECK_FALSE(directVoid->hasValidSize());
        CHECK(directVoid->sizeInBytes() == 0);

        auto unkType = std::make_shared<Type>(TypeKind::Unknown, true, false);
        CHECK(Type::getArray(unkType, 4) == nullptr);
        auto directUnk = std::make_shared<ArrayType>(unkType, 4);
        CHECK_FALSE(directUnk->hasValidSize());
        CHECK(directUnk->sizeInBytes() == 0);
    }

    SECTION("Group F: Character-array initialization regression") {
        struct StrInitCase {
            const char* src;
            std::size_t expectedDim;
            bool expectConst;
            bool expectVolatile;
        };
        const StrInitCase cases[] = {
            {"char name[] = \"Hello\";", 6, false, false},
            {"char empty[] = \"\";", 1, false, false},
            {"char exact[5] = \"Hello\";", 5, false, false},
            {"char larger[10] = \"Hello\";", 10, false, false},
            {"const char text[] = \"Hello\";", 6, true, false},
            {"volatile char buffer[] = \"Hello\";", 6, false, true},
        };

        for (const auto& tc : cases) {
            INFO("String init: " << tc.src);
            Parser p = makeParser(tc.src);
            auto decl = p.parseVarDecl();
            REQUIRE(decl != nullptr);
            CHECK_FALSE(p.hasError());
            const auto* arr = dynamic_cast<const ArrayType*>(decl->type());
            REQUIRE(arr != nullptr);
            CHECK(arr->arraySize() == tc.expectedDim);
            CHECK(arr->hasValidSize());
            CHECK(arr->sizeInBytes() == tc.expectedDim * charSize);
            CHECK(arr->elementType()->isChar());
            CHECK(arr->elementType()->isConst() == tc.expectConst);
            CHECK(arr->elementType()->isVolatile() == tc.expectVolatile);

            TypeChecker tcChecker;
            CHECK(tcChecker.check(*decl));
            CHECK_FALSE(tcChecker.hasErrors());
        }
    }

    SECTION("Group G: Pointer and qualifier regressions") {
        // Array-to-pointer decay remains intact
        SymbolTable tbl;
        auto arrInt = Type::getArray(Type::getInt(), 5);
        REQUIRE(arrInt != nullptr);
        tbl.insert(Symbol::createVariable("arr", arrInt));
        TypeChecker tc(tbl);
        auto decayExpr = makeParser("arr + 1").parseExpression();
        REQUIRE(decayExpr != nullptr);
        auto inferred = tc.inferType(*decayExpr);
        REQUIRE(inferred != nullptr);
        CHECK(inferred->toString() == "int*");
        CHECK_FALSE(tc.hasErrors());

        // Pointer-to-array and array-of-pointers remain intact
        auto ptrToArr = Type::getPointer(Type::getArray(Type::getInt(), 4));
        REQUIRE(ptrToArr != nullptr);
        CHECK(ptrToArr->sizeInBytes() == ptrSize);
        CHECK(ptrToArr->toString() == "int[4]*");

        auto arrOfPtrs = Type::getArray(Type::getPointer(Type::getInt()), 5);
        REQUIRE(arrOfPtrs != nullptr);
        CHECK(arrOfPtrs->hasValidSize());
        CHECK(arrOfPtrs->sizeInBytes() == 5 * ptrSize);

        // Qualifier transformations preserve valid 2D arrays and reject overflowing ones
        auto mat = Type::getArray(Type::getArray(Type::getInt(), 4), 3);
        REQUIRE(mat != nullptr);
        auto constMat = mat->withConst(true);
        REQUIRE(constMat != nullptr);
        CHECK(constMat->isConst());
        CHECK(constMat->size() == 3 * 4 * intSize);
        CHECK(constMat->toString() == "const int[3][4]");

        auto volMat = mat->withVolatile(true);
        REQUIRE(volMat != nullptr);
        CHECK(volMat->isVolatile());
        CHECK(volMat->size() == 3 * 4 * intSize);
        CHECK(volMat->toString() == "volatile int[3][4]");

        auto badDirectArr = std::make_shared<ArrayType>(Type::getInt(), (maxSizeT / intSize) + 1);
        CHECK(badDirectArr->withConst(true) == nullptr);
        CHECK(badDirectArr->withVolatile(true) == nullptr);

        // DEF-001 malformed array safety preserved
        auto malformedNullArr = std::make_shared<ArrayType>(nullptr, 4);
        CHECK_FALSE(TypeChecker::isAssignable(*malformedNullArr, *Type::getPointer(Type::getInt())));
    }

    SECTION("Group H: Parser diagnostics for invalid/overflowing dimensions") {
        for (const char* badSrc : {"int a[0];", "int a[-5];", "int a[09];"}) {
            Parser p = makeParser(badSrc);
            CHECK(p.parseVarDecl() == nullptr);
            CHECK(p.hasError());
            CHECK_FALSE(p.errorMessage().empty());
        }

        const std::string mulOverSrc = "int over[" + std::to_string((maxSizeT / intSize) + 1) + "];";
        Parser pMul = makeParser(mulOverSrc);
        CHECK(pMul.parseVarDecl() == nullptr);
        CHECK(pMul.hasError());
        CHECK(pMul.errorMessage().find("maximum representable size") != std::string::npos);

        const std::string dimOverSrc = "char over[" + incrementDecimalString(std::to_string(maxSizeT)) + "];";
        Parser pDim = makeParser(dimOverSrc);
        CHECK(pDim.parseVarDecl() == nullptr);
        CHECK(pDim.hasError());
        CHECK(pDim.errorMessage().find("maximum representable size") != std::string::npos);
    }
}
