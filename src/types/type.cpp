#include "types/type.h"

#include <array>
#include <atomic>
#include <limits>
#include <unordered_map>
#include <unordered_set>

// =============================================================================
// Canonical Flyweight Singletons for Primitive Types (Day 36, Day 38, Day 42)
// =============================================================================
//
// 5 primitive types x 2 const states x 2 volatile states = 20 flyweights.
// Indices:
//   Kind: Void(0), Char(1), Int(2), Float(3), Double(4)
//   Const: 0 (false), 1 (true)
//   Volatile: 0 (false), 1 (true)
//
static const auto s_primitives = []() {
    std::array<std::array<std::array<std::shared_ptr<PrimitiveType>, 2>, 2>, 5> table;
    const TypeKind kinds[5] = {TypeKind::Void, TypeKind::Char, TypeKind::Int, TypeKind::Float, TypeKind::Double};
    for (std::size_t k = 0; k < 5; ++k) {
        for (int c = 0; c < 2; ++c) {
            for (int v = 0; v < 2; ++v) {
                table[k][c][v] = std::make_shared<PrimitiveType>(kinds[k], c != 0, v != 0);
            }
        }
    }
    return table;
}();

static inline std::size_t kindToIndex(TypeKind kind) {
    switch (kind) {
        case TypeKind::Void:   return 0;
        case TypeKind::Char:   return 1;
        case TypeKind::Int:    return 2;
        case TypeKind::Float:  return 3;
        case TypeKind::Double: return 4;
        default:               return 0;
    }
}

// =============================================================================
// Type Implementation
// =============================================================================

Type::Type(TypeKind kind, bool isConst, bool isVolatile)
    : m_kind(kind)
    , m_isConst(isConst)
    , m_isVolatile(isVolatile) {
}

std::size_t Type::size() const {
    return 0;
}

std::string Type::toString() const {
    std::string prefix;
    if (m_isConst && m_isVolatile) {
        prefix = "const volatile ";
    } else if (m_isConst) {
        prefix = "const ";
    } else if (m_isVolatile) {
        prefix = "volatile ";
    }
    return prefix + typeKindToString(m_kind);
}

const char* Type::name() const {
    if (m_isConst && m_isVolatile) {
        switch (m_kind) {
            case TypeKind::Void:   return "const volatile void";
            case TypeKind::Char:   return "const volatile char";
            case TypeKind::Int:    return "const volatile int";
            case TypeKind::Float:  return "const volatile float";
            case TypeKind::Double: return "const volatile double";
            default:               return "<unknown>";
        }
    }
    if (m_isConst) {
        switch (m_kind) {
            case TypeKind::Void:   return "const void";
            case TypeKind::Char:   return "const char";
            case TypeKind::Int:    return "const int";
            case TypeKind::Float:  return "const float";
            case TypeKind::Double: return "const double";
            default:               return "<unknown>";
        }
    }
    if (m_isVolatile) {
        switch (m_kind) {
            case TypeKind::Void:   return "volatile void";
            case TypeKind::Char:   return "volatile char";
            case TypeKind::Int:    return "volatile int";
            case TypeKind::Float:  return "volatile float";
            case TypeKind::Double: return "volatile double";
            default:               return "<unknown>";
        }
    }
    return typeKindName(m_kind);
}

bool Type::equals(const Type& other) const {
    return m_kind == other.m_kind && m_isConst == other.m_isConst && m_isVolatile == other.m_isVolatile;
}

std::shared_ptr<Type> Type::withConst(bool isConst) const {
    if (isPrimitive()) {
        return getPrimitive(m_kind, isConst, m_isVolatile);
    }
    return nullptr;
}

std::shared_ptr<Type> Type::withVolatile(bool isVolatile) const {
    if (isPrimitive()) {
        return getPrimitive(m_kind, m_isConst, isVolatile);
    }
    return nullptr;
}

std::shared_ptr<Type> Type::getVoid(bool isConst, bool isVolatile) {
    return s_primitives[0][isConst ? 1 : 0][isVolatile ? 1 : 0];
}

std::shared_ptr<Type> Type::getChar(bool isConst, bool isVolatile) {
    return s_primitives[1][isConst ? 1 : 0][isVolatile ? 1 : 0];
}

