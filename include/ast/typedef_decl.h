#pragma once

#include "ast/statement.h"
#include "types/type.h"

#include <memory>
#include <string>

// =============================================================================
// TypedefDecl — AST Node for C Typedef Declarations (Day 69A)
// =============================================================================
//
// Represents a C typedef type-alias declaration such as:
//   typedef int number;
//   typedef struct Student Student;
//   typedef int *IntPtr;
//
// Preserves the alias identifier, declaration locations, and the resolved
// underlying Type without introducing a distinct nominal type category.
//
class TypedefDecl : public Statement {
public:
    TypedefDecl(std::string name,
                std::shared_ptr<Type> aliasedType,
                SourceLocation nameLocation = {},
                SourceLocation loc = {});
    ~TypedefDecl() override;

    // Alias identifier accessors
    const std::string& name() const noexcept { return m_name; }
    const std::string& aliasName() const noexcept { return m_name; }
    SourceLocation nameLocation() const noexcept { return m_nameLocation; }

    // Underlying resolved type accessors
    const Type* aliasedType() const noexcept { return m_aliasedType.get(); }
    const std::shared_ptr<Type>& aliasedTypeShared() const noexcept { return m_aliasedType; }
    const Type* type() const noexcept { return m_aliasedType.get(); }
    const std::shared_ptr<Type>& typeShared() const noexcept { return m_aliasedType; }
    TypeKind typeKind() const noexcept { return m_aliasedType ? m_aliasedType->kind() : TypeKind::Unknown; }

    std::string toString() const override;

private:
    std::string m_name;
    std::shared_ptr<Type> m_aliasedType;
    SourceLocation m_nameLocation;
};
