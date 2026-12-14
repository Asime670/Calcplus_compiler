
#ifndef IR_H
#define IR_H

#include "ast.h"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>

/* Maximum sizes for IR fields */
#define IR_MAX_OPERATOR 16
#define IR_MAX_OPERAND 128

/* Represents one Three-Address Code instruction */
typedef struct {
    char op[IR_MAX_OPERATOR];
    char arg1[IR_MAX_OPERAND];
    char arg2[IR_MAX_OPERAND];
    char result[IR_MAX_OPERAND];
} Quadruple;

/* Stores all generated quadruples */
typedef struct {
    Quadruple *items;
    size_t count;
    size_t capacity;
    unsigned int next_temp;
} IRProgram;

/* Intermediate Representation management */
void ir_init(IRProgram *program);
void ir_free(IRProgram *program);

/* Temporary variable generation */
int ir_new_temp(IRProgram *program, char *buffer, size_t size);

/* Add a quadruple instruction */
int ir_add_quad(
    IRProgram *program,
    const char *op,
    const char *arg1,
    const char *arg2,
    const char *result
);

/* Postfix generation */
char *ir_generate_postfix(const char *infix);

/*
 * Generate Three-Address Code from an AST expression.
 *
 * Returns 1 on success and 0 on failure.
 * result receives the final operand or temporary name.
 */
int ir_generate_expression(
    IRProgram *program,
    const ASTNode *node,
    char *result,
    size_t result_size
);

/*
 * Generate TAC for an assignment statement.
 *
 * Example: total = a + b
 *
 * Returns 1 on success and 0 on failure.
 */
int ir_generate_assignment(
    IRProgram *program,
    const char *target,
    const ASTNode *expression
);

/*
 * Generate TAC for a print statement.
 */
int ir_generate_print(
    IRProgram *program,
    const ASTNode *expression
);

/*
 * Generate TAC for a return statement.
 */
int ir_generate_return(
    IRProgram *program,
    const ASTNode *expression
);

/* Terminal output */
void ir_print_postfix(const char *postfix);
void ir_print_quadruples(const IRProgram *program);

/* File output */
int ir_write_postfix(const char *postfix, const char *filename);
int ir_write_quadruples(
    const IRProgram *program,
    const char *filename
);

#endif
