
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/symtab.h"

/*
 * CALCPlus Compiler
 * Symbol Table and Static Type Checker Tests
 *
 * These tests verify:
 * 1. Symbol table initialization and cleanup.
 * 2. Global and local scopes.
 * 3. Duplicate declaration prevention.
 * 4. Variable shadowing.
 * 5. Expression type checking.
 * 6. Assignment compatibility.
 * 7. Function declarations and signatures.
 * 8. Function argument count validation.
 * 9. Function argument type validation.
 * 10. Function calls inside expressions.
 * 11. Invalid declarations.
 */

static int passed = 0;
static int failed = 0;

#define CHECK(condition, description)                         \
    do {                                                      \
        if (condition) {                                      \
            printf("PASS: %s\n", description);                \
            passed++;                                         \
        } else {                                              \
            printf("FAIL: %s\n", description);                \
            failed++;                                         \
        }                                                     \
    } while (0)

/* Allocate an argument array for a function-call AST node. */
static ASTNode **create_arguments(size_t count)
{
    return (ASTNode **)malloc(count * sizeof(ASTNode *));
}

/* ---------------------------------------------------------
 * TEST 1: SYMBOL TABLE SCOPES
 * --------------------------------------------------------- */

static void test_symbol_table_scopes(void)
{
    SymbolTable table;

    symtab_init(&table);

    CHECK(table.current_scope == 0,
          "Initialize symbol table in global scope");

    CHECK(symtab_declare_variable(
              &table, "globalNumber", TYPE_INT),
          "Declare a global integer variable");

    CHECK(symtab_lookup(&table, "globalNumber") != NULL,
          "Find a declared global variable");

    CHECK(!symtab_declare_variable(
              &table, "globalNumber", TYPE_FLOAT),
          "Reject duplicate global variable declaration");

    CHECK(symtab_enter_scope(&table),
          "Enter function-local scope");

    CHECK(table.current_scope == 1,
          "Confirm function-local scope is active");

    CHECK(symtab_declare_variable(
              &table, "localNumber", TYPE_FLOAT),
          "Declare a local floating-point variable");

    CHECK(symtab_lookup(&table, "globalNumber") != NULL,
          "Access global variable from local scope");

    CHECK(symtab_lookup(&table, "localNumber") != NULL,
          "Find a local variable");

    CHECK(!symtab_declare_variable(
              &table, "localNumber", TYPE_INT),
          "Reject duplicate local variable declaration");

    CHECK(symtab_declare_variable(
              &table, "globalNumber", TYPE_FLOAT),
          "Allow local variable to shadow a global variable");

    CHECK(symtab_lookup_current(&table, "globalNumber")->type
              == TYPE_FLOAT,
          "Local lookup returns the shadowing variable");

    symtab_exit_scope(&table);

    CHECK(table.current_scope == 0,
          "Return to global scope");

    CHECK(symtab_lookup(&table, "localNumber") == NULL,
          "Remove local variables when leaving scope");

    CHECK(symtab_lookup(&table, "globalNumber")->type == TYPE_INT,
          "Restore access to the original global variable");

    symtab_free(&table);

    CHECK(table.symbols == NULL,
          "Free all symbol table entries");
}

/* ---------------------------------------------------------
 * TEST 2: EXPRESSION TYPE CHECKING
 * --------------------------------------------------------- */

