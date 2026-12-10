
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/ir.h"

/*
 * Test the infix-to-postfix conversion function.
 * Each test compares the actual result with the expected result.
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

int main(void)
{
    int failures = 0;

    printf("POSTFIX CONVERSION TESTS\n");
    printf("========================\n");

    failures += run_postfix_test("a + b", "a b +");
    failures += run_postfix_test("a + b * c", "a b c * +");
    failures += run_postfix_test("(a + b) * c", "a b + c *");
    failures += run_postfix_test("a - b / c", "a b c / -");

    /* Test left-to-right associativity */
failures += run_postfix_test("a - b - c", "a b - c -");
failures += run_postfix_test("a / b * c", "a b / c *");

/* Test nested and overriding parentheses */
failures += run_postfix_test("a * (b + c)", "a b c + *");
failures += run_postfix_test("((a + b) * (c - d))", "a b + c d - *");

    printf("\n========================\n");

    if (failures == 0) {
        printf("All tests passed!\n");
    } else {
        printf("%d test(s) failed.\n", failures);
    }

    return failures == 0 ? 0 : 1;
}
