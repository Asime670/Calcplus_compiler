
/*
 * ir.c
 * ----
 * Implementation of the Intermediate Representation (IR)
 * module for the Calcplus compiler.
 *
 * This file currently implements the core storage operations
 * required by the IR generator:
 *
 * 1. Initialize an IR program.
 * 2. Release allocated memory.
 * 3. Generate unique temporary variables.
 * 4. Store quadruple instructions.
 *
//  postfix convertion is implemented in this file using the
//  shunting yard algorithm.

//  complete three-Address Code (TAC) generation will be
// implementated in subsequent milestones.

#include <ctype.h>
#include "ir.h"
#include <string.h>
#include <stdint.h>


/*
 * copy_field()
 * ------------
 * Safely copies a string into a fixed-size destination field.
 *
 * This helper ensures that strings do not exceed the available
 * buffer size and that the destination is null-terminated.
 *
 * destination - Field receiving the copied string.
 * source      - String to copy.
 * destination_size - Maximum capacity of the destination.
 */
static void copy_field(char *destination,
                       const char *source,
                       size_t destination_size)
{
    if (destination == NULL || destination_size == 0) {
        return;
    }

    if (source == NULL) {
        destination[0] = '\0';
        return;
    }

    snprintf(destination, destination_size, "%s", source);
}


/*
 * ir_init()
 * ---------
 * Initializes an IRProgram before instructions are generated.
 *
 * An initial capacity of eight quadruples is allocated.
 * The array can grow later when more instructions are added.
 *
 * program - IR program to initialize.
 */
void ir_init(IRProgram *program)
{
    if (program == NULL) {
        return;
    }

    program->count = 0;
    program->capacity = 8;
    program->next_temp = 1;

    program->items = malloc(program->capacity * sizeof(Quadruple));

    /*
     * If memory allocation fails, reset capacity to zero.
     * This allows the caller to detect that initialization
     * did not successfully allocate storage.
     */
    if (program->items == NULL) {
        program->capacity = 0;
    }
}


/*
 * ir_free()
 * ---------
 * Releases all dynamically allocated memory belonging to
 * the IRProgram.
 *
 * After releasing memory, the structure is reset to an empty
 * state to avoid retaining invalid pointers.
 *
 * program - IR program whose memory should be released.
 */
void ir_free(IRProgram *program)
{
    if (program == NULL) {
        return;
    }

    free(program->items);

    program->items = NULL;
    program->count = 0;
    program->capacity = 0;
    program->next_temp = 1;
}


/*
 * ir_new_temp()
 * -------------
 * Generates a unique temporary variable name.
 *
 * Temporary variables are used to store intermediate results
 * during expression translation.
 *
 * Example:
 *     t1 = a + b
 *     t2 = t1 * c
 *
 * program - IR program containing the temporary counter.
 * buffer  - Destination buffer for the generated name.
 * size    - Size of the destination buffer.
 */
void ir_new_temp(IRProgram *program, char *buffer, size_t size)
{
    if (program == NULL || buffer == NULL || size == 0) {
        return;
    }

    snprintf(buffer, size, "t%u", program->next_temp);
    program->next_temp++;
}


/*
 * ir_add_quad()
 * -------------
 * Adds one quadruple instruction to the IR program.
 *
 * Each quadruple stores:
 *     Operation | First operand | Second operand | Result
 *
 * If the allocated array becomes full, its capacity is doubled
 * using realloc() to accommodate additional instructions.
 *
 * program - IR program receiving the instruction.
 * op      - Operation to perform.
 * arg1    - First operand.
 * arg2    - Second operand.
 * result  - Destination of the operation.
 *
 * Returns:
 *     1 when the quadruple is stored successfully.
 *     0 when an invalid argument or memory error occurs.
 */
int ir_add_quad(IRProgram *program,
                const char *op,
                const char *arg1,
                const char *arg2,
                const char *result)
{
    if (program == NULL || op == NULL || arg1 == NULL ||
        arg2 == NULL || result == NULL) {
        return 0;
    }

    /*
     * Check whether additional storage is required.
     * Double the capacity instead of reallocating for every
     * new instruction, reducing repeated memory operations.
     */
    if (program->count >= program->capacity) {

        size_t new_capacity;

        if (program->capacity == 0) {
            new_capacity = 8;
        } else {
            if (program->capacity > SIZE_MAX / 2) {
                return 0;
            }

            new_capacity = program->capacity * 2;
        }

        if (new_capacity > SIZE_MAX / sizeof(Quadruple)) {
            return 0;
        }

        Quadruple *new_items = realloc(
            program->items,
            new_capacity * sizeof(Quadruple)
        );

        /*
         * Do not overwrite the original pointer if realloc()
         * fails. The existing instructions remain available.
         */
        if (new_items == NULL) {
            return 0;
        }

        program->items = new_items;
        program->capacity = new_capacity;
    }

    /*
     * Store the instruction in the next available position.
     * copy_field() safely copies each component into its field.
     */
    Quadruple *quad = &program->items[program->count];

    copy_field(quad->op, op, sizeof(quad->op));
    copy_field(quad->arg1, arg1, sizeof(quad->arg1));
    copy_field(quad->arg2, arg2, sizeof(quad->arg2));
    copy_field(quad->result, result, sizeof(quad->result));

    /* Update the number of stored instructions. */
    program->count++;

    return 1;
}


