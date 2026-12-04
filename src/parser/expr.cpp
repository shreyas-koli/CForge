#include "parser/parser.h"
#include "ast/call_expr.h"
#include "ast/index_expr.h"
#include "ast/member_access_expr.h"

// =============================================================================
// parseExpression() & parseBinaryExpression() — Day 15 & Day 16
// =============================================================================
//
// Precedence-climbing binary expression parser.
// Precedence levels (highest to lowest among binary operators):
//   Level 8: Multiplicative ('*', '/', '%')
//   Level 7: Additive ('+', '-')
//   Level 6: Shift ('<<', '>>')
//   Level 5: Relational ('<', '>', '<=', '>=')
//   Level 4: Bitwise AND ('&')
//   Level 3: Bitwise XOR ('^')
//   Level 2: Bitwise OR ('|')
//   Level 1: Equality ('==', '!=')
//
// All supported binary operators are left-associative. Left-associativity is preserved by
// passing (precedence + 1) as the minimum precedence for the right-hand operand.
//
static int getOperatorPrecedence(const Token& tok) {
    if (tok.type != TokenType::Operator) {
        return 0;
    }
    if (tok.lexeme == "*" || tok.lexeme == "/" || tok.lexeme == "%") {
        return 8;
    }
    if (tok.lexeme == "+" || tok.lexeme == "-") {
        return 7;
    }
    if (tok.lexeme == "<<" || tok.lexeme == ">>") {
        return 6;
    }
    if (tok.lexeme == "<" || tok.lexeme == ">" ||
        tok.lexeme == "<=" || tok.lexeme == ">=") {
        return 5;
    }
    if (tok.lexeme == "&") {
        return 4;
    }
    if (tok.lexeme == "^") {
        return 3;
    }
    if (tok.lexeme == "|") {
        return 2;
    }
    if (tok.lexeme == "==" || tok.lexeme == "!=") {
        return 1;
    }
    return 0;
}

static bool isPrefixUnaryOperator(const Token& tok) {
    if (tok.type != TokenType::Operator) {
        return false;
    }
    return tok.lexeme == "-" || tok.lexeme == "+" ||
           tok.lexeme == "!" || tok.lexeme == "~" ||
           tok.lexeme == "++" || tok.lexeme == "--" ||
           tok.lexeme == "&" || tok.lexeme == "*";
}

