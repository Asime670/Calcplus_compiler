
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/ir.h"

/*
 * Test valid infix-to-postfix conversions.
 */
int run_postfix_test(const char *infix, const char *expected)
{
    char *actual = ir_generate_postfix(infix);

    if (actual == NULL) {
        printf("FAIL: %s (conversion returned NULL)\n", infix);
        return 1;
    }

    if (strcmp(actual, expected) == 0) {
        printf("PASS: %s -> %s\n", infix, actual);
        free(actual);
        return 0;
    }

    printf("FAIL: %s\n", infix);
    printf("Expected: %s\n", expected);
    printf("Actual:   %s\n", actual);

    free(actual);
    return 1;
}

/*
 * Test invalid expressions.
 * Invalid expressions are expected to return NULL.
 */
int run_invalid_postfix_test(const char *infix)
{
    char *actual = ir_generate_postfix(infix);

    if (actual == NULL) {
        printf("PASS: Invalid expression rejected\n");
        return 0;
    }

    printf("FAIL: Invalid expression was accepted: %s\n", infix);

    free(actual);
    return 1;
}

int main(void)
{
    int failures = 0;

    printf("POSTFIX CONVERSION TESTS\n");
    printf("========================\n");

    /* Basic arithmetic */
    failures += run_postfix_test("a + b", "a b +");
    failures += run_postfix_test("a + b * c", "a b c * +");
    failures += run_postfix_test("(a + b) * c", "a b + c *");
    failures += run_postfix_test("a - b / c", "a b c / -");

    /* Operator associativity */
    failures += run_postfix_test("a - b - c", "a b - c -");
    failures += run_postfix_test("a / b * c", "a b / c *");

    /* Nested and overriding parentheses */
    failures += run_postfix_test("a * (b + c)", "a b c + *");
    failures += run_postfix_test(
        "((a + b) * (c - d))",
        "a b + c d - *"
    );


    /* Exponentiation and operator associativity */
    failures += run_postfix_test("a ^ b ^ c", "a b c ^ ^");

    /* Unary operators */
    failures += run_postfix_test("-a ^ b", "a b ^ u-");
    failures += run_postfix_test("a ^ -b", "a b u- ^");
    failures += run_postfix_test("a + -b", "a b u- +");
    failures += run_postfix_test("--a", "a u- u-");

    /* Boolean expressions */
    failures += run_postfix_test("!(a && b)", "a b && !");
    failures += run_postfix_test(
        "a <= b || c != d",
        "a b <= c d != ||"
    );

    /* Invalid expressions */
    printf("\nINVALID EXPRESSION TESTS\n");
    printf("========================\n");

    failures += run_invalid_postfix_test("");
    failures += run_invalid_postfix_test("a +");
    failures += run_invalid_postfix_test("(a + b");
    failures += run_invalid_postfix_test("a + b)");
    failures += run_invalid_postfix_test("a * / b");

    failures += run_invalid_postfix_test("()");
    failures += run_invalid_postfix_test("a b");
    failures += run_invalid_postfix_test("a &&");
    failures += run_invalid_postfix_test("a + * b");
    failures += run_invalid_postfix_test("a < = b");


    printf("\n========================\n");

    if (failures == 0) {
        printf("All tests passed!\n");
    } else {
        printf("%d test(s) failed.\n", failures);
    }

    return failures == 0 ? 0 : 1;
}
