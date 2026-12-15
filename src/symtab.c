#include "symtab.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

/* ---------- Small internal utilities ---------- */

static char *duplicate_string(const char *text)
{
    size_t length;
    char *copy;

    if (text == NULL) {
        return NULL;
    }

    length = strlen(text) + 1;
    copy = (char *)malloc(length);

    if (copy != NULL) {
        memcpy(copy, text, length);
    }

    return copy;
}

static void set_error(char *buffer, size_t size, const char *format, ...)
{
    va_list args;

    if (buffer == NULL || size == 0) {
        return;
    }

    va_start(args, format);
    (void)vsnprintf(buffer, size, format, args);
    va_end(args);
}

static int is_numeric(DataType type)
{
    return type == TYPE_INT || type == TYPE_FLOAT;
}

static int is_valid_type(DataType type)
{
    return type == TYPE_INT ||
           type == TYPE_FLOAT ||
           type == TYPE_BOOL ||
           type == TYPE_VOID ||
           type == TYPE_ERROR;
}

static int types_compatible(DataType expected, DataType actual)
{
    if (expected == TYPE_ERROR || actual == TYPE_ERROR ||
        expected == TYPE_VOID || actual == TYPE_VOID) {
        return 0;
    }

    return expected == actual ||
           (expected == TYPE_FLOAT && actual == TYPE_INT);
}

const char *symtab_type_name(DataType type)
{
    switch (type) {
        case TYPE_INT:   return "int";
        case TYPE_FLOAT: return "float";
        case TYPE_BOOL:  return "bool";
        case TYPE_VOID:  return "void";
        case TYPE_ERROR: return "error";
        default:         return "unknown";
    }
}

int symtab_can_assign(DataType destination, DataType source)
{
    return types_compatible(destination, source);
}

/* ---------- Symbol-table lifecycle ---------- */

void symtab_init(SymbolTable *table)
{
    if (table == NULL) {
        return;
    }

    table->symbols = NULL;
    table->current_scope = 0;
}

void symtab_free(SymbolTable *table)
{
    Symbol *symbol;
    Symbol *next;

    if (table == NULL) {
        return;
    }

    symbol = table->symbols;
    while (symbol != NULL) {
        next = symbol->next;
        free(symbol->name);
        free(symbol->parameter_types);
        free(symbol);
        symbol = next;
    }

    table->symbols = NULL;
    table->current_scope = 0;
}

int symtab_enter_scope(SymbolTable *table)
{
    if (table == NULL || table->current_scope != 0) {
        return 0;
    }

    table->current_scope = 1;
    return 1;
}

void symtab_exit_scope(SymbolTable *table)
{
    Symbol **link;

    if (table == NULL || table->current_scope == 0) {
        return;
    }

    link = &table->symbols;
    while (*link != NULL) {
        Symbol *symbol = *link;

        if (symbol->scope_id == table->current_scope) {
            *link = symbol->next;
            free(symbol->name);
            free(symbol->parameter_types);
            free(symbol);
        } else {
            link = &symbol->next;
        }
    }

    table->current_scope = 0;
}

/* ---------- Lookup ---------- */

const Symbol *symtab_lookup_current(
    const SymbolTable *table,
    const char *name)
{
    const Symbol *symbol;

    if (table == NULL || name == NULL) {
        return NULL;
    }

    for (symbol = table->symbols; symbol != NULL; symbol = symbol->next) {
        if (symbol->scope_id == table->current_scope &&
            strcmp(symbol->name, name) == 0) {
            return symbol;
        }
    }

    return NULL;
}

const Symbol *symtab_lookup(const SymbolTable *table, const char *name)
{
    const Symbol *symbol;
    const Symbol *best = NULL;

    if (table == NULL || name == NULL) {
        return NULL;
    }

    /* Prefer the nearest scope: local (1) before global (0). */
    for (symbol = table->symbols; symbol != NULL; symbol = symbol->next) {
        if (strcmp(symbol->name, name) == 0 &&
            (best == NULL || symbol->scope_id > best->scope_id)) {
            best = symbol;
        }
    }

    return best;
}

const Symbol *symtab_lookup_function(
    const SymbolTable *table,
    const char *name)
{
    const Symbol *symbol = symtab_lookup(table, name);

    if (symbol == NULL || symbol->kind != SYMBOL_FUNCTION) {
        return NULL;
    }

    return symbol;
}