// =============================================================================
// parseUnary() — Day 16 Unary Expressions, Day 58 Address-Of, Day 59 Dereference
// =============================================================================
//
// Grammar:
//   unary-expression:
//       ('+' | '-' | '!' | '~' | '++' | '--' | '&' | '*') unary-expression
//       primary-expression
//
// When a prefix unary operator is found, consumes it and recursively calls
// parseUnary() to parse its operand, supporting operator chains like "!-x" or "--x".
// If no prefix operator matches, delegates to parsePrimary().
//
std::unique_ptr<Expression> Parser::parseUnary() {
    if (isAtEnd()) {
        return nullptr;
    }

    if (isPrefixUnaryOperator(peek())) {
        Token opToken = advance();
        SourceLocation loc = makeLocation(opToken);

        std::unique_ptr<Expression> operand = parseUnary();
        if (!operand) {
            if (!hasError()) {
                error("Expected expression after '" + opToken.lexeme + "'");
            }
            return nullptr;
        }

        return std::make_unique<UnaryExpr>(opToken.lexeme, std::move(operand), loc);
    }

    auto expr = parsePrimary();
    if (!expr) {
        return nullptr;
    }

    // Postfix operators ('++', '--', and function call '()')
    while (!isAtEnd()) {
        if (check(TokenType::Operator) && (peek().lexeme == "++" || peek().lexeme == "--")) {
            Token opToken = advance();
            expr = std::make_unique<UnaryExpr>(opToken.lexeme, std::move(expr), expr->location());
        } else if (check(TokenType::Punctuation) && peek().lexeme == "(") {
            Token openParen = advance(); // consume '('
            std::vector<std::unique_ptr<Expression>> args;
            if (!(check(TokenType::Punctuation) && peek().lexeme == ")")) {
                while (!isAtEnd()) {
                    auto arg = parseAssignment();
                    if (!arg) {
                        return nullptr;
                    }
                    args.push_back(std::move(arg));
                    if (check(TokenType::Punctuation) && peek().lexeme == ",") {
                        advance(); // consume ','
                    } else {
                        break;
                    }
                }
            }
            if (isAtEnd() || !check(TokenType::Punctuation) || peek().lexeme != ")") {
                error("Expected ')' after argument list");
                return nullptr;
            }
            advance(); // consume ')'
            SourceLocation loc = expr ? expr->location() : makeLocation(openParen);
            expr = std::make_unique<CallExpr>(std::move(expr), std::move(args), loc);
        } else if (check(TokenType::Punctuation) && peek().lexeme == "[") {
            Token openBracket = advance(); // consume '['

            if (check(TokenType::Punctuation) && peek().lexeme == "]") {
                error("Expected expression between '[' and ']'");
                return nullptr;
            }

            auto index = parseExpression();
            if (!index) {
                if (!hasError()) {
                    error("Expected expression after '['");
                }
                return nullptr;
            }

            if (isAtEnd() || !check(TokenType::Punctuation) || peek().lexeme != "]") {
                error("Expected ']' after index expression");
                return nullptr;
            }
            advance(); // consume ']'

            SourceLocation loc = expr ? expr->location() : makeLocation(openBracket);
            expr = std::make_unique<IndexExpr>(std::move(expr), std::move(index), loc);
        } else if (check(TokenType::Punctuation) && peek().lexeme == ".") {
            Token dotToken = advance(); // consume '.'
            if (isAtEnd() || !check(TokenType::Identifier)) {
                error("Expected member identifier after '.'");
                return nullptr;
            }
            Token memberTok = advance();
            SourceLocation loc = expr ? expr->location() : makeLocation(dotToken);
            expr = std::make_unique<MemberAccessExpr>(
                std::move(expr),
                memberTok.lexeme,
                loc,
                makeLocation(memberTok));
        } else if (check(TokenType::Operator) && peek().lexeme == "->") {
            Token arrowToken = advance(); // consume '->'
            if (isAtEnd() || !check(TokenType::Identifier)) {
                error("Expected member identifier after '->'");
                return nullptr;
            }
            Token memberTok = advance();
            SourceLocation loc = expr ? expr->location() : makeLocation(arrowToken);
            auto derefExpr = std::make_unique<UnaryExpr>(
                "*", std::move(expr), makeLocation(arrowToken));
            expr = std::make_unique<MemberAccessExpr>(
                std::move(derefExpr),
                memberTok.lexeme,
                loc,
                makeLocation(memberTok));
        } else {
            break;
        }
    }

    return expr;
}

std::unique_ptr<Expression> Parser::parseBinaryExpression(int minPrecedence) {
    std::unique_ptr<Expression> left = parseUnary();
    if (!left) {
        return nullptr;
    }

    while (!isAtEnd()) {
        const Token& opToken = peek();
        int prec = getOperatorPrecedence(opToken);
        if (prec < minPrecedence) {
            break;
        }

        Token op = advance();
        SourceLocation loc = left->location();

        // Left-associative: pass prec + 1
        std::unique_ptr<Expression> right = parseBinaryExpression(prec + 1);
        if (!right) {
            if (!hasError()) {
                error("Expected expression after '" + op.lexeme + "'");
            }
            return nullptr;
        }

        left = std::make_unique<BinaryExpr>(op.lexeme, std::move(left), std::move(right), loc);
    }

    return left;
}

static bool isAssignmentOperator(const Token& tok) {
    if (tok.type != TokenType::Operator) {
        return false;
    }
    return tok.lexeme == "=" || tok.lexeme == "+=" ||
           tok.lexeme == "-=" || tok.lexeme == "*=" ||
           tok.lexeme == "/=";
}

// =============================================================================
// parseConditional() — Day 26 Ternary Conditional Expressions
// =============================================================================
//
// Grammar:
//   conditional-expression:
//       binary-expression
//       binary-expression '?' expression ':' conditional-expression
//
// The conditional operator '? :' has lower precedence than binary expressions
// and higher precedence than assignment. It is right-associative:
//   "a ? b : c ? d : e" -> a ? b : (c ? d : e)
//   "a + b ? c : d"     -> (a + b) ? c : d
//
std::unique_ptr<Expression> Parser::parseConditional() {
    std::unique_ptr<Expression> condition = parseBinaryExpression(1);
    if (!condition) {
        return nullptr;
    }

    if (!isAtEnd() && peek().lexeme == "?") {
        advance(); // consume '?'
        SourceLocation loc = condition->location();

        std::unique_ptr<Expression> thenExpr = parseExpression();
        if (!thenExpr) {
            if (!hasError()) {
                error("Expected expression after '?'");
            }
            return nullptr;
        }

        if (isAtEnd() || peek().lexeme != ":") {
            if (!hasError()) {
                error("Expected ':' in conditional expression");
            }
            return nullptr;
        }
        advance(); // consume ':'

        std::unique_ptr<Expression> elseExpr = parseConditional();
        if (!elseExpr) {
            if (!hasError()) {
                error("Expected expression after ':'");
            }
            return nullptr;
        }

        return std::make_unique<ConditionalExpr>(
            std::move(condition), std::move(thenExpr), std::move(elseExpr), loc);
    }

    return condition;
}

