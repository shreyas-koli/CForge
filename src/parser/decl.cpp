#include "parser/parser.h"
#include "ast/function.h"
#include "ast/struct_decl.h"
#include "ast/union_decl.h"
#include "ast/enum_decl.h"
#include "ast/typedef_decl.h"
#include "ast/variable_declaration.h"
#include "ast/var_decl.h"
#include "ast/program.h"
#include "ast/literal_expression.h"
#include "ast/storage_class.h"
#include "types/type.h"

#include <cerrno>
#include <cstdlib>
#include <limits>
#include <unordered_set>
#include <vector>

// =============================================================================
// Helper Functions for Declaration Parsing (Day 18, 36, 38, 42)
// =============================================================================

static bool isTypeSpecifier(const Token& tok) {
    return isPrimitiveTypeToken(tok) ||
           (tok.type == TokenType::Keyword &&
            (tok.lexeme == "struct" || tok.lexeme == "union" || tok.lexeme == "enum"));
}

static bool isStorageClassSpecifier(const Token& tok) {
    if (tok.type != TokenType::Keyword) return false;
    return tok.lexeme == "static" || tok.lexeme == "extern" || tok.lexeme == "register";
}

static bool isTypeQualifier(const Token& tok) {
    if (tok.type != TokenType::Keyword) return false;
    return tok.lexeme == "const" || tok.lexeme == "volatile";
}

static bool isDeclarationSpecifier(const Token& tok) {
    return isTypeSpecifier(tok) || isTypeQualifier(tok) || isStorageClassSpecifier(tok);
}

bool Parser::isDeclarationSpecifier(const Token& tok) const {
    return ::isDeclarationSpecifier(tok) ||
           (tok.type == TokenType::Identifier && isTypedefName(tok.lexeme));
}

struct DeclSpecifiers {
    StorageClass storageClass{StorageClass::None};
    std::string storageClassToken;
    bool isTypedef{false};
    bool isConst{false};
    bool isVolatile{false};
    TypeKind typeKind{TypeKind::Unknown};
    std::shared_ptr<Type> aggregateType;
    SourceLocation loc;
    bool hasLoc{false};
    bool hasType{false};
    Token lastSpecifierTok;
};

static std::shared_ptr<Type> buildSpecifierType(const DeclSpecifiers& specs) {
    if (specs.aggregateType) {
        std::shared_ptr<Type> result = specs.aggregateType;
        if (specs.isConst && !result->isConst()) {
            result = result->withConst(true);
        }
        if (specs.isVolatile && result && !result->isVolatile()) {
            result = result->withVolatile(true);
        }
        return result;
    }
    return getPrimitiveType(specs.typeKind, specs.isConst, specs.isVolatile);
}

static const char* tagKindKeyword(TagKind kind) noexcept {
    switch (kind) {
        case TagKind::Struct: return "struct";
        case TagKind::Union:  return "union";
        case TagKind::Enum:   return "enum";
    }
    return "<unknown>";
}

static bool parseDeclarationSpecifiers(Parser& parser, DeclSpecifiers& specs,
                                       bool allowStorageClass = true,
                                       bool allowRegisterOnly = false,
                                       bool allowTagSpecifier = false,
                                       bool allowTypedefSpecifier = true,
                                       bool allowTypedefKeyword = false) {
    while (!parser.isAtEnd()) {
        const Token& tok = parser.peek();
        if (tok.type == TokenType::Identifier) {
            if (!allowTypedefSpecifier || specs.hasType) {
                break;
            }
            auto resolvedTypedef = parser.lookupTypedef(tok.lexeme);
            if (!resolvedTypedef) {
                break;
            }
            Token aliasTok = parser.advance();
            if (!specs.hasLoc) {
                specs.loc = parser.makeLocation(aliasTok);
                specs.hasLoc = true;
            }
            specs.hasType = true;
            specs.typeKind = resolvedTypedef->kind();
            specs.aggregateType = std::move(resolvedTypedef);
            specs.lastSpecifierTok = aliasTok;
            continue;
        }
        if (tok.type != TokenType::Keyword) {
            break;
        }

        // 1. Storage-class specifiers (Day 42) and 'typedef' (Day 69A)
        if (tok.lexeme == "typedef") {
            if (!allowTypedefKeyword) {
                parser.error("'typedef' specifier is not allowed here");
                return false;
            }
            if (specs.isTypedef) {
                parser.error("Duplicate 'typedef' specifier");
                return false;
            }
            if (specs.storageClass != StorageClass::None) {
                parser.error("Cannot combine 'typedef' with '" + specs.storageClassToken + "'");
                return false;
            }
            Token tdTok = parser.advance();
            if (!specs.hasLoc) {
                specs.loc = parser.makeLocation(tdTok);
                specs.hasLoc = true;
            }
            specs.isTypedef = true;
            specs.lastSpecifierTok = tdTok;
            continue;
        }

        if (tok.lexeme == "static" || tok.lexeme == "extern" || tok.lexeme == "register") {
            if (!allowStorageClass) {
                parser.error("Storage class specifier not allowed here");
                return false;
            }
            if (allowRegisterOnly && tok.lexeme != "register") {
                parser.error("Parameter cannot have '" + tok.lexeme + "' storage class");
                return false;
            }
            if (specs.isTypedef) {
                parser.error("Cannot combine 'typedef' with '" + tok.lexeme + "'");
                return false;
            }

            StorageClass sc = StorageClass::None;
            if (tok.lexeme == "static") sc = StorageClass::Static;
            else if (tok.lexeme == "extern") sc = StorageClass::Extern;
            else if (tok.lexeme == "register") sc = StorageClass::Register;

            if (specs.storageClass != StorageClass::None) {
                if (specs.storageClass == sc) {
                    parser.error("Duplicate storage class specifier '" + tok.lexeme + "'");
                } else {
                    parser.error("Multiple storage class specifiers in declaration");
                }
                return false;
            }

            Token scTok = parser.advance();
            if (!specs.hasLoc) {
                specs.loc = parser.makeLocation(scTok);
                specs.hasLoc = true;
            }
            specs.storageClass = sc;
            specs.storageClassToken = scTok.lexeme;
            specs.lastSpecifierTok = scTok;
            continue;
        }

        // 2. Type qualifiers (Day 38 const, Day 42 volatile)
        if (tok.lexeme == "const") {
            Token constTok = parser.advance();
            if (!specs.hasLoc) {
                specs.loc = parser.makeLocation(constTok);
                specs.hasLoc = true;
            }
            specs.isConst = true;
            specs.lastSpecifierTok = constTok;
            continue;
        }

        if (tok.lexeme == "volatile") {
            Token volTok = parser.advance();
            if (!specs.hasLoc) {
                specs.loc = parser.makeLocation(volTok);
                specs.hasLoc = true;
            }
            specs.isVolatile = true;
            specs.lastSpecifierTok = volTok;
            continue;
        }

        // 3. Struct, union, and enum tag type specifiers (Day 65, Day 68A, Day 68B)
        if (tok.lexeme == "struct" || tok.lexeme == "union" || tok.lexeme == "enum") {
            if (!allowTagSpecifier) {
                break;
            }
            if (specs.hasType) {
                parser.error("Cannot combine with previous type specifier '" + typeKindToString(specs.typeKind) + "'");
                return false;
            }
            TagKind expectedKind = TagKind::Struct;
            TypeKind expectedTypeKind = TypeKind::Struct;
            if (tok.lexeme == "union") {
                expectedKind = TagKind::Union;
                expectedTypeKind = TypeKind::Union;
            } else if (tok.lexeme == "enum") {
                expectedKind = TagKind::Enum;
                expectedTypeKind = TypeKind::Enum;
            }
            const std::string kwWord = tok.lexeme;
            Token tagKwTok = parser.advance();
            if (!specs.hasLoc) {
                specs.loc = parser.makeLocation(tagKwTok);
                specs.hasLoc = true;
            }
            if (parser.isAtEnd() || !parser.check(TokenType::Identifier)) {
                parser.error("Expected " + kwWord + " tag identifier after '" + kwWord + "'");
                return false;
            }
            Token tagTok = parser.advance();
            TagKind existingKind = expectedKind;
            auto resolvedTag = parser.lookupTagType(tagTok.lexeme, &existingKind);
            if (!resolvedTag) {
                parser.error("Undefined " + kwWord + " '" + kwWord + " " + tagTok.lexeme + "'");
                return false;
            }
            if (existingKind != expectedKind) {
                parser.error("Tag '" + tagTok.lexeme + "' defined as '" +
                             std::string(tagKindKeyword(existingKind)) + " " + tagTok.lexeme +
                             "', not '" + kwWord + "'");
                return false;
            }
            specs.hasType = true;
            specs.typeKind = expectedTypeKind;
            specs.aggregateType = std::move(resolvedTag);
            specs.lastSpecifierTok = tagTok;
            continue;
        }

        // 4. Primitive type specifier
        if (isPrimitiveTypeToken(tok)) {
            if (specs.hasType) {
                parser.error("Cannot combine with previous type specifier '" + typeKindToString(specs.typeKind) + "'");
                return false;
            }
            Token typeTok = parser.advance();
            if (!specs.hasLoc) {
                specs.loc = parser.makeLocation(typeTok);
                specs.hasLoc = true;
            }
            specs.hasType = true;
            specs.typeKind = typeKindFromToken(typeTok);
            specs.lastSpecifierTok = typeTok;
            continue;
        }

        // Other keywords (if, while, return, etc.) break declaration specifiers
        break;
    }

    if (!specs.hasType) {
        if (specs.isConst) {
            parser.error("Expected type specifier after 'const'");
        } else if (specs.isVolatile) {
            parser.error("Expected type specifier after 'volatile'");
        } else if (specs.isTypedef && !parser.isAtEnd() && parser.check(TokenType::Identifier)) {
            parser.error("Unknown type name '" + parser.peek().lexeme + "'");
        } else if (specs.isTypedef) {
            parser.error("Expected type specifier after 'typedef'");
        } else if (specs.storageClass != StorageClass::None) {
            parser.error("Expected type specifier after '" + specs.storageClassToken + "'");
        } else {
            parser.error("Expected type specifier");
        }
        return false;
    }

    return true;
}

