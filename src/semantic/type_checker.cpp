#include "semantic/type_checker.h"
#include "ast/call_expr.h"

// =============================================================================
// TypeChecker Implementation (Day 49)
// =============================================================================

TypeChecker::TypeChecker()
    : m_ownedTable(std::make_unique<SymbolTable>())
    , m_table(*m_ownedTable)
{}

TypeChecker::TypeChecker(SymbolTable& table)
    : m_ownedTable(nullptr)
    , m_table(table)
{}

void TypeChecker::clear() {
    m_diagnostics.clear();
    m_table.clear();
}

void TypeChecker::reportError(const std::string& message, SourceLocation loc, const std::string& id) {
    m_diagnostics.emplace_back(
        id,
        message,
        loc,
        SourceLocation{},
        false,
        DiagnosticSeverity::Error
    );
}

void TypeChecker::reportWarning(const std::string& message, SourceLocation loc, const std::string& id) {
    m_diagnostics.emplace_back(
        id,
        message,
        loc,
        SourceLocation{},
        false,
        DiagnosticSeverity::Warning
    );
}

// -----------------------------------------------------------------------------
// Common Type Computation (C17 §6.3.1.8 Usual Arithmetic Conversions)
// -----------------------------------------------------------------------------

std::shared_ptr<Type> TypeChecker::commonType(const Type& t1, const Type& t2) {
    if (!t1.isArithmetic() || !t2.isArithmetic()) {
        return nullptr;
    }
    if (t1.isDouble() || t2.isDouble()) {
        return Type::getDouble();
    }
    if (t1.isFloat() || t2.isFloat()) {
        return Type::getFloat();
    }
    // Both are integer types (char or int); integer promotion promotes char to int
    return Type::getInt();
}

std::shared_ptr<Type> TypeChecker::commonType(const std::shared_ptr<Type>& t1,
                                              const std::shared_ptr<Type>& t2) {
    if (!t1 || !t2) {
        return nullptr;
    }
    return commonType(*t1, *t2);
}

static bool isValidPointeeType(const Type* type) {
    while (type) {
        if (type->isUnknown()) {
            return false;
        }
        if (type->isArray()) {
            const auto* arr = dynamic_cast<const ArrayType*>(type);
            if (!arr || !arr->hasValidSize()) {
                return false;
            }
            // hasValidSize() recursively validates all contiguous nested ArrayType
            // dimensions; advance directly to the non-array element type so deeper
            // pointer levels (e.g. arrays of pointers) are still checked without
            // redundant O(D^2) size recalculation.
            type = arr->elementType();
            while (type && type->isArray()) {
                const auto* innerArr = dynamic_cast<const ArrayType*>(type);
                if (!innerArr) {
                    return false;
                }
                type = innerArr->elementType();
            }
            continue;
        }
        if (type->isPointer()) {
            const auto* ptr = dynamic_cast<const PointerType*>(type);
            if (!ptr || !ptr->pointeeType()) {
                return false;
            }
            type = ptr->pointeeType();
            continue;
        }
        if (type->isStruct()) {
            const auto* st = dynamic_cast<const StructType*>(type);
            return st && !st->tag().empty() && !st->members().empty();
        }
        if (type->isUnion()) {
            const auto* ut = dynamic_cast<const UnionType*>(type);
            return ut && !ut->tag().empty() && !ut->members().empty();
        }
        return true;
    }
    return false;
}

static std::shared_ptr<Type> stripTopLevelQualifiers(const Type& type) {
    auto withoutConst = type.withConst(false);
    if (!withoutConst) {
        return nullptr;
    }
    return withoutConst->withVolatile(false);
}

static bool areNormalizedPointeesCompatible(const Type& srcNorm, const Type& dstNorm) {
    if (srcNorm.equals(dstNorm)) {
        return true;
    }
    // C17 §6.7.2.2p4: within CForge's int-compatible enum model, an enumerated type
    // is compatible with 'int' (though distinct enum tags remain mutually incompatible).
    if ((srcNorm.isEnum() && dstNorm.isInt()) || (srcNorm.isInt() && dstNorm.isEnum())) {
        return true;
    }
    return false;
}

static bool isPointerAssignable(const PointerType& source, const PointerType& destination) {
    const Type* srcPointee = source.pointeeType();
    const Type* dstPointee = destination.pointeeType();
    if (!isValidPointeeType(srcPointee) || !isValidPointeeType(dstPointee)) {
        return false;
    }

    // Immediate pointee must not discard const or volatile qualifiers
    // (e.g., const int* -> int* is invalid, while int* -> const int* is valid).
    if (srcPointee->isConst() && !dstPointee->isConst()) {
        return false;
    }
    if (srcPointee->isVolatile() && !dstPointee->isVolatile()) {
        return false;
    }

    // Object pointer <-> void* compatibility (C17 §6.5.16.1)
    if (srcPointee->isVoid() || dstPointee->isVoid()) {
        return true;
    }

    // Deeper pointer levels require exact qualifier equality (e.g. int** -> const int**
    // is invalid), while the immediate pointee may gain const/volatile qualifiers.
    if (srcPointee->isConst() != dstPointee->isConst() ||
        srcPointee->isVolatile() != dstPointee->isVolatile()) {
        auto normalizedSrc = stripTopLevelQualifiers(*srcPointee);
        auto normalizedDst = stripTopLevelQualifiers(*dstPointee);
        return normalizedSrc && normalizedDst && areNormalizedPointeesCompatible(*normalizedSrc, *normalizedDst);
    }

    return areNormalizedPointeesCompatible(*srcPointee, *dstPointee);
}

