/*
 * codegen.h
 * ---------
 * Target Code Generation & Sethi-Ullman Labeling interface
 * for the CALC+ mini-compiler (Module 7).
 *
 * Responsibilities:
 *   1. Represent AST expressions, statements, and user-defined functions.
 *   2. Label AST expression trees using the Sethi-Ullman algorithm to
 *      compute minimum register requirements and avoid unnecessary spills.
 *   3. Build activation frame layouts (parameters and local variables)
 *      for user-defined functions.
 *   4. Emit target pseudo-assembly (LOAD, ADD, MUL, PUSH, CALL, RET,
 *      SYSCALL_PRINT, etc.) using Sethi-Ullman evaluation order.
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include <stddef.h>
#include <stdio.h>

/* Default sizes and register configuration */
#define CODEGEN_MAX_NAME     64
#define CODEGEN_DEFAULT_REGS 8
#define CODEGEN_WORD_SIZE    4

/* CALC+ primitive data types */
typedef enum {
    CG_TYPE_INT = 0,
    CG_TYPE_FLOAT,
    CG_TYPE_BOOL
} CGDataType;

/* Supported binary operators in AST expressions */
typedef enum {
    CG_OP_ADD = 0,
    CG_OP_SUB,
    CG_OP_MUL,
    CG_OP_DIV,
    CG_OP_EQ,
    CG_OP_LT,
    CG_OP_GT
} CGBinOp;

/* Expression AST node kinds */
typedef enum {
    CG_EXPR_INT_LIT = 0,
    CG_EXPR_FLOAT_LIT,
    CG_EXPR_BOOL_LIT,
    CG_EXPR_VAR,
    CG_EXPR_BINOP,
    CG_EXPR_CALL
} CGExprKind;

/*
 * CGExpr
 * ------
 * Represents a node in an AST expression tree.
 * The field `su_label` stores the Sethi-Ullman register requirement
 * computed for the subtree rooted at this node (1 for leaves).
 */
typedef struct CGExpr {
    CGExprKind kind;
    CGDataType data_type;
    int su_label;
    union {
        int int_val;
        double float_val;
        int bool_val;
        char var_name[CODEGEN_MAX_NAME];
        struct {
            CGBinOp op;
            struct CGExpr *left;
            struct CGExpr *right;
        } binop;
        struct {
            char func_name[CODEGEN_MAX_NAME];
            struct CGExpr **args;
            size_t arg_count;
        } call;
    } as;
} CGExpr;

/* Statement AST node kinds */
typedef enum {
    CG_STMT_VAR_DECL = 0,
    CG_STMT_ASSIGN,
    CG_STMT_PRINT,
    CG_STMT_RETURN,
    CG_STMT_EXPR
} CGStmtKind;

/*
 * CGStmt
 * ------
 * Represents a statement inside a function body or top-level block.
 */
typedef struct {
    CGStmtKind kind;
    CGDataType var_type;
    char target_name[CODEGEN_MAX_NAME];
    CGExpr *expr;
} CGStmt;

/* Function parameter descriptor */
typedef struct {
    char name[CODEGEN_MAX_NAME];
    CGDataType type;
} CGParam;

/*
 * CGFunction
 * ----------
 * Represents a user-defined CALC+ function with parameters and body.
 */
typedef struct {
    char name[CODEGEN_MAX_NAME];
    CGDataType return_type;
    CGParam *params;
    size_t param_count;
    CGStmt **body;
    size_t body_count;
} CGFunction;

/*
 * CGProgram
 * ---------
 * Top-level program containing user-defined functions and main statements.
 */
typedef struct {
    CGFunction **functions;
    size_t function_count;
    CGStmt **main_stmts;
    size_t main_stmt_count;
} CGProgram;

/*
 * CGFrameSlot & CGFrame
 * ---------------------
 * Tracks stack-frame offsets relative to the frame pointer (FP):
 *   - Parameters sit above saved FP/ret address: [FP + 8], [FP + 12], ...
 *   - Local variables sit below FP:              [FP - 4], [FP - 8], ...
 */