static void parsePointerDeclarators(Parser& parser, std::shared_ptr<Type>& type) {
    // Pointer declarators: zero or more '*' with optional cv-qualifiers (Day 57)
    while (!parser.isAtEnd() && parser.check(TokenType::Operator) && parser.peek().lexeme == "*") {
        parser.advance(); // consume '*'
        bool ptrConst = false;
        bool ptrVolatile = false;
        while (!parser.isAtEnd() && parser.check(TokenType::Keyword) &&
               (parser.peek().lexeme == "const" || parser.peek().lexeme == "volatile")) {
            if (parser.peek().lexeme == "const") {
                ptrConst = true;
            } else {
                ptrVolatile = true;
            }
            parser.advance();
        }
        type = std::make_shared<PointerType>(std::move(type), ptrConst, ptrVolatile);
    }
}

static bool parseArrayDimensions(Parser& parser,
                                 std::shared_ptr<Type>& type,
                                 bool allowUnsized,
                                 bool& hasUnsizedArray) {
    hasUnsizedArray = false;
    if (parser.isAtEnd() || !parser.check(TokenType::Punctuation) || parser.peek().lexeme != "[") {
        return true;
    }

    // Collect all dimension sizes in declaration order: int a[D0][D1][D2]
    std::vector<std::size_t> dims;

    while (!parser.isAtEnd() && parser.check(TokenType::Punctuation) && parser.peek().lexeme == "[") {
        parser.advance(); // consume '['

        if (parser.isAtEnd()) {
            parser.error("Expected array size before end of input");
            return false;
        }

        // Empty array size: '[]'
        if (parser.check(TokenType::Punctuation) && parser.peek().lexeme == "]") {
            parser.advance(); // consume ']'
            // Unsized '[]' is only permitted for a single-dimensional array followed by '='
            if (allowUnsized && dims.empty() && !hasUnsizedArray &&
                !parser.isAtEnd() && parser.check(TokenType::Operator) && parser.peek().lexeme == "=") {
                hasUnsizedArray = true;
                break;
            }
            parser.error("Expected array size between '[' and ']'");
            return false;
        }

        // Negative array size: '[-5]'
        if (parser.check(TokenType::Operator) && parser.peek().lexeme == "-") {
            parser.advance(); // consume '-'
            parser.error("Array size must be positive");
            return false;
        }

        // Identifier / variable-length array: '[size]'
        if (parser.check(TokenType::Identifier)) {
            parser.error("Variable-length arrays are not supported");
            return false;
        }

        // Must be an integer literal
        if (!parser.check(TokenType::Integer)) {
            parser.error("Expected integer constant for array size");
            return false;
        }

        Token sizeTok = parser.advance();
        errno = 0;
        char* endPtr = nullptr;
        const unsigned long long parsedSize = std::strtoull(sizeTok.lexeme.c_str(), &endPtr, 0);
        if (endPtr == sizeTok.lexeme.c_str() || *endPtr != '\0') {
            parser.error("Expected integer constant for array size");
            return false;
        }
        if (errno == ERANGE || parsedSize > std::numeric_limits<std::size_t>::max()) {
            parser.error("Array size exceeds maximum representable size");
            return false;
        }
        if (parsedSize == 0) {
            parser.error("Array size must be greater than zero");
            return false;
        }

        // Expect closing ']'
        if (parser.isAtEnd() || !parser.check(TokenType::Punctuation) || parser.peek().lexeme != "]") {
            parser.error("Expected ']' after array size");
            return false;
        }
        parser.advance(); // consume ']'

        dims.push_back(static_cast<std::size_t>(parsedSize));
    }

    // If '[]' was followed by another '[' (e.g. 'int a[][4]'), reject as missing size
    if (hasUnsizedArray && !parser.isAtEnd() && parser.check(TokenType::Punctuation) && parser.peek().lexeme == "[") {
        parser.error("Expected array size between '[' and ']'");
        return false;
    }

    // Construct nested ArrayType from innermost dimension outward so that
    // the outermost dimension (dims[0]) becomes the outermost ArrayType.
    for (auto it = dims.rbegin(); it != dims.rend(); ++it) {
        if (type && (type->isStruct() || type->isUnion())) {
            const bool hasLayout = type->isStruct()
                ? static_cast<const StructType*>(type.get())->hasComputedLayout()
                : static_cast<const UnionType*>(type.get())->hasComputedLayout();
            if (!hasLayout) {
                const std::string kindWord = type->isStruct() ? "struct" : "union";
                parser.error("Cannot declare array of " + kindWord + " type '" + type->toString() + "' without computed layout");
                return false;
            }
        }
        type = Type::getArray(std::move(type), *it);
        if (!type) {
            parser.error("Array size in bytes exceeds maximum representable size");
            return false;
        }
    }

    return true;
}

