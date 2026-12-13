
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
    int line;

    union {
        int int_value;
        float float_value;
        int bool_value;
        char *identifier;

        struct {
            char *operator;
            ASTNode *left;
            ASTNode *right;
        } binary;

        struct {
            char *operator;
            ASTNode *operand;
        } unary;

        struct {
            char *function_name;
            ASTNode **arguments;
            int argument_count;
        } function_call;

    } data;
};

/* AST construction functions */
ASTNode *make_int_literal(int value, int line);

ASTNode *make_float_literal(float value, int line);

ASTNode *make_bool_literal(int value, int line);

ASTNode *make_identifier(const char *name, int line);

ASTNode *make_binop(const char *operator,
                    ASTNode *left,
                    ASTNode *right,
                    int line);

ASTNode *make_unop(const char *operator,
                   ASTNode *operand,
                   int line);

ASTNode *make_call(const char *name,
                   ASTNode **arguments,
                   int argument_count,
                   int line);

/* Free AST memory */
void ast_free(ASTNode *node);

/* Display AST */
void ast_print(ASTNode *node, int indent);

#endif
