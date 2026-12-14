
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/ir.h"

/*
 * CALCPlus Compiler
 * AST-to-Three-Address Code Tests
 *
 * These tests verify that AST expressions are correctly
 * translated into Intermediate Representation quadruples.
 */

static int tests_passed = 0;
static int tests_failed = 0;

/* Compare one generated quadruple with expected values. */
static void check_quad(
    const IRProgram *program,
    size_t index,
    const char *op,
    const char *arg1,
    const char *arg2,
    const char *result)
{
    if (index >= program->count) {
        printf("FAIL: Missing quadruple at index %zu\n", index);
        tests_failed++;
        return;
    }

    const Quadruple *quad = &program->items[index];

    if (strcmp(quad->op, op) == 0 &&
        strcmp(quad->arg1, arg1) == 0 &&
        strcmp(quad->arg2, arg2) == 0 &&
        strcmp(quad->result, result) == 0) {

        tests_passed++;

    } else {
        printf("FAIL: Incorrect quadruple at index %zu\n", index);
        printf("Expected: (%s, %s, %s, %s)\n",
               op, arg1, arg2, result);
        printf("Actual:   (%s, %s, %s, %s)\n",
               quad->op, quad->arg1,
               quad->arg2, quad->result);

        tests_failed++;
    }
}

/* Test literal and identifier expressions. */
static void test_literals_and_identifier(void)
{
    IRProgram program;
    char result[IR_MAX_OPERAND];

    ir_init(&program);

    ASTNode *integer = make_int_literal(25, 1);

    if (integer != NULL &&
        ir_generate_expression(&program, integer,
                               result, sizeof(result)) &&
        strcmp(result, "25") == 0 &&
        program.count == 0) {
        tests_passed++;
    } else {
        printf("FAIL: Integer literal generation\n");
        tests_failed++;
    }

    ast_free(integer);

    ASTNode *floating = make_float_literal(3.5f, 1);

    if (floating != NULL &&
        ir_generate_expression(&program, floating,
                               result, sizeof(result)) &&
        strcmp(result, "3.5") == 0 &&
        program.count == 0) {
        tests_passed++;
    } else {
        printf("FAIL: Floating-point literal generation\n");
        tests_failed++;
    }

    ast_free(floating);

    ASTNode *boolean = make_bool_literal(1, 1);

    if (boolean != NULL &&
        ir_generate_expression(&program, boolean,
                               result, sizeof(result)) &&
        strcmp(result, "true") == 0 &&
        program.count == 0) {
        tests_passed++;
    } else {
        printf("FAIL: Boolean literal generation\n");
        tests_failed++;
    }

    ast_free(boolean);

    ASTNode *identifier = make_identifier("total", 1);

    if (identifier != NULL &&
        ir_generate_expression(&program, identifier,
                               result, sizeof(result)) &&
        strcmp(result, "total") == 0 &&
        program.count == 0) {
        tests_passed++;
    } else {
        printf("FAIL: Identifier generation\n");
        tests_failed++;
    }

    ast_free(identifier);
    ir_free(&program);
}

/* Test a simple binary expression: a + b */
static void test_binary_expression(void)
{
    IRProgram program;
    char result[IR_MAX_OPERAND];

    ir_init(&program);

    ASTNode *left = make_identifier("a", 1);
    ASTNode *right = make_identifier("b", 1);

    ASTNode *expression = make_binop("+", left, right, 1);

    if (expression != NULL &&
        ir_generate_expression(&program, expression,
                               result, sizeof(result)) &&
        strcmp(result, "t1") == 0 &&
        program.count == 1) {

        tests_passed++;

        check_quad(&program, 0, "+", "a", "b", "t1");

    } else {
        printf("FAIL: Binary expression generation\n");
        tests_failed++;
    }

    ast_free(expression);
    ir_free(&program);
}