std::shared_ptr<Type> Type::getInt(bool isConst, bool isVolatile) {
    return s_primitives[2][isConst ? 1 : 0][isVolatile ? 1 : 0];
}

std::shared_ptr<Type> Type::getFloat(bool isConst, bool isVolatile) {
    return s_primitives[3][isConst ? 1 : 0][isVolatile ? 1 : 0];
}

std::shared_ptr<Type> Type::getDouble(bool isConst, bool isVolatile) {
    return s_primitives[4][isConst ? 1 : 0][isVolatile ? 1 : 0];
}

std::shared_ptr<Type> Type::getPrimitive(TypeKind kind, bool isConst, bool isVolatile) {
    if (!isPrimitiveTypeKind(kind)) {
        return nullptr;
    }
    return s_primitives[kindToIndex(kind)][isConst ? 1 : 0][isVolatile ? 1 : 0];
}

std::shared_ptr<Type> Type::fromKeyword(const std::string& keyword, bool isConst, bool isVolatile) {
    return primitiveTypeFromKeyword(keyword, isConst, isVolatile);
}

std::shared_ptr<Type> Type::fromToken(const Token& token, bool isConst, bool isVolatile) {
    return primitiveTypeFromToken(token, isConst, isVolatile);
}

// =============================================================================
// PrimitiveType Implementation
// =============================================================================

PrimitiveType::PrimitiveType(TypeKind kind, bool isConst, bool isVolatile)
    : Type(kind, isConst, isVolatile) {
}

std::size_t PrimitiveType::size() const {
    switch (kind()) {
        case TypeKind::Void:   return 0;
        case TypeKind::Char:   return 1;
        case TypeKind::Int:    return 4;
        case TypeKind::Float:  return 4;
        case TypeKind::Double: return 8;
        default:               return 0;
    }
}

std::string PrimitiveType::toString() const {
    return Type::toString();
}

const char* PrimitiveType::name() const {
    return Type::name();
}

bool PrimitiveType::equals(const Type& other) const {
    if (this == &other) {
        return true;
    }
    return other.isPrimitive() && (kind() == other.kind()) && (isConst() == other.isConst()) && (isVolatile() == other.isVolatile());
}

std::shared_ptr<Type> PrimitiveType::withConst(bool isConst) const {
    return Type::getPrimitive(kind(), isConst, isVolatile());
}

std::shared_ptr<Type> PrimitiveType::withVolatile(bool isVolatile) const {
    return Type::getPrimitive(kind(), isConst(), isVolatile);
}

// =============================================================================
// Helper Functions for Keyword <-> Type Mapping
// =============================================================================

bool isPrimitiveTypeKind(TypeKind kind) {
    switch (kind) {
        case TypeKind::Void:
        case TypeKind::Char:
        case TypeKind::Int:
        case TypeKind::Float:
        case TypeKind::Double:
            return true;
        default:
            return false;
    }
}

const char* typeKindName(TypeKind kind) {
    switch (kind) {
        case TypeKind::Void:   return "void";
        case TypeKind::Char:   return "char";
        case TypeKind::Int:    return "int";
        case TypeKind::Float:  return "float";
        case TypeKind::Double:  return "double";
        case TypeKind::Array:   return "array";
        case TypeKind::Pointer: return "pointer";
        case TypeKind::Struct:  return "struct";
        case TypeKind::Union:   return "union";
        case TypeKind::Enum:    return "enum";
        default:                return "<unknown>";
    }
}

std::string typeKindToString(TypeKind kind) {
    return typeKindName(kind);
}

TypeKind typeKindFromKeyword(const std::string& name) {
    static const std::unordered_map<std::string, TypeKind> keywordMap = {
        {"void",   TypeKind::Void},
        {"char",   TypeKind::Char},
        {"int",    TypeKind::Int},
        {"float",  TypeKind::Float},
        {"double", TypeKind::Double},
    };

    auto it = keywordMap.find(name);
    if (it != keywordMap.end()) {
        return it->second;
    }
    return TypeKind::Unknown;
}

bool isPrimitiveTypeKeyword(const std::string& name) {
    return isPrimitiveTypeKind(typeKindFromKeyword(name));
}

