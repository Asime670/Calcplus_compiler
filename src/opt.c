
#include "opt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>

/* -------------------------------------------------
   HELPER FUNCTIONS
   ------------------------------------------------- */

/* Case-insensitive string comparison. */
static int str_equal(const char *a, const char *b)
{
    if (a == NULL || b == NULL)
        return 0;

    while (*a && *b) {
        if (tolower((unsigned char)*a) !=
            tolower((unsigned char)*b))
            return 0;

        a++;
        b++;
    }

    return *a == '\0' && *b == '\0';
}

/* Check whether a string represents a number. */
static int is_number(const char *text, double *value)
{
    char *end;
    double number;

    if (text == NULL || text[0] == '\0')
        return 0;

    errno = 0;
    number = strtod(text, &end);

    if (end == text || *end != '\0' || errno == ERANGE)
        return 0;

    if (!isfinite(number))
        return 0;

    if (value != NULL)
        *value = number;

    return 1;
}

/* Replace an instruction with an assignment. */
static void make_assignment(Quadruple *q, const char *value)
{
    snprintf(q->op, sizeof(q->op), "=");
    snprintf(q->arg1, sizeof(q->arg1), "%s", value);
    q->arg2[0] = '\0';
}

/* -------------------------------------------------
   BRANCH AND LABEL DETECTION
   ------------------------------------------------- */

/* Check whether an instruction defines a label. */
static int is_label(const Quadruple *q)
{
    return str_equal(q->op, "label");
}

/* Check whether an instruction is an unconditional jump. */
static int is_unconditional_jump(const Quadruple *q)
{
    return str_equal(q->op, "goto") ||
           str_equal(q->op, "jmp") ||
           str_equal(q->op, "jump");
}

/* Check whether an instruction is a conditional jump. */
static int is_conditional_jump(const Quadruple *q)
{
    return str_equal(q->op, "if") ||
           str_equal(q->op, "if<") ||
           str_equal(q->op, "if>") ||
           str_equal(q->op, "if<=") ||
           str_equal(q->op, "if>=") ||
           str_equal(q->op, "if==") ||
           str_equal(q->op, "if!=") ||
           str_equal(q->op, "if_goto") ||
           str_equal(q->op, "ifgoto");
}

/* Check whether an instruction terminates normal execution. */
static int is_return(const Quadruple *q)
{
    return str_equal(q->op, "return") ||
           str_equal(q->op, "ret");
}

/* Get the target label from a jump instruction. */
static const char *get_jump_target(const Quadruple *q)
{
    if (q->result[0] != '\0')
        return q->result;

    if (q->arg2[0] != '\0')
        return q->arg2;

    if (q->arg1[0] != '\0')
        return q->arg1;

    return NULL;
}

/* Get the name of a label instruction. */
static const char *get_label_name(const Quadruple *q)
{
    if (q->result[0] != '\0')
        return q->result;

    if (q->arg1[0] != '\0')
        return q->arg1;

    return NULL;
}

/* Find the instruction index belonging to a label. */
static int find_label(const IRProgram *program, const char *name)
{
    size_t i;

    if (name == NULL)
        return -1;

    for (i = 0; i < program->count; i++) {
        if (is_label(&program->items[i])) {
            const char *label = get_label_name(&program->items[i]);

            if (label != NULL && strcmp(label, name) == 0)
                return (int)i;
        }
    }

    return -1;
}

/* -------------------------------------------------
   BASIC BLOCK AND CONTROL FLOW GRAPH
   ------------------------------------------------- */