/* ---------- Declaration ---------- */

static int insert_symbol(
    SymbolTable *table,
    const char *name,
    SymbolKind kind,
    DataType type,
    const DataType *parameter_types,
    size_t parameter_count)
{
    Symbol *symbol;
    size_t i;

    if (table == NULL || name == NULL || name[0] == '\0') {
        return 0;
    }

    if (kind != SYMBOL_VARIABLE && kind != SYMBOL_FUNCTION) {
        return 0;
    }

    if (!is_valid_type(type) || type == TYPE_ERROR) {
        return 0;
    }

    if (kind == SYMBOL_VARIABLE &&
        (type == TYPE_VOID || parameter_count != 0)) {
        return 0;
    }

    if (kind == SYMBOL_FUNCTION &&
        parameter_count > 0 && parameter_types == NULL) {
        return 0;
    }

    if (parameter_count > ((size_t)-1) / sizeof(DataType)) {
        return 0;
    }

    /* Function parameters cannot have void or error types. */
    for (i = 0; i < parameter_count; i++) {
        if (!is_valid_type(parameter_types[i]) ||
            parameter_types[i] == TYPE_VOID ||
            parameter_types[i] == TYPE_ERROR) {
            return 0;
        }
    }

    if (symtab_lookup_current(table, name) != NULL) {
        return 0;
    }

    symbol = (Symbol *)calloc(1, sizeof(*symbol));
    if (symbol == NULL) {
        return 0;
    }

    symbol->name = duplicate_string(name);
    if (symbol->name == NULL) {
        free(symbol);
        return 0;
    }

    if (parameter_count > 0) {
        size_t bytes = parameter_count * sizeof(DataType);

        symbol->parameter_types = (DataType *)malloc(bytes);
        if (symbol->parameter_types == NULL) {
            free(symbol->name);
            free(symbol);
            return 0;
        }

        memcpy(symbol->parameter_types, parameter_types, bytes);
    }

    symbol->kind = kind;
    symbol->type = type;
    symbol->scope_id = table->current_scope;
    symbol->parameter_count = parameter_count;

    symbol->next = table->symbols;
    table->symbols = symbol;

    return 1;
}


int symtab_declare_variable(
    SymbolTable *table,
    const char *name,
    DataType type)
{
    return insert_symbol(
        table, name, SYMBOL_VARIABLE, type, NULL, 0
    );
}
int symtab_declare_function(
    SymbolTable *table,
    const char *name,
    DataType return_type,
    const DataType *parameter_types,
    size_t parameter_count)
{
    if (table == NULL ||
        table->current_scope != 0 ||
        !is_valid_type(return_type) ||
        return_type == TYPE_ERROR) {
        return 0;
    }

    return insert_symbol(
        table,
        name,
        SYMBOL_FUNCTION,
        return_type,
        parameter_types,
        parameter_count
    );
}
/* ---------- Expression type checking ---------- */

static DataType check_expression(
    const SymbolTable *table,
    const ASTNode *node,
    char *error_buffer,
    size_t error_buffer_size);

static DataType check_call(
    const SymbolTable *table,
    const ASTNode *node,
    char *error_buffer,
    size_t error_buffer_size)
{
    const Symbol *function;
    size_t i;

    if (node == NULL ||
        node->data.function_call.function_name == NULL ||
        node->data.function_call.argument_count < 0) {
        set_error(error_buffer, error_buffer_size,
                  "Malformed function call.");
        return TYPE_ERROR;
    }

    if (node->data.function_call.argument_count > 0 &&
        node->data.function_call.arguments == NULL) {
        set_error(error_buffer, error_buffer_size,
                  "Missing function-call argument list.");
        return TYPE_ERROR;
    }

    function = symtab_lookup_function(
        table, node->data.function_call.function_name
    );

    if (function == NULL) {
        set_error(error_buffer, error_buffer_size,
                  "Function '%s' was not declared.",
                  node->data.function_call.function_name);
        return TYPE_ERROR;
    }

    if ((size_t)node->data.function_call.argument_count !=
        function->parameter_count) {
        set_error(error_buffer, error_buffer_size,
                  "Function '%s' expects %zu argument(s), but received %d.",
                  function->name,
                  function->parameter_count,
                  node->data.function_call.argument_count);
        return TYPE_ERROR;
    }

    for (i = 0; i < function->parameter_count; i++) {
        DataType actual = check_expression(
            table,
            node->data.function_call.arguments[i],
            error_buffer,
            error_buffer_size
        );

        if (actual == TYPE_ERROR) {
            return TYPE_ERROR;
        }

        if (!types_compatible(function->parameter_types[i], actual)) {
            set_error(error_buffer, error_buffer_size,
                      "Argument %zu of '%s' expects %s, but received %s.",
                      i + 1,
                      function->name,
                      symtab_type_name(function->parameter_types[i]),
                      symtab_type_name(actual));
            return TYPE_ERROR;
        }
    }

    return function->type;
}


