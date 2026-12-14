
#include <stdio.h>
#include <string.h>

#include "../src/ir.h"

/* Count successful and failed checks. */
static int passed = 0;
static int failed = 0;

/* Compare a generated quadruple with expected values. */
static void check_quad(
    const IRProgram *program,
    size_t index,
    const char *op,
    const char *arg1,
    const char *arg2,
    const char *result
) {
    if (index >= program->count) {
        printf("FAIL: Missing quadruple at index %zu\n", index);
        failed++;
        return;
    }

    Quadruple *quad = &program->items[index];

    if (strcmp(quad->op, op) == 0 &&
        strcmp(quad->arg1, arg1) == 0 &&
        strcmp(quad->arg2, arg2) == 0 &&
        strcmp(quad->result, result) == 0) {
        printf("PASS: Quadruple %zu\n", index);
        passed++;
    } else {
        printf("FAIL: Quadruple %zu does not match\n", index);
        failed++;
    }
}

/* Test assignment: total = a + b */
static void test_assignment(void) {
    IRProgram program;
    ir_init(&program);

    ASTNode *expression = make_binop(
        "+",
        make_identifier("a", 1),
        make_identifier("b", 1),
        1
    );

    if (expression == NULL ||
        !ir_generate_assignment(&program, "total", expression)) {
        printf("FAIL: Assignment generation\n");
        failed++;
    } else {
        check_quad(&program, 0, "+", "a", "b", "t1");
        check_quad(&program, 1, "=", "t1", "", "total");
    }

    ast_free(expression);
    ir_free(&program);
}

/* Test print(a + b). */
static void test_print(void) {
    IRProgram program;
    ir_init(&program);

    ASTNode *expression = make_binop(
        "+",
        make_identifier("a", 1),
        make_identifier("b", 1),
        1
    );

    if (expression == NULL ||
        !ir_generate_print(&program, expression)) {
        printf("FAIL: Print generation\n");
        failed++;
    } else {
        check_quad(&program, 0, "+", "a", "b", "t1");
        check_quad(&program, 1, "print", "t1", "", "");
    }

    ast_free(expression);
    ir_free(&program);
}

/* Test return(a + b). */
static void test_return(void) {
    IRProgram program;
    ir_init(&program);

    ASTNode *expression = make_binop(
        "+",
        make_identifier("a", 1),
        make_identifier("b", 1),
        1
    );

    if (expression == NULL ||
        !ir_generate_return(&program, expression)) {
        printf("FAIL: Return generation\n");
        failed++;
    } else {
        check_quad(&program, 0, "+", "a", "b", "t1");
        check_quad(&program, 1, "return", "t1", "", "");
    }

    ast_free(expression);
    ir_free(&program);
}

int main(void) {
    printf("\n=== Statement Generation Tests ===\n");

    test_assignment();
    test_print();
    test_return();

    printf("\n=== Test Summary ===\n");
    printf("Passed: %d\n", passed);
    printf("Failed: %d\n", failed);

    return failed == 0 ? 0 : 1;
}