int opt_build_cfg(const IRProgram *program, ControlFlowGraph *cfg)
{
    size_t i;
    size_t block_count = 0;
    size_t *block_map = NULL;
    int *leaders = NULL;
    int *block_starts = NULL;

    if (program == NULL || cfg == NULL)
        return 0;

    cfg->blocks = NULL;
    cfg->count = 0;

    if (program->count == 0)
        return 1;

    /*
     * A leader is:
     * 1. The first instruction.
     * 2. The target of a jump.
     * 3. The instruction following a jump or return.
     */

    leaders = calloc(program->count, sizeof(int));

    if (leaders == NULL)
        return 0;

    leaders[0] = 1;

    for (i = 0; i < program->count; i++) {
        const Quadruple *q = &program->items[i];

        if (is_unconditional_jump(q) ||
            is_conditional_jump(q)) {

            const char *target = get_jump_target(q);
            int target_index = find_label(program, target);

            if (target_index >= 0)
                leaders[target_index] = 1;

            if (i + 1 < program->count)
                leaders[i + 1] = 1;
        }
        else if (is_return(q)) {
            if (i + 1 < program->count)
                leaders[i + 1] = 1;
        }
        else if (is_label(q)) {
            leaders[i] = 1;
        }
    }

    /* Count the number of Basic Blocks. */
    for (i = 0; i < program->count; i++) {
        if (leaders[i])
            block_count++;
    }

    cfg->blocks = calloc(block_count, sizeof(BasicBlock));
    block_map = malloc(program->count * sizeof(size_t));
    block_starts = malloc(block_count * sizeof(int));

    if (cfg->blocks == NULL ||
        block_map == NULL ||
        block_starts == NULL) {

        free(leaders);
        free(block_map);
        free(block_starts);
        opt_free_cfg(cfg);

        return 0;
    }

    cfg->count = block_count;

    /* Create the Basic Blocks. */
    {
        size_t current_block = 0;

        for (i = 0; i < program->count; i++) {
            if (leaders[i]) {
                if (current_block > 0)
                    cfg->blocks[current_block - 1].end = i - 1;

                cfg->blocks[current_block].start = i;
                block_starts[current_block] = (int)i;

                current_block++;
            }

            block_map[i] = current_block - 1;
        }

        cfg->blocks[block_count - 1].end =
            program->count - 1;
    }

    /* Construct the edges between Basic Blocks. */
    for (i = 0; i < block_count; i++) {
        BasicBlock *block = &cfg->blocks[i];

        const Quadruple *last =
            &program->items[block->end];

        int target_block = -1;

        /* Unconditional jump: only the target is reachable. */
        if (is_unconditional_jump(last)) {
            int target_index =
                find_label(program, get_jump_target(last));

            if (target_index >= 0)
                target_block = (int)block_map[target_index];

            if (target_block >= 0) {
                block->successors[block->successor_count++] =
                    target_block;
            }
        }

        /* Conditional jump: target and fall-through. */
        else if (is_conditional_jump(last)) {
            int target_index =
                find_label(program, get_jump_target(last));

            if (target_index >= 0)
                target_block = (int)block_map[target_index];

            if (target_block >= 0) {
                block->successors[block->successor_count++] =
                    target_block;
            }

            if (i + 1 < block_count &&
                block->successor_count < 2) {

                block->successors[block->successor_count++] =
                    (int)(i + 1);
            }
        }

        /* Return instructions have no outgoing edges. */
        else if (is_return(last)) {
            /* No successor. */
        }

        /* Normal block: execution continues to the next block. */
        else if (i + 1 < block_count) {
            block->successors[block->successor_count++] =
                (int)(i + 1);
        }
    }

    free(leaders);
    free(block_map);
    free(block_starts);

    return 1;
}

/* Release CFG memory. */
void opt_free_cfg(ControlFlowGraph *cfg)
{
    if (cfg == NULL)
        return;

    free(cfg->blocks);

    cfg->blocks = NULL;
    cfg->count = 0;
}

/* Display the Control Flow Graph. */
void opt_print_cfg(const ControlFlowGraph *cfg)
{
    size_t i;
    size_t j;

    if (cfg == NULL)
        return;

    printf("\nCONTROL FLOW GRAPH\n");
    printf("==================\n");

    for (i = 0; i < cfg->count; i++) {
        const BasicBlock *block = &cfg->blocks[i];

        printf("\nBasic Block B%zu\n", i);
        printf("Instructions: %zu to %zu\n",
               block->start, block->end);

        printf("Successors: ");

        if (block->successor_count == 0) {
            printf("None");
        }
        else {
            for (j = 0; j < block->successor_count; j++) {
                printf("B%d", block->successors[j]);

                if (j + 1 < block->successor_count)
                    printf(", ");
            }
        }

        printf("\n");
    }
}

/* -------------------------------------------------
   CONSTANT FOLDING
   ------------------------------------------------- */

size_t opt_constant_folding(IRProgram *program)
{
    size_t i;
    size_t optimizations = 0;

    if (program == NULL)
        return 0;

    for (i = 0; i < program->count; i++) {
        Quadruple *q = &program->items[i];

        double a;
        double b;
        double result;
        char buffer[IR_MAX_OPERAND];

        /* Both operands must be numeric constants. */
        if (!is_number(q->arg1, &a) ||
            !is_number(q->arg2, &b))
            continue;

        if (strcmp(q->op, "+") == 0) {
            result = a + b;
        }
        else if (strcmp(q->op, "-") == 0) {
            result = a - b;
        }
        else if (strcmp(q->op, "*") == 0) {
            result = a * b;
        }
        else if (strcmp(q->op, "/") == 0) {
            if (b == 0.0)
                continue;

            result = a / b;
        }
        else {
            continue;
        }

        if (!isfinite(result))
            continue;

        snprintf(buffer, sizeof(buffer), "%.15g", result);

        make_assignment(q, buffer);
        optimizations++;
    }

    return optimizations;
}

