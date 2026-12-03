#include "ast/member_access_expr.h"
#include <utility>

MemberAccessExpr::MemberAccessExpr(std::unique_ptr<Expression> base,
                                   std::string memberName,
                                   SourceLocation loc,
                                   SourceLocation memberLoc)
    : Expression(std::move(loc))
    , m_base(std::move(base))
    , m_memberName(std::move(memberName))
    , m_memberLoc(std::move(memberLoc)) {
}

MemberAccessExpr::~MemberAccessExpr() = default;

std::string MemberAccessExpr::toString() const {
    std::string bStr = m_base ? m_base->toString() : "null";
    return "MemberAccessExpr(" + bStr + "." + m_memberName + ")";
}