/*
 * POSTFIX CONVERSION
 * ==================
 *
 * The following functions implement the Shunting Yard algorithm.
 * This algorithm converts infix expressions into postfix notation
 * while respecting operator precedence and associativity.
 *
 * Example:
 * Infix:  a + b * c
 * Postfix: a b c * +
 */


/*
 * operator_precedence()
 * ---------------------
 * Returns the precedence level of an operator.
 *
 * Operators with higher precedence are evaluated first.
 *
 * Precedence levels:
 *     ||                 1
 *     &&                 2
 *     ==, !=             3
 *     <, >, <=, >=       4
 *     +, -               5
 *     *, /, %            6
 *     Unary operators    7
 *     ^                  8
 */
static int operator_precedence(const char *op)
{
    if (strcmp(op, "||") == 0) return 1;
    if (strcmp(op, "&&") == 0) return 2;

    if (strcmp(op, "==") == 0 ||
        strcmp(op, "!=") == 0) return 3;

    if (strcmp(op, "<") == 0 ||
        strcmp(op, ">") == 0 ||
        strcmp(op, "<=") == 0 ||
        strcmp(op, ">=") == 0) return 4;

    if (strcmp(op, "+") == 0 ||
        strcmp(op, "-") == 0) return 5;

    if (strcmp(op, "*") == 0 ||
        strcmp(op, "/") == 0 ||
        strcmp(op, "%") == 0) return 6;

    if (strcmp(op, "u-") == 0 ||
        strcmp(op, "u+") == 0 ||
        strcmp(op, "!") == 0) return 7;

    if (strcmp(op, "^") == 0) return 8;

    return 0;
}


/*
 * is_right_associative()
 * ----------------------
 * Determines whether an operator is right-associative.
 *
 * Exponentiation and unary operators are right-associative.
 * Other supported binary operators are left-associative.
 */
static int is_right_associative(const char *op)
{
    return strcmp(op, "^") == 0 ||
           strcmp(op, "u-") == 0 ||
           strcmp(op, "u+") == 0 ||
           strcmp(op, "!") == 0;
}


/*
 * append_token()
 * --------------
 * Appends a token to the postfix output buffer.
 *
 * A space is inserted between tokens to make the resulting
 * postfix expression easy to read and process.
 *
 * output      - Destination buffer.
 * output_size - Total capacity of the buffer.
 * output_len  - Current number of characters in the output.
 * token       - Token to append.
 *
 * Returns 1 on success and 0 if there is insufficient space.
 */
static int append_token(char *output,
                        size_t output_size,
                        size_t *output_len,
                        const char *token)
{
    size_t token_len = strlen(token);
    size_t separator = (*output_len > 0) ? 1 : 0;

    if (separator + token_len + 1 > output_size - *output_len) {
        return 0;
    }

    if (separator) {
        output[(*output_len)++] = ' ';
    }

    memcpy(output + *output_len, token, token_len);
    *output_len += token_len;
    output[*output_len] = '\0';

    return 1;
}


/*
 * ir_generate_postfix()
 * ---------------------
 * Converts a textual infix expression into postfix notation.
 *
 * The function uses the Shunting Yard algorithm:
 *
 * 1. Operands are sent directly to the output.
 * 2. Operators are temporarily stored on a stack.
 * 3. Higher-precedence operators are processed first.
 * 4. Parentheses control the order of evaluation.
 * 5. Remaining operators are transferred to the output.
 *
 * Supported operands:
 *     Variable names and numeric literals.
 *
 * Supported operators:
 *     +  -  *  /  %  ^
 *     <  >  <= >= == !=
 *     && ||
 *     Unary +, unary -, !
 *
 * Returns:
 *     A dynamically allocated postfix string on success.
 *     NULL if the expression is invalid or memory allocation fails.
 *
 * IMPORTANT:
 *     The caller must release the returned string using free().
 */
