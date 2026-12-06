#pragma once

#include "ast/ast.h"
#include "lexer/lexer.h"
#include "lexer/token.h"

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// Tag namespaces in C (Day 65, Day 68A)
enum class TagKind {
    Struct,
    Union,
    Enum,
};

// =============================================================================
// Parser — CForge Recursive-Descent Parser
// =============================================================================
//
// Converts a stream of Tokens produced by the Lexer into an Abstract Syntax Tree (AST).
//
class Parser {
public:
    explicit Parser(std::vector<Token> tokens, std::string filename = "");
    explicit Parser(Lexer& lexer, std::string filename = "");

    void setFilename(std::string filename) { m_filename = std::move(filename); }
    const std::string& filename() const noexcept { return m_filename; }

    SourceLocation makeLocation(const Token& tok) const {
        return SourceLocation(m_filename, tok.line, tok.column);
    }
    SourceLocation makeLocation(int line, int col) const {
        return SourceLocation(m_filename, line, col);
    }

    // Program & Declaration parsing (Day 18)
    // Entry point for full translation unit parsing.
    std::unique_ptr<Program> parseProgram();

    // Declaration parsing (Day 18)
    // Top-level declaration parser delegating to parseFunctionDeclaration().
    std::unique_ptr<Function> parseDeclaration();

    // Function declaration and definition parsing (Day 18)
    // Grammar:
    //   function-declaration:
    //       type-specifier identifier '(' parameter-list? ')' ';'
    //       type-specifier identifier '(' parameter-list? ')' '{' ... '}'
    std::unique_ptr<Function> parseFunctionDeclaration();

    // Variable declaration parsing (Day 37)
    // Grammar:
    //   variable-declaration:
    //       type-specifier identifier ( '=' expression )? ';'
    std::unique_ptr<VarDecl> parseVarDecl();
    std::unique_ptr<VarDecl> parseVariableDeclaration();

    // Struct, Union, Enum & Typedef declaration parsing (Day 64, Day 68A, Day 68B, Day 69A)
    // Grammar:
    //   struct-declaration:
    //       'struct' identifier '{' struct-member-declaration+ '}' ';'
    //   union-declaration:
    //       'union' identifier '{' union-member-declaration+ '}' ';'
    //   enum-declaration:
    //       'enum' identifier '{' enumerator (',' enumerator)* ','? '}' ';'
    //   typedef-declaration:
    //       'typedef' declaration-specifiers declarator ';'
    std::unique_ptr<StructDecl> parseStructDeclaration();
    std::unique_ptr<UnionDecl> parseUnionDeclaration();
    std::unique_ptr<EnumDecl> parseEnumDeclaration();
    std::unique_ptr<TypedefDecl> parseTypedefDeclaration();

    // Statement parsing (Day 28)
    // Entry point for statement parsing. Currently parses compound statements.
    std::unique_ptr<Statement> parseStatement();

    // Compound statement parsing (Day 28)
    // Grammar:
    //   compound-statement:
    //       '{' block-item-list? '}'
    //   block-item-list:
    //       block-item*
    //   block-item:
    //       declaration
    //       statement
    std::unique_ptr<CompoundStmt> parseCompoundStatement();
    std::unique_ptr<Statement> parseBlockItem();

    // Declaration specifier check (Day 42, Day 43)
    bool isDeclarationSpecifier(const Token& tok) const;

    // Selection statement parsing — 'if' (Day 29)
    // Grammar:
    //   selection-statement:
    //       'if' '(' expression ')' statement
    std::unique_ptr<IfStmt> parseIfStatement();

    // Iteration statement parsing — 'while' (Day 31)
    // Grammar:
    //   iteration-statement:
    //       'while' '(' expression ')' statement
    std::unique_ptr<WhileStmt> parseWhileStatement();

    // Iteration statement parsing — 'do-while' (Day 32)
    // Grammar:
    //   iteration-statement:
    //       'do' statement 'while' '(' expression ')' ';'
    std::unique_ptr<DoWhileStmt> parseDoWhileStatement();

    // Iteration statement parsing — 'for' (Day 33)
    // Grammar:
    //   iteration-statement:
    //       'for' '(' expression? ';' expression? ';' expression? ')' statement
    std::unique_ptr<ForStmt> parseForStatement();