bool TypeChecker::isLvalueExpr(const Expression* expr) const {
    if (const auto* id = dynamic_cast<const IdentifierExpression*>(expr)) {
        const Symbol* sym = m_table.lookup(id->name());
        if (sym && (sym->isEnumConstant() || sym->isTypedef())) {
            return false;
        }
        return true;
    }
    if (dynamic_cast<const IndexExpr*>(expr) != nullptr) {
        return true;
    }
    if (const auto* un = dynamic_cast<const UnaryExpr*>(expr)) {
        return un->op() == "*";
    }
    if (const auto* ma = dynamic_cast<const MemberAccessExpr*>(expr)) {
        return ma->base() && isLvalueExpr(ma->base());
    }
    return false;
}

static std::shared_ptr<Type> decayArrayType(const std::shared_ptr<Type>& type) {
    if (!type || !type->isArray()) {
        return type;
    }
    const auto* arr = dynamic_cast<const ArrayType*>(type.get());
    if (!arr || !arr->elementTypeShared() || !isValidPointeeType(arr)) {
        return nullptr;
    }
    return Type::getPointer(arr->elementTypeShared());
}

static std::shared_ptr<Type> unqualifiedResultType(const std::shared_ptr<Type>& type) {
    if (!type) {
        return nullptr;
    }
    if (type->isPrimitive()) {
        return Type::getPrimitive(type->kind());
    }
    if (type->isEnum()) {
        return stripTopLevelQualifiers(*type);
    }
    if (type->isPointer() && (type->isConst() || type->isVolatile())) {
        const auto* ptr = dynamic_cast<const PointerType*>(type.get());
        return ptr ? Type::getPointer(ptr->pointeeTypeShared()) : nullptr;
    }
    return type;
}

bool TypeChecker::isAssignable(const Type& source, const Type& destination) {
    if (destination.isPointer()) {
        const auto* dstPtr = dynamic_cast<const PointerType*>(&destination);
        if (!dstPtr) {
            return false;
        }
        if (source.isPointer()) {
            const auto* srcPtr = dynamic_cast<const PointerType*>(&source);
            return srcPtr && isPointerAssignable(*srcPtr, *dstPtr);
        }
        // Expression-level array-to-pointer decay in assignment/initialization contexts
        if (source.isArray()) {
            const auto* srcArr = dynamic_cast<const ArrayType*>(&source);
            if (!srcArr || !srcArr->hasValidSize() || !srcArr->elementTypeShared()) {
                return false;
            }
            PointerType decayedSrc(srcArr->elementTypeShared());
            return isPointerAssignable(decayedSrc, *dstPtr);
        }
        return false;
    }
    return isImplicitlyConvertible(source, destination);
}

bool TypeChecker::isAssignable(const std::shared_ptr<Type>& source,
                               const std::shared_ptr<Type>& destination) {
    if (!source || !destination) {
        return false;
    }
    return isAssignable(*source, *destination);
}

bool TypeChecker::isStrictlyImplicitConversion(const Type& source, const Type& destination) {
    return isStrictlyImplicit(source, destination);
}

bool TypeChecker::isStrictlyImplicitConversion(const std::shared_ptr<Type>& source,
                                               const std::shared_ptr<Type>& destination) {
    if (!source || !destination) {
        return false;
    }
    return isStrictlyImplicit(*source, *destination);
}

// -----------------------------------------------------------------------------
// Expression Type Inference
// -----------------------------------------------------------------------------

std::shared_ptr<Type> TypeChecker::inferType(const Expression& expr) {
    if (const auto* lit = dynamic_cast<const LiteralExpression*>(&expr)) {
        return inferLiteral(*lit);
    }
    if (const auto* id = dynamic_cast<const IdentifierExpression*>(&expr)) {
        return inferIdentifier(*id);
    }
    if (const auto* bin = dynamic_cast<const BinaryExpr*>(&expr)) {
        return inferBinary(*bin);
    }
    if (const auto* unary = dynamic_cast<const UnaryExpr*>(&expr)) {
        return inferUnary(*unary);
    }
    if (const auto* idx = dynamic_cast<const IndexExpr*>(&expr)) {
        return inferIndex(*idx);
    }
    if (const auto* ma = dynamic_cast<const MemberAccessExpr*>(&expr)) {
        return inferMemberAccess(*ma);
    }
    if (const auto* assign = dynamic_cast<const AssignExpr*>(&expr)) {
        return inferAssign(*assign);
    }
    if (const auto* cond = dynamic_cast<const ConditionalExpr*>(&expr)) {
        return inferConditional(*cond);
    }
    if (const auto* call = dynamic_cast<const CallExpr*>(&expr)) {
        return inferCall(*call);
    }
    return nullptr;
}

std::shared_ptr<Type> TypeChecker::inferType(const ASTNode& node) {
    if (const auto* expr = dynamic_cast<const Expression*>(&node)) {
        return inferType(*expr);
    }
    return nullptr;
}

