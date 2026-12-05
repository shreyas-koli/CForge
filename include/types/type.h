#pragma once

#include "lexer/token.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// =============================================================================
// TypeKind — CForge Type Classification (Day 36)
// =============================================================================
//
// Identifies the primary category or primitive type.
// Designed to be extensible in subsequent days for composite types:
// Pointers, Arrays, Functions, Structs, etc.
//
enum class TypeKind {
    Unknown, // Invalid or non-type token/specifier
    Void,
    Char,
    Int,
    Float,
    Double,
    Array,
    Pointer,
    Struct,
    Union,
    Enum,
    // Future kinds:
    // Function,
};

// =============================================================================
// Type — Base Class for all C Types in CForge
// =============================================================================
//
// Abstract representation of a C type. Provides common kind and category
// queries, stringification, structural equality, and canonical factory
// methods for primitive types. Supports type qualifiers (const).
//
class ArrayType;
class PointerType;
class StructType;
struct StructMember;
class UnionType;
struct UnionMember;
class EnumType;
struct Enumerator;

class Type {
public:
    explicit Type(TypeKind kind, bool isConst = false, bool isVolatile = false);
    virtual ~Type() = default;

    TypeKind kind() const { return m_kind; }
    TypeKind getKind() const { return m_kind; }

    // Qualifier queries (Day 38 & Day 42)
    bool isConst() const { return m_isConst; }
    bool isVolatile() const { return m_isVolatile; }
    bool isQualified() const { return m_isConst || m_isVolatile; }

    // Kind queries
    bool isVoid() const { return m_kind == TypeKind::Void; }
    bool isChar() const { return m_kind == TypeKind::Char; }
    bool isInt() const { return m_kind == TypeKind::Int; }
    bool isFloat() const { return m_kind == TypeKind::Float; }
    bool isDouble() const { return m_kind == TypeKind::Double; }
    bool isArray() const { return m_kind == TypeKind::Array; }
    bool isPointer() const { return m_kind == TypeKind::Pointer; }
    bool isStruct() const { return m_kind == TypeKind::Struct; }
    bool isUnion() const { return m_kind == TypeKind::Union; }
    bool isEnum() const { return m_kind == TypeKind::Enum; }
    bool isUnknown() const { return m_kind == TypeKind::Unknown; }

    // Category queries
    virtual bool isPrimitive() const { return false; }
    bool isInteger() const { return isChar() || isInt() || isEnum(); }
    bool isFloatingPoint() const { return isFloat() || isDouble(); }
    bool isArithmetic() const { return isInteger() || isFloatingPoint(); }

    // Standard size in bytes (target-dependent default)
    virtual std::size_t size() const;

    // Display name / stringification (e.g. "int", "char", "void", "const int")
    virtual std::string toString() const;
    virtual const char* name() const;

    // Structural equivalence comparison
    virtual bool equals(const Type& other) const;

    bool operator==(const Type& other) const { return equals(other); }
    bool operator!=(const Type& other) const { return !equals(other); }

    // Canonical primitive type instances (Flyweight / singleton pattern)
    static std::shared_ptr<Type> getVoid(bool isConst = false, bool isVolatile = false);
    static std::shared_ptr<Type> getChar(bool isConst = false, bool isVolatile = false);
    static std::shared_ptr<Type> getInt(bool isConst = false, bool isVolatile = false);
    static std::shared_ptr<Type> getFloat(bool isConst = false, bool isVolatile = false);
    static std::shared_ptr<Type> getDouble(bool isConst = false, bool isVolatile = false);

    // Array type factory (Day 54)
    static std::shared_ptr<ArrayType> getArray(std::shared_ptr<Type> elementType, std::size_t size);

    // Pointer type factory (Day 57)
    static std::shared_ptr<PointerType> getPointer(std::shared_ptr<Type> pointeeType,
                                                   bool isConst = false,
                                                   bool isVolatile = false);

    // Struct type factory (Day 64)
    static std::shared_ptr<StructType> getStruct(std::string tag,
                                                 std::vector<StructMember> members,
                                                 bool isConst = false,
                                                 bool isVolatile = false);

    // Union type factory (Day 68A)
    static std::shared_ptr<UnionType> getUnion(std::string tag,
                                               std::vector<UnionMember> members,
                                               bool isConst = false,
                                               bool isVolatile = false);