    // Jump statement parsing — 'break', 'continue', and 'return' (Day 34, Day 51)
    // Grammar:
    //   jump-statement:
    //       'break' ';'
    //       'continue' ';'
    //       'return' expression? ';'
    std::unique_ptr<BreakStmt> parseBreakStatement();
    std::unique_ptr<ContinueStmt> parseContinueStatement();
    std::unique_ptr<ReturnStmt> parseReturnStatement();

    // Expression parsing (Day 13 — Day 17)
    // Top-level expression entry point delegating to assignment parsing.
    std::unique_ptr<Expression> parseExpression();

    // Assignment expression parsing (Day 17)
    // Operators: '=', '+=', '-=', '*=', '/='
    // Right-associative. Lowest expression precedence level.
    std::unique_ptr<Expression> parseAssignment();

    // Conditional / ternary operator expression parsing (Day 26)
    // Operators: '?' and ':'
    // Grammar:
    //   conditional-expression:
    //       binary-expression
    //       binary-expression '?' expression ':' conditional-expression
    // Right-associative. Precedence between binary expressions and assignment.
    std::unique_ptr<Expression> parseConditional();

    // Precedence-climbing binary expression parser (Day 15, Day 21, Day 22, Day 23, Day 25)
    // Precedence levels:
    //   Level 8 (highest): '*', '/', '%'
    //   Level 7:           '+', '-'
    //   Level 6:           '<<', '>>'
    //   Level 5:           '<', '>', '<=', '>='
    //   Level 4:           '&'
    //   Level 3:           '^'
    //   Level 2:           '|'
    //   Level 1:           '==', '!='
    // Left-associative: recursive right-hand calls use precedence + 1.
    std::unique_ptr<Expression> parseBinaryExpression(int minPrecedence = 1);

    // Unary expression parsing (Day 16)
    // Grammar:
    //   unary-expression:
    //       ('+' | '-' | '!' | '~' | '++' | '--') unary-expression
    //       primary-expression
    std::unique_ptr<Expression> parseUnary();

    // Primary expression parsing (Day 12 & Day 13)
    // Grammar:
    //   primary-expression:
    //       identifier
    //       integer-literal
    //       float-literal
    //       char-literal
    //       string-literal
    //       ( expression )
    // Returns std::unique_ptr<Expression> if current token begins a primary expression,
    // or nullptr cleanly without consuming tokens if current token is not a primary expression.
    std::unique_ptr<Expression> parsePrimary();

    // Shared C tag resolution within the parser's translation-unit environment (Day 65, Day 68A, Day 68B)
    std::shared_ptr<Type> lookupTagType(const std::string& tag, TagKind* outKind = nullptr) const;
    std::shared_ptr<StructType> lookupStructTag(const std::string& tag) const;
    bool hasStructTag(const std::string& tag) const;
    std::shared_ptr<UnionType> lookupUnionTag(const std::string& tag) const;
    bool hasUnionTag(const std::string& tag) const;
    std::shared_ptr<EnumType> lookupEnumTag(const std::string& tag) const;
    bool hasEnumTag(const std::string& tag) const;

    // Parser-visible typedef alias and ordinary identifier scope management (Day 69A)
    enum class ParserNameKind {
        Typedef,
        Ordinary,
    };
    struct ParserNameEntry {
        ParserNameKind kind{ParserNameKind::Typedef};
        std::shared_ptr<Type> type;
    };

    void pushNameScope();
    void popNameScope();
    void recordOrdinaryName(const std::string& name);
    std::shared_ptr<Type> lookupTypedef(const std::string& name) const;
    bool isTypedefName(const std::string& name) const;

    // Parser State & Lookahead Helpers
    bool isAtEnd() const;
    const Token& peek() const;
    const Token& peekAt(std::size_t offset) const;
    const Token& peekNext() const;
    const Token& previous() const;
    Token advance();
    bool check(TokenType type) const;
    bool match(TokenType type);

    // Error handling (Day 13)
    bool hasError() const { return m_hasError; }
    const std::string& errorMessage() const { return m_errorMessage; }
    void error(const std::string& message);

private:
    struct TagEntry {
        TagKind kind;
        std::shared_ptr<Type> type;
    };

    std::vector<Token> m_tokens;
    std::size_t m_current{0};
    bool m_hasError{false};
    std::string m_errorMessage;
    std::string m_filename{};
    std::unordered_map<std::string, TagEntry> m_tags;
    std::vector<std::unordered_map<std::string, ParserNameEntry>> m_nameScopes;
};