char *ir_generate_postfix(const char *infix)
{
    if (infix == NULL) {
        return NULL;
    }

    size_t length = strlen(infix);

    if (length == 0 ||
        length > (SIZE_MAX - 2) / 2 ||
        length >= SIZE_MAX / sizeof(char[3]) - 1) {
        return NULL;
    }

    /* Allocate space for the postfix result. */
    size_t output_size = (length * 2) + 2;
    char *output = malloc(output_size);

    /* Allocate an operator stack based on input length. */
    char (*stack)[3] = malloc((length + 1) * sizeof(*stack));

    if (output == NULL || stack == NULL) {
        free(output);
        free(stack);
        return NULL;
    }

    output[0] = '\0';

    size_t output_len = 0;
    size_t top = 0;
    size_t i = 0;

    /* Tracks whether the next token should be an operand. */
    int expect_operand = 1;
    int has_token = 0;

    while (i < length) {

        unsigned char current = (unsigned char)infix[i];

        /* Ignore whitespace between tokens. */
        if (isspace(current)) {
            i++;
            continue;
        }

        /*
         * OPERAND HANDLING
         * ----------------
         * Recognize identifiers and numeric literals.
         */
        if (isalpha(current) || current == '_' ||
            isdigit(current) ||
            (current == '.' &&
             isdigit((unsigned char)infix[i + 1]))) {

            if (!expect_operand) {
                goto invalid_expression;
            }

            size_t start = i;

            /* Recognize variable names. */
            if (isalpha(current) || current == '_') {

                i++;

                while (isalnum((unsigned char)infix[i]) ||
                       infix[i] == '_') {
                    i++;
                }

            } else {

                /* Recognize integer and decimal numbers. */
                while (isdigit((unsigned char)infix[i])) {
                    i++;
                }

                if (infix[i] == '.') {
                    i++;

                    while (isdigit((unsigned char)infix[i])) {
                        i++;
                    }
                }

                /* Recognize an optional scientific exponent. */
                if (infix[i] == 'e' || infix[i] == 'E') {

                    i++;

                    if (infix[i] == '+' || infix[i] == '-') {
                        i++;
                    }

                    if (!isdigit((unsigned char)infix[i])) {
                        goto invalid_expression;
                    }

                    while (isdigit((unsigned char)infix[i])) {
                        i++;
                    }
                }
            }

            size_t token_len = i - start;

            char *token = malloc(token_len + 1);

            if (token == NULL) {
                goto invalid_expression;
            }

            memcpy(token, infix + start, token_len);
            token[token_len] = '\0';

            int success = append_token(
                output, output_size, &output_len, token
            );

            free(token);

            if (!success) {
                goto invalid_expression;
            }

            expect_operand = 0;
            has_token = 1;
            continue;
        }

        /*
         * OPENING PARENTHESIS
         * -------------------
         * Push '(' onto the operator stack.
         */
        if (current == '(') {

            if (!expect_operand || top >= length + 1) {
                goto invalid_expression;
            }

            strcpy(stack[top++], "(");

            expect_operand = 1;
            has_token = 1;
            i++;
            continue;
        }

        /*
         * CLOSING PARENTHESIS
         * -------------------
         * Pop operators until the matching '(' is found.
         */
        if (current == ')') {

            if (expect_operand) {
                goto invalid_expression;
            }

            while (top > 0 && strcmp(stack[top - 1], "(") != 0) {

                if (!append_token(output, output_size,
                                  &output_len, stack[--top])) {
                    goto invalid_expression;
                }
            }

            if (top == 0) {
                goto invalid_expression;
            }

            /* Remove the matching opening parenthesis. */
            top--;

            expect_operand = 0;
            i++;
            continue;
        }

        /*
         * OPERATOR HANDLING
         * -----------------
         * Recognize single-character and two-character operators.
         */
        char op[3] = {0};
        size_t operator_length = 1;

        if (i + 1 < length) {

            char pair[3] = {infix[i], infix[i + 1], '\0'};

            if (strcmp(pair, "==") == 0 ||
                strcmp(pair, "!=") == 0 ||
                strcmp(pair, "<=") == 0 ||
                strcmp(pair, ">=") == 0 ||
                strcmp(pair, "&&") == 0 ||
                strcmp(pair, "||") == 0) {

                strcpy(op, pair);
                operator_length = 2;
            }
        }

        if (operator_length == 1) {

            if (strchr("+-*/%^<>!", current) == NULL) {
                goto invalid_expression;
            }

            op[0] = (char)current;
            op[1] = '\0';
        }

        /*
         * Identify unary operators when an operand is expected.
         */
        if (expect_operand) {

            if (strcmp(op, "+") == 0) {
                strcpy(op, "u+");
            } else if (strcmp(op, "-") == 0) {
                strcpy(op, "u-");
            } else if (strcmp(op, "!") != 0) {
                goto invalid_expression;
            }

            if (top >= length + 1) {
                goto invalid_expression;
            }

            /*
             * Prefix unary operators are pushed directly.
             * This also correctly handles expressions such as
             * a ^ -b and -a ^ b.
             */
            strcpy(stack[top++], op);

        } else {

            if (strcmp(op, "!") == 0) {
                goto invalid_expression;
            }

            int current_precedence = operator_precedence(op);

            if (current_precedence == 0) {
                goto invalid_expression;
            }

            /*
             * Move operators with higher precedence to output.
             * Equal precedence is also popped for left-associative
             * operators, but not for right-associative operators.
             */
            while (top > 0 &&
                   strcmp(stack[top - 1], "(") != 0) {

                int stack_precedence =
                    operator_precedence(stack[top - 1]);

                if (stack_precedence > current_precedence ||
                    (stack_precedence == current_precedence &&
                     !is_right_associative(op))) {

                    if (!append_token(output, output_size,
                                      &output_len, stack[--top])) {
                        goto invalid_expression;
                    }

                } else {
                    break;
                }
            }

            if (top >= length + 1) {
                goto invalid_expression;
            }

            strcpy(stack[top++], op);
        }

        expect_operand = 1;
        i += operator_length;
    }

    /* Reject empty or incomplete expressions. */
    if (!has_token || expect_operand) {
        goto invalid_expression;
    }

    /*
     * Transfer all remaining operators to the output.
     * An opening parenthesis at this stage indicates a mismatch.
     */
    while (top > 0) {

        if (strcmp(stack[top - 1], "(") == 0) {
            goto invalid_expression;
        }

        if (!append_token(output, output_size,
                          &output_len, stack[--top])) {
            goto invalid_expression;
        }
    }

    free(stack);
    return output;


invalid_expression:

    /* Release all temporary memory before reporting failure. */
    free(stack);
    free(output);

    return NULL;
}