std::shared_ptr<Type> TypeChecker::inferLiteral(const LiteralExpression& lit) {
    switch (lit.kind()) {
        case LiteralKind::Integer:
            return Type::getInt();

        case LiteralKind::Char:
            return Type::getChar();

        case LiteralKind::Float: {
            const std::string& val = lit.value();
            if (!val.empty()) {
                char suffix = val.back();
                if (suffix == 'f' || suffix == 'F') {
                    return Type::getFloat();
                }
                if (suffix == 'l' || suffix == 'L') {
                    reportError("unsupported literal suffix '" + std::string(1, suffix) + "' ('long double' is not supported)", lit.location());
                    return nullptr;
                }
            }
            return Type::getDouble();
        }

        case LiteralKind::String:
            // Character-array string initialization is handled in checkVarDecl/checkVariableDeclaration.
            // General string-literal expressions remain outside the current CForge subset.
            reportError("general string-literal expressions are not supported by the current CForge subset",
                        lit.location());
            return nullptr;

        default:
            return nullptr;
    }
}

std::shared_ptr<Type> TypeChecker::inferIdentifier(const IdentifierExpression& id) {
    const Symbol* sym = m_table.lookup(id.name());
    if (!sym) {
        // Do not report type error for undeclared identifier to avoid cascading diagnostics
        return nullptr;
    }
    if (sym->isTypedef()) {
        reportError("unexpected type name '" + id.name() + "' in expression",
                    id.location(), id.name());
        return nullptr;
    }
    return sym->getType();
}

std::shared_ptr<Type> TypeChecker::inferBinary(const BinaryExpr& bin) {
    if (!bin.left() || !bin.right()) {
        return nullptr;
    }

    auto leftType = inferType(*bin.left());
    auto rightType = inferType(*bin.right());
    if (!leftType || !rightType) {
        return nullptr;
    }

    const std::string& op = bin.op();

    // 1. Modulo operator (%) requires integer operands
    if (op == "%") {
        if (!leftType->isInteger() || !rightType->isInteger()) {
            reportError("invalid operands to binary operator '%' (have '" +
                        leftType->toString() + "' and '" + rightType->toString() + "')",
                        bin.location());
            return nullptr;
        }
        return Type::getInt();
    }

    // 2. Bitwise operators (&, |, ^, <<, >>) require integer operands
    if (op == "&" || op == "|" || op == "^" || op == "<<" || op == ">>") {
        if (!leftType->isInteger() || !rightType->isInteger()) {
            reportError("invalid operands to binary operator '" + op + "' (have '" +
                        leftType->toString() + "' and '" + rightType->toString() + "')",
                        bin.location());
            return nullptr;
        }
        return Type::getInt();
    }

    // 3. Relational comparisons (<, <=, >, >=) require arithmetic operands and yield int
    if (op == "<" || op == "<=" || op == ">" || op == ">=") {
        if (!leftType->isArithmetic() || !rightType->isArithmetic()) {
            reportError("invalid operands to comparison operator '" + op + "' (have '" +
                        leftType->toString() + "' and '" + rightType->toString() + "')",
                        bin.location());
            return nullptr;
        }
        return Type::getInt();
    }

    // 4. Equality operators (==, !=) require compatible arithmetic operands and yield int
    if (op == "==" || op == "!=") {
        if (!leftType->isArithmetic() || !rightType->isArithmetic()) {
            reportError("comparison between incompatible types ('" +
                        leftType->toString() + "' and '" + rightType->toString() + "')",
                        bin.location());
            return nullptr;
        }
        return Type::getInt();
    }

    // 5. Logical operators (&&, ||) require scalar operands and yield int
    if (op == "&&" || op == "||") {
        if (!leftType->isArithmetic() || !rightType->isArithmetic()) {
            reportError("invalid operands to logical operator '" + op + "' (have '" +
                        leftType->toString() + "' and '" + rightType->toString() + "')",
                        bin.location());
            return nullptr;
        }
        return Type::getInt();
    }

    // 6. Arithmetic operators (+, -, *, /)
    if (op == "+" || op == "-") {
        auto effLeft = leftType->isArray() ? decayArrayType(leftType) : leftType;
        auto effRight = rightType->isArray() ? decayArrayType(rightType) : rightType;
        if (!effLeft || !effRight) {
            return nullptr;
        }
        if (effLeft->isPointer() || effRight->isPointer()) {
            std::shared_ptr<Type> ptrOperand;
            if (op == "+" && effLeft->isPointer() && effRight->isInteger()) {
                ptrOperand = effLeft;
            } else if (op == "+" && effLeft->isInteger() && effRight->isPointer()) {
                ptrOperand = effRight;
            } else if (op == "-" && effLeft->isPointer() && effRight->isInteger()) {
                ptrOperand = effLeft;
            } else {
                reportError("invalid operands to binary operator '" + op + "' (have '" +
                            leftType->toString() + "' and '" + rightType->toString() + "')",
                            bin.location());
                return nullptr;
            }

            const auto* ptrType = dynamic_cast<const PointerType*>(ptrOperand.get());
            if (!ptrType || !ptrType->pointeeType() || ptrType->pointeeType()->isUnknown()) {
                reportError("invalid pointer operand '" + ptrOperand->toString() +
                            "' to binary operator '" + op + "'",
                            bin.location());
                return nullptr;
            }
            if (ptrType->pointeeType()->isVoid()) {
                reportError("cannot perform pointer arithmetic on pointer to void ('" +
                            ptrOperand->toString() + "')",
                            bin.location());
                return nullptr;
            }
            return unqualifiedResultType(ptrOperand);
        }
    }

    if (op == "+" || op == "-" || op == "*" || op == "/") {
        auto common = commonType(*leftType, *rightType);
        if (!common) {
            reportError("invalid operands to binary operator '" + op + "' (have '" +
                        leftType->toString() + "' and '" + rightType->toString() + "')",
                        bin.location());
            return nullptr;
        }
        return common;
    }

    reportError("unsupported binary operator '" + op + "'", bin.location());
    return nullptr;
}

