#include "ast/union_decl.h"

#include <sstream>
#include <utility>

UnionDecl::UnionDecl(std::shared_ptr<UnionType> unionType,
                     std::vector<SourceLocation> memberLocations,
                     SourceLocation loc)
    : Statement(std::move(loc))
    , m_unionType(std::move(unionType))
    , m_memberLocations(std::move(memberLocations)) {
}

UnionDecl::~UnionDecl() = default;

const std::string& UnionDecl::tag() const noexcept {
    static const std::string emptyTag;
    return m_unionType ? m_unionType->tag() : emptyTag;
}

const std::vector<UnionMember>& UnionDecl::members() const noexcept {
    static const std::vector<UnionMember> emptyMembers;
    return m_unionType ? m_unionType->members() : emptyMembers;
}

std::string UnionDecl::toString() const {
    if (!m_unionType) {
        return "UnionDecl: <invalid>";
    }
    std::ostringstream ss;
    ss << "UnionDecl: union " << m_unionType->tag() << " { ";
    const auto& list = m_unionType->members();
    for (std::size_t i = 0; i < list.size(); ++i) {
        ss << (list[i].type ? list[i].type->toString() : "<unknown>")
           << " " << list[i].name << "; ";
    }
    ss << "}";
    return ss.str();
}