TypeKind typeKindFromToken(const Token& token) {
    if (token.type != TokenType::Keyword) {
        return TypeKind::Unknown;
    }
    return typeKindFromKeyword(token.lexeme);
}

bool isPrimitiveTypeToken(const Token& token) {
    return isPrimitiveTypeKind(typeKindFromToken(token));
}

std::shared_ptr<Type> getPrimitiveType(TypeKind kind, bool isConst, bool isVolatile) {
    return Type::getPrimitive(kind, isConst, isVolatile);
}

std::shared_ptr<Type> getPrimitiveType(const std::string& keyword, bool isConst, bool isVolatile) {
    return primitiveTypeFromKeyword(keyword, isConst, isVolatile);
}

std::shared_ptr<Type> primitiveTypeFromKeyword(const std::string& name, bool isConst, bool isVolatile) {
    std::string cleanName = name;
    bool explicitConst = isConst;
    bool explicitVolatile = isVolatile;
    bool matched = true;
    while (matched) {
        if (cleanName.rfind("const ", 0) == 0) {
            explicitConst = true;
            cleanName = cleanName.substr(6);
        } else if (cleanName.rfind("volatile ", 0) == 0) {
            explicitVolatile = true;
            cleanName = cleanName.substr(9);
        } else {
            matched = false;
        }
    }
    TypeKind kind = typeKindFromKeyword(cleanName);
    if (isPrimitiveTypeKind(kind)) {
        return getPrimitiveType(kind, explicitConst, explicitVolatile);
    }
    return nullptr;
}

std::shared_ptr<Type> primitiveTypeFromToken(const Token& token, bool isConst, bool isVolatile) {
    TypeKind kind = typeKindFromToken(token);
    if (isPrimitiveTypeKind(kind)) {
        return getPrimitiveType(kind, isConst, isVolatile);
    }
    return nullptr;
}

// =============================================================================
// ArrayType Implementation (Day 54)
// =============================================================================

ArrayType::ArrayType(std::shared_ptr<Type> elementType, std::size_t size)
    : Type(TypeKind::Array,
           elementType ? elementType->isConst() : false,
           elementType ? elementType->isVolatile() : false)
    , m_elementType(std::move(elementType))
    , m_size(size) {
    // Build toString() with correct dimension order: outermost dimension first.
    // Walk the chain of nested ArrayType elements to collect all dimensions in
    // declaration order, then format as: baseType[d0][d1]...[dN].
    std::string dims = "[" + std::to_string(m_size) + "]";
    const Type* inner = m_elementType.get();
    while (inner && inner->isArray()) {
        const auto* innerArr = static_cast<const ArrayType*>(inner);
        dims += "[" + std::to_string(innerArr->arraySize()) + "]";
        inner = innerArr->elementType();
    }
    if (inner) {
        m_cachedString = inner->toString() + dims;
    } else {
        m_cachedString = "<unknown>" + dims;
    }
}

static bool computeArrayByteSize(const Type* elementType,
                                 std::size_t count,
                                 std::size_t& outSize) noexcept {
    outSize = 0;
    if (!elementType || count == 0) {
        return false;
    }

    std::size_t elemSize = 0;
    if (elementType->isArray()) {
        const auto* innerArr = dynamic_cast<const ArrayType*>(elementType);
        if (!innerArr || !innerArr->trySizeInBytes(elemSize)) {
            return false;
        }
    } else {
        elemSize = elementType->size();
        if (elemSize == 0) {
            return false;
        }
    }

    if (count > std::numeric_limits<std::size_t>::max() / elemSize) {
        return false;
    }

    outSize = count * elemSize;
    return true;
}

bool ArrayType::trySizeInBytes(std::size_t& outSize) const noexcept {
    return computeArrayByteSize(m_elementType.get(), m_size, outSize);
}

bool ArrayType::hasValidSize() const noexcept {
    std::size_t ignored = 0;
    return trySizeInBytes(ignored);
}

std::size_t ArrayType::sizeInBytes() const noexcept {
    std::size_t total = 0;
    return trySizeInBytes(total) ? total : 0;
}

std::size_t ArrayType::size() const {
    return sizeInBytes();
}

std::string ArrayType::toString() const {
    return m_cachedString;
}