static DataType check_expression(
    const SymbolTable *table,
    const ASTNode *node,
    char *error_buffer,
    size_t error_buffer_size)
{
    DataType left_type;
    DataType right_type;
    const char *op;

    if (node == NULL) {
        set_error(error_buffer, error_buffer_size,
                  "Missing expression.");
        return TYPE_ERROR;
    }

    switch (node->type) {
        case AST_INT_LITERAL:
            return TYPE_INT;

        case AST_FLOAT_LITERAL:
            return TYPE_FLOAT;

        case AST_BOOL_LITERAL:
            return TYPE_BOOL;

        case AST_IDENTIFIER: {
            const Symbol *symbol;

            if (node->data.identifier == NULL) {
                set_error(error_buffer, error_buffer_size,
                          "Malformed identifier.");
                return TYPE_ERROR;
            }

            symbol = symtab_lookup(table, node->data.identifier);
            if (symbol == NULL) {
                set_error(error_buffer, error_buffer_size,
                          "Identifier '%s' was not declared.",
                          node->data.identifier);
                return TYPE_ERROR;
            }

            if (symbol->kind != SYMBOL_VARIABLE) {
                set_error(error_buffer, error_buffer_size,
                          "'%s' is a function, not a variable.",
                          node->data.identifier);
                return TYPE_ERROR;
            }

            return symbol->type;
        }

        case AST_UNARY_OP:
            op = node->data.unary.operator;
            if (op == NULL || node->data.unary.operand == NULL) {
                set_error(error_buffer, error_buffer_size,
                          "Malformed unary expression.");
                return TYPE_ERROR;
            }

            left_type = check_expression(
                table, node->data.unary.operand,
                error_buffer, error_buffer_size
            );
            if (left_type == TYPE_ERROR) {
                return TYPE_ERROR;
            }

            if ((strcmp(op, "+") == 0 || strcmp(op, "-") == 0) &&
                is_numeric(left_type)) {
                return left_type;
            }

            if (strcmp(op, "!") == 0 && left_type == TYPE_BOOL) {
                return TYPE_BOOL;
            }

            set_error(error_buffer, error_buffer_size,
                      "Operator '%s' cannot be applied to %s.",
                      op, symtab_type_name(left_type));
            return TYPE_ERROR;

        case AST_BINARY_OP:
            op = node->data.binary.operator;
            if (op == NULL || node->data.binary.left == NULL ||
                node->data.binary.right == NULL) {
                set_error(error_buffer, error_buffer_size,
                          "Malformed binary expression.");
                return TYPE_ERROR;
            }

            left_type = check_expression(
                table, node->data.binary.left,
                error_buffer, error_buffer_size
            );
            if (left_type == TYPE_ERROR) {
                return TYPE_ERROR;
            }

            right_type = check_expression(
                table, node->data.binary.right,
                error_buffer, error_buffer_size
            );
            if (right_type == TYPE_ERROR) {
                return TYPE_ERROR;
            }

            if (strcmp(op, "+") == 0 || strcmp(op, "-") == 0 ||
                strcmp(op, "*") == 0 || strcmp(op, "/") == 0 ||
                strcmp(op, "%") == 0 || strcmp(op, "^") == 0) {
                if (!is_numeric(left_type) || !is_numeric(right_type)) {
                    set_error(error_buffer, error_buffer_size,
                              "Arithmetic operator '%s' requires numeric operands.",
                              op);
                    return TYPE_ERROR;
                }
                if (strcmp(op, "%") == 0 &&
                    (left_type != TYPE_INT || right_type != TYPE_INT)) {
                    set_error(error_buffer, error_buffer_size,
                              "Operator '%%' requires int operands.");
                    return TYPE_ERROR;
                }
                return (left_type == TYPE_FLOAT ||
                        right_type == TYPE_FLOAT) ? TYPE_FLOAT : TYPE_INT;
            }

            if (strcmp(op, "<") == 0 || strcmp(op, ">") == 0 ||
                strcmp(op, "<=") == 0 || strcmp(op, ">=") == 0) {
                if (!is_numeric(left_type) || !is_numeric(right_type)) {
                    set_error(error_buffer, error_buffer_size,
                              "Comparison '%s' requires numeric operands.", op);
                    return TYPE_ERROR;
                }
                return TYPE_BOOL;
            }

            if (strcmp(op, "==") == 0 || strcmp(op, "!=") == 0) {
                if (!((is_numeric(left_type) && is_numeric(right_type)) ||
                      left_type == right_type)) {
                    set_error(error_buffer, error_buffer_size,
                              "Equality operator '%s' has incompatible operands.",
                              op);
                    return TYPE_ERROR;
                }
                return TYPE_BOOL;
            }

            if (strcmp(op, "&&") == 0 || strcmp(op, "||") == 0) {
                if (left_type != TYPE_BOOL || right_type != TYPE_BOOL) {
                    set_error(error_buffer, error_buffer_size,
                              "Logical operator '%s' requires bool operands.",
                              op);
                    return TYPE_ERROR;
                }
                return TYPE_BOOL;
            }

            set_error(error_buffer, error_buffer_size,
                      "Unsupported binary operator '%s'.", op);
            return TYPE_ERROR;

        case AST_FUNCTION_CALL:
            if (node->data.function_call.argument_count > 0 &&
                node->data.function_call.arguments == NULL) {
                set_error(error_buffer, error_buffer_size,
                          "Malformed function-call arguments.");
                return TYPE_ERROR;
            }
            return check_call(table, node, error_buffer, error_buffer_size);

        default:
            set_error(error_buffer, error_buffer_size,
                      "Unsupported AST node type.");
            return TYPE_ERROR;
    }
}