static void test_expression_types(void)
{
    SymbolTable table;
    ASTNode *expression;
    DataType result;
    char error[256];

    symtab_init(&table);

    symtab_declare_variable(&table, "age", TYPE_INT);
    symtab_declare_variable(&table, "price", TYPE_FLOAT);
    symtab_declare_variable(&table, "active", TYPE_BOOL);

    /* Integer literal. */
    expression = make_int_literal(10, 1);

    result = symtab_check_expression(
        &table, expression, error, sizeof(error)
    );

    CHECK(result == TYPE_INT,
          "Recognize integer literal type");

    ast_free(expression);

    /* Floating-point literal. */
    expression = make_float_literal(10.5f, 1);

    result = symtab_check_expression(
        &table, expression, error, sizeof(error)
    );

    CHECK(result == TYPE_FLOAT,
          "Recognize floating-point literal type");

    ast_free(expression);

    /* Boolean literal. */
    expression = make_bool_literal(1, 1);

    result = symtab_check_expression(
        &table, expression, error, sizeof(error)
    );

    CHECK(result == TYPE_BOOL,
          "Recognize Boolean literal type");

    ast_free(expression);

    /* Identifier lookup. */
    expression = make_identifier("age", 1);

    result = symtab_check_expression(
        &table, expression, error, sizeof(error)
    );

    CHECK(result == TYPE_INT,
          "Determine type of declared identifier");

    ast_free(expression);

    /* Integer plus integer. */
    expression = make_binop(
        "+",
        make_int_literal(5, 1),
        make_int_literal(3, 1),
        1
    );

    result = symtab_check_expression(
        &table, expression, error, sizeof(error)
    );

    CHECK(result == TYPE_INT,
          "Accept integer addition");

    ast_free(expression);

    /* Integer plus float. */
    expression = make_binop(
        "+",
        make_int_literal(5, 1),
        make_float_literal(2.5f, 1),
        1
    );

    result = symtab_check_expression(
        &table, expression, error, sizeof(error)
    );

    CHECK(result == TYPE_FLOAT,
          "Promote integer and float arithmetic to float");

    ast_free(expression);

    /* Boolean AND Boolean. */
    expression = make_binop(
        "&&",
        make_bool_literal(1, 1),
        make_bool_literal(0, 1),
        1
    );

    result = symtab_check_expression(
        &table, expression, error, sizeof(error)
    );

    CHECK(result == TYPE_BOOL,
          "Accept Boolean AND operation");

    ast_free(expression);

    /* Reject Boolean arithmetic. */
    expression = make_binop(
        "+",
        make_bool_literal(1, 1),
        make_bool_literal(0, 1),
        1
    );

    result = symtab_check_expression(
        &table, expression, error, sizeof(error)
    );

    CHECK(result == TYPE_ERROR,
          "Reject arithmetic using Boolean operands");

    ast_free(expression);

    /* Reject undeclared identifier. */
    expression = make_identifier("unknownVariable", 1);

    result = symtab_check_expression(
        &table, expression, error, sizeof(error)
    );

    CHECK(result == TYPE_ERROR,
          "Reject use of an undeclared identifier");

    CHECK(strstr(error, "not declared") != NULL,
          "Provide an undeclared identifier error message");

    ast_free(expression);

    symtab_free(&table);
}

/* ---------------------------------------------------------
 * TEST 3: ASSIGNMENT TYPE COMPATIBILITY
 * --------------------------------------------------------- */

static void test_assignment_compatibility(void)
{
    CHECK(symtab_can_assign(TYPE_INT, TYPE_INT),
          "Allow integer assigned to integer");

    CHECK(symtab_can_assign(TYPE_FLOAT, TYPE_FLOAT),
          "Allow float assigned to float");

    CHECK(symtab_can_assign(TYPE_FLOAT, TYPE_INT),
          "Allow integer-to-float widening");

    CHECK(!symtab_can_assign(TYPE_INT, TYPE_FLOAT),
          "Reject float-to-integer narrowing");

    CHECK(symtab_can_assign(TYPE_BOOL, TYPE_BOOL),
          "Allow Boolean assigned to Boolean");

    CHECK(!symtab_can_assign(TYPE_INT, TYPE_BOOL),
          "Reject Boolean assigned to integer");

    CHECK(!symtab_can_assign(TYPE_VOID, TYPE_INT),
          "Reject assignment to void type");

    CHECK(!symtab_can_assign(TYPE_INT, TYPE_VOID),
          "Reject void expression assigned to integer");

    CHECK(!symtab_can_assign(TYPE_ERROR, TYPE_INT),
          "Reject assignment involving error type");

    CHECK(!symtab_can_assign(TYPE_INT, TYPE_ERROR),
          "Reject assignment from error expression");
}

/* ---------------------------------------------------------
 * TEST 4: FUNCTION DECLARATIONS AND SIGNATURES
 * --------------------------------------------------------- */

