#include "ast/struct_decl.h"

#include <sstream>
#include <utility>

StructDecl::StructDecl(std::shared_ptr<StructType> structType,
                       std::vector<SourceLocation> memberLocations,
                       SourceLocation loc)
    : Statement(std::move(loc))
    , m_structType(std::move(structType))
    , m_memberLocations(std::move(memberLocations)) {
}

StructDecl::~StructDecl() = default;

const std::string& StructDecl::tag() const noexcept {
    static const std::string emptyTag;
    return m_structType ? m_structType->tag() : emptyTag;
}

const std::vector<StructMember>& StructDecl::members() const noexcept {
    static const std::vector<StructMember> emptyMembers;
    return m_structType ? m_structType->members() : emptyMembers;
}

std::string StructDecl::toString() const {
    if (!m_structType) {
        return "StructDecl: <invalid>";
    }
    std::ostringstream ss;
    ss << "StructDecl: struct " << m_structType->tag() << " { ";
    const auto& list = m_structType->members();
    for (std::size_t i = 0; i < list.size(); ++i) {
        ss << (list[i].type ? list[i].type->toString() : "<unknown>")
           << " " << list[i].name << "; ";
    }
    ss << "}";
    return ss.str();
}
