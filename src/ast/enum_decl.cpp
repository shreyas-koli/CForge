#include "ast/enum_decl.h"

#include <sstream>
#include <utility>

EnumDecl::EnumDecl(std::shared_ptr<EnumType> enumType,
                   std::vector<SourceLocation> enumeratorLocations,
                   SourceLocation loc)
    : Statement(std::move(loc))
    , m_enumType(std::move(enumType))
    , m_enumeratorLocations(std::move(enumeratorLocations)) {
}

EnumDecl::~EnumDecl() = default;

const std::string& EnumDecl::tag() const noexcept {
    static const std::string emptyTag;
    return m_enumType ? m_enumType->tag() : emptyTag;
}

const std::vector<Enumerator>& EnumDecl::enumerators() const noexcept {
    static const std::vector<Enumerator> emptyEnumerators;
    return m_enumType ? m_enumType->enumerators() : emptyEnumerators;
}

std::string EnumDecl::toString() const {
    if (!m_enumType) {
        return "EnumDecl: <invalid>";
    }
    std::ostringstream ss;
    ss << "EnumDecl: enum " << m_enumType->tag() << " { ";
    const auto& list = m_enumType->enumerators();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (i > 0) {
            ss << ", ";
        }
        ss << list[i].name << " = " << list[i].value;
    }
    ss << " }";
    return ss.str();
}