/* =========================================
   TERMINAL OUTPUT FUNCTIONS
   ========================================= */

/* Display a postfix expression in the terminal. */
void ir_print_postfix(const char *postfix)
{
    if (postfix == NULL) {
        printf("Postfix: Invalid expression\n");
        return;
    }

    printf("Postfix: %s\n", postfix);
}

/* Display all quadruples in the terminal. */
void ir_print_quadruples(const IRProgram *program)
{
    if (program == NULL) {
        printf("No IR program available.\n");
        return;
    }

    printf("\nTHREE-ADDRESS CODE (QUADRUPLES)\n");
    printf("---------------------------------------------\n");
    printf("No.\tOperator\tArg1\tArg2\tResult\n");
    printf("---------------------------------------------\n");

    for (size_t i = 0; i < program->count; i++) {
        const Quadruple *quad = &program->items[i];

        printf("%zu\t%s\t\t%s\t%s\t%s\n",
               i + 1,
               quad->op,
               quad->arg1,
               quad->arg2,
               quad->result);
    }
}

/* =========================================
   FILE OUTPUT FUNCTIONS
   ========================================= */

/* Save a postfix expression to a file. */
int ir_write_postfix(const char *postfix, const char *filename)
{
    if (postfix == NULL || filename == NULL) {
        return 0;
    }

    FILE *file = fopen(filename, "w");

    if (file == NULL) {
        return 0;
    }

    int success = fprintf(file, "Postfix: %s\n", postfix) >= 0;

    if (fclose(file) != 0) {
        success = 0;
    }

    return success;
}

/* Save generated quadruples to a file. */
int ir_write_quadruples(
    const IRProgram *program,
    const char *filename)
{
    if (program == NULL || filename == NULL) {
        return 0;
    }

    FILE *file = fopen(filename, "w");

    if (file == NULL) {
        return 0;
    }

    int success = fprintf(
        file,
        "THREE-ADDRESS CODE (QUADRUPLES)\n"
        "---------------------------------------------\n"
        "No.\tOperator\tArg1\tArg2\tResult\n"
    ) >= 0;

    for (size_t i = 0; success && i < program->count; i++) {
        const Quadruple *quad = &program->items[i];

        if (fprintf(file, "%zu\t%s\t\t%s\t%s\t%s\n",
                    i + 1,
                    quad->op,
                    quad->arg1,
                    quad->arg2,
                    quad->result) < 0) {
            success = 0;
        }
    }

    if (fclose(file) != 0) {
        success = 0;
    }

    return success;
}