/* Test a nested expression: (a + b) * c */
static void test_nested_expression(void)
{
    IRProgram program;
    char result[IR_MAX_OPERAND];

    ir_init(&program);

    ASTNode *a = make_identifier("a", 1);
    ASTNode *b = make_identifier("b", 1);
    ASTNode *c = make_identifier("c", 1);

    ASTNode *addition = make_binop("+", a, b, 1);
    ASTNode *expression = make_binop("*", addition, c, 1);

    if (expression != NULL &&
        ir_generate_expression(&program, expression,
                               result, sizeof(result)) &&
        strcmp(result, "t2") == 0 &&
        program.count == 2) {

        tests_passed++;

        check_quad(&program, 0, "+", "a", "b", "t1");
        check_quad(&program, 1, "*", "t1", "c", "t2");

    } else {
        printf("FAIL: Nested expression generation\n");
        tests_failed++;
    }

    ast_free(expression);
    ir_free(&program);
}

/* Test a unary expression: -a */
static void test_unary_expression(void)
{
    IRProgram program;
    char result[IR_MAX_OPERAND];

    ir_init(&program);

    ASTNode *operand = make_identifier("a", 1);
    ASTNode *expression = make_unop("-", operand, 1);

    if (expression != NULL &&
        ir_generate_expression(&program, expression,
                               result, sizeof(result)) &&
        strcmp(result, "t1") == 0 &&
        program.count == 1) {

        tests_passed++;

        check_quad(&program, 0, "-", "a", "", "t1");

    } else {
        printf("FAIL: Unary expression generation\n");
        tests_failed++;
    }

    ast_free(expression);
    ir_free(&program);
}

/*
 * Test a function call:
 *
 * calculate(a, b + 2)
 *
 * Expected:
 * (+, b, 2, t1)
 * (param, a, , )
 * (param, t1, , )
 * (call, calculate, 2, t2)
 */
static void test_function_call(void)
{
    IRProgram program;
    char result[IR_MAX_OPERAND];

    ir_init(&program);

    ASTNode **arguments = calloc(2, sizeof(ASTNode *));

    if (arguments == NULL) {
        printf("FAIL: Function-call test allocation\n");
        tests_failed++;
        ir_free(&program);
        return;
    }

    arguments[0] = make_identifier("a", 1);

    ASTNode *b = make_identifier("b", 1);
    ASTNode *two = make_int_literal(2, 1);

    arguments[1] = make_binop("+", b, two, 1);

    if (arguments[0] == NULL || arguments[1] == NULL) {
        ast_free(arguments[0]);
        ast_free(arguments[1]);
        free(arguments);
        printf("FAIL: Function-call AST construction\n");
        tests_failed++;
        ir_free(&program);
        return;
    }

    ASTNode *call = make_call("calculate", arguments, 2, 1);

    if (call == NULL) {
        ast_free(arguments[0]);
        ast_free(arguments[1]);
        free(arguments);
        printf("FAIL: Function-call AST construction\n");
        tests_failed++;
        ir_free(&program);
        return;
    }

    if (ir_generate_expression(&program, call,
                               result, sizeof(result)) &&
        strcmp(result, "t2") == 0 &&
        program.count == 4) {

        tests_passed++;

        check_quad(&program, 0, "+", "b", "2", "t1");
        check_quad(&program, 1, "param", "a", "", "");
        check_quad(&program, 2, "param", "t1", "", "");
        check_quad(&program, 3, "call", "calculate", "2", "t2");

    } else {
        printf("FAIL: Function-call generation\n");
        tests_failed++;
    }

    ast_free(call);
    ir_free(&program);
}

/* Test a function call with no arguments. */
static void test_empty_function_call(void)
{
    IRProgram program;
    char result[IR_MAX_OPERAND];

    ir_init(&program);

    ASTNode *call = make_call("getValue", NULL, 0, 1);

    if (call != NULL &&
        ir_generate_expression(&program, call,
                               result, sizeof(result)) &&
        strcmp(result, "t1") == 0 &&
        program.count == 1) {

        tests_passed++;

        check_quad(&program, 0, "call", "getValue", "0", "t1");

    } else {
        printf("FAIL: Empty function-call generation\n");
        tests_failed++;
    }

    ast_free(call);
    ir_free(&program);
}