// =============================================================================
// Parser::parseFunctionDeclaration()
// =============================================================================
//
// Grammar:
//   function-declaration:
//       storage-class-specifier? type-qualifier* type-specifier identifier '(' parameter-list? ')' ';'
//       storage-class-specifier? type-qualifier* type-specifier identifier '(' parameter-list? ')' '{' ... '}'
//
//   parameter-list:
//       'void'
//       parameter ( ',' parameter )*
//
//   parameter:
//       'register'? type-qualifier* type-specifier identifier?
//
std::unique_ptr<Function> Parser::parseFunctionDeclaration() {
    if (isAtEnd()) {
        return nullptr;
    }

    if (!isDeclarationSpecifier(peek())) {
        return nullptr;
    }

    // Lookahead scan: count declaration specifier tokens to find the identifier and '('
    std::size_t offset = 0;
    bool seenType = false;
    while (true) {
        const Token& t = peekAt(offset);
        if (::isDeclarationSpecifier(t)) {
            if (isPrimitiveTypeToken(t)) {
                seenType = true;
            }
            offset++;
            continue;
        }
        if (!seenType && t.type == TokenType::Identifier && isTypedefName(t.lexeme)) {
            seenType = true;
            offset++;
            continue;
        }
        break;
    }

    if (offset == 0) {
        return nullptr;
    }

    // Special check for error cases where identifier was expected:
    // e.g. 'int 123();' or 'void ();'
    if (peekAt(offset).type != TokenType::Identifier) {
        if (peekAt(offset).type == TokenType::Punctuation && peekAt(offset).lexeme == "(") {
            Token typeTok = advance();
            error("Expected identifier after '" + typeTok.lexeme + "'");
            return nullptr;
        }
        if (peekAt(offset + 1).type == TokenType::Punctuation && peekAt(offset + 1).lexeme == "(") {
            Token typeTok = advance();
            error("Expected identifier after '" + typeTok.lexeme + "'");
            return nullptr;
        }
        // It's a variable declaration or other statement (e.g. 'int x;', 'const int x = 10;').
        // Return nullptr without consuming any tokens.
        return nullptr;
    }

    // Check if token after identifier is '('
    if (peekAt(offset + 1).type != TokenType::Punctuation || peekAt(offset + 1).lexeme != "(") {
        // Not a function declaration!
        return nullptr;
    }

    // It is a function declaration: parse declaration specifiers
    DeclSpecifiers specs;
    if (!parseDeclarationSpecifiers(*this, specs, /*allowStorageClass=*/true, /*allowRegisterOnly=*/false,
                                    /*allowTagSpecifier=*/false, /*allowTypedefSpecifier=*/true)) {
        return nullptr;
    }

    if (specs.storageClass == StorageClass::Register) {
        error("Function declaration cannot have 'register' storage class");
        return nullptr;
    }

    Token nameTok = advance();
    std::string name = nameTok.lexeme;

    auto returnTypeObj = buildSpecifierType(specs);
    auto function = std::make_unique<Function>(std::move(name), std::move(returnTypeObj), specs.loc, false,
                                               ParameterListKind::Unspecified, specs.storageClass);

    // Consume '('
    advance();

    // Parse parameter list
    // Case 1: Empty parameter list '()' — C17 unspecified parameters
    if (check(TokenType::Punctuation) && peek().lexeme == ")") {
        advance(); // consume ')'
        function->setParameterListKind(ParameterListKind::Unspecified);
    }
    // Case 2: Explicit '(void)' no-parameter list — C17 explicit zero parameters
    else if (check(TokenType::Keyword) && peek().lexeme == "void" &&
             peekNext().type == TokenType::Punctuation && peekNext().lexeme == ")") {
        advance(); // consume 'void'
        advance(); // consume ')'
        function->setParameterListKind(ParameterListKind::Void);
    }
    // Case 3: Parameter declarations
    else {
        function->setParameterListKind(ParameterListKind::Typed);

        // Disallow 'void' with comma or as named parameter (e.g. 'void, ...' or 'void x')
        if (check(TokenType::Keyword) && peek().lexeme == "void") {
            advance(); // consume 'void'
            if (check(TokenType::Punctuation) && peek().lexeme == ",") {
                error("Expected ')' after 'void' in parameter list");
            } else {
                error("Parameter cannot have 'void' type");
            }
            return nullptr;
        }

        while (true) {
            if (isAtEnd()) {
                error("Expected ')' after parameter list");
                return nullptr;
            }

            if (!isDeclarationSpecifier(peek())) {
                if (peek().type == TokenType::Identifier) {
                    error("Expected parameter type before '" + peek().lexeme + "'");
                } else {
                    error("Expected parameter type");
                }
                return nullptr;
            }

            DeclSpecifiers paramSpecs;
            if (!parseDeclarationSpecifiers(*this, paramSpecs, /*allowStorageClass=*/true, /*allowRegisterOnly=*/true,
                                            /*allowTagSpecifier=*/false, /*allowTypedefSpecifier=*/true)) {
                return nullptr;
            }

            if (paramSpecs.typeKind == TypeKind::Void) {
                error("Parameter cannot have 'void' type");
                return nullptr;
            }

            auto typeObj = buildSpecifierType(paramSpecs);

            // Parameter name: optional in prototypes, required in definitions
            std::string paramName;
            if (!isAtEnd() && peek().type == TokenType::Identifier) {
                Token paramNameTok = advance();
                paramName = paramNameTok.lexeme;
            }

            auto param = std::make_unique<VariableDeclaration>(
                std::move(typeObj), std::move(paramName), nullptr, paramSpecs.loc, paramSpecs.storageClass);
            function->addParameter(std::move(param));

            if (isAtEnd()) {
                error("Expected ')' after parameter list");
                return nullptr;
            }

            if (peek().type == TokenType::Punctuation && peek().lexeme == ",") {
                advance(); // consume ','
                if (peek().type == TokenType::Punctuation && peek().lexeme == ")") {
                    error("Expected parameter declaration after ','");
                    return nullptr;
                }
                continue;
            } else if (peek().type == TokenType::Punctuation && peek().lexeme == ")") {
                advance(); // consume ')'
                break;
            } else {
                error("Expected ',' or ')' after parameter declaration");
                return nullptr;
            }
        }
    }

    // Now check for prototype ';' or definition '{ ... }'
    if (isAtEnd()) {
        error("Expected ';' or '{' after function declarator");
        return nullptr;
    }

    if (peek().type == TokenType::Punctuation && peek().lexeme == ";") {
        advance(); // consume ';'
        function->setIsDefinition(false);
        recordOrdinaryName(function->name());
        return function;
    }

    if (peek().type == TokenType::Punctuation && peek().lexeme == "{") {
        // Function definitions require named parameters
        for (std::size_t i = 0; i < function->parameterCount(); ++i) {
            const auto* param = function->parameter(i);
            if (param && !param->hasName()) {
                error("Function definition requires parameter names");
                return nullptr;
            }
        }

        function->setIsDefinition(true);
        advance(); // consume opening '{'

        // Safely consume function body via balanced-brace tracking.
        // Full statement parsing inside function bodies is deferred to future days;
        // currently the body statements vector is left empty as a documented stub.
        int braceDepth = 1;
        while (braceDepth > 0 && !isAtEnd()) {
            const Token& tok = peek();
            if (tok.type == TokenType::Punctuation) {
                if (tok.lexeme == "{") {
                    braceDepth++;
                } else if (tok.lexeme == "}") {
                    braceDepth--;
                    if (braceDepth == 0) {
                        advance(); // consume closing '}'
                        break;
                    }
                }
            }
            advance();
        }

        if (braceDepth > 0) {
            error("Expected '}' to close function body");
            return nullptr;
        }

        recordOrdinaryName(function->name());
        return function;
    }

    error("Expected ';' or '{' after function declarator, found '" + peek().lexeme + "'");
    return nullptr;
}