static void test_function_signatures(void)
{
    SymbolTable table;

    DataType parameters[2] = {
        TYPE_INT,
        TYPE_FLOAT
    };

    ASTNode *arguments[2];

    char error[256];

    symtab_init(&table);

    CHECK(symtab_declare_function(
              &table,
              "calculate",
              TYPE_FLOAT,
              parameters,
              2),
          "Declare function with two parameters");

    CHECK(symtab_lookup_function(&table, "calculate") != NULL,
          "Find declared function");

    CHECK(symtab_lookup_function(&table, "calculate")->type
              == TYPE_FLOAT,
          "Store function return type");

    CHECK(symtab_lookup_function(&table, "calculate")->parameter_count
              == 2,
          "Store function parameter count");

    CHECK(!symtab_declare_function(
              &table,
              "calculate",
              TYPE_INT,
              parameters,
              2),
          "Reject duplicate function declaration");

    /* Valid arguments. */
    arguments[0] = make_int_literal(5, 1);
    arguments[1] = make_float_literal(2.5f, 1);

    CHECK(arguments[0] != NULL && arguments[1] != NULL,
          "Create valid function-call arguments");

    if (arguments[0] != NULL && arguments[1] != NULL) {
        CHECK(symtab_check_function_call(
                  &table,
                  "calculate",
                  (const ASTNode *const *)arguments,
                  2,
                  error,
                  sizeof(error)),
              "Accept function call with correct arguments");

        ast_free(arguments[0]);
        ast_free(arguments[1]);
    } else {
        ast_free(arguments[0]);
        ast_free(arguments[1]);
    }

    /* Incorrect number of arguments. */
    CHECK(!symtab_check_function_call(
              &table,
              "calculate",
              NULL,
              0,
              error,
              sizeof(error)),
          "Reject function call with incorrect argument count");

    CHECK(strstr(error, "expects 2") != NULL,
          "Report incorrect function argument count");

    /* Incorrect argument type. */
    arguments[0] = make_bool_literal(1, 1);
    arguments[1] = make_float_literal(2.5f, 1);

    if (arguments[0] != NULL && arguments[1] != NULL) {
        CHECK(!symtab_check_function_call(
                  &table,
                  "calculate",
                  (const ASTNode *const *)arguments,
                  2,
                  error,
                  sizeof(error)),
              "Reject function call with incompatible argument type");

        ast_free(arguments[0]);
        ast_free(arguments[1]);
    } else {
        ast_free(arguments[0]);
        ast_free(arguments[1]);
        CHECK(0, "Create incompatible function-call arguments");
    }

    CHECK(!symtab_check_function_call(
              &table,
              "missingFunction",
              NULL,
              0,
              error,
              sizeof(error)),
          "Reject call to undeclared function");

    symtab_free(&table);
}

/* ---------------------------------------------------------
 * TEST 5: INVALID DECLARATIONS
 * --------------------------------------------------------- */

static void test_invalid_declarations(void)
{
    SymbolTable table;

    DataType valid_parameter = TYPE_INT;
    DataType void_parameter = TYPE_VOID;
    DataType error_parameter = TYPE_ERROR;
    DataType invalid_parameter = (DataType)99;

    symtab_init(&table);

    CHECK(!symtab_declare_variable(
              &table, "voidVariable", TYPE_VOID),
          "Reject void variable declaration");

    CHECK(!symtab_declare_variable(
              &table, "errorVariable", TYPE_ERROR),
          "Reject error-type variable declaration");

    CHECK(!symtab_declare_variable(
              &table, "invalidVariable", (DataType)99),
          "Reject invalid variable type");

    CHECK(!symtab_declare_function(
              &table, "badFunction", TYPE_ERROR, NULL, 0),
          "Reject function with error return type");

    CHECK(!symtab_declare_function(
              &table, "voidParameterFunction", TYPE_INT,
              &void_parameter, 1),
          "Reject void function parameter");

    CHECK(!symtab_declare_function(
              &table, "errorParameterFunction", TYPE_INT,
              &error_parameter, 1),
          "Reject error-type function parameter");

    CHECK(!symtab_declare_function(
              &table, "invalidParameterFunction", TYPE_INT,
              &invalid_parameter, 1),
          "Reject invalid function parameter type");

    CHECK(!symtab_declare_function(
              &table, "missingParameters", TYPE_INT, NULL, 1),
          "Reject missing parameter type array");

    CHECK(symtab_declare_function(
              &table, "validVoidFunction", TYPE_VOID, NULL, 0),
          "Allow a void function without parameters");

     CHECK(symtab_enter_scope(&table),
          "Enter local scope for function declaration test");

    CHECK(!symtab_declare_function(
              &table, "localOnlyFunction", TYPE_INT,
              &valid_parameter, 1),
          "Reject function declaration inside local scope");

    symtab_exit_scope(&table);

    symtab_free(&table);
}