    // Enum type factory (Day 68B)
    static std::shared_ptr<EnumType> getEnum(std::string tag,
                                             std::vector<Enumerator> enumerators,
                                             bool isConst = false,
                                             bool isVolatile = false);

    // Factory by TypeKind or keyword/token
    static std::shared_ptr<Type> getPrimitive(TypeKind kind, bool isConst = false, bool isVolatile = false);
    static std::shared_ptr<Type> fromKeyword(const std::string& keyword, bool isConst = false, bool isVolatile = false);
    static std::shared_ptr<Type> fromToken(const Token& token, bool isConst = false, bool isVolatile = false);

    // Qualifier transformation helpers
    virtual std::shared_ptr<Type> withConst(bool isConst = true) const;
    virtual std::shared_ptr<Type> withVolatile(bool isVolatile = true) const;
    std::shared_ptr<Type> asConst() const { return withConst(true); }
    std::shared_ptr<Type> asVolatile() const { return withVolatile(true); }

private:
    TypeKind m_kind;
    bool m_isConst{false};
    bool m_isVolatile{false};
};

// =============================================================================
// PrimitiveType — Concrete Class for C Primitive Types
// =============================================================================
class PrimitiveType : public Type {
public:
    explicit PrimitiveType(TypeKind kind, bool isConst = false, bool isVolatile = false);
    ~PrimitiveType() override = default;

    bool isPrimitive() const override { return true; }
    std::size_t size() const override;
    std::string toString() const override;
    const char* name() const override;
    bool equals(const Type& other) const override;
    std::shared_ptr<Type> withConst(bool isConst = true) const override;
    std::shared_ptr<Type> withVolatile(bool isVolatile = true) const override;
};

// =============================================================================
// ArrayType — Concrete Class for C Fixed-Size Array Types (Day 54)
// =============================================================================
class ArrayType : public Type {
public:
    ArrayType(std::shared_ptr<Type> elementType, std::size_t size);
    ~ArrayType() override = default;

    // Element type accessors
    const Type* elementType() const noexcept { return m_elementType.get(); }
    const std::shared_ptr<Type>& elementTypeShared() const noexcept { return m_elementType; }
    const std::shared_ptr<Type>& getElementType() const noexcept { return m_elementType; }

    // Array dimension / element count accessors
    std::size_t arraySize() const noexcept { return m_size; }
    std::size_t getArraySize() const noexcept { return m_size; }
    std::size_t elementCount() const noexcept { return m_size; }
    std::size_t getElementCount() const noexcept { return m_size; }
    std::size_t numElements() const noexcept { return m_size; }
    std::size_t length() const noexcept { return m_size; }

    // Total byte size (element size * dimension)
    // trySizeInBytes checks validity and overflow; sizeInBytes()/size() return 0 on failure.
    bool trySizeInBytes(std::size_t& outSize) const noexcept;
    bool hasValidSize() const noexcept;
    std::size_t sizeInBytes() const noexcept;
    std::size_t size() const override;

    // String representations
    std::string toString() const override;
    const char* name() const override;

    // Structural equivalence comparison
    bool equals(const Type& other) const override;

    // Qualifier transformation helpers
    std::shared_ptr<Type> withConst(bool isConst = true) const override;
    std::shared_ptr<Type> withVolatile(bool isVolatile = true) const override;

private:
    std::shared_ptr<Type> m_elementType;
    std::size_t m_size{0};
    std::string m_cachedString;
};

// =============================================================================
// PointerType — Concrete Class for C Pointer Types (Day 57)
// =============================================================================
class PointerType : public Type {
public:
    explicit PointerType(std::shared_ptr<Type> pointeeType,
                         bool isConst = false,
                         bool isVolatile = false);
    ~PointerType() override = default;

    // Pointee type accessors
    const Type* pointeeType() const noexcept { return m_pointeeType.get(); }
    const std::shared_ptr<Type>& pointeeTypeShared() const noexcept { return m_pointeeType; }
    const std::shared_ptr<Type>& getPointeeType() const noexcept { return m_pointeeType; }

    // Pointer size in bytes (target pointer width)
    std::size_t sizeInBytes() const noexcept;
    std::size_t size() const override;