const char* ArrayType::name() const {
    return m_cachedString.c_str();
}

bool ArrayType::equals(const Type& other) const {
    if (this == &other) {
        return true;
    }
    if (other.kind() != TypeKind::Array) {
        return false;
    }
    const auto* otherArr = dynamic_cast<const ArrayType*>(&other);
    if (!otherArr) {
        return false;
    }
    if (m_size != otherArr->m_size) {
        return false;
    }
    if (isConst() != otherArr->isConst() || isVolatile() != otherArr->isVolatile()) {
        return false;
    }
    if (!m_elementType && !otherArr->m_elementType) {
        return true;
    }
    if (!m_elementType || !otherArr->m_elementType) {
        return false;
    }
    return m_elementType->equals(*otherArr->m_elementType);
}

std::shared_ptr<Type> ArrayType::withConst(bool isConst) const {
    if (!m_elementType) {
        return nullptr;
    }
    return Type::getArray(m_elementType->withConst(isConst), m_size);
}

std::shared_ptr<Type> ArrayType::withVolatile(bool isVolatile) const {
    if (!m_elementType) {
        return nullptr;
    }
    return Type::getArray(m_elementType->withVolatile(isVolatile), m_size);
}

std::shared_ptr<ArrayType> Type::getArray(std::shared_ptr<Type> elementType, std::size_t size) {
    std::size_t totalBytes = 0;
    if (!computeArrayByteSize(elementType.get(), size, totalBytes)) {
        return nullptr;
    }
    return std::make_shared<ArrayType>(std::move(elementType), size);
}

// =============================================================================
// PointerType Implementation (Day 57)
// =============================================================================

PointerType::PointerType(std::shared_ptr<Type> pointeeType, bool isConst, bool isVolatile)
    : Type(TypeKind::Pointer, isConst, isVolatile)
    , m_pointeeType(std::move(pointeeType)) {
    std::string base = m_pointeeType ? m_pointeeType->toString() : "<unknown>";
    m_cachedString = base + "*";
    if (isConst && isVolatile) {
        m_cachedString += " const volatile";
    } else if (isConst) {
        m_cachedString += " const";
    } else if (isVolatile) {
        m_cachedString += " volatile";
    }
}

std::size_t PointerType::sizeInBytes() const noexcept {
    return sizeof(void*);
}

std::size_t PointerType::size() const {
    return sizeInBytes();
}

std::string PointerType::toString() const {
    return m_cachedString;
}

const char* PointerType::name() const {
    return m_cachedString.c_str();
}

bool PointerType::equals(const Type& other) const {
    if (this == &other) {
        return true;
    }
    if (other.kind() != TypeKind::Pointer) {
        return false;
    }
    const auto* otherPtr = dynamic_cast<const PointerType*>(&other);
    if (!otherPtr) {
        return false;
    }
    if (isConst() != otherPtr->isConst() || isVolatile() != otherPtr->isVolatile()) {
        return false;
    }
    if (!m_pointeeType && !otherPtr->m_pointeeType) {
        return true;
    }
    if (!m_pointeeType || !otherPtr->m_pointeeType) {
        return false;
    }
    return m_pointeeType->equals(*otherPtr->m_pointeeType);
}

std::shared_ptr<Type> PointerType::withConst(bool isConst) const {
    return std::make_shared<PointerType>(m_pointeeType, isConst, isVolatile());
}

std::shared_ptr<Type> PointerType::withVolatile(bool isVolatile) const {
    return std::make_shared<PointerType>(m_pointeeType, isConst(), isVolatile);
}

std::shared_ptr<PointerType> Type::getPointer(std::shared_ptr<Type> pointeeType,
                                              bool isConst,
                                              bool isVolatile) {
    return std::make_shared<PointerType>(std::move(pointeeType), isConst, isVolatile);
}

// =============================================================================
// Shared Aggregate Helpers & StructType / UnionType Implementations
// =============================================================================

static std::uint64_t nextAggregateIdentityId() noexcept {
    static std::atomic<std::uint64_t> counter{1};
    return counter.fetch_add(1, std::memory_order_relaxed);
}

