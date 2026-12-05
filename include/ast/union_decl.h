#pragma once

#include "ast/statement.h"
#include "types/type.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// =============================================================================
// UnionDecl — AST Node for C Union Definitions (Day 68A)
// =============================================================================
//
// Represents a named C union type definition such as:
//   union Data {
//       int i;
//       float f;
//       char c;
//   };
//
// Stores the single authoritative UnionType representation (tag, ordered
// member names, and member types) alongside per-member source locations so
// metadata is never duplicated across separate member AST nodes.
//
class UnionDecl : public Statement {
public:
    UnionDecl(std::shared_ptr<UnionType> unionType,
              std::vector<SourceLocation> memberLocations = {},
              SourceLocation loc = {});
    ~UnionDecl() override;

    // Union tag accessors
    const std::string& tag() const noexcept;
    const std::string& name() const noexcept { return tag(); }

    // Associated type accessors
    const UnionType* unionType() const noexcept { return m_unionType.get(); }
    const std::shared_ptr<UnionType>& unionTypeShared() const noexcept { return m_unionType; }
    const Type* type() const noexcept { return m_unionType.get(); }
    std::shared_ptr<Type> typeShared() const noexcept { return m_unionType; }
    TypeKind typeKind() const noexcept { return m_unionType ? m_unionType->kind() : TypeKind::Unknown; }

    // Ordered member accessors (delegating directly to UnionType)
    std::size_t memberCount() const noexcept { return m_unionType ? m_unionType->memberCount() : 0; }
    const std::vector<UnionMember>& members() const noexcept;
    const UnionMember* member(std::size_t index) const noexcept {
        return m_unionType ? m_unionType->member(index) : nullptr;
    }
    const UnionMember* findMember(const std::string& memberName) const noexcept {
        return m_unionType ? m_unionType->findMember(memberName) : nullptr;
    }
    bool hasMember(const std::string& memberName) const noexcept {
        return m_unionType && m_unionType->hasMember(memberName);
    }

    SourceLocation memberLocation(std::size_t index) const noexcept {
        return index < m_memberLocations.size() ? m_memberLocations[index] : SourceLocation{};
    }

    std::string toString() const override;

private:
    std::shared_ptr<UnionType> m_unionType;
    std::vector<SourceLocation> m_memberLocations;
};