    // String representations
    std::string toString() const override;
    const char* name() const override;

    // Structural equivalence comparison
    bool equals(const Type& other) const override;

    // Qualifier transformation helpers (qualify the pointer itself, not pointee)
    std::shared_ptr<Type> withConst(bool isConst = true) const override;
    std::shared_ptr<Type> withVolatile(bool isVolatile = true) const override;

private:
    std::shared_ptr<Type> m_pointeeType;
    std::string m_cachedString;
};

// =============================================================================
// StructMember & StructType — Concrete Class for C Struct Types (Day 64)
// =============================================================================
//
// Represents a named struct type with ordered member definitions.
// ABI-dependent memory layout (alignment, padding, offsets, total byte size)
// is intentionally deferred beyond Day 64: hasComputedLayout() returns false,
// trySizeInBytes() returns false, and size() returns 0 so callers never treat
// an uncomputed struct layout as a completed object size.
//
struct StructMember {
    std::string name;
    std::shared_ptr<Type> type;
};

class StructType : public Type {
public:
    StructType(std::string tag,
               std::vector<StructMember> members,
               bool isConst = false,
               bool isVolatile = false);
    ~StructType() override = default;

    // Struct tag and per-definition identity
    const std::string& tag() const noexcept { return m_tag; }
    std::uint64_t identityId() const noexcept { return m_identityId; }

    // Ordered member accessors
    std::size_t memberCount() const noexcept { return m_members.size(); }
    const std::vector<StructMember>& members() const noexcept { return m_members; }
    const StructMember* member(std::size_t index) const noexcept;
    const StructMember* findMember(const std::string& memberName) const noexcept;
    bool hasMember(const std::string& memberName) const noexcept;

    // Deferred ABI layout contract
    bool hasComputedLayout() const noexcept { return false; }
    bool trySizeInBytes(std::size_t& outSize) const noexcept;
    std::size_t size() const override;

    // String representations
    std::string toString() const override;
    const char* name() const override;

    // Structural / nominal identity comparison preserving qualifier variants
    bool equals(const Type& other) const override;

    // Qualifier transformation helpers (preserve struct definition identity)
    std::shared_ptr<Type> withConst(bool isConst = true) const override;
    std::shared_ptr<Type> withVolatile(bool isVolatile = true) const override;

private:
    struct PreserveIdentityTag {};
    StructType(PreserveIdentityTag,
               std::uint64_t identityId,
               std::string tag,
               std::vector<StructMember> members,
               bool isConst,
               bool isVolatile);

    std::uint64_t m_identityId{0};
    std::string m_tag;
    std::vector<StructMember> m_members;
    std::string m_cachedString;
};

// =============================================================================
// UnionMember & UnionType — Concrete Class for C Union Types (Day 68A)
// =============================================================================
//
// Represents a named union type with ordered member definitions whose storage
// overlaps conceptually from the same base offset.
// ABI-dependent memory layout (alignment, overlapping byte size, padding) is
// intentionally deferred beyond Day 68A: hasComputedLayout() returns false,
// trySizeInBytes() returns false, and size() returns 0 so callers never treat
// an uncomputed union layout as a completed object size.
//
struct UnionMember {
    std::string name;
    std::shared_ptr<Type> type;
};

class UnionType : public Type {
public:
    UnionType(std::string tag,
              std::vector<UnionMember> members,
              bool isConst = false,
              bool isVolatile = false);
    ~UnionType() override = default;

    // Union tag and per-definition identity
    const std::string& tag() const noexcept { return m_tag; }
    std::uint64_t identityId() const noexcept { return m_identityId; }

    // Ordered member accessors
    std::size_t memberCount() const noexcept { return m_members.size(); }
    const std::vector<UnionMember>& members() const noexcept { return m_members; }
    const UnionMember* member(std::size_t index) const noexcept;
    const UnionMember* findMember(const std::string& memberName) const noexcept;
    bool hasMember(const std::string& memberName) const noexcept;

    // Deferred ABI layout contract
    bool hasComputedLayout() const noexcept { return false; }
    bool trySizeInBytes(std::size_t& outSize) const noexcept;
    std::size_t size() const override;

    // String representations
    std::string toString() const override;
    const char* name() const override;

    // Nominal identity comparison preserving qualifier variants
    bool equals(const Type& other) const override;

