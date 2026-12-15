#ifndef SYMTAB_H
#define SYMTAB_H

#include "ast.h"
#include <stddef.h>

/*
 * Scoped symbol table, static type checking, and function-call validation.
 *
 * Scope 0 is global. Scope 1 is the current function-local scope.
 */

typedef enum {
    TYPE_INT,
    TYPE_FLOAT,
    TYPE_BOOL,
    TYPE_VOID,
    TYPE_ERROR
} DataType;

typedef enum {
    SYMBOL_VARIABLE,
    SYMBOL_FUNCTION
} SymbolKind;

typedef struct Symbol {
    char *name;
    SymbolKind kind;
    DataType type;              /* Variable type or function return type. */
    int scope_id;
    DataType *parameter_types;   /* Used only by function symbols. */
    size_t parameter_count;
    struct Symbol *next;
} Symbol;

typedef struct {
    Symbol *symbols;
    int current_scope;          /* 0 = global, 1 = function-local. */
} SymbolTable;

/* Type utilities. */
const char *symtab_type_name(DataType type);
int symtab_can_assign(DataType destination, DataType source);

/* Symbol-table lifecycle and scope management. */
void symtab_init(SymbolTable *table);
void symtab_free(SymbolTable *table);
int symtab_enter_scope(SymbolTable *table);
void symtab_exit_scope(SymbolTable *table);

/* Declarations and lookup. Return 1 on success, 0 on failure. */
int symtab_declare_variable(
    SymbolTable *table,
    const char *name,
    DataType type
);

int symtab_declare_function(
    SymbolTable *table,
    const char *name,
    DataType return_type,
    const DataType *parameter_types,
    size_t parameter_count
);

const Symbol *symtab_lookup(const SymbolTable *table, const char *name);
const Symbol *symtab_lookup_current(
    const SymbolTable *table,
    const char *name
);
const Symbol *symtab_lookup_function(
    const SymbolTable *table,
    const char *name
);

/*
 * Check an expression and return its resulting type.
 * On failure, returns TYPE_ERROR and writes a diagnostic when error_buffer
 * is non-NULL and error_buffer_size is greater than zero.
 */
DataType symtab_check_expression(
    const SymbolTable *table,
    const ASTNode *expression,
    char *error_buffer,
    size_t error_buffer_size
);

/* Validate a call against a previously declared function signature. */
int symtab_check_function_call(
    const SymbolTable *table,
    const char *function_name,
    const ASTNode *const *arguments,
    size_t argument_count,
    char *error_buffer,
    size_t error_buffer_size
);

#endif