std::shared_ptr<Type> TypeChecker::inferUnary(const UnaryExpr& unary) {
    if (!unary.operand()) {
        return nullptr;
    }

    auto operandType = inferType(*unary.operand());
    if (!operandType) {
        return nullptr;
    }

    const std::string& op = unary.op();

    // 1. Unary plus and minus (+, -)
    if (op == "+" || op == "-") {
        if (!operandType->isArithmetic()) {
            reportError("invalid argument type '" + operandType->toString() +
                        "' to unary operator '" + op + "'", unary.location());
            return nullptr;
        }
        if (operandType->isDouble()) return Type::getDouble();
        if (operandType->isFloat()) return Type::getFloat();
        // Char undergoes integer promotion to int
        return Type::getInt();
    }

    // 2. Bitwise NOT (~) requires integer operand
    if (op == "~") {
        if (!operandType->isInteger()) {
            reportError("invalid argument type '" + operandType->toString() +
                        "' to unary operator '~'", unary.location());
            return nullptr;
        }
        return Type::getInt();
    }

    // 3. Logical NOT (!) yields int
    if (op == "!") {
        if (!operandType->isArithmetic()) {
            reportError("invalid argument type '" + operandType->toString() +
                        "' to unary operator '!'", unary.location());
            return nullptr;
        }
        return Type::getInt();
    }

    // 4. Prefix/postfix increment and decrement (++, --)
    if (op == "++" || op == "--") {
        if (!operandType->isArithmetic()) {
            reportError("invalid argument type '" + operandType->toString() +
                        "' to unary operator '" + op + "'", unary.location());
            return nullptr;
        }
        if (operandType->isConst()) {
            reportError("cannot modify constant value of type '" + operandType->toString() + "'",
                        unary.location());
            return nullptr;
        }
        if (!isLvalueExpr(unary.operand()) ||
            !dynamic_cast<const IdentifierExpression*>(unary.operand())) {
            reportError("expression is not assignable", unary.location());
            return nullptr;
        }
        return operandType->isPrimitive()
            ? Type::getPrimitive(operandType->kind())
            : unqualifiedResultType(operandType);
    }

    // 5. Address-of operator (&) — Day 58 & Day 63
    if (op == "&") {
        if (!isLvalueExpr(unary.operand())) {
            reportError("lvalue required as unary '&' operand", unary.location());
            return nullptr;
        }
        return Type::getPointer(operandType);
    }

    // 6. Dereference operator (*) — Day 59
    if (op == "*") {
        if (!operandType->isPointer()) {
            reportError("indirection requires pointer operand ('" +
                        operandType->toString() + "' invalid)",
                        unary.location());
            return nullptr;
        }
        const auto* ptrType = dynamic_cast<const PointerType*>(operandType.get());
        if (!ptrType || !ptrType->pointeeTypeShared()) {
            reportError("cannot dereference incomplete pointer type '" +
                        operandType->toString() + "'",
                        unary.location());
            return nullptr;
        }
        if (ptrType->pointeeType()->isVoid()) {
            reportError("cannot dereference pointer to void ('" +
                        operandType->toString() + "')",
                        unary.location());
            return nullptr;
        }
        return ptrType->pointeeTypeShared();
    }

    reportError("unsupported unary operator '" + op + "'", unary.location());
    return nullptr;
}

std::shared_ptr<Type> TypeChecker::inferIndex(const IndexExpr& idx) {
    if (!idx.base() || !idx.index()) {
        return nullptr;
    }

    auto baseType = inferType(*idx.base());
    auto indexType = inferType(*idx.index());
    if (!baseType || !indexType) {
        return nullptr;
    }

    // Standard C subscripting: E1[E2] is equivalent to *((E1) + (E2)),
    // requiring one pointer (or decayed array) operand and one integer operand.
    std::shared_ptr<Type> ptrOperand;
    std::shared_ptr<Type> intOperand;

    if (baseType->isArray() || baseType->isPointer()) {
        ptrOperand = baseType->isArray() ? decayArrayType(baseType) : baseType;
        intOperand = indexType;
    } else if (indexType->isArray() || indexType->isPointer()) {
        ptrOperand = indexType->isArray() ? decayArrayType(indexType) : indexType;
        intOperand = baseType;
    } else {
        reportError("subscripted value is neither array nor pointer (have '" +
                    baseType->toString() + "')",
                    idx.location());
        return nullptr;
    }

    if (!intOperand->isInteger()) {
        reportError("array subscript is not an integer (have '" +
                    intOperand->toString() + "')",
                    idx.location());
        return nullptr;
    }

    const auto* ptrType = dynamic_cast<const PointerType*>(ptrOperand.get());
    if (!ptrType || !ptrType->pointeeTypeShared() || ptrType->pointeeType()->isUnknown()) {
        reportError("invalid pointer operand '" + baseType->toString() + "' in subscript",
                    idx.location());
        return nullptr;
    }

    if (ptrType->pointeeType()->isVoid()) {
        reportError("cannot subscript pointer to void ('" +
                    ptrType->toString() + "')",
                    idx.location());
        return nullptr;
    }

    return ptrType->pointeeTypeShared();
}

