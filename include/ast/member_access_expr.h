#pragma once

#include "ast/expression.h"
#include <memory>
#include <string>

// =============================================================================
// MemberAccessExpr — AST Node for Dot Member-Access Expressions (Day 66)
// =============================================================================
//
// Represents struct member access using the dot operator:
//   base.memberName
//
// Examples:
//   s.age
//   s.grade
//   (*p).age
//   a.b.c
//
class MemberAccessExpr : public Expression {
public:
    MemberAccessExpr(std::unique_ptr<Expression> base,
                     std::string memberName,
                     SourceLocation loc = {},
                     SourceLocation memberLoc = {});
    ~MemberAccessExpr() override;

    // Base expression accessors
    const Expression* base() const noexcept { return m_base.get(); }
    Expression* base() noexcept { return m_base.get(); }
    const Expression* getBase() const noexcept { return m_base.get(); }
    Expression* getBase() noexcept { return m_base.get(); }
    const Expression& baseRef() const noexcept { return *m_base; }
    Expression& baseRef() noexcept { return *m_base; }

    // Member identifier accessors
    const std::string& memberName() const noexcept { return m_memberName; }
    const std::string& getMemberName() const noexcept { return m_memberName; }
    const std::string& member() const noexcept { return m_memberName; }
    SourceLocation memberLocation() const noexcept { return m_memberLoc; }

    // Ownership transfer helper
    std::unique_ptr<Expression> takeBase() noexcept { return std::move(m_base); }

    std::string toString() const override;

private:
    std::unique_ptr<Expression> m_base;
    std::string m_memberName;
    SourceLocation m_memberLoc;
};

using MemberAccessExpression = MemberAccessExpr;