/* -------------------------------------------------
   ALGEBRAIC IDENTITY OPTIMISATION
   ------------------------------------------------- */

size_t opt_algebraic_identity(IRProgram *program)
{
    size_t i;
    size_t optimizations = 0;

    if (program == NULL)
        return 0;

    for (i = 0; i < program->count; i++) {
        Quadruple *q = &program->items[i];

        double a;
        double b;

        int first_is_number = is_number(q->arg1, &a);
        int second_is_number = is_number(q->arg2, &b);

        /* x + 0 = x */
        if (strcmp(q->op, "+") == 0 &&
            second_is_number && b == 0.0) {

            make_assignment(q, q->arg1);
            optimizations++;
        }

        /* 0 + x = x */
        else if (strcmp(q->op, "+") == 0 &&
                 first_is_number && a == 0.0) {

            make_assignment(q, q->arg2);
            optimizations++;
        }

        /* x - 0 = x */
        else if (strcmp(q->op, "-") == 0 &&
                 second_is_number && b == 0.0) {

            make_assignment(q, q->arg1);
            optimizations++;
        }

        /* x * 1 = x */
        else if (strcmp(q->op, "*") == 0 &&
                 second_is_number && b == 1.0) {

            make_assignment(q, q->arg1);
            optimizations++;
        }

        /* 1 * x = x */
        else if (strcmp(q->op, "*") == 0 &&
                 first_is_number && a == 1.0) {

            make_assignment(q, q->arg2);
            optimizations++;
        }

        /* x * 0 = 0 */
        else if (strcmp(q->op, "*") == 0 &&
                 second_is_number && b == 0.0) {

            make_assignment(q, "0");
            optimizations++;
        }

        /* 0 * x = 0 */
        else if (strcmp(q->op, "*") == 0 &&
                 first_is_number && a == 0.0) {

            make_assignment(q, "0");
            optimizations++;
        }

        /* x / 1 = x */
        else if (strcmp(q->op, "/") == 0 &&
                 second_is_number && b == 1.0) {

            make_assignment(q, q->arg1);
            optimizations++;
        }
    }

    return optimizations;
}

/* -------------------------------------------------
   ALGEBRAIC IDENTITY OPTIMISATION
   ------------------------------------------------- */

size_t opt_algebraic_identity(IRProgram *program)
{
    size_t i;
    size_t optimizations = 0;

    if (program == NULL)
        return 0;

    for (i = 0; i < program->count; i++) {
        Quadruple *q = &program->items[i];

        double a;
        double b;

        int first_is_number = is_number(q->arg1, &a);
        int second_is_number = is_number(q->arg2, &b);

        /* x + 0 = x */
        if (strcmp(q->op, "+") == 0 &&
            second_is_number && b == 0.0) {

            make_assignment(q, q->arg1);
            optimizations++;
        }

        /* 0 + x = x */
        else if (strcmp(q->op, "+") == 0 &&
                 first_is_number && a == 0.0) {

            make_assignment(q, q->arg2);
            optimizations++;
        }

        /* x - 0 = x */
        else if (strcmp(q->op, "-") == 0 &&
                 second_is_number && b == 0.0) {

            make_assignment(q, q->arg1);
            optimizations++;
        }

        /* x * 1 = x */
        else if (strcmp(q->op, "*") == 0 &&
                 second_is_number && b == 1.0) {

            make_assignment(q, q->arg1);
            optimizations++;
        }

        /* 1 * x = x */
        else if (strcmp(q->op, "*") == 0 &&
                 first_is_number && a == 1.0) {

            make_assignment(q, q->arg2);
            optimizations++;
        }

        /* x * 0 = 0 */
        else if (strcmp(q->op, "*") == 0 &&
                 second_is_number && b == 0.0) {

            make_assignment(q, "0");
            optimizations++;
        }

        /* 0 * x = 0 */
        else if (strcmp(q->op, "*") == 0 &&
                 first_is_number && a == 0.0) {

            make_assignment(q, "0");
            optimizations++;
        }

        /* x / 1 = x */
        else if (strcmp(q->op, "/") == 0 &&
                 second_is_number && b == 1.0) {

            make_assignment(q, q->arg1);
            optimizations++;
        }
    }

    return optimizations;
}

/* -------------------------------------------------
   COMPLETE OPTIMISATION PROCESS
   ------------------------------------------------- */

size_t opt_optimize(IRProgram *program)
{
    size_t total = 0;

    if (program == NULL)
        return 0;

    total += opt_constant_folding(program);
    total += opt_algebraic_identity(program);

    return total;
}