// =============================================================================
// Parser::parseDeclaration()
// =============================================================================
std::unique_ptr<Function> Parser::parseDeclaration() {
    return parseFunctionDeclaration();
}

// =============================================================================
// Parser::parseVarDecl() — Day 37, Day 38, Day 42
// =============================================================================
//
// Grammar:
//   variable-declaration:
//       storage-class-specifier? type-qualifier* type-specifier type-qualifier* identifier ( '=' expression )? ';'
//
std::unique_ptr<VarDecl> Parser::parseVarDecl() {
    if (isAtEnd()) {
        return nullptr;
    }

    if (!isDeclarationSpecifier(peek())) {
        error("Expected type specifier");
        return nullptr;
    }

    DeclSpecifiers specs;
    if (!parseDeclarationSpecifiers(*this, specs, /*allowStorageClass=*/true, /*allowRegisterOnly=*/false,
                                    /*allowTagSpecifier=*/true, /*allowTypedefSpecifier=*/true)) {
        return nullptr;
    }

    auto type = buildSpecifierType(specs);

    parsePointerDeclarators(*this, type);

    if (isAtEnd() || peek().type != TokenType::Identifier) {
        error("Expected identifier after type specifier");
        return nullptr;
    }

    Token nameTok = advance();
    std::string name = nameTok.lexeme;

    // Array declarator: one or more consecutive '[' size ']' dimensions (Day 54 / Day 56)
    // or unsized '[]' for string-literal character array initialization (Day 62)
    bool hasUnsizedArray = false;
    if (!parseArrayDimensions(*this, type, /*allowUnsized=*/true, hasUnsizedArray)) {
        return nullptr;
    }

    std::unique_ptr<Expression> initializer = nullptr;
    if (!isAtEnd() && check(TokenType::Operator) && peek().lexeme == "=") {
        if (type && type->isStruct()) {
            error("Struct initialization is not supported");
            return nullptr;
        }
        if (type && type->isUnion()) {
            error("Union initialization is not supported");
            return nullptr;
        }

        const bool isSingleDimArray = type && type->isArray() &&
            static_cast<const ArrayType*>(type.get())->elementType() &&
            !static_cast<const ArrayType*>(type.get())->elementType()->isArray();

        // Non-string array initializers remain unsupported (e.g. 'int a[10] = 5;')
        if (type && type->isArray() && !(isSingleDimArray && peekNext().type == TokenType::String)) {
            error("Array initialization is not supported");
            return nullptr;
        }

        advance(); // consume '='

        if (isAtEnd() || (check(TokenType::Punctuation) && peek().lexeme == ";")) {
            error("Expected expression after '='");
            return nullptr;
        }

        initializer = parseExpression();
        if (!initializer) {
            if (!hasError()) {
                error("Expected expression after '='");
            }
            return nullptr;
        }

        if (hasUnsizedArray) {
            const auto* strLit = dynamic_cast<const LiteralExpression*>(initializer.get());
            if (!strLit || strLit->kind() != LiteralKind::String) {
                error("Array initialization is not supported");
                return nullptr;
            }
            if (!type || !type->isChar()) {
                error("Only character arrays can be initialized with a string literal");
                return nullptr;
            }
            std::string decoded;
            if (!strLit->tryDecodeString(decoded)) {
                error("Invalid escape sequence in string literal");
                return nullptr;
            }
            const std::size_t decodedLen = decoded.size();
            if (decodedLen == std::numeric_limits<std::size_t>::max()) {
                error("Array size in bytes exceeds maximum representable size");
                return nullptr;
            }
            type = Type::getArray(std::move(type), decodedLen + 1);
            if (!type) {
                error("Array size in bytes exceeds maximum representable size");
                return nullptr;
            }
        } else if (type && type->isArray()) {
            const auto* strLit = dynamic_cast<const LiteralExpression*>(initializer.get());
            const auto* arrType = static_cast<const ArrayType*>(type.get());
            if (!strLit || strLit->kind() != LiteralKind::String) {
                error("Array initialization is not supported");
                return nullptr;
            }
            if (arrType->elementType() && arrType->elementType()->isChar()) {
                std::string decoded;
                if (!strLit->tryDecodeString(decoded)) {
                    error("Invalid escape sequence in string literal");
                    return nullptr;
                }
                const std::size_t decodedLen = decoded.size();
                if (arrType->arraySize() < decodedLen) {
                    error("Initializer-string for char array is too long");
                    return nullptr;
                }
            }
        }
    } else if (hasUnsizedArray) {
        error("Expected array size between '[' and ']'");
        return nullptr;
    }

    if (isAtEnd() || !check(TokenType::Punctuation) || peek().lexeme != ";") {
        error("Expected ';' after variable declaration");
        return nullptr;
    }
    advance(); // consume ';'

    recordOrdinaryName(name);
    return std::make_unique<VarDecl>(std::move(type), std::move(name), std::move(initializer), specs.loc, specs.storageClass);
}

