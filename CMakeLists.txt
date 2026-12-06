cmake_minimum_required(VERSION 3.20)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
project(CForge VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

# -----------------------------------------------------------------------------
# Compiler Executable Target
#   Sources:
#     - src/driver/main.cpp     : Entry point; argc/argv parsing
#     - src/driver/pipeline.cpp : Compilation pipeline (stub stages)
#     - src/lexer/token.cpp     : Token type name helper (Day 4)
#     - src/lexer/lexer.cpp     : Lexer: identifier/keyword scanning (Day 5)
# -----------------------------------------------------------------------------
add_executable(cforge
    src/driver/main.cpp
    src/driver/pipeline.cpp
    src/lexer/token.cpp
    src/lexer/lexer.cpp
    src/ast/ast_node.cpp
    src/ast/statement.cpp
    src/ast/compound_stmt.cpp
    src/ast/if_stmt.cpp
    src/ast/while_stmt.cpp
    src/ast/do_while_stmt.cpp
    src/ast/for_stmt.cpp
    src/ast/break_stmt.cpp
    src/ast/continue_stmt.cpp
    src/ast/return_stmt.cpp
    src/ast/expression.cpp
    src/ast/program.cpp
    src/ast/function.cpp
    src/ast/struct_decl.cpp
    src/ast/union_decl.cpp
    src/ast/enum_decl.cpp
    src/ast/typedef_decl.cpp
    src/ast/variable_declaration.cpp
    src/ast/var_decl.cpp
    src/ast/literal_expression.cpp
    src/ast/identifier_expression.cpp
    src/ast/call_expr.cpp
    src/ast/index_expr.cpp
    src/ast/member_access_expr.cpp
    src/ast/assign_expr.cpp
    src/ast/conditional_expr.cpp
    src/ast/binary_expr.cpp
    src/ast/unary_expr.cpp
    src/ast/printer.cpp
    src/parser/parser.cpp
    src/parser/expr.cpp
    src/parser/decl.cpp
    src/parser/stmt.cpp
    src/types/type.cpp
    src/types/conversions.cpp
    src/semantic/symbol_table.cpp
    src/semantic/diagnostics.cpp
    src/semantic/checks/redeclaration.cpp
    src/semantic/checks/undeclared.cpp
    src/semantic/checks/call_check.cpp
    src/semantic/checks/return_check.cpp
    src/semantic/type_checker.cpp
)

# -----------------------------------------------------------------------------
# Testing Configuration (Catch2 v2.13.10 + CTest)
#   Sources:
#     - tests/test_main.cpp    : Catch2 runner entry point + sanity check (Day 2)
#     - tests/test_driver.cpp  : Driver + pipeline unit tests (Day 3)
#     - tests/test_token.cpp   : Token / TokenType unit tests (Day 4)
#     - tests/test_lexer.cpp   : Lexer identifier/keyword tests (Day 5)
#     - tests/test_ast.cpp     : AST architecture tests (Day 11)
#     - tests/test_parser.cpp  : Primary expression parser tests (Day 12)
#     - src/driver/pipeline.cpp: Shared with cforge target; main.cpp excluded
#     - src/lexer/token.cpp    : Shared with cforge target
#     - src/lexer/lexer.cpp    : Shared with cforge target
#     - src/ast/*.cpp          : Shared AST implementations
#     - src/parser/*.cpp       : Shared Parser implementations
# -----------------------------------------------------------------------------
enable_testing()
include(CTest)

include(FetchContent)
FetchContent_Declare(
    Catch2
    URL https://github.com/catchorg/Catch2/archive/refs/tags/v2.13.10.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(Catch2)

add_executable(cforge_tests
    tests/test_main.cpp
    tests/test_driver.cpp
    tests/test_token.cpp
    tests/test_lexer.cpp
    tests/test_ast.cpp
    tests/test_parser.cpp
    tests/parser/test_phase2_integration.cpp
    tests/parser/test_arithmetic_operators.cpp
    tests/parser/test_relational_operators.cpp
    tests/parser/test_equality_operators.cpp
    tests/parser/test_bitwise_operators.cpp
    tests/parser/test_conditional_operator.cpp
    tests/expr/test_expression_integration.cpp
    tests/parser/test_compound_statement.cpp
    tests/parser/test_if_statement.cpp
    tests/parser/test_while_statement.cpp
    tests/parser/test_do_while_statement.cpp
    tests/parser/test_for_statement.cpp
    tests/parser/test_jump_statements.cpp
    tests/parser/control_flow/test_control_flow_integration.cpp
    tests/types/test_primitive_types.cpp
    tests/types/test_conversions.cpp
    tests/types/test_array_type.cpp
    tests/types/test_pointer_type.cpp
    tests/parser/test_variable_declaration.cpp
    tests/parser/test_array_declaration.cpp
    tests/parser/test_array_indexing.cpp
    tests/parser/test_multidimensional_arrays.cpp
    tests/parser/test_pointer_declaration.cpp
    tests/parser/test_address_of.cpp
    tests/parser/test_dereference.cpp
    tests/parser/test_string_array_init.cpp
    tests/parser/test_const_qualifier.cpp
    tests/parser/test_function_parameter_types.cpp
    tests/parser/test_function_return_types.cpp
    tests/parser/test_storage_and_qualifiers.cpp
    tests/parser/test_declarations_and_scopes.cpp
    tests/types/test_phase5_integration.cpp
    tests/types/test_struct_type.cpp
    tests/parser/test_struct_declaration.cpp
    tests/parser/test_struct_object.cpp
    tests/parser/test_member_access.cpp
    tests/semantic/test_member_access.cpp
    tests/parser/test_arrow_access.cpp
    tests/semantic/test_arrow_access.cpp
    tests/types/test_union_type.cpp
    tests/parser/test_union_declaration.cpp
    tests/semantic/test_union.cpp
    tests/types/test_enum_type.cpp
    tests/parser/test_enum_declaration.cpp
    tests/semantic/test_enum.cpp
    tests/types/test_type_aliases.cpp
    tests/parser/test_typedef.cpp
    tests/semantic/test_typedef.cpp
    tests/aggregate_types/test_aggregate_integration.cpp
    tests/semantic/test_symbol_table.cpp
    tests/semantic/test_scope_management.cpp
    tests/semantic/test_redeclaration.cpp
    tests/semantic/test_undeclared.cpp
    tests/semantic/test_type_checker.cpp
    tests/semantic/test_pointer_assignment.cpp
    tests/semantic/test_pointer_arithmetic.cpp
    tests/arrays_pointers/test_array_pointer_integration.cpp
    tests/semantic/test_call_check.cpp
    tests/semantic/test_return_check.cpp
    tests/semantic/test_diagnostics.cpp
    tests/semantic/test_semantic_regression.cpp
    src/driver/pipeline.cpp
    src/lexer/token.cpp
    src/lexer/lexer.cpp
    src/ast/ast_node.cpp
    src/ast/statement.cpp
    src/ast/compound_stmt.cpp
    src/ast/if_stmt.cpp
    src/ast/while_stmt.cpp
    src/ast/do_while_stmt.cpp
    src/ast/for_stmt.cpp
    src/ast/break_stmt.cpp
    src/ast/continue_stmt.cpp
    src/ast/return_stmt.cpp
    src/ast/expression.cpp
    src/ast/program.cpp
    src/ast/function.cpp
    src/ast/struct_decl.cpp
    src/ast/union_decl.cpp
    src/ast/enum_decl.cpp
    src/ast/typedef_decl.cpp
    src/ast/variable_declaration.cpp
    src/ast/var_decl.cpp
    src/ast/literal_expression.cpp
    src/ast/identifier_expression.cpp
    src/ast/call_expr.cpp
    src/ast/index_expr.cpp
    src/ast/member_access_expr.cpp
    src/ast/assign_expr.cpp
    src/ast/conditional_expr.cpp
    src/ast/binary_expr.cpp
    src/ast/unary_expr.cpp
    src/ast/printer.cpp
    src/parser/parser.cpp
    src/parser/expr.cpp
    src/parser/decl.cpp
    src/parser/stmt.cpp
    src/types/type.cpp
    src/types/conversions.cpp
    src/semantic/symbol_table.cpp
    src/semantic/diagnostics.cpp
    src/semantic/checks/redeclaration.cpp
    src/semantic/checks/undeclared.cpp
    src/semantic/checks/call_check.cpp
    src/semantic/checks/return_check.cpp
    src/semantic/type_checker.cpp
)
target_link_libraries(cforge_tests PRIVATE Catch2::Catch2)

# Enable CTest integration for Catch2
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/contrib)
include(Catch)
catch_discover_tests(cforge_tests)
