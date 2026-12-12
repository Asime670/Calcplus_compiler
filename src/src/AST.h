
#ifndef AST_H
#define AST_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Types of AST nodes */
typedef enum {
    AST_INT_LITERAL,
    AST_FLOAT_LITERAL,
    AST_BOOL_LITERAL,
    AST_IDENTIFIER,
    AST_BINARY_OP,
    AST_UNARY_OP,
    AST_FUNCTION_CALL
} ASTNodeType;

/* Forward declaration */
typedef struct ASTNode ASTNode;

/* AST Node structure */
struct ASTNode {

    ASTNodeType type;

    /* Source line number */
    int line;

    union {

        /* Integer literal */
        int int_value;

        /* Floating-point literal */
        float float_value;

        /* Boolean literal */
        int bool_value;

        /* Variable identifier */
        char *identifier;

        /* Binary operation: a + b */
        struct {
            char *operator;
            ASTNode *left;
            ASTNode *right;
        } binary;

        /* Unary operation: -a */
        struct {
            char *operator;
            ASTNode *operand;
        } unary;

        /* Function call: calculate(a, b) */
        struct {
            char *function_name;
            ASTNode **arguments;
            int argument_count;
        } function_call;

    } data;
};

/* AST construction functions */

/* Create integer literal */
ASTNode *make_int_literal(int value, int line);

/* Create floating-point literal */
ASTNode *make_float_literal(float value, int line);

/* Create Boolean literal */
ASTNode *make_bool_literal(int value, int line);

/* Create identifier */
ASTNode *make_identifier(const char *name, int line);

/* Create binary operation */
ASTNode *make_binop(const char *operator,
                    ASTNode *left,
                    ASTNode *right,
                    int line);

/* Create unary operation */
ASTNode *make_unop(const char *operator,
                   ASTNode *operand,
                   int line);

/* Create function call */
ASTNode *make_call(const char *name,
                   ASTNode **arguments,
                   int argument_count,
                   int line);

/* Free AST memory */
void ast_free(ASTNode *node);

/* Display AST */
void ast_print(ASTNode *node, int indent);

#endif