DataType symtab_check_expression(
    const SymbolTable *table,
    const ASTNode *expression,
    char *error_buffer,
    size_t error_buffer_size)
{
    if (error_buffer != NULL && error_buffer_size > 0) {
        error_buffer[0] = '\0';
    }

    return check_expression(
        table, expression, error_buffer, error_buffer_size
    );
}

int symtab_check_function_call(
    const SymbolTable *table,
    const char *function_name,
    const ASTNode *const *arguments,
    size_t argument_count,
    char *error_buffer,
    size_t error_buffer_size)
{
    const Symbol *function;
    size_t i;

    if (error_buffer != NULL && error_buffer_size > 0) {
        error_buffer[0] = '\0';
    }

    function = symtab_lookup_function(table, function_name);
    if (function == NULL) {
        set_error(error_buffer, error_buffer_size,
                  "Function '%s' was not declared.",
                  function_name != NULL ? function_name : "(null)");
        return 0;
    }

    if (argument_count != function->parameter_count) {
        set_error(error_buffer, error_buffer_size,
                  "Function '%s' expects %zu argument(s), but received %zu.",
                  function->name, function->parameter_count, argument_count);
        return 0;
    }

    if (argument_count > 0 && arguments == NULL) {
        set_error(error_buffer, error_buffer_size,
                  "Missing argument list for function '%s'.", function->name);
        return 0;
    }

    for (i = 0; i < argument_count; i++) {
        DataType actual = symtab_check_expression(
            table, arguments[i], error_buffer, error_buffer_size
        );

        if (actual == TYPE_ERROR) {
            return 0;
        }

        if (!types_compatible(function->parameter_types[i], actual)) {
            set_error(error_buffer, error_buffer_size,
                      "Argument %zu of '%s' expects %s, but received %s.",
                      i + 1, function->name,
                      symtab_type_name(function->parameter_types[i]),
                      symtab_type_name(actual));
            return 0;
        }
    }

    return 1;
}
