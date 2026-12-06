#include "ast/typedef_decl.h"

#include <sstream>
#include <utility>

TypedefDecl::TypedefDecl(std::string name,
                         std::shared_ptr<Type> aliasedType,
                         SourceLocation nameLocation,
                         SourceLocation loc)
    : Statement(std::move(loc))
    , m_name(std::move(name))
    , m_aliasedType(std::move(aliasedType))
    , m_nameLocation(nameLocation) {
}

TypedefDecl::~TypedefDecl() = default;

std::string TypedefDecl::toString() const {
    std::ostringstream ss;
    ss << "TypedefDecl: typedef "
       << (m_aliasedType ? m_aliasedType->toString() : "<unknown>")
       << " " << m_name;
    return ss.str();
}