/* Test rollback when expression generation fails. */
static void test_failure_rollback(void)
{
    IRProgram program;
    char result[IR_MAX_OPERAND];

    ir_init(&program);

    ASTNode *left = make_identifier("a", 1);

    /* A malformed binary node with a missing right operand. */
    ASTNode *expression = make_binop("+", left, NULL, 1);

    if (expression == NULL) {
        /*
         * make_binop rejects a NULL child.
         * Create a malformed node directly for this test.
         */
        expression = calloc(1, sizeof(ASTNode));

        if (expression == NULL) {
            printf("FAIL: Rollback test allocation\n");
            tests_failed++;
            ast_free(left);
            ir_free(&program);
            return;
        }

        expression->type = AST_BINARY_OP;
        expression->data.binary.operator = malloc(2);

        if (expression->data.binary.operator == NULL) {
            printf("FAIL: Rollback test allocation\n");
            tests_failed++;
            free(expression);
            ast_free(left);
            ir_free(&program);
            return;
        }

        strcpy(expression->data.binary.operator, "+");
        expression->data.binary.left = left;
        expression->data.binary.right = NULL;
    }

    if (!ir_generate_expression(&program, expression,
                                result, sizeof(result)) &&
        program.count == 0 &&
        program.next_temp == 1 &&
        result[0] == '\0') {

        tests_passed++;

    } else {
        printf("FAIL: Expression failure rollback\n");
        tests_failed++;
    }

    ast_free(expression);
    ir_free(&program);
}
/* Test assignment generation: total = a + b */
static void test_assignment_generation(void)
{
    IRProgram program;
    ir_init(&program);

    ASTNode *a = make_identifier("a", 1);
    ASTNode *b = make_identifier("b", 1);
    ASTNode *expression = make_binop("+", a, b, 1);

    if (expression != NULL &&
        ir_generate_assignment(&program, "total", expression) &&
        program.count == 2) {

        tests_passed++;

        check_quad(&program, 0, "+", "a", "b", "t1");
        check_quad(&program, 1, "=", "t1", "", "total");

    } else {
        printf("FAIL: Assignment generation\n");
        tests_failed++;
    }

    ast_free(expression);
    ir_free(&program);
}

/* Test print generation: print(total) */
static void test_print_generation(void)
{
    IRProgram program;
    ir_init(&program);

    ASTNode *expression = make_identifier("total", 1);

    if (expression != NULL &&
        ir_generate_print(&program, expression) &&
        program.count == 1) {

        tests_passed++;

        check_quad(&program, 0, "print", "total", "", "");

    } else {
        printf("FAIL: Print generation\n");
        tests_failed++;
    }

    ast_free(expression);
    ir_free(&program);
}

/* Test return generation: return result */
static void test_return_generation(void)
{
    IRProgram program;
    ir_init(&program);

    ASTNode *expression = make_identifier("result", 1);

    if (expression != NULL &&
        ir_generate_return(&program, expression) &&
        program.count == 1) {

        tests_passed++;

        check_quad(&program, 0, "return", "result", "", "");

    } else {
        printf("FAIL: Return generation\n");
        tests_failed++;
    }

    ast_free(expression);
    ir_free(&program);
}
int main(void)
{
    printf("\nCALCPlus AST-to-TAC Tests\n");
    printf("=========================\n");

    test_literals_and_identifier();
    test_binary_expression();
    test_nested_expression();
    test_unary_expression();
    test_function_call();
    test_empty_function_call();
    test_failure_rollback();
    test_assignment_generation();
    test_print_generation();
    test_return_generation();

    printf("\n=========================\n");
    printf("Checks passed: %d\n", tests_passed);
    printf("Checks failed: %d\n", tests_failed);
    printf("=========================\n");

    return tests_failed == 0 ? 0 : 1;
}
