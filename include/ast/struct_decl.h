#pragma once

#include "ast/statement.h"
#include "types/type.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// =============================================================================
// StructDecl — AST Node for C Struct Definitions (Day 64)
// =============================================================================
//
// Represents a named C struct type definition such as:
//   struct Student {
//       int age;
//       char grade;
//   };
//
// Stores the single authoritative StructType representation (tag, ordered
// member names, and member types) alongside per-member source locations so
// metadata is never duplicated across separate member AST nodes.
//
class StructDecl : public Statement {
public:
    StructDecl(std::shared_ptr<StructType> structType,
               std::vector<SourceLocation> memberLocations = {},
               SourceLocation loc = {});
    ~StructDecl() override;

    // Struct tag accessors
    const std::string& tag() const noexcept;
    const std::string& name() const noexcept { return tag(); }

    // Associated type accessors
    const StructType* structType() const noexcept { return m_structType.get(); }
    const std::shared_ptr<StructType>& structTypeShared() const noexcept { return m_structType; }
    const Type* type() const noexcept { return m_structType.get(); }
    std::shared_ptr<Type> typeShared() const noexcept { return m_structType; }
    TypeKind typeKind() const noexcept { return m_structType ? m_structType->kind() : TypeKind::Unknown; }

    // Ordered member accessors (delegating directly to StructType)
    std::size_t memberCount() const noexcept { return m_structType ? m_structType->memberCount() : 0; }
    const std::vector<StructMember>& members() const noexcept;
    const StructMember* member(std::size_t index) const noexcept {
        return m_structType ? m_structType->member(index) : nullptr;
    }
    const StructMember* findMember(const std::string& memberName) const noexcept {
        return m_structType ? m_structType->findMember(memberName) : nullptr;
    }
    bool hasMember(const std::string& memberName) const noexcept {
        return m_structType && m_structType->hasMember(memberName);
    }

    SourceLocation memberLocation(std::size_t index) const noexcept {
        return index < m_memberLocations.size() ? m_memberLocations[index] : SourceLocation{};
    }

    std::string toString() const override;

private:
    std::shared_ptr<StructType> m_structType;
    std::vector<SourceLocation> m_memberLocations;
};