std::shared_ptr<Type> TypeChecker::inferMemberAccess(const MemberAccessExpr& expr) {
    if (!expr.base()) {
        return nullptr;
    }

    auto baseType = inferType(*expr.base());
    if (!baseType) {
        // Preserve diagnostics already emitted for invalid base subexpressions, or avoid
        // cascading diagnostics when the base is an undeclared identifier.
        return nullptr;
    }

    SourceLocation diagLoc = expr.memberLocation().hasLocation()
        ? expr.memberLocation()
        : expr.location();

    if (!baseType->isStruct() && !baseType->isUnion()) {
        reportError("member reference base type '" + baseType->toString() + "' is not a structure or union",
                    diagLoc);
        return nullptr;
    }

    std::string aggLabel;
    std::shared_ptr<Type> memberType;
    bool foundMember = false;

    if (baseType->isStruct()) {
        const auto* structType = dynamic_cast<const StructType*>(baseType.get());
        if (!structType) {
            reportError("malformed struct type representation", expr.location());
            return nullptr;
        }
        aggLabel = structType->tag().empty()
            ? structType->toString()
            : ("struct " + structType->tag());
        if (const StructMember* m = structType->findMember(expr.memberName())) {
            foundMember = true;
            memberType = m->type;
        }
    } else {
        const auto* unionType = dynamic_cast<const UnionType*>(baseType.get());
        if (!unionType) {
            reportError("malformed union type representation", expr.location());
            return nullptr;
        }
        aggLabel = unionType->tag().empty()
            ? unionType->toString()
            : ("union " + unionType->tag());
        if (const UnionMember* m = unionType->findMember(expr.memberName())) {
            foundMember = true;
            memberType = m->type;
        }
    }

    if (!foundMember) {
        reportError("'" + aggLabel + "' has no member named '" + expr.memberName() + "'",
                    diagLoc, expr.memberName());
        return nullptr;
    }

    if (!memberType || memberType->isUnknown()) {
        reportError("member '" + expr.memberName() + "' in '" + aggLabel + "' has invalid type",
                    diagLoc, expr.memberName());
        return nullptr;
    }

    if (memberType->isArray()) {
        const auto* arrType = dynamic_cast<const ArrayType*>(memberType.get());
        if (!arrType || !arrType->hasValidSize()) {
            reportError("member '" + expr.memberName() + "' in '" + aggLabel + "' has invalid array type",
                        diagLoc, expr.memberName());
            return nullptr;
        }
    }

    std::shared_ptr<Type> result = std::move(memberType);
    if (baseType->isConst() && !result->isConst()) {
        auto qualified = result->withConst(true);
        if (!qualified) {
            reportError("failed to apply 'const' qualifier to member '" + expr.memberName() + "'",
                        diagLoc, expr.memberName());
            return nullptr;
        }
        result = std::move(qualified);
    }
    if (baseType->isVolatile() && !result->isVolatile()) {
        auto qualified = result->withVolatile(true);
        if (!qualified) {
            reportError("failed to apply 'volatile' qualifier to member '" + expr.memberName() + "'",
                        diagLoc, expr.memberName());
            return nullptr;
        }
        result = std::move(qualified);
    }

    return result;
}

std::shared_ptr<Type> TypeChecker::inferAssign(const AssignExpr& assign) {
    if (!assign.left() || !assign.right()) {
        return nullptr;
    }

    // Left operand must be an lvalue (variable, subscript, or dereferenced pointer)
    if (!isLvalueExpr(assign.left())) {
        reportError("expression is not assignable", assign.location());
        return nullptr;
    }

    const auto* idLeft = dynamic_cast<const IdentifierExpression*>(assign.left());
    std::string targetName = idLeft ? idLeft->name() : "";

    auto leftType = inferType(*assign.left());
    auto rightType = inferType(*assign.right());
    if (!leftType || !rightType) {
        return nullptr;
    }

    // Arrays are non-modifiable lvalues in C
    if (leftType->isArray()) {
        reportError("assignment to expression with array type '" +
                    leftType->toString() + "'", assign.location(), targetName);
        return nullptr;
    }

    // Cannot assign to const-qualified lvalue
    if (leftType->isConst()) {
        reportError("cannot assign to variable with const-qualified type '" +
                    leftType->toString() + "'", assign.location(), targetName);
        return nullptr;
    }

    const std::string& op = assign.op();

    // Direct assignment: '='
    if (op == "=") {
        if (!isAssignable(*rightType, *leftType)) {
            reportError("incompatible types in assignment (cannot convert '" +
                        rightType->toString() + "' to '" + leftType->toString() + "')",
                        assign.location(), targetName);
            return nullptr;
        }
        return unqualifiedResultType(leftType);
    }

    // Compound assignments: '+=', '-=', '*=', '/='
    if (op == "+=" || op == "-=" || op == "*=" || op == "/=") {
        if (!leftType->isArithmetic() || !rightType->isArithmetic()) {
            reportError("invalid operands to compound assignment '" + op + "' ('" +
                        leftType->toString() + "' and '" + rightType->toString() + "')",
                        assign.location(), targetName);
            return nullptr;
        }
        auto resultType = commonType(*leftType, *rightType);
        if (!resultType || !isAssignable(*resultType, *leftType)) {
            reportError("incompatible types in compound assignment '" + op + "' ('" +
                        rightType->toString() + "' to '" + leftType->toString() + "')",
                        assign.location(), targetName);
            return nullptr;
        }
        return unqualifiedResultType(leftType);
    }

    reportError("unsupported assignment operator '" + op + "'", assign.location());
    return nullptr;
}

