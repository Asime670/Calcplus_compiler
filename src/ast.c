#include "ast.h"

#include <stdio.h>
#include <stdlib.h>

Node *ast_root = NULL;

static Node *new_node(AstKind kind, int line)
{
    Node *node = calloc(1, sizeof(*node));
    if (!node) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    node->kind = kind;
    node->line = line;
    return node;
}

Node *make_int_lit(int value, int line)
{
    Node *node = new_node(AST_INT, line);
    node->u.ival = value;
    return node;
}

Node *make_float_lit(double value, int line)
{
    Node *node = new_node(AST_FLOAT, line);
    node->u.fval = value;
    return node;
}

Node *make_bool_lit(int value, int line)
{
    Node *node = new_node(AST_BOOL, line);
    node->u.ival = value ? 1 : 0;
    return node;
}

/* name is the string the scanner already copied with strdup. */
Node *make_id(char *name, int line)
{
    Node *node = new_node(AST_ID, line);
    node->u.name = name;
    return node;
}

/* op is the token: '+', '-', EQ, AND, and so on. */
Node *make_binop(int op, Node *lhs, Node *rhs, int line)
{
    Node *node = new_node(AST_BINOP, line);
    node->u.bin.op = op;
    node->u.bin.lhs = lhs;
    node->u.bin.rhs = rhs;
    return node;
}

Node *make_unop(int op, Node *expr, int line)
{
    Node *node = new_node(AST_UNOP, line);
    node->u.un.op = op;
    node->u.un.expr = expr;
    return node;
}

Node *make_call(char *name, Node *args, int line)
{
    Node *node = new_node(AST_CALL, line);
    node->u.call.name = name;
    node->u.call.args = args;
    return node;
}

Node *ast_append(Node *list, Node *item)
{
    Node *cur;

    if (!item)
        return list;
    if (!list)
        return item;
    cur = list;
    while (cur->next)
        cur = cur->next;
    cur->next = item;
    return list;
}

void ast_free(Node *node)
{
    while (node) {
        Node *next = node->next;
        node->next = NULL;
        switch (node->kind) {
        case AST_ID:
            free(node->u.name);
            break;
        case AST_BINOP:
            ast_free(node->u.bin.lhs);
            ast_free(node->u.bin.rhs);
            break;
        case AST_UNOP:
            ast_free(node->u.un.expr);
            break;
        case AST_CALL:
            free(node->u.call.name);
            ast_free(node->u.call.args);
            break;
        default:
            break;
        }
        free(node);
        node = next;
    }
}