static std::string buildAggregateString(const char* keyword,
                                        const std::string& tag,
                                        bool isConst,
                                        bool isVolatile) {
    std::string result;
    if (isConst && isVolatile) {
        result = "const volatile ";
    } else if (isConst) {
        result = "const ";
    } else if (isVolatile) {
        result = "volatile ";
    }
    result += keyword;
    result += ' ';
    result += tag.empty() ? "<anonymous>" : tag;
    return result;
}

static bool isValidAggregateMemberType(const Type* type) {
    if (!type || type->isUnknown() || type->isVoid() || type->isStruct() || type->isUnion()) {
        return false;
    }

    const Type* cur = type;
    while (cur) {
        if (cur->isUnknown()) {
            return false;
        }
        if (cur->isArray()) {
            const auto* arr = dynamic_cast<const ArrayType*>(cur);
            if (!arr || !arr->hasValidSize()) {
                return false;
            }
            cur = arr->elementType();
            while (cur && cur->isArray()) {
                const auto* innerArr = dynamic_cast<const ArrayType*>(cur);
                if (!innerArr) {
                    return false;
                }
                cur = innerArr->elementType();
            }
            continue;
        }
        if (cur->isPointer()) {
            const auto* ptr = dynamic_cast<const PointerType*>(cur);
            if (!ptr || !ptr->pointeeType()) {
                return false;
            }
            cur = ptr->pointeeType();
            continue;
        }
        return true;
    }
    return false;
}

template <typename MemberT>
static bool areValidUniqueAggregateMembers(const std::string& tag,
                                           const std::vector<MemberT>& members) {
    if (tag.empty() || members.empty()) {
        return false;
    }
    std::unordered_set<std::string> seenNames;
    seenNames.reserve(members.size());
    for (const auto& member : members) {
        if (member.name.empty() || !isValidAggregateMemberType(member.type.get())) {
            return false;
        }
        if (!seenNames.insert(member.name).second) {
            return false;
        }
    }
    return true;
}

template <typename MemberT>
static bool aggregateMembersEqual(const std::vector<MemberT>& lhs,
                                  const std::vector<MemberT>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }
    for (std::size_t i = 0; i < lhs.size(); ++i) {
        if (lhs[i].name != rhs[i].name) {
            return false;
        }
        if (!lhs[i].type && !rhs[i].type) {
            continue;
        }
        if (!lhs[i].type || !rhs[i].type) {
            return false;
        }
        if (!lhs[i].type->equals(*rhs[i].type)) {
            return false;
        }
    }
    return true;
}

template <typename MemberT>
static const MemberT* findAggregateMember(const std::vector<MemberT>& members,
                                          const std::string& memberName) noexcept {
    for (const auto& m : members) {
        if (m.name == memberName) {
            return &m;
        }
    }
    return nullptr;
}

StructType::StructType(std::string tag,
                       std::vector<StructMember> members,
                       bool isConst,
                       bool isVolatile)
    : Type(TypeKind::Struct, isConst, isVolatile)
    , m_identityId(nextAggregateIdentityId())
    , m_tag(std::move(tag))
    , m_members(std::move(members))
    , m_cachedString(buildAggregateString("struct", m_tag, isConst, isVolatile)) {
}

StructType::StructType(PreserveIdentityTag,
                       std::uint64_t identityId,
                       std::string tag,
                       std::vector<StructMember> members,
                       bool isConst,
                       bool isVolatile)
    : Type(TypeKind::Struct, isConst, isVolatile)
    , m_identityId(identityId)
    , m_tag(std::move(tag))
    , m_members(std::move(members))
    , m_cachedString(buildAggregateString("struct", m_tag, isConst, isVolatile)) {
}

const StructMember* StructType::member(std::size_t index) const noexcept {
    return index < m_members.size() ? &m_members[index] : nullptr;
}

const StructMember* StructType::findMember(const std::string& memberName) const noexcept {
    return findAggregateMember(m_members, memberName);
}

bool StructType::hasMember(const std::string& memberName) const noexcept {
    return findMember(memberName) != nullptr;
}

bool StructType::trySizeInBytes(std::size_t& outSize) const noexcept {
    outSize = 0;
    return false;
}

std::size_t StructType::size() const {
    return 0;
}

std::string StructType::toString() const {
    return m_cachedString;
}

