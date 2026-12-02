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

bool LiteralExpression::tryDecodeString(std::string& out) const {
    out.clear();
    if (m_kind != LiteralKind::String || m_value.size() < 2 ||
        m_value.front() != '"' || m_value.back() != '"') {
        return false;
    }
    std::string result;
    const std::size_t end = m_value.size() - 1;
    for (std::size_t i = 1; i < end; ++i) {
        if (m_value[i] == '\\') {
            if (i + 1 >= end) {
                return false;
            }
            char decodedChar = '\0';
            if (!decodeEscape(m_value[i + 1], decodedChar)) {
                return false;
            }
            if (m_value[i + 1] == '0' && i + 2 < end &&
                m_value[i + 2] >= '0' && m_value[i + 2] <= '7') {
                return false;
            }
            result.push_back(decodedChar);
            ++i;
        } else {
            result.push_back(m_value[i]);
        }
    }
    out = std::move(result);
    return true;
}

std::string LiteralExpression::decodedString() const {
    std::string result;
    if (!tryDecodeString(result)) {
        return {};
    }
    return result;
}

std::string LiteralExpression::toString() const {
    return std::string("LiteralExpression(") + literalKindName(m_kind) + ", " + m_value + ")";
}