std::shared_ptr<Type> TypeChecker::inferConditional(const ConditionalExpr& cond) {
    if (!cond.condition() || !cond.thenExpr() || !cond.elseExpr()) {
        return nullptr;
    }

    auto condType = inferType(*cond.condition());
    auto thenType = inferType(*cond.thenExpr());
    auto elseType = inferType(*cond.elseExpr());
    if (!condType || !thenType || !elseType) {
        return nullptr;
    }

    // Condition must be scalar/arithmetic
    if (!condType->isArithmetic()) {
        reportError("condition in conditional expression must have scalar type (found '" +
                    condType->toString() + "')", cond.location());
        return nullptr;
    }

    // If both branches are void, result is void
    if (thenType->isVoid() && elseType->isVoid()) {
        return Type::getVoid();
    }

    // If both branches are arithmetic, usual arithmetic conversions apply
    if (thenType->isArithmetic() && elseType->isArithmetic()) {
        auto common = commonType(*thenType, *elseType);
        if (!common) {
            reportError("incompatible operand types in conditional expression ('" +
                        thenType->toString() + "' and '" + elseType->toString() + "')",
                        cond.location());
            return nullptr;
        }
        return common;
    }

    // Incompatible branches
    reportError("incompatible operand types in conditional expression ('" +
                thenType->toString() + "' and '" + elseType->toString() + "')",
                cond.location());
    return nullptr;
}

std::shared_ptr<Type> TypeChecker::inferCall(const CallExpr& call) {
    const std::string& name = call.calleeName();
    if (name.empty()) {
        return nullptr;
    }
    const Symbol* sym = m_table.lookup(name);
    if (!sym || !sym->isFunction()) {
        return nullptr;
    }
    return sym->returnTypeShared();
}

bool TypeChecker::checkCall(const CallExpr& call) {
    bool ok = true;
    for (const auto& arg : call.arguments()) {
        if (arg) {
            if (!inferType(*arg)) {
                ok = false;
            }
        }
    }
    return ok;
}

// -----------------------------------------------------------------------------
// Validation Entry Points
// -----------------------------------------------------------------------------

bool TypeChecker::check(const Program& program) {
    return checkProgram(program);
}

bool TypeChecker::check(const ASTNode& node) {
    if (const auto* prog = dynamic_cast<const Program*>(&node)) {
        return check(*prog);
    }
    if (const auto* fn = dynamic_cast<const Function*>(&node)) {
        return check(*fn);
    }
    if (const auto* comp = dynamic_cast<const CompoundStmt*>(&node)) {
        return check(*comp);
    }
    if (const auto* var = dynamic_cast<const VarDecl*>(&node)) {
        return check(*var);
    }
    if (const auto* varLegacy = dynamic_cast<const VariableDeclaration*>(&node)) {
        return check(*varLegacy);
    }
    if (const auto* ifStmt = dynamic_cast<const IfStmt*>(&node)) {
        return checkIfStmt(*ifStmt);
    }
    if (const auto* whileStmt = dynamic_cast<const WhileStmt*>(&node)) {
        return checkWhileStmt(*whileStmt);
    }
    if (const auto* doWhileStmt = dynamic_cast<const DoWhileStmt*>(&node)) {
        return checkDoWhileStmt(*doWhileStmt);
    }
    if (const auto* forStmt = dynamic_cast<const ForStmt*>(&node)) {
        return checkForStmt(*forStmt);
    }
    if (const auto* stmt = dynamic_cast<const Statement*>(&node)) {
        return checkStatement(*stmt);
    }
    if (const auto* expr = dynamic_cast<const Expression*>(&node)) {
        return check(*expr);
    }
    return true;
}

bool TypeChecker::check(const Statement& stmt) {
    return checkStatement(stmt);
}

bool TypeChecker::check(const Expression& expr) {
    inferType(expr);
    return !hasErrors();
}

bool TypeChecker::check(const CompoundStmt& compound) {
    return checkCompoundStmt(compound);
}

bool TypeChecker::check(const Function& fn) {
    return checkFunction(fn);
}

bool TypeChecker::check(const VarDecl& varDecl) {
    return checkVarDecl(varDecl);
}

bool TypeChecker::check(const VariableDeclaration& varDecl) {
    return checkVariableDeclaration(varDecl);
}

bool TypeChecker::check(const IfStmt& ifStmt) {
    return checkIfStmt(ifStmt);
}

bool TypeChecker::check(const WhileStmt& whileStmt) {
    return checkWhileStmt(whileStmt);
}

bool TypeChecker::check(const DoWhileStmt& doWhileStmt) {
    return checkDoWhileStmt(doWhileStmt);
}

bool TypeChecker::check(const ForStmt& forStmt) {
    return checkForStmt(forStmt);
}

// -----------------------------------------------------------------------------
// Internal Statement Traversal
// -----------------------------------------------------------------------------