std::unique_ptr<VarDecl> Parser::parseVariableDeclaration() {
    return parseVarDecl();
}

// =============================================================================
// Shared Struct / Union Definition Parser Helper (Day 64, Day 68A)
// =============================================================================
//
// Grammar:
//   aggregate-declaration:
//       ('struct' | 'union') identifier '{' member-declaration+ '}' ';'
//
//   member-declaration:
//       type-qualifier* primitive-type-specifier type-qualifier*
//           pointer-declarators? identifier array-dimensions? ';'
//
template <typename MemberT>
static bool parseAggregateDefinition(Parser& parser,
                                     TagKind expectedKind,
                                     const std::string& kindWord,
                                     const std::string& kindTitle,
                                     SourceLocation& outDeclLoc,
                                     std::string& outTag,
                                     std::vector<MemberT>& outMembers,
                                     std::vector<SourceLocation>& outMemberLocs) {
    if (parser.isAtEnd() || !parser.check(TokenType::Keyword) || parser.peek().lexeme != kindWord) {
        if (!parser.hasError()) {
            parser.error("Expected '" + kindWord + "' keyword");
        }
        return false;
    }

    Token kwTok = parser.advance(); // consume 'struct' or 'union'
    outDeclLoc = parser.makeLocation(kwTok);

    if (parser.isAtEnd()) {
        parser.error("Expected " + kindWord + " tag name after '" + kindWord + "'");
        return false;
    }

    if (parser.check(TokenType::Punctuation) && parser.peek().lexeme == "{") {
        parser.error("Anonymous " + kindWord + " declarations are not supported (expected " + kindWord + " tag name)");
        return false;
    }

    if (!parser.check(TokenType::Identifier)) {
        parser.error("Expected " + kindWord + " tag identifier after '" + kindWord + "'");
        return false;
    }

    Token tagTok = parser.advance();
    outTag = tagTok.lexeme;

    if (parser.isAtEnd()) {
        parser.error("Expected '{' after '" + kindWord + " " + outTag + "'");
        return false;
    }

    if (parser.check(TokenType::Punctuation) && parser.peek().lexeme == ";") {
        parser.error(kindTitle + " forward declarations are not supported (expected '{')");
        return false;
    }

    if (!parser.check(TokenType::Punctuation) || parser.peek().lexeme != "{") {
        parser.error("Expected '{' after '" + kindWord + " " + outTag + "'");
        return false;
    }
    parser.advance(); // consume '{'

    TagKind existingKind = expectedKind;
    if (parser.lookupTagType(outTag, &existingKind)) {
        if (existingKind == expectedKind) {
            parser.error("Redefinition of '" + kindWord + " " + outTag + "'");
        } else {
            parser.error("'" + outTag + "' redeclared as wrong kind of tag (previously declared as '" +
                         std::string(tagKindKeyword(existingKind)) + " " + outTag + "')");
        }
        return false;
    }

    if (parser.isAtEnd()) {
        parser.error("Expected '}' to close " + kindWord + " '" + outTag + "'");
        return false;
    }

    if (parser.check(TokenType::Punctuation) && parser.peek().lexeme == "}") {
        parser.error("Empty " + kindWord + " definitions are not supported in " + kindWord + " '" + outTag + "'");
        return false;
    }

    std::unordered_set<std::string> seenMemberNames;

    while (!parser.isAtEnd() && !(parser.check(TokenType::Punctuation) && parser.peek().lexeme == "}")) {
        DeclSpecifiers memSpecs;
        if (!parseDeclarationSpecifiers(parser, memSpecs, /*allowStorageClass=*/false,
                                        /*allowRegisterOnly=*/false, /*allowTagSpecifier=*/false,
                                        /*allowTypedefSpecifier=*/true)) {
            return false;
        }

        auto memType = buildSpecifierType(memSpecs);
        parsePointerDeclarators(parser, memType);

        // Reject direct 'void' object members (while allowing 'void *' pointers)
        if (memType && memType->isVoid()) {
            parser.error(kindTitle + " member cannot have 'void' type");
            return false;
        }

        if (parser.isAtEnd() || !parser.check(TokenType::Identifier)) {
            parser.error("Expected member identifier in " + kindWord + " '" + outTag + "'");
            return false;
        }

        Token memNameTok = parser.advance();
        std::string memName = memNameTok.lexeme;

        if (!seenMemberNames.insert(memName).second) {
            parser.error("Duplicate member '" + memName + "' in " + kindWord + " '" + outTag + "'");
            return false;
        }

        bool unusedUnsized = false;
        if (!parseArrayDimensions(parser, memType, /*allowUnsized=*/false, unusedUnsized)) {
            return false;
        }

        if (parser.isAtEnd()) {
            parser.error("Expected ';' after " + kindWord + " member '" + memName + "'");
            return false;
        }

        if (parser.check(TokenType::Operator) && parser.peek().lexeme == "=") {
            parser.error(kindTitle + " member '" + memName + "' cannot have an initializer");
            return false;
        }

        if (parser.check(TokenType::Punctuation) && parser.peek().lexeme == ":") {
            parser.error("Bit-field syntax is not supported in " + kindWord + " member '" + memName + "'");
            return false;
        }

        if (parser.check(TokenType::Punctuation) && parser.peek().lexeme == ",") {
            parser.error("Multiple declarators in a single " + kindWord + " member declaration are not supported");
            return false;
        }

        if (!parser.check(TokenType::Punctuation) || parser.peek().lexeme != ";") {
            parser.error("Expected ';' after " + kindWord + " member '" + memName + "'");
            return false;
        }
        parser.advance(); // consume ';'

        outMembers.push_back(MemberT{std::move(memName), std::move(memType)});
        outMemberLocs.push_back(memSpecs.loc);
    }

    if (parser.isAtEnd() || !parser.check(TokenType::Punctuation) || parser.peek().lexeme != "}") {
        parser.error("Expected '}' to close " + kindWord + " '" + outTag + "'");
        return false;
    }
    parser.advance(); // consume '}'

    if (parser.isAtEnd()) {
        parser.error("Expected ';' after " + kindWord + " '" + outTag + "' definition");
        return false;
    }

    if (parser.check(TokenType::Identifier)) {
        parser.error(kindTitle + " variable declarators after '}' are not supported (expected ';')");
        return false;
    }

    if (!parser.check(TokenType::Punctuation) || parser.peek().lexeme != ";") {
        parser.error("Expected ';' after " + kindWord + " '" + outTag + "' definition");
        return false;
    }
    parser.advance(); // consume ';'

    return true;
}

