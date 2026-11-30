#include "ast/literal_expression.h"
#include "lexer/lexer.h"
#include <utility>

const char* literalKindName(LiteralKind kind) {
    switch (kind) {
        case LiteralKind::Integer: return "Integer";
        case LiteralKind::Float:   return "Float";
        case LiteralKind::Char:    return "Char";
        case LiteralKind::String:  return "String";
    }
    return "Unknown";
}

LiteralExpression::LiteralExpression(LiteralKind kind, std::string value, SourceLocation loc)
    : Expression(loc)
    , m_kind(kind)
    , m_value(std::move(value)) {}

LiteralExpression::~LiteralExpression() = default;

std::string LiteralExpression::decodedString() const {
    if (m_kind != LiteralKind::String || m_value.size() < 2) {
        return {};
    }
    std::string result;
    const std::size_t end = m_value.size() - 1;
    for (std::size_t i = 1; i < end; ++i) {
        if (m_value[i] == '\\' && i + 1 < end) {
            result.push_back(decodeEscape(m_value[i + 1]));
            ++i;
        } else {
            result.push_back(m_value[i]);
        }
    }
    return result;
}

std::string LiteralExpression::toString() const {
    return std::string("LiteralExpression(") + literalKindName(m_kind) + ", " + m_value + ")";
}