bool TypeChecker::checkProgram(const Program& program) {
    bool ok = true;
    for (const auto& stmt : program.statements()) {
        if (stmt) {
            if (!checkStatement(*stmt)) {
                ok = false;
            }
        }
    }
    return ok;
}

bool TypeChecker::checkStatement(const Statement& stmt) {
    if (const auto* var = dynamic_cast<const VarDecl*>(&stmt)) {
        return checkVarDecl(*var);
    }
    if (const auto* varLegacy = dynamic_cast<const VariableDeclaration*>(&stmt)) {
        return checkVariableDeclaration(*varLegacy);
    }
    if (const auto* compound = dynamic_cast<const CompoundStmt*>(&stmt)) {
        return checkCompoundStmt(*compound);
    }
    if (const auto* fn = dynamic_cast<const Function*>(&stmt)) {
        return checkFunction(*fn);
    }
    if (const auto* ifStmt = dynamic_cast<const IfStmt*>(&stmt)) {
        return checkIfStmt(*ifStmt);
    }
    if (const auto* whileStmt = dynamic_cast<const WhileStmt*>(&stmt)) {
        return checkWhileStmt(*whileStmt);
    }
    if (const auto* doWhileStmt = dynamic_cast<const DoWhileStmt*>(&stmt)) {
        return checkDoWhileStmt(*doWhileStmt);
    }
    if (const auto* forStmt = dynamic_cast<const ForStmt*>(&stmt)) {
        return checkForStmt(*forStmt);
    }
    if (const auto* ret = dynamic_cast<const ReturnStmt*>(&stmt)) {
        if (ret->hasExpression() && ret->expression()) {
            return check(*ret->expression());
        }
        return true;
    }
    if (const auto* ed = dynamic_cast<const EnumDecl*>(&stmt)) {
        (void)m_table.insert(*ed);
        return true;
    }
    if (const auto* td = dynamic_cast<const TypedefDecl*>(&stmt)) {
        (void)m_table.insert(*td);
        return true;
    }
    return true;
}

bool TypeChecker::checkCompoundStmt(const CompoundStmt& compound) {
    ScopeGuard guard(m_table);
    bool ok = true;
    for (const auto& stmt : compound.statements()) {
        if (stmt) {
            if (!checkStatement(*stmt)) {
                ok = false;
            }
        }
    }
    return ok;
}

bool TypeChecker::checkFunction(const Function& fn) {
    const std::string& name = fn.name();
    const Symbol* existing = m_table.lookupCurrentScope(name);
    bool ok = true;

    if (existing == nullptr) {
        m_table.insert(fn);
    } else if (existing->isFunction() && !existing->isDefinition() && fn.isDefinition()) {
        auto* nonConstSym = m_table.lookupCurrentScope(name);
        if (nonConstSym) {
            nonConstSym->setIsDefinition(true);
            nonConstSym->setASTNode(&fn);
        }
    }

    if (fn.isDefinition() || fn.parameterCount() > 0) {
        ScopeGuard guard(m_table);

        for (std::size_t i = 0; i < fn.parameterCount(); ++i) {
            if (const auto* param = fn.parameter(i)) {
                if (param->hasName()) {
                    m_table.insert(*param);
                    if (param->hasInitializer() && param->initializer()) {
                        if (!check(*param->initializer())) {
                            ok = false;
                        }
                    }
                }
            }
        }

        if (fn.isDefinition()) {
            if (fn.body().size() == 1 && dynamic_cast<const CompoundStmt*>(fn.body()[0].get())) {
                const auto* outerCompound = dynamic_cast<const CompoundStmt*>(fn.body()[0].get());
                for (const auto& stmt : outerCompound->statements()) {
                    if (stmt) {
                        if (!checkStatement(*stmt)) {
                            ok = false;
                        }
                    }
                }
            } else {
                for (const auto& stmt : fn.body()) {
                    if (stmt) {
                        if (!checkStatement(*stmt)) {
                            ok = false;
                        }
                    }
                }
            }
        }
    }

    return ok;
}

static std::string checkStringArrayInitializer(const Type* targetType,
                                               const LiteralExpression& lit) {
    if (!targetType) {
        return "invalid target type for string literal";
    }
    const auto* arrType = dynamic_cast<const ArrayType*>(targetType);
    if (!arrType || !arrType->elementType() || !arrType->elementType()->isChar()) {
        return "incompatible types in initialization (cannot initialize '" +
               targetType->toString() + "' with string literal)";
    }
    std::string decoded;
    if (!lit.tryDecodeString(decoded)) {
        return "invalid escape sequence in string literal";
    }
    const std::size_t decodedLen = decoded.size();
    if (arrType->arraySize() < decodedLen) {
        return "initializer-string for array of 'char' is too long (array size " +
               std::to_string(arrType->arraySize()) + ", requires at least " +
               std::to_string(decodedLen) + ")";
    }
    return {};
}

bool TypeChecker::checkVarDecl(const VarDecl& varDecl) {
    m_table.insert(varDecl);

    if (varDecl.hasInitializer() && varDecl.initializer() && varDecl.type()) {
        if (const auto* lit = dynamic_cast<const LiteralExpression*>(varDecl.initializer())) {
            if (lit->kind() == LiteralKind::String) {
                std::string err = checkStringArrayInitializer(varDecl.type(), *lit);
                if (!err.empty()) {
                    reportError(err, varDecl.location(), varDecl.name());
                    return false;
                }
                return true;
            }
        }

        auto initType = inferType(*varDecl.initializer());
        if (!initType) {
            return false;
        }

        if (!isAssignable(*initType, *varDecl.type())) {
            reportError("incompatible types in initialization (cannot convert '" +
                        initType->toString() + "' to '" + varDecl.type()->toString() + "')",
                        varDecl.location(), varDecl.name());
            return false;
        }
    }
    return true;
}