typedef struct {
    char name[CODEGEN_MAX_NAME];
    CGDataType type;
    int fp_offset;
    int is_param;
} CGFrameSlot;

typedef struct {
    CGFrameSlot *slots;
    size_t slot_count;
    size_t slot_capacity;
    int param_bytes;
    int local_bytes;
} CGFrame;

/* =========================================================================
 * AST Construction and Cleanup Helpers
 * ========================================================================= */

CGExpr *cg_expr_int(int value);
CGExpr *cg_expr_float(double value);
CGExpr *cg_expr_bool(int value);
CGExpr *cg_expr_var(const char *name, CGDataType type);
CGExpr *cg_expr_binop(CGBinOp op, CGExpr *left, CGExpr *right, CGDataType type);
CGExpr *cg_expr_call(const char *func_name,
                     CGExpr **args,
                     size_t arg_count,
                     CGDataType return_type);
void cg_expr_free(CGExpr *expr);

CGStmt *cg_stmt_var_decl(const char *name, CGDataType type, CGExpr *init_expr);
CGStmt *cg_stmt_assign(const char *name, CGExpr *expr);
CGStmt *cg_stmt_print(CGExpr *expr);
CGStmt *cg_stmt_return(CGExpr *expr);
CGStmt *cg_stmt_expr(CGExpr *expr);
void cg_stmt_free(CGStmt *stmt);

CGFunction *cg_func_create(const char *name, CGDataType return_type);
int cg_func_add_param(CGFunction *func, const char *name, CGDataType type);
int cg_func_add_stmt(CGFunction *func, CGStmt *stmt);
void cg_func_free(CGFunction *func);

CGProgram *cg_program_create(void);
int cg_program_add_function(CGProgram *program, CGFunction *func);
int cg_program_add_main_stmt(CGProgram *program, CGStmt *stmt);
void cg_program_free(CGProgram *program);

/* =========================================================================
 * Sethi-Ullman Labeling
 * ========================================================================= */

/*
 * Computes and stores `su_label` on every node in `expr`.
 * Returns the root Sethi-Ullman register count, or 0 if `expr` is NULL.
 */
int codegen_label_sethi_ullman(CGExpr *expr);

/*
 * Prints an indented view of `expr` showing each node's Sethi-Ullman label.
 */
void codegen_print_ast_labels(const CGExpr *expr, FILE *out, int indent);

/* =========================================================================
 * Activation Frame Management
 * ========================================================================= */

void cg_frame_init(CGFrame *frame);
void cg_frame_free(CGFrame *frame);
int cg_frame_build(CGFrame *frame, const CGFunction *func);
const CGFrameSlot *cg_frame_lookup(const CGFrame *frame, const char *name);

/* =========================================================================
 * Target Pseudo-Assembly Emission
 * ========================================================================= */

/*
 * Emits target pseudo-assembly for `expr` using register pool [base_reg..num_regs-1].
 * Returns the register index holding the evaluated result, or -1 on error.
 */
int codegen_emit_expr(CGExpr *expr,
                      const CGFrame *frame,
                      FILE *out,
                      int num_regs,
                      int base_reg);

/*
 * Emits activation frame setup, body statements, and teardown/RET for `func`.
 * Returns 1 on success, 0 on error.
 */
int codegen_emit_function(const CGFunction *func, FILE *out, int num_regs);

/*
 * Emits target pseudo-assembly for an entire CALC+ program to `out`.
 * Returns 1 on success, 0 on error.
 */
int codegen_generate_program(const CGProgram *program, FILE *out, int num_regs);

/*
 * Emits target pseudo-assembly for `program` directly to `filename`.
 * Returns 1 on success, 0 on error.
 */
int codegen_generate_to_file(const CGProgram *program,
                             const char *filename,
                             int num_regs);

#endif