/* ---------------------------------------------------------
 * TEST 6: FUNCTION CALLS INSIDE EXPRESSIONS
 * --------------------------------------------------------- */

static void test_function_calls_in_expressions(void)
{
    SymbolTable table;

    DataType parameters[2] = {
        TYPE_INT,
        TYPE_FLOAT
    };

    ASTNode **arguments;
    ASTNode *expression;

    char error[256];
    DataType result;

    symtab_init(&table);

    CHECK(symtab_declare_function(
              &table,
              "calculate",
              TYPE_FLOAT,
              parameters,
              2),
          "Declare function for expression-level call tests");

    /* Valid function call. */
    arguments = create_arguments(2);

    if (arguments == NULL) {
        CHECK(0, "Allocate valid function-call arguments");
    } else {
        arguments[0] = make_int_literal(5, 1);
        arguments[1] = make_float_literal(2.5f, 1);

        if (arguments[0] == NULL || arguments[1] == NULL) {
            ast_free(arguments[0]);
            ast_free(arguments[1]);
            free(arguments);

            CHECK(0, "Create function-call argument nodes");
        } else {
            expression = make_call(
                "calculate",
                arguments,
                2,
                1
            );

            if (expression != NULL) {
                result = symtab_check_expression(
                    &table,
                    expression,
                    error,
                    sizeof(error)
                );

                CHECK(result == TYPE_FLOAT,
                      "Accept a valid function call as an expression");

                ast_free(expression);
            } else {
                ast_free(arguments[0]);
                ast_free(arguments[1]);
                free(arguments);

                CHECK(0, "Create a valid function-call AST");
            }
        }
    }

    /* Incorrect number of arguments. */
    arguments = create_arguments(1);

    if (arguments == NULL) {
        CHECK(0, "Allocate incorrect-arity function-call arguments");
    } else {
        arguments[0] = make_int_literal(5, 1);

        if (arguments[0] == NULL) {
            free(arguments);

            CHECK(0, "Create incorrect-arity argument node");
        } else {
            expression = make_call(
                "calculate",
                arguments,
                1,
                1
            );

            if (expression != NULL) {
                result = symtab_check_expression(
                    &table,
                    expression,
                    error,
                    sizeof(error)
                );

                CHECK(result == TYPE_ERROR &&
                      strstr(error, "expects 2") != NULL,
                      "Reject expression-level function call with incorrect arity");

                ast_free(expression);
            } else {
                ast_free(arguments[0]);
                free(arguments);

                CHECK(0, "Create incorrect-arity function-call AST");
            }
        }
    }

    symtab_free(&table);
}

/* ---------------------------------------------------------
 * MAIN TEST RUNNER
 * --------------------------------------------------------- */

int main(void)
{
    printf("\n");
    printf("============================================\n");
    printf(" CALCPlus Symbol Table and Type Checker Tests\n");
    printf("============================================\n\n");

    test_symbol_table_scopes();
    test_expression_types();
    test_assignment_compatibility();
    test_function_signatures();
    test_invalid_declarations();
    test_function_calls_in_expressions();

    printf("\n============================================\n");
    printf(" TEST SUMMARY\n");
    printf("============================================\n");

    printf("Passed: %d\n", passed);
    printf("Failed: %d\n", failed);
    printf("Total:  %d\n", passed + failed);

    if (failed == 0) {
        printf("\nAll tests passed.\n");
        return 0;
    }

    printf("\nSome tests failed.\n");
    return 1;
}