std::unique_ptr<StructDecl> Parser::parseStructDeclaration() {
    SourceLocation structLoc;
    std::string tag;
    std::vector<StructMember> members;
    std::vector<SourceLocation> memberLocs;
    if (!parseAggregateDefinition(*this, TagKind::Struct, "struct", "Struct",
                                  structLoc, tag, members, memberLocs)) {
        return nullptr;
    }

    auto structType = Type::getStruct(tag, std::move(members));
    if (!structType) {
        error("Invalid struct '" + tag + "' definition");
        return nullptr;
    }

    m_tags.emplace(tag, TagEntry{TagKind::Struct, structType});
    return std::make_unique<StructDecl>(std::move(structType), std::move(memberLocs), structLoc);
}

std::unique_ptr<UnionDecl> Parser::parseUnionDeclaration() {
    SourceLocation unionLoc;
    std::string tag;
    std::vector<UnionMember> members;
    std::vector<SourceLocation> memberLocs;
    if (!parseAggregateDefinition(*this, TagKind::Union, "union", "Union",
                                  unionLoc, tag, members, memberLocs)) {
        return nullptr;
    }

    auto unionType = Type::getUnion(tag, std::move(members));
    if (!unionType) {
        error("Invalid union '" + tag + "' definition");
        return nullptr;
    }

    m_tags.emplace(tag, TagEntry{TagKind::Union, unionType});
    return std::make_unique<UnionDecl>(std::move(unionType), std::move(memberLocs), unionLoc);
}

std::shared_ptr<Type> Parser::lookupTagType(const std::string& tag, TagKind* outKind) const {
    auto it = m_tags.find(tag);
    if (it == m_tags.end()) {
        return nullptr;
    }
    if (outKind) {
        *outKind = it->second.kind;
    }
    return it->second.type;
}

std::shared_ptr<StructType> Parser::lookupStructTag(const std::string& tag) const {
    TagKind kind = TagKind::Struct;
    auto type = lookupTagType(tag, &kind);
    if (!type || kind != TagKind::Struct) {
        return nullptr;
    }
    return std::dynamic_pointer_cast<StructType>(type);
}

bool Parser::hasStructTag(const std::string& tag) const {
    return lookupStructTag(tag) != nullptr;
}

std::shared_ptr<UnionType> Parser::lookupUnionTag(const std::string& tag) const {
    TagKind kind = TagKind::Union;
    auto type = lookupTagType(tag, &kind);
    if (!type || kind != TagKind::Union) {
        return nullptr;
    }
    return std::dynamic_pointer_cast<UnionType>(type);
}

// =============================================================================
// Checked Enumerator Integer Constant Parsing (Day 68B)
// =============================================================================
//
// Parses: [ "+" | "-" ] integer-literal
// Validates exact token consumption and signed `int` representability without
// intermediate signed overflow (handling std::numeric_limits<int>::min() cleanly).
//
static bool parseEnumIntegerConstant(Parser& parser,
                                     const std::string& enumeratorName,
                                     int& outValue) {
    bool isNegative = false;
    bool hasSign = false;
    if (!parser.isAtEnd() && parser.check(TokenType::Operator) &&
        (parser.peek().lexeme == "+" || parser.peek().lexeme == "-")) {
        isNegative = (parser.peek().lexeme == "-");
        hasSign = true;
        parser.advance();
    }

    if (parser.isAtEnd()) {
        parser.error("Expected integer constant after '=' in enumerator '" + enumeratorName + "'");
        return false;
    }

    if (parser.check(TokenType::Float)) {
        parser.error("Floating-point literal is not valid for enumerator '" + enumeratorName + "'");
        return false;
    }

    if (!parser.check(TokenType::Integer)) {
        if (hasSign) {
            parser.error("Expected integer literal after sign in enumerator '" + enumeratorName + "'");
        } else {
            parser.error("Unsupported constant expression for enumerator '" + enumeratorName + "' (expected integer constant)");
        }
        return false;
    }

    Token numTok = parser.advance();
    errno = 0;
    char* endPtr = nullptr;
    const unsigned long long magnitude = std::strtoull(numTok.lexeme.c_str(), &endPtr, 0);
    if (endPtr == numTok.lexeme.c_str() || *endPtr != '\0') {
        parser.error("Invalid integer constant '" + numTok.lexeme + "' for enumerator '" + enumeratorName + "'");
        return false;
    }

    constexpr unsigned long long kMaxPositive =
        static_cast<unsigned long long>(std::numeric_limits<int>::max());
    constexpr unsigned long long kMaxNegativeMagnitude =
        static_cast<unsigned long long>(-(std::numeric_limits<int>::min() + 1)) + 1ULL;

    if (isNegative) {
        if (errno == ERANGE || magnitude > kMaxNegativeMagnitude) {
            parser.error("Enumerator value '-" + numTok.lexeme + "' for '" + enumeratorName + "' is out of 'int' range");
            return false;
        }
        if (magnitude == kMaxNegativeMagnitude) {
            outValue = std::numeric_limits<int>::min();
        } else {
            outValue = -static_cast<int>(magnitude);
        }
        return true;
    }

    if (errno == ERANGE || magnitude > kMaxPositive) {
        parser.error("Enumerator value '" + numTok.lexeme + "' for '" + enumeratorName + "' is out of 'int' range");
        return false;
    }
    outValue = static_cast<int>(magnitude);
    return true;
}

