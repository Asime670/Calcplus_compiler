#ifndef AST_H
#define AST_H

/* Expression tree only.
   The parser accepts whole programs (functions, if, while, print).
   It stores just the expressions, using the constructors the brief names:
   make_binop, make_unop, make_call, and the literal helpers.
   Statements themselves are not nodes. Team 2 can add that later. */

typedef enum {
    AST_INT,
    AST_FLOAT,
    AST_BOOL,
    AST_ID,
    AST_BINOP,
    AST_UNOP,
    AST_CALL
} AstKind;

typedef struct Node {
    AstKind kind;
    int line;             /* source line, copied from the scanner */
    struct Node *next;    /* next expression, or next call argument */
    union {
        int ival;
        double fval;
        char *name;
        struct { int op; struct Node *lhs; struct Node *rhs; } bin;
        struct { int op; struct Node *expr; } un;
        struct { char *name; struct Node *args; } call;
    } u;
} Node;

extern Node *ast_root;

Node *make_int_lit(int value, int line);
Node *make_float_lit(double value, int line);
Node *make_bool_lit(int value, int line);
Node *make_id(char *name, int line);
Node *make_binop(int op, Node *lhs, Node *rhs, int line);
Node *make_unop(int op, Node *expr, int line);
Node *make_call(char *name, Node *args, int line);

/* Join two expression lists. A NULL item is skipped. */
Node *ast_append(Node *list, Node *item);
void ast_free(Node *node);

#endif