const char* StructType::name() const {
    return m_cachedString.c_str();
}

bool StructType::equals(const Type& other) const {
    if (this == &other) {
        return true;
    }
    if (other.kind() != TypeKind::Struct) {
        return false;
    }
    const auto* otherStruct = dynamic_cast<const StructType*>(&other);
    if (!otherStruct) {
        return false;
    }
    return m_identityId == otherStruct->m_identityId &&
           m_tag == otherStruct->m_tag &&
           isConst() == otherStruct->isConst() &&
           isVolatile() == otherStruct->isVolatile() &&
           aggregateMembersEqual(m_members, otherStruct->m_members);
}

std::shared_ptr<Type> StructType::withConst(bool isConst) const {
    return std::shared_ptr<StructType>(
        new StructType(PreserveIdentityTag{}, m_identityId, m_tag, m_members, isConst, isVolatile()));
}

std::shared_ptr<Type> StructType::withVolatile(bool isVolatile) const {
    return std::shared_ptr<StructType>(
        new StructType(PreserveIdentityTag{}, m_identityId, m_tag, m_members, isConst(), isVolatile));
}

std::shared_ptr<StructType> Type::getStruct(std::string tag,
                                            std::vector<StructMember> members,
                                            bool isConst,
                                            bool isVolatile) {
    if (!areValidUniqueAggregateMembers(tag, members)) {
        return nullptr;
    }
    return std::make_shared<StructType>(std::move(tag), std::move(members), isConst, isVolatile);
}

// =============================================================================
// UnionType Implementation (Day 68A)
// =============================================================================

UnionType::UnionType(std::string tag,
                     std::vector<UnionMember> members,
                     bool isConst,
                     bool isVolatile)
    : Type(TypeKind::Union, isConst, isVolatile)
    , m_identityId(nextAggregateIdentityId())
    , m_tag(std::move(tag))
    , m_members(std::move(members))
    , m_cachedString(buildAggregateString("union", m_tag, isConst, isVolatile)) {
}

UnionType::UnionType(PreserveIdentityTag,
                     std::uint64_t identityId,
                     std::string tag,
                     std::vector<UnionMember> members,
                     bool isConst,
                     bool isVolatile)
    : Type(TypeKind::Union, isConst, isVolatile)
    , m_identityId(identityId)
    , m_tag(std::move(tag))
    , m_members(std::move(members))
    , m_cachedString(buildAggregateString("union", m_tag, isConst, isVolatile)) {
}

const UnionMember* UnionType::member(std::size_t index) const noexcept {
    return index < m_members.size() ? &m_members[index] : nullptr;
}

const UnionMember* UnionType::findMember(const std::string& memberName) const noexcept {
    return findAggregateMember(m_members, memberName);
}

bool UnionType::hasMember(const std::string& memberName) const noexcept {
    return findMember(memberName) != nullptr;
}

bool UnionType::trySizeInBytes(std::size_t& outSize) const noexcept {
    outSize = 0;
    return false;
}

std::size_t UnionType::size() const {
    return 0;
}

std::string UnionType::toString() const {
    return m_cachedString;
}

const char* UnionType::name() const {
    return m_cachedString.c_str();
}

bool UnionType::equals(const Type& other) const {
    if (this == &other) {
        return true;
    }
    if (other.kind() != TypeKind::Union) {
        return false;
    }
    const auto* otherUnion = dynamic_cast<const UnionType*>(&other);
    if (!otherUnion) {
        return false;
    }
    return m_identityId == otherUnion->m_identityId &&
           m_tag == otherUnion->m_tag &&
           isConst() == otherUnion->isConst() &&
           isVolatile() == otherUnion->isVolatile() &&
           aggregateMembersEqual(m_members, otherUnion->m_members);
}

std::shared_ptr<Type> UnionType::withConst(bool isConst) const {
    return std::shared_ptr<UnionType>(
        new UnionType(PreserveIdentityTag{}, m_identityId, m_tag, m_members, isConst, isVolatile()));
}

std::shared_ptr<Type> UnionType::withVolatile(bool isVolatile) const {
    return std::shared_ptr<UnionType>(
        new UnionType(PreserveIdentityTag{}, m_identityId, m_tag, m_members, isConst(), isVolatile));
}

