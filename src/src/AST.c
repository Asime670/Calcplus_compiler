
#include "ast.h"

/* Duplicate a string so that the AST owns its own copy. */
static char *copy_string(const char *source)
{
    if (source == NULL) {
        return NULL;
    }

    size_t length = strlen(source) + 1;
    char *copy = malloc(length);

    if (copy == NULL) {
        fprintf(stderr, "Error: memory allocation failed.\n");
        return NULL;
    }

    memcpy(copy, source, length);
    return copy;
}

/* Allocate and initialise a new AST node. */
static ASTNode *create_node(ASTNodeType type, int line)
{
    ASTNode *node = malloc(sizeof(ASTNode));

    if (node == NULL) {
        fprintf(stderr, "Error: unable to allocate AST node.\n");
        return NULL;
    }

    memset(node, 0, sizeof(ASTNode));

    node->type = type;
    node->line = line;

    return node;
}

/* Create an integer literal. */
ASTNode *make_int_literal(int value, int line)
{
    ASTNode *node = create_node(AST_INT_LITERAL, line);

    if (node != NULL) {
        node->data.int_value = value;
    }

    return node;
}

/* Create a floating-point literal. */
ASTNode *make_float_literal(float value, int line)
{
    ASTNode *node = create_node(AST_FLOAT_LITERAL, line);

    if (node != NULL) {
        node->data.float_value = value;
    }

    return node;
}

/* Create a Boolean literal. */
ASTNode *make_bool_literal(int value, int line)
{
    ASTNode *node = create_node(AST_BOOL_LITERAL, line);

    if (node != NULL) {
        node->data.bool_value = value ? 1 : 0;
    }

    return node;
}

/* Create a variable identifier. */
ASTNode *make_identifier(const char *name, int line)
{
    if (name == NULL) {
        return NULL;
    }

    ASTNode *node = create_node(AST_IDENTIFIER, line);

    if (node == NULL) {
        return NULL;
    }

    node->data.identifier = copy_string(name);

    if (node->data.identifier == NULL) {
        free(node);
        return NULL;
    }

    return node;
}

/* Create a binary operation, such as a + b. */
ASTNode *make_binop(const char *operator,
                    ASTNode *left,
                    ASTNode *right,
                    int line)
{
    if (operator == NULL || left == NULL || right == NULL) {
        return NULL;
    }

    ASTNode *node = create_node(AST_BINARY_OP, line);

    if (node == NULL) {
        return NULL;
    }

    node->data.binary.operator = copy_string(operator);

    if (node->data.binary.operator == NULL) {
        free(node);
        return NULL;
    }

    node->data.binary.left = left;
    node->data.binary.right = right;

    return node;
}

/* Create a unary operation, such as -a. */
ASTNode *make_unop(const char *operator,
                   ASTNode *operand,
                   int line)
{
    if (operator == NULL || operand == NULL) {
        return NULL;
    }

    ASTNode *node = create_node(AST_UNARY_OP, line);

    if (node == NULL) {
        return NULL;
    }

    node->data.unary.operator = copy_string(operator);

    if (node->data.unary.operator == NULL) {
        free(node);
        return NULL;
    }

    node->data.unary.operand = operand;

    return node;
}

/* Create a function call. */
ASTNode *make_call(const char *name,
                   ASTNode **arguments,
                   int argument_count,
                   int line)
{
    if (name == NULL || argument_count < 0) {
        return NULL;
    }

    if (argument_count > 0 && arguments == NULL) {
        return NULL;
    }

    ASTNode *node = create_node(AST_FUNCTION_CALL, line);

    if (node == NULL) {
        return NULL;
    }

    node->data.function_call.function_name = copy_string(name);

    if (node->data.function_call.function_name == NULL) {
        free(node);
        return NULL;
    }

    node->data.function_call.arguments = arguments;
    node->data.function_call.argument_count = argument_count;

    return node;
}

/* Free an AST recursively. */
void ast_free(ASTNode *node)
{
    if (node == NULL) {
        return;
    }

    switch (node->type) {

        case AST_IDENTIFIER:
            free(node->data.identifier);
            break;

        case AST_BINARY_OP:
            free(node->data.binary.operator);
            ast_free(node->data.binary.left);
            ast_free(node->data.binary.right);
            break;

        case AST_UNARY_OP:
            free(node->data.unary.operator);
            ast_free(node->data.unary.operand);
            break;

        case AST_FUNCTION_CALL:
            free(node->data.function_call.function_name);

            for (int i = 0;
                 i < node->data.function_call.argument_count;
                 i++) {
                ast_free(node->data.function_call.arguments[i]);
            }

            free(node->data.function_call.arguments);
            break;

        case AST_INT_LITERAL:
        case AST_FLOAT_LITERAL:
        case AST_BOOL_LITERAL:
            break;
    }

    free(node);
}

/* Print indentation for the AST display. */
static void print_indent(int indent)
{
    for (int i = 0; i < indent; i++) {
        printf("  ");
    }
}

/* Display the AST recursively. */
void ast_print(ASTNode *node, int indent)
{
    if (node == NULL) {
        print_indent(indent);
        printf("(null)\n");
        return;
    }

    print_indent(indent);

    switch (node->type) {

        case AST_INT_LITERAL:
            printf("Integer: %d (line %d)\n",
                   node->data.int_value, node->line);
            break;

        case AST_FLOAT_LITERAL:
            printf("Float: %g (line %d)\n",
                   (double)node->data.float_value, node->line);
            break;

        case AST_BOOL_LITERAL:
            printf("Boolean: %s (line %d)\n",
                   node->data.bool_value ? "true" : "false",
                   node->line);
            break;

        case AST_IDENTIFIER:
            printf("Identifier: %s (line %d)\n",
                   node->data.identifier, node->line);
            break;

        case AST_BINARY_OP:
            printf("Binary Operation: %s (line %d)\n",
                   node->data.binary.operator, node->line);

            ast_print(node->data.binary.left, indent + 1);
            ast_print(node->data.binary.right, indent + 1);
            break;

        case AST_UNARY_OP:
            printf("Unary Operation: %s (line %d)\n",
                   node->data.unary.operator, node->line);

            ast_print(node->data.unary.operand, indent + 1);
            break;

        case AST_FUNCTION_CALL:
            printf("Function Call: %s (line %d)\n",
                   node->data.function_call.function_name,
                   node->line);

            for (int i = 0;
                 i < node->data.function_call.argument_count;
                 i++) {
                ast_print(node->data.function_call.arguments[i],
                          indent + 1);
            }
            break;
    }
}