std::unique_ptr<EnumDecl> Parser::parseEnumDeclaration() {
    if (isAtEnd() || !check(TokenType::Keyword) || peek().lexeme != "enum") {
        if (!hasError()) {
            error("Expected 'enum' keyword");
        }
        return nullptr;
    }

    Token enumTok = advance(); // consume 'enum'
    SourceLocation enumLoc = makeLocation(enumTok);

    if (isAtEnd()) {
        error("Expected enum tag name after 'enum'");
        return nullptr;
    }

    if (check(TokenType::Punctuation) && peek().lexeme == "{") {
        error("Anonymous enum declarations are not supported (expected enum tag name)");
        return nullptr;
    }

    if (!check(TokenType::Identifier)) {
        error("Expected enum tag identifier after 'enum'");
        return nullptr;
    }

    Token tagTok = advance();
    std::string tag = tagTok.lexeme;

    if (isAtEnd()) {
        error("Expected '{' after 'enum " + tag + "'");
        return nullptr;
    }

    if (check(TokenType::Punctuation) && peek().lexeme == ";") {
        error("Enum forward declarations are not supported (expected '{')");
        return nullptr;
    }

    if (!check(TokenType::Punctuation) || peek().lexeme != "{") {
        error("Expected '{' after 'enum " + tag + "'");
        return nullptr;
    }
    advance(); // consume '{'

    TagKind existingKind = TagKind::Enum;
    if (lookupTagType(tag, &existingKind)) {
        if (existingKind == TagKind::Enum) {
            error("Redefinition of 'enum " + tag + "'");
        } else {
            error("'" + tag + "' redeclared as wrong kind of tag (previously declared as '" +
                  std::string(tagKindKeyword(existingKind)) + " " + tag + "')");
        }
        return nullptr;
    }

    if (isAtEnd()) {
        error("Expected '}' to close enum '" + tag + "'");
        return nullptr;
    }

    if (check(TokenType::Punctuation) && peek().lexeme == "}") {
        error("Empty enum definitions are not supported in enum '" + tag + "'");
        return nullptr;
    }

    std::vector<Enumerator> enumerators;
    std::vector<SourceLocation> enumeratorLocs;
    std::unordered_set<std::string> seenNames;
    bool havePrevValue = false;
    int prevValue = 0;

    while (!isAtEnd() && !(check(TokenType::Punctuation) && peek().lexeme == "}")) {
        if (!check(TokenType::Identifier)) {
            error("Expected enumerator identifier in enum '" + tag + "'");
            return nullptr;
        }

        Token nameTok = advance();
        std::string memName = nameTok.lexeme;
        SourceLocation memLoc = makeLocation(nameTok);

        if (!seenNames.insert(memName).second) {
            error("Duplicate enumerator '" + memName + "' in enum '" + tag + "'");
            return nullptr;
        }

        int resolvedValue = 0;
        bool hadExplicitInit = false;
        if (!isAtEnd() && check(TokenType::Operator) && peek().lexeme == "=") {
            advance(); // consume '='
            hadExplicitInit = true;
            if (!parseEnumIntegerConstant(*this, memName, resolvedValue)) {
                return nullptr;
            }
        } else if (!havePrevValue) {
            resolvedValue = 0;
        } else {
            if (prevValue == std::numeric_limits<int>::max()) {
                error("Enumerator value overflow for '" + memName + "' in enum '" + tag + "'");
                return nullptr;
            }
            resolvedValue = prevValue + 1;
        }

        havePrevValue = true;
        prevValue = resolvedValue;
        enumerators.push_back(Enumerator{std::move(memName), resolvedValue});
        enumeratorLocs.push_back(memLoc);

        if (isAtEnd()) {
            error("Expected '}' to close enum '" + tag + "'");
            return nullptr;
        }

        if (check(TokenType::Punctuation) && peek().lexeme == ",") {
            advance(); // consume ','
            if (isAtEnd()) {
                error("Expected '}' to close enum '" + tag + "'");
                return nullptr;
            }
            if (check(TokenType::Punctuation) && peek().lexeme == "}") {
                break; // optional trailing comma
            }
            if (check(TokenType::Punctuation) && peek().lexeme == ",") {
                error("Expected enumerator identifier after ',' in enum '" + tag + "'");
                return nullptr;
            }
            continue;
        }

        if (check(TokenType::Punctuation) && peek().lexeme == "}") {
            break;
        }

        if (hadExplicitInit) {
            error("Expected ',' or '}' after enumerator '" + enumerators.back().name +
                  "' (unsupported constant expression)");
        } else {
            error("Expected ',' or '}' after enumerator '" + enumerators.back().name + "'");
        }
        return nullptr;
    }

    if (isAtEnd() || !check(TokenType::Punctuation) || peek().lexeme != "}") {
        error("Expected '}' to close enum '" + tag + "'");
        return nullptr;
    }
    advance(); // consume '}'

    if (isAtEnd()) {
        error("Expected ';' after enum '" + tag + "' definition");
        return nullptr;
    }

    if (check(TokenType::Identifier)) {
        error("Enum variable declarators after '}' are not supported (expected ';')");
        return nullptr;
    }

    if (!check(TokenType::Punctuation) || peek().lexeme != ";") {
        error("Expected ';' after enum '" + tag + "' definition");
        return nullptr;
    }
    advance(); // consume ';'

    auto enumType = Type::getEnum(tag, std::move(enumerators));
    if (!enumType) {
        error("Invalid enum '" + tag + "' definition");
        return nullptr;
    }

    m_tags.emplace(tag, TagEntry{TagKind::Enum, enumType});
    return std::make_unique<EnumDecl>(std::move(enumType), std::move(enumeratorLocs), enumLoc);
}

bool Parser::hasUnionTag(const std::string& tag) const {
    return lookupUnionTag(tag) != nullptr;
}

std::shared_ptr<EnumType> Parser::lookupEnumTag(const std::string& tag) const {
    TagKind kind = TagKind::Enum;
    auto type = lookupTagType(tag, &kind);
    if (!type || kind != TagKind::Enum) {
        return nullptr;
    }
    return std::dynamic_pointer_cast<EnumType>(type);
}

bool Parser::hasEnumTag(const std::string& tag) const {
    return lookupEnumTag(tag) != nullptr;
}