// =============================================================================
// parseAssignment() — Day 17 Assignment Expressions
// =============================================================================
//
// Grammar:
//   assignment-expression:
//       conditional-expression [ ('=' | '+=' | '-=' | '*=' | '/=') assignment-expression ]
//
// Assignment has the lowest precedence level and is right-associative:
//   "a = b = c" -> a = (b = c)
//   "x = a + b * c" -> x = (a + (b * c))
//   "x = condition ? a : b" -> x = (condition ? a : b)
//
std::unique_ptr<Expression> Parser::parseAssignment() {
    std::unique_ptr<Expression> left = parseConditional();
    if (!left) {
        return nullptr;
    }

    if (!isAtEnd() && isAssignmentOperator(peek())) {
        Token opToken = advance();
        SourceLocation loc = left->location();

        // Right-associative: parse right-hand side as assignment expression
        std::unique_ptr<Expression> right = parseAssignment();
        if (!right) {
            if (!hasError()) {
                error("Expected expression after '" + opToken.lexeme + "'");
            }
            return nullptr;
        }

        return std::make_unique<AssignExpr>(opToken.lexeme, std::move(left), std::move(right), loc);
    }

    return left;
}

std::unique_ptr<Expression> Parser::parseExpression() {
    return parseAssignment();
}

// =============================================================================
// parsePrimary() — Day 12 & Day 13
// =============================================================================
//
// Grammar:
//   primary-expression:
//       identifier
//       integer-literal
//       float-literal
//       char-literal
//       string-literal
//       ( expression )
//
// Behavior:
//   If current token matches one of the primary categories, advances the token
//   stream and returns a std::unique_ptr to the corresponding AST node.
//   If current token is not a primary expression (or at EOF), returns nullptr
//   without advancing the token stream.
//
std::unique_ptr<Expression> Parser::parsePrimary() {
    if (isAtEnd()) {
        return nullptr;
    }

    const Token& tok = peek();

    // 1. Integer Literal
    if (tok.type == TokenType::Integer) {
        advance();
        return std::make_unique<LiteralExpression>(
            LiteralKind::Integer, tok.lexeme, makeLocation(tok));
    }

    // 2. Float Literal
    if (tok.type == TokenType::Float) {
        advance();
        return std::make_unique<LiteralExpression>(
            LiteralKind::Float, tok.lexeme, makeLocation(tok));
    }

    // 3. Char Literal
    if (tok.type == TokenType::Char) {
        advance();
        return std::make_unique<LiteralExpression>(
            LiteralKind::Char, tok.lexeme, makeLocation(tok));
    }

    // 4. String Literal
    if (tok.type == TokenType::String) {
        advance();
        return std::make_unique<LiteralExpression>(
            LiteralKind::String, tok.lexeme, makeLocation(tok));
    }

    // 5. Bare Identifier
    if (tok.type == TokenType::Identifier) {
        advance();
        return std::make_unique<IdentifierExpression>(
            tok.lexeme, makeLocation(tok));
    }

    // 6. Parenthesized Expression: ( expression )
    if (tok.type == TokenType::Punctuation && tok.lexeme == "(") {
        advance(); // consume '('

        // Check for empty parentheses: ()
        if (check(TokenType::Punctuation) && peek().lexeme == ")") {
            advance(); // consume ')'
            error("Empty parenthesized expression");
            return nullptr;
        }

        std::unique_ptr<Expression> expr = parseExpression();
        if (!expr) {
            if (!hasError()) {
                error("Expected expression after '('");
            }
            return nullptr;
        }

        if (!check(TokenType::Punctuation) || peek().lexeme != ")") {
            error("Expected ')' after expression");
            return nullptr;
        }

        advance(); // consume ')'
        return expr;
    }

    // Not a primary expression: fail cleanly without consuming tokens.
    return nullptr;
}