    // Qualifier transformation helpers (preserve union definition identity)
    std::shared_ptr<Type> withConst(bool isConst = true) const override;
    std::shared_ptr<Type> withVolatile(bool isVolatile = true) const override;

private:
    struct PreserveIdentityTag {};
    UnionType(PreserveIdentityTag,
              std::uint64_t identityId,
              std::string tag,
              std::vector<UnionMember> members,
              bool isConst,
              bool isVolatile);

    std::uint64_t m_identityId{0};
    std::string m_tag;
    std::vector<UnionMember> m_members;
    std::string m_cachedString;
};

// =============================================================================
// Enumerator & EnumType — Concrete Class for C Enumerated Types (Day 68B)
// =============================================================================
//
// Represents a named C enumerated type with ordered enumerator constants and
// their resolved integer values. Within CForge's restricted subset, EnumType
// uses Type::getInt()->size() as its compatible integer representation size
// while preserving distinct nominal identity from PrimitiveType(int) and other
// enum declarations.
//
struct Enumerator {
    std::string name;
    int value{0};
};

class EnumType : public Type {
public:
    EnumType(std::string tag,
             std::vector<Enumerator> enumerators,
             bool isConst = false,
             bool isVolatile = false);
    ~EnumType() override = default;

    // Enum tag and per-definition identity
    const std::string& tag() const noexcept { return m_tag; }
    std::uint64_t identityId() const noexcept { return m_identityId; }

    // Ordered enumerator accessors
    std::size_t enumeratorCount() const noexcept { return m_enumerators.size(); }
    const std::vector<Enumerator>& enumerators() const noexcept { return m_enumerators; }
    const Enumerator* enumerator(std::size_t index) const noexcept;
    const Enumerator* findEnumerator(const std::string& name) const noexcept;
    bool hasEnumerator(const std::string& name) const noexcept;

    // Compatible integer representation size (delegated to int representation)
    std::size_t size() const override;

    // String representations
    std::string toString() const override;
    const char* name() const override;

    // Nominal identity comparison preserving qualifier variants
    bool equals(const Type& other) const override;

    // Qualifier transformation helpers (preserve enum definition identity)
    std::shared_ptr<Type> withConst(bool isConst = true) const override;
    std::shared_ptr<Type> withVolatile(bool isVolatile = true) const override;

private:
    struct PreserveIdentityTag {};
    EnumType(PreserveIdentityTag,
             std::uint64_t identityId,
             std::string tag,
             std::vector<Enumerator> enumerators,
             bool isConst,
             bool isVolatile);

    std::uint64_t m_identityId{0};
    std::string m_tag;
    std::vector<Enumerator> m_enumerators;
    std::string m_cachedString;
};

// =============================================================================
// Helper Functions for Keyword <-> Type Mapping
// =============================================================================

// Returns true if kind is one of Void, Char, Int, Float, Double
bool isPrimitiveTypeKind(TypeKind kind);

// Returns human-readable name of a TypeKind (e.g. "int", "void")
const char* typeKindName(TypeKind kind);
std::string typeKindToString(TypeKind kind);

// Check if a string matches any primitive type keyword ("int", "char", "float", "double", "void")
bool isPrimitiveTypeKeyword(const std::string& name);

// Check if a Token is a Keyword representing a primitive type
bool isPrimitiveTypeToken(const Token& token);

// Resolve keyword string to TypeKind, or TypeKind::Unknown if not a primitive keyword
TypeKind typeKindFromKeyword(const std::string& name);

// Resolve Token to TypeKind, or TypeKind::Unknown if not a primitive keyword token
TypeKind typeKindFromToken(const Token& token);

// Factory helpers returning canonical shared_ptr<Type>, or nullptr if not primitive
std::shared_ptr<Type> getPrimitiveType(TypeKind kind, bool isConst = false, bool isVolatile = false);
std::shared_ptr<Type> getPrimitiveType(const std::string& keyword, bool isConst = false, bool isVolatile = false);
std::shared_ptr<Type> primitiveTypeFromKeyword(const std::string& name, bool isConst = false, bool isVolatile = false);
std::shared_ptr<Type> primitiveTypeFromToken(const Token& token, bool isConst = false, bool isVolatile = false);
