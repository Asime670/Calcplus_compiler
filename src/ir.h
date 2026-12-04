
#ifndef IR_H
#define IR_H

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
void ir_new_temp(IRProgram *program, char *buffer, size_t size);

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