std::shared_ptr<UnionType> Type::getUnion(std::string tag,
                                          std::vector<UnionMember> members,
                                          bool isConst,
                                          bool isVolatile) {
    if (!areValidUniqueAggregateMembers(tag, members)) {
        return nullptr;
    }
    return std::make_shared<UnionType>(std::move(tag), std::move(members), isConst, isVolatile);
}

// =============================================================================
// EnumType Implementation (Day 68B)
// =============================================================================

EnumType::EnumType(std::string tag,
                   std::vector<Enumerator> enumerators,
                   bool isConst,
                   bool isVolatile)
    : Type(TypeKind::Enum, isConst, isVolatile)
    , m_identityId(nextAggregateIdentityId())
    , m_tag(std::move(tag))
    , m_enumerators(std::move(enumerators))
    , m_cachedString(buildAggregateString("enum", m_tag, isConst, isVolatile)) {
}

EnumType::EnumType(PreserveIdentityTag,
                   std::uint64_t identityId,
                   std::string tag,
                   std::vector<Enumerator> enumerators,
                   bool isConst,
                   bool isVolatile)
    : Type(TypeKind::Enum, isConst, isVolatile)
    , m_identityId(identityId)
    , m_tag(std::move(tag))
    , m_enumerators(std::move(enumerators))
    , m_cachedString(buildAggregateString("enum", m_tag, isConst, isVolatile)) {
}

const Enumerator* EnumType::enumerator(std::size_t index) const noexcept {
    return index < m_enumerators.size() ? &m_enumerators[index] : nullptr;
}

const Enumerator* EnumType::findEnumerator(const std::string& enumeratorName) const noexcept {
    return findAggregateMember(m_enumerators, enumeratorName);
}

bool EnumType::hasEnumerator(const std::string& enumeratorName) const noexcept {
    return findEnumerator(enumeratorName) != nullptr;
}

std::size_t EnumType::size() const {
    const auto intType = Type::getInt();
    return intType ? intType->size() : 0;
}

std::string EnumType::toString() const {
    return m_cachedString;
}

const char* EnumType::name() const {
    return m_cachedString.c_str();
}

bool EnumType::equals(const Type& other) const {
    if (this == &other) {
        return true;
    }
    if (other.kind() != TypeKind::Enum) {
        return false;
    }
    const auto* otherEnum = dynamic_cast<const EnumType*>(&other);
    if (!otherEnum) {
        return false;
    }
    if (m_identityId != otherEnum->m_identityId ||
        m_tag != otherEnum->m_tag ||
        isConst() != otherEnum->isConst() ||
        isVolatile() != otherEnum->isVolatile() ||
        m_enumerators.size() != otherEnum->m_enumerators.size()) {
        return false;
    }
    for (std::size_t i = 0; i < m_enumerators.size(); ++i) {
        if (m_enumerators[i].name != otherEnum->m_enumerators[i].name ||
            m_enumerators[i].value != otherEnum->m_enumerators[i].value) {
            return false;
        }
    }
    return true;
}

std::shared_ptr<Type> EnumType::withConst(bool isConst) const {
    return std::shared_ptr<EnumType>(
        new EnumType(PreserveIdentityTag{}, m_identityId, m_tag, m_enumerators, isConst, isVolatile()));
}

std::shared_ptr<Type> EnumType::withVolatile(bool isVolatile) const {
    return std::shared_ptr<EnumType>(
        new EnumType(PreserveIdentityTag{}, m_identityId, m_tag, m_enumerators, isConst(), isVolatile));
}

std::shared_ptr<EnumType> Type::getEnum(std::string tag,
                                        std::vector<Enumerator> enumerators,
                                        bool isConst,
                                        bool isVolatile) {
    if (tag.empty() || enumerators.empty()) {
        return nullptr;
    }
    std::unordered_set<std::string> seenNames;
    seenNames.reserve(enumerators.size());
    for (const auto& entry : enumerators) {
        if (entry.name.empty()) {
            return nullptr;
        }
        if (!seenNames.insert(entry.name).second) {
            return nullptr;
        }
    }
    return std::make_shared<EnumType>(std::move(tag), std::move(enumerators), isConst, isVolatile);
}