bool TypeChecker::checkVariableDeclaration(const VariableDeclaration& varDecl) {
    if (varDecl.hasName()) {
        m_table.insert(varDecl);
    }

    if (varDecl.hasInitializer() && varDecl.initializer() && varDecl.declaredType()) {
        if (const auto* lit = dynamic_cast<const LiteralExpression*>(varDecl.initializer())) {
            if (lit->kind() == LiteralKind::String) {
                std::string err = checkStringArrayInitializer(varDecl.declaredType(), *lit);
                if (!err.empty()) {
                    reportError(err, varDecl.location(), varDecl.name());
                    return false;
                }
                return true;
            }
        }

        auto initType = inferType(*varDecl.initializer());
        if (!initType) {
            return false;
        }

        if (!isAssignable(*initType, *varDecl.declaredType())) {
            reportError("incompatible types in initialization (cannot convert '" +
                        initType->toString() + "' to '" + varDecl.declaredType()->toString() + "')",
                        varDecl.location(), varDecl.name());
            return false;
        }
    }
    return true;
}

bool TypeChecker::checkIfStmt(const IfStmt& ifStmt) {
    bool ok = true;
    if (ifStmt.condition()) {
        auto condType = inferType(*ifStmt.condition());
        if (condType && !condType->isArithmetic()) {
            reportError("condition in if statement must have scalar type (found '" +
                        condType->toString() + "')", ifStmt.location());
            ok = false;
        }
    }
    if (ifStmt.thenBranch()) {
        if (!checkStatement(*ifStmt.thenBranch())) {
            ok = false;
        }
    }
    if (ifStmt.hasElse() && ifStmt.elseBranch()) {
        if (!checkStatement(*ifStmt.elseBranch())) {
            ok = false;
        }
    }
    return ok;
}

bool TypeChecker::checkWhileStmt(const WhileStmt& whileStmt) {
    bool ok = true;
    if (whileStmt.condition()) {
        auto condType = inferType(*whileStmt.condition());
        if (condType && !condType->isArithmetic()) {
            reportError("condition in while statement must have scalar type (found '" +
                        condType->toString() + "')", whileStmt.location());
            ok = false;
        }
    }
    if (whileStmt.body()) {
        if (!checkStatement(*whileStmt.body())) {
            ok = false;
        }
    }
    return ok;
}

bool TypeChecker::checkDoWhileStmt(const DoWhileStmt& doWhileStmt) {
    bool ok = true;
    if (doWhileStmt.body()) {
        if (!checkStatement(*doWhileStmt.body())) {
            ok = false;
        }
    }
    if (doWhileStmt.condition()) {
        auto condType = inferType(*doWhileStmt.condition());
        if (condType && !condType->isArithmetic()) {
            reportError("condition in do-while statement must have scalar type (found '" +
                        condType->toString() + "')", doWhileStmt.location());
            ok = false;
        }
    }
    return ok;
}

bool TypeChecker::checkForStmt(const ForStmt& forStmt) {
    bool ok = true;
    if (forStmt.initializer()) {
        if (!check(*forStmt.initializer())) {
            ok = false;
        }
    }
    if (forStmt.condition()) {
        auto condType = inferType(*forStmt.condition());
        if (condType && !condType->isArithmetic()) {
            reportError("condition in for statement must have scalar type (found '" +
                        condType->toString() + "')", forStmt.location());
            ok = false;
        }
    }
    if (forStmt.post()) {
        if (!check(*forStmt.post())) {
            ok = false;
        }
    }
    if (forStmt.body()) {
        if (!checkStatement(*forStmt.body())) {
            ok = false;
        }
    }
    return ok;
}

// =============================================================================
// Convenience Checking Functions
// =============================================================================

std::shared_ptr<Type> inferExpressionType(const Expression& expr) {
    TypeChecker checker;
    return checker.inferType(expr);
}

std::shared_ptr<Type> inferExpressionType(const Expression& expr, SymbolTable& table) {
    TypeChecker checker(table);
    return checker.inferType(expr);
}

std::vector<Diagnostic> checkTypes(const Expression& expr) {
    TypeChecker checker;
    checker.check(expr);
    return checker.diagnostics();
}

std::vector<Diagnostic> checkTypes(const Expression& expr, SymbolTable& table) {
    TypeChecker checker(table);
    checker.check(expr);
    return checker.diagnostics();
}

std::vector<Diagnostic> checkTypes(const Statement& stmt) {
    TypeChecker checker;
    checker.check(stmt);
    return checker.diagnostics();
}

std::vector<Diagnostic> checkTypes(const Statement& stmt, SymbolTable& table) {
    TypeChecker checker(table);
    checker.check(stmt);
    return checker.diagnostics();
}

std::vector<Diagnostic> checkTypes(const Program& program) {
    TypeChecker checker;
    checker.check(program);
    return checker.diagnostics();
}

std::vector<Diagnostic> checkTypes(const Program& program, SymbolTable& table) {
    TypeChecker checker(table);
    checker.check(program);
    return checker.diagnostics();
}
