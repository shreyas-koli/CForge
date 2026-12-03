#include "parser/parser.h"
#include "ast/function.h"
#include "ast/struct_decl.h"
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
    return isPrimitiveTypeToken(tok) || (tok.type == TokenType::Keyword && tok.lexeme == "struct");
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
    return ::isDeclarationSpecifier(tok);
}

struct DeclSpecifiers {
    StorageClass storageClass{StorageClass::None};
    std::string storageClassToken;
    bool isConst{false};
    bool isVolatile{false};
    TypeKind typeKind{TypeKind::Unknown};
    std::shared_ptr<StructType> structType;
    SourceLocation loc;
    bool hasLoc{false};
    bool hasType{false};
    Token lastSpecifierTok;
};

static std::shared_ptr<Type> buildSpecifierType(const DeclSpecifiers& specs) {
    if (specs.structType) {
        std::shared_ptr<Type> result = specs.structType;
        if (specs.isConst) {
            result = result->withConst(true);
        }
        if (specs.isVolatile && result) {
            result = result->withVolatile(true);
        }
        return result;
    }
    return getPrimitiveType(specs.typeKind, specs.isConst, specs.isVolatile);
}

static bool parseDeclarationSpecifiers(Parser& parser, DeclSpecifiers& specs,
                                       bool allowStorageClass = true,
                                       bool allowRegisterOnly = false,
                                       bool allowStructSpecifier = false) {
    while (!parser.isAtEnd()) {
        const Token& tok = parser.peek();
        if (tok.type != TokenType::Keyword) {
            break;
        }

        // 1. Storage-class specifiers (Day 42)
        if (tok.lexeme == "static" || tok.lexeme == "extern" || tok.lexeme == "register") {
            if (!allowStorageClass) {
                parser.error("Storage class specifier not allowed here");
                return false;
            }
            if (allowRegisterOnly && tok.lexeme != "register") {
                parser.error("Parameter cannot have '" + tok.lexeme + "' storage class");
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

        // 3. Struct type specifier (Day 65)
        if (tok.lexeme == "struct") {
            if (!allowStructSpecifier) {
                break;
            }
            if (specs.hasType) {
                parser.error("Cannot combine with previous type specifier '" + typeKindToString(specs.typeKind) + "'");
                return false;
            }
            Token structTok = parser.advance();
            if (!specs.hasLoc) {
                specs.loc = parser.makeLocation(structTok);
                specs.hasLoc = true;
            }
            if (parser.isAtEnd() || !parser.check(TokenType::Identifier)) {
                parser.error("Expected struct tag identifier after 'struct'");
                return false;
            }
            Token tagTok = parser.advance();
            auto resolvedStruct = parser.lookupStructTag(tagTok.lexeme);
            if (!resolvedStruct) {
                parser.error("Undefined struct 'struct " + tagTok.lexeme + "'");
                return false;
            }
            specs.hasType = true;
            specs.typeKind = TypeKind::Struct;
            specs.structType = std::move(resolvedStruct);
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
        if (type && type->isStruct()) {
            const auto* st = static_cast<const StructType*>(type.get());
            if (!st->hasComputedLayout()) {
                parser.error("Cannot declare array of struct type '" + type->toString() + "' without computed layout");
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
    while (isDeclarationSpecifier(peekAt(offset))) {
        offset++;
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
    if (!parseDeclarationSpecifiers(*this, specs, /*allowStorageClass=*/true, /*allowRegisterOnly=*/false)) {
        return nullptr;
    }

    if (specs.storageClass == StorageClass::Register) {
        error("Function declaration cannot have 'register' storage class");
        return nullptr;
    }

    Token nameTok = advance();
    std::string name = nameTok.lexeme;

    auto returnTypeObj = getPrimitiveType(specs.typeKind, specs.isConst, specs.isVolatile);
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
            if (!parseDeclarationSpecifiers(*this, paramSpecs, /*allowStorageClass=*/true, /*allowRegisterOnly=*/true)) {
                return nullptr;
            }

            if (paramSpecs.typeKind == TypeKind::Void) {
                error("Parameter cannot have 'void' type");
                return nullptr;
            }

            auto typeObj = getPrimitiveType(paramSpecs.typeKind, paramSpecs.isConst, paramSpecs.isVolatile);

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
                                    /*allowStructSpecifier=*/true)) {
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

    return std::make_unique<VarDecl>(std::move(type), std::move(name), std::move(initializer), specs.loc, specs.storageClass);
}

std::unique_ptr<VarDecl> Parser::parseVariableDeclaration() {
    return parseVarDecl();
}

// =============================================================================
// Parser::parseStructDeclaration() — Day 64 Struct Definitions
// =============================================================================
//
// Grammar:
//   struct-declaration:
//       'struct' identifier '{' struct-member-declaration+ '}' ';'
//
//   struct-member-declaration:
//       type-qualifier* primitive-type-specifier type-qualifier*
//           pointer-declarators? identifier array-dimensions? ';'
//
std::unique_ptr<StructDecl> Parser::parseStructDeclaration() {
    if (isAtEnd() || !check(TokenType::Keyword) || peek().lexeme != "struct") {
        if (!hasError()) {
            error("Expected 'struct' keyword");
        }
        return nullptr;
    }

    Token structTok = advance(); // consume 'struct'
    SourceLocation structLoc = makeLocation(structTok);

    if (isAtEnd()) {
        error("Expected struct tag name after 'struct'");
        return nullptr;
    }

    if (check(TokenType::Punctuation) && peek().lexeme == "{") {
        error("Anonymous struct declarations are not supported (expected struct tag name)");
        return nullptr;
    }

    if (!check(TokenType::Identifier)) {
        error("Expected struct tag identifier after 'struct'");
        return nullptr;
    }

    Token tagTok = advance();
    std::string tag = tagTok.lexeme;

    if (isAtEnd()) {
        error("Expected '{' after 'struct " + tag + "'");
        return nullptr;
    }

    if (check(TokenType::Punctuation) && peek().lexeme == ";") {
        error("Struct forward declarations are not supported (expected '{')");
        return nullptr;
    }

    if (!check(TokenType::Punctuation) || peek().lexeme != "{") {
        error("Expected '{' after 'struct " + tag + "'");
        return nullptr;
    }
    advance(); // consume '{'

    if (m_structTags.find(tag) != m_structTags.end()) {
        error("Redefinition of 'struct " + tag + "'");
        return nullptr;
    }

    if (isAtEnd()) {
        error("Expected '}' to close struct '" + tag + "'");
        return nullptr;
    }

    if (check(TokenType::Punctuation) && peek().lexeme == "}") {
        error("Empty struct definitions are not supported in struct '" + tag + "'");
        return nullptr;
    }

    std::vector<StructMember> members;
    std::vector<SourceLocation> memberLocs;
    std::unordered_set<std::string> seenMemberNames;

    while (!isAtEnd() && !(check(TokenType::Punctuation) && peek().lexeme == "}")) {
        DeclSpecifiers memSpecs;
        if (!parseDeclarationSpecifiers(*this, memSpecs, /*allowStorageClass=*/false, /*allowRegisterOnly=*/false)) {
            return nullptr;
        }

        auto memType = getPrimitiveType(memSpecs.typeKind, memSpecs.isConst, memSpecs.isVolatile);
        parsePointerDeclarators(*this, memType);

        // Reject direct 'void' object members (while allowing 'void *' pointers)
        if (memType && memType->isVoid()) {
            error("Struct member cannot have 'void' type");
            return nullptr;
        }

        if (isAtEnd() || !check(TokenType::Identifier)) {
            error("Expected member identifier in struct '" + tag + "'");
            return nullptr;
        }

        Token memNameTok = advance();
        std::string memName = memNameTok.lexeme;

        if (!seenMemberNames.insert(memName).second) {
            error("Duplicate member '" + memName + "' in struct '" + tag + "'");
            return nullptr;
        }

        bool unusedUnsized = false;
        if (!parseArrayDimensions(*this, memType, /*allowUnsized=*/false, unusedUnsized)) {
            return nullptr;
        }

        if (isAtEnd()) {
            error("Expected ';' after struct member '" + memName + "'");
            return nullptr;
        }

        if (check(TokenType::Operator) && peek().lexeme == "=") {
            error("Struct member '" + memName + "' cannot have an initializer");
            return nullptr;
        }

        if (check(TokenType::Punctuation) && peek().lexeme == ":") {
            error("Bit-field syntax is not supported in struct member '" + memName + "'");
            return nullptr;
        }

        if (check(TokenType::Punctuation) && peek().lexeme == ",") {
            error("Multiple declarators in a single struct member declaration are not supported");
            return nullptr;
        }

        if (!check(TokenType::Punctuation) || peek().lexeme != ";") {
            error("Expected ';' after struct member '" + memName + "'");
            return nullptr;
        }
        advance(); // consume ';'

        members.push_back(StructMember{std::move(memName), std::move(memType)});
        memberLocs.push_back(memSpecs.loc);
    }

    if (isAtEnd() || !check(TokenType::Punctuation) || peek().lexeme != "}") {
        error("Expected '}' to close struct '" + tag + "'");
        return nullptr;
    }
    advance(); // consume '}'

    if (isAtEnd()) {
        error("Expected ';' after struct '" + tag + "' definition");
        return nullptr;
    }

    if (check(TokenType::Identifier)) {
        error("Struct variable declarators after '}' are not supported (expected ';')");
        return nullptr;
    }

    if (!check(TokenType::Punctuation) || peek().lexeme != ";") {
        error("Expected ';' after struct '" + tag + "' definition");
        return nullptr;
    }
    advance(); // consume ';'

    auto structType = Type::getStruct(tag, std::move(members));
    if (!structType) {
        error("Invalid struct '" + tag + "' definition");
        return nullptr;
    }

    m_structTags.emplace(tag, structType);
    return std::make_unique<StructDecl>(std::move(structType), std::move(memberLocs), structLoc);
}

std::shared_ptr<StructType> Parser::lookupStructTag(const std::string& tag) const {
    auto it = m_structTags.find(tag);
    return it != m_structTags.end() ? it->second : nullptr;
}

bool Parser::hasStructTag(const std::string& tag) const {
    return m_structTags.find(tag) != m_structTags.end();
}

enum class TopLevelStructKind {
    None,
    DefinitionOrUnsupported,
    ObjectDeclaration,
};

static TopLevelStructKind classifyTopLevelStruct(const Parser& parser) {
    std::size_t qOffset = 0;
    while (isTypeQualifier(parser.peekAt(qOffset)) || isStorageClassSpecifier(parser.peekAt(qOffset))) {
        qOffset++;
    }

    const Token& kw = parser.peekAt(qOffset);
    if (kw.type != TokenType::Keyword || kw.lexeme != "struct") {
        return TopLevelStructKind::None;
    }

    // Leading qualifiers/storage class before 'struct' (e.g. 'const struct Student cs;')
    // indicate a variable declaration rather than a pure struct definition.
    if (qOffset > 0) {
        return TopLevelStructKind::ObjectDeclaration;
    }

    // Leading 'struct' with no qualifiers: distinguish definition/forward-decl vs object declaration.
    const Token& afterStruct = parser.peekAt(1);
    if (afterStruct.type != TokenType::Identifier) {
        return TopLevelStructKind::DefinitionOrUnsupported;
    }

    const Token& afterTag = parser.peekAt(2);
    if (afterTag.type == TokenType::Punctuation && (afterTag.lexeme == "{" || afterTag.lexeme == ";")) {
        return TopLevelStructKind::DefinitionOrUnsupported;
    }
    if (afterTag.type == TokenType::Eof || (afterTag.type == TokenType::Punctuation && afterTag.lexeme == "(")) {
        return TopLevelStructKind::DefinitionOrUnsupported;
    }

    return TopLevelStructKind::ObjectDeclaration;
}

// =============================================================================
// Parser::parseProgram()
// =============================================================================
std::unique_ptr<Program> Parser::parseProgram() {
    auto program = std::make_unique<Program>();
    while (!isAtEnd()) {
        std::unique_ptr<Statement> decl;
        switch (classifyTopLevelStruct(*this)) {
            case TopLevelStructKind::DefinitionOrUnsupported:
                decl = parseStructDeclaration();
                break;
            case TopLevelStructKind::ObjectDeclaration:
                decl = parseVarDecl();
                break;
            case TopLevelStructKind::None:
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

