#pragma once

#include "ast/statement.h"
#include "types/type.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// =============================================================================
// EnumDecl — AST Node for C Enum Definitions (Day 68B)
// =============================================================================
//
// Represents a named C enumeration definition such as:
//   enum Color {
//       RED,
//       GREEN,
//       BLUE
//   };
//
// Stores the single authoritative EnumType representation (tag, ordered
// enumerator names, and resolved integer values) alongside per-enumerator
// source locations so metadata is never duplicated across AST and type nodes.
//
class EnumDecl : public Statement {
public:
    EnumDecl(std::shared_ptr<EnumType> enumType,
             std::vector<SourceLocation> enumeratorLocations = {},
             SourceLocation loc = {});
    ~EnumDecl() override;

    // Enum tag accessors
    const std::string& tag() const noexcept;
    const std::string& name() const noexcept { return tag(); }

    // Associated type accessors
    const EnumType* enumType() const noexcept { return m_enumType.get(); }
    const std::shared_ptr<EnumType>& enumTypeShared() const noexcept { return m_enumType; }
    const Type* type() const noexcept { return m_enumType.get(); }
    std::shared_ptr<Type> typeShared() const noexcept { return m_enumType; }
    TypeKind typeKind() const noexcept { return m_enumType ? m_enumType->kind() : TypeKind::Unknown; }

    // Ordered enumerator accessors (delegating directly to EnumType)
    std::size_t enumeratorCount() const noexcept { return m_enumType ? m_enumType->enumeratorCount() : 0; }
    const std::vector<Enumerator>& enumerators() const noexcept;
    const Enumerator* enumerator(std::size_t index) const noexcept {
        return m_enumType ? m_enumType->enumerator(index) : nullptr;
    }
    const Enumerator* findEnumerator(const std::string& enumeratorName) const noexcept {
        return m_enumType ? m_enumType->findEnumerator(enumeratorName) : nullptr;
    }
    bool hasEnumerator(const std::string& enumeratorName) const noexcept {
        return m_enumType && m_enumType->hasEnumerator(enumeratorName);
    }

    SourceLocation enumeratorLocation(std::size_t index) const noexcept {
        return index < m_enumeratorLocations.size() ? m_enumeratorLocations[index] : SourceLocation{};
    }

    std::string toString() const override;

private:
    std::shared_ptr<EnumType> m_enumType;
    std::vector<SourceLocation> m_enumeratorLocations;
};