// =============================================================================
// Parser::parseTypedefDeclaration() — Day 69A Type Aliases
// =============================================================================
//
// Grammar:
//   typedef-declaration:
//       'typedef' declaration-specifiers pointer-declarators? identifier array-dimensions? ';'
//
std::unique_ptr<TypedefDecl> Parser::parseTypedefDeclaration() {
    if (isAtEnd()) {
        return nullptr;
    }

    DeclSpecifiers specs;
    if (!parseDeclarationSpecifiers(*this, specs,
                                    /*allowStorageClass=*/true,
                                    /*allowRegisterOnly=*/false,
                                    /*allowTagSpecifier=*/true,
                                    /*allowTypedefSpecifier=*/true,
                                    /*allowTypedefKeyword=*/true)) {
        return nullptr;
    }

    if (!specs.isTypedef) {
        error("Expected 'typedef' keyword");
        return nullptr;
    }

    auto type = buildSpecifierType(specs);
    if (!type) {
        error("Expected valid underlying type in typedef");
        return nullptr;
    }

    parsePointerDeclarators(*this, type);

    if (!isAtEnd() && check(TokenType::Punctuation) && peek().lexeme == "(") {
        error("Complex parenthesized declarators in typedef are not supported");
        return nullptr;
    }

    if (isAtEnd() || !check(TokenType::Identifier)) {
        error("Expected typedef name identifier");
        return nullptr;
    }

    Token nameTok = advance();
    std::string aliasName = nameTok.lexeme;
    SourceLocation nameLoc = makeLocation(nameTok);

    bool unusedUnsized = false;
    if (!parseArrayDimensions(*this, type, /*allowUnsized=*/false, unusedUnsized)) {
        return nullptr;
    }

    if (!isAtEnd() && check(TokenType::Operator) && peek().lexeme == "=") {
        error("Typedef declaration '" + aliasName + "' cannot have an initializer");
        return nullptr;
    }

    if (!isAtEnd() && check(TokenType::Punctuation) && peek().lexeme == ",") {
        error("Multiple declarators in a single typedef declaration are not supported");
        return nullptr;
    }

    if (isAtEnd() || !check(TokenType::Punctuation) || peek().lexeme != ";") {
        error("Expected ';' after typedef declaration '" + aliasName + "'");
        return nullptr;
    }
    advance(); // consume ';'

    if (m_nameScopes.empty()) {
        m_nameScopes.emplace_back();
    }
    auto& currentScope = m_nameScopes.back();
    auto existingIt = currentScope.find(aliasName);
    if (existingIt != currentScope.end() && existingIt->second.kind == ParserNameKind::Typedef) {
        if (!existingIt->second.type || !type || !existingIt->second.type->equals(*type)) {
            error("Typedef redefinition with different types ('" + type->toString() +
                  "' vs '" + (existingIt->second.type ? existingIt->second.type->toString() : "<unknown>") + "')");
            return nullptr;
        }
    } else if (existingIt == currentScope.end()) {
        currentScope.emplace(aliasName, ParserNameEntry{ParserNameKind::Typedef, type});
    }

    return std::make_unique<TypedefDecl>(
        std::move(aliasName), std::move(type), nameLoc, specs.loc);
}

void Parser::pushNameScope() {
    m_nameScopes.emplace_back();
}

void Parser::popNameScope() {
    if (m_nameScopes.size() > 1) {
        m_nameScopes.pop_back();
    }
}

void Parser::recordOrdinaryName(const std::string& name) {
    if (name.empty()) {
        return;
    }
    if (m_nameScopes.empty()) {
        m_nameScopes.emplace_back();
    }
    auto& currentScope = m_nameScopes.back();
    if (currentScope.find(name) == currentScope.end()) {
        currentScope.emplace(name, ParserNameEntry{ParserNameKind::Ordinary, nullptr});
    }
}

std::shared_ptr<Type> Parser::lookupTypedef(const std::string& name) const {
    for (auto it = m_nameScopes.rbegin(); it != m_nameScopes.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) {
            if (found->second.kind == ParserNameKind::Typedef) {
                return found->second.type;
            }
            return nullptr; // Shadowed by ordinary variable/function in inner scope
        }
    }
    return nullptr;
}

bool Parser::isTypedefName(const std::string& name) const {
    return lookupTypedef(name) != nullptr;
}

enum class TopLevelTagKind {
    None,
    TypedefDeclaration,
    StructDefinitionOrUnsupported,
    UnionDefinitionOrUnsupported,
    EnumDefinitionOrUnsupported,
    ObjectDeclaration,
    TypedefLedDeclaration,
};

static TopLevelTagKind classifyTopLevelTag(const Parser& parser) {
    std::size_t qOffset = 0;
    while (true) {
        const Token& tok = parser.peekAt(qOffset);
        if (tok.type == TokenType::Keyword && tok.lexeme == "typedef") {
            return TopLevelTagKind::TypedefDeclaration;
        }
        if (isTypeQualifier(tok) || isStorageClassSpecifier(tok)) {
            qOffset++;
            continue;
        }
        break;
    }

    const Token& kw = parser.peekAt(qOffset);
    if (kw.type == TokenType::Identifier && parser.isTypedefName(kw.lexeme)) {
        return TopLevelTagKind::TypedefLedDeclaration;
    }

    if (kw.type != TokenType::Keyword ||
        (kw.lexeme != "struct" && kw.lexeme != "union" && kw.lexeme != "enum")) {
        return TopLevelTagKind::None;
    }

    TopLevelTagKind defKind = TopLevelTagKind::StructDefinitionOrUnsupported;
    if (kw.lexeme == "union") {
        defKind = TopLevelTagKind::UnionDefinitionOrUnsupported;
    } else if (kw.lexeme == "enum") {
        defKind = TopLevelTagKind::EnumDefinitionOrUnsupported;
    }

    // Leading qualifiers/storage class before 'struct'/'union'/'enum' (e.g. 'const enum Color cc;')
    // indicate a variable declaration rather than a pure tag definition.
    if (qOffset > 0) {
        return TopLevelTagKind::ObjectDeclaration;
    }

    // Leading 'struct'/'union'/'enum' with no qualifiers: distinguish definition/forward-decl vs object declaration.
    const Token& afterKw = parser.peekAt(1);
    if (afterKw.type != TokenType::Identifier) {
        return defKind;
    }

    const Token& afterTag = parser.peekAt(2);
    if (afterTag.type == TokenType::Punctuation && (afterTag.lexeme == "{" || afterTag.lexeme == ";")) {
        return defKind;
    }
    if (afterTag.type == TokenType::Eof || (afterTag.type == TokenType::Punctuation && afterTag.lexeme == "(")) {
        return defKind;
    }

    return TopLevelTagKind::ObjectDeclaration;
}

// =============================================================================
// Parser::parseProgram()
// =============================================================================
std::unique_ptr<Program> Parser::parseProgram() {
    auto program = std::make_unique<Program>();
    while (!isAtEnd()) {
        std::unique_ptr<Statement> decl;
        switch (classifyTopLevelTag(*this)) {
            case TopLevelTagKind::TypedefDeclaration:
                decl = parseTypedefDeclaration();
                break;
            case TopLevelTagKind::StructDefinitionOrUnsupported:
                decl = parseStructDeclaration();
                break;
            case TopLevelTagKind::UnionDefinitionOrUnsupported:
                decl = parseUnionDeclaration();
                break;
            case TopLevelTagKind::EnumDefinitionOrUnsupported:
                decl = parseEnumDeclaration();
                break;
            case TopLevelTagKind::ObjectDeclaration:
                decl = parseVarDecl();
                break;
            case TopLevelTagKind::TypedefLedDeclaration:
                decl = parseFunctionDeclaration();
                if (!decl && !hasError()) {
                    decl = parseVarDecl();
                }
                break;
            case TopLevelTagKind::None:
                decl = parseDeclaration();
                break;
        }
        if (!decl) {
            if (!hasError()) {
                error("Unexpected token in translation unit: '" + peek().lexeme + "'");
            }
            return nullptr;
        }
        program->addStatement(std::move(decl));
    }
    return program;
}

