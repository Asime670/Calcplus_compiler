/*
 * codegen.c
 * ---------
 * Implementation of AST construction helpers, Sethi-Ullman register
 * labeling, activation frame layout, and target pseudo-assembly emission
 * for the CALC+ mini-compiler (Module 7).
 */

#include "codegen.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/*
 * copy_name()
 * -----------
 * Safely copies an identifier or function name into a fixed-size buffer
 * and ensures null termination.
 */
static void copy_name(char *dest, const char *src, size_t dest_size)
{
    if (dest == NULL || dest_size == 0) {
        return;
    }
    if (src == NULL) {
        dest[0] = '\0';
        return;
    }
    snprintf(dest, dest_size, "%s", src);
}

/*
 * append_pointer()
 * ----------------
 * Appends a non-NULL pointer element to a dynamically resized pointer array.
 */
static int append_pointer(void ***items, size_t *count, void *elem)
{
    size_t new_count;
    void **resized;

    if (items == NULL || count == NULL || elem == NULL) {
        return 0;
    }
    if (*count > (SIZE_MAX / sizeof(void *)) - 1) {
        return 0;
    }

    new_count = *count + 1;
    resized = realloc(*items, new_count * sizeof(void *));
    if (resized == NULL) {
        return 0;
    }

    *items = resized;
    (*items)[*count] = elem;
    *count = new_count;
    return 1;
}

static const char *binop_symbol(CGBinOp op)
{
    switch (op) {
        case CG_OP_ADD: return "+";
        case CG_OP_SUB: return "-";
        case CG_OP_MUL: return "*";
        case CG_OP_DIV: return "/";
        case CG_OP_EQ:  return "==";
        case CG_OP_LT:  return "<";
        case CG_OP_GT:  return ">";
        default:        return "?";
    }
}

/* =========================================================================
 * AST Construction and Cleanup Helpers
 * ========================================================================= */

static CGExpr *alloc_expr(CGExprKind kind, CGDataType type)
{
    CGExpr *expr = calloc(1, sizeof(CGExpr));
    if (expr == NULL) {
        return NULL;
    }
    expr->kind = kind;
    expr->data_type = type;
    expr->su_label = 0;
    return expr;
}

CGExpr *cg_expr_int(int value)
{
    CGExpr *expr = alloc_expr(CG_EXPR_INT_LIT, CG_TYPE_INT);
    if (expr != NULL) {
        expr->as.int_val = value;
    }
    return expr;
}

CGExpr *cg_expr_float(double value)
{
    CGExpr *expr = alloc_expr(CG_EXPR_FLOAT_LIT, CG_TYPE_FLOAT);
    if (expr != NULL) {
        expr->as.float_val = value;
    }
    return expr;
}

CGExpr *cg_expr_bool(int value)
{
    CGExpr *expr = alloc_expr(CG_EXPR_BOOL_LIT, CG_TYPE_BOOL);
    if (expr != NULL) {
        expr->as.bool_val = (value != 0) ? 1 : 0;
    }
    return expr;
}

CGExpr *cg_expr_var(const char *name, CGDataType type)
{
    CGExpr *expr;
    if (name == NULL) {
        return NULL;
    }
    expr = alloc_expr(CG_EXPR_VAR, type);
    if (expr != NULL) {
        copy_name(expr->as.var_name, name, sizeof(expr->as.var_name));
    }
    return expr;
}

CGExpr *cg_expr_binop(CGBinOp op, CGExpr *left, CGExpr *right, CGDataType type)
{
    CGExpr *expr;
    if (left == NULL || right == NULL) {
        return NULL;
    }
    expr = alloc_expr(CG_EXPR_BINOP, type);
    if (expr != NULL) {
        expr->as.binop.op = op;
        expr->as.binop.left = left;
        expr->as.binop.right = right;
    }
    return expr;
}

CGExpr *cg_expr_call(const char *func_name,
                     CGExpr **args,
                     size_t arg_count,
                     CGDataType return_type)
{
    CGExpr *expr;
    if (func_name == NULL || (arg_count > 0 && args == NULL)) {
        return NULL;
    }

    expr = alloc_expr(CG_EXPR_CALL, return_type);
    if (expr == NULL) {
        return NULL;
    }

    copy_name(expr->as.call.func_name, func_name, sizeof(expr->as.call.func_name));
    expr->as.call.arg_count = arg_count;

    if (arg_count > 0) {
        if (arg_count > SIZE_MAX / sizeof(CGExpr *)) {
            free(expr);
            return NULL;
        }
        expr->as.call.args = malloc(arg_count * sizeof(CGExpr *));
        if (expr->as.call.args == NULL) {
            free(expr);
            return NULL;
        }
        memcpy(expr->as.call.args, args, arg_count * sizeof(CGExpr *));
    }

    return expr;
}

void cg_expr_free(CGExpr *expr)
{
    size_t i;
    if (expr == NULL) {
        return;
    }

    if (expr->kind == CG_EXPR_BINOP) {
        cg_expr_free(expr->as.binop.left);
        cg_expr_free(expr->as.binop.right);
    } else if (expr->kind == CG_EXPR_CALL) {
        for (i = 0; i < expr->as.call.arg_count; i++) {
            cg_expr_free(expr->as.call.args[i]);
        }
        free(expr->as.call.args);
    }

    free(expr);
}

static CGStmt *alloc_stmt(CGStmtKind kind,
                          CGDataType var_type,
                          const char *target_name,
                          CGExpr *expr)
{
    CGStmt *stmt = calloc(1, sizeof(CGStmt));
    if (stmt == NULL) {
        return NULL;
    }
    stmt->kind = kind;
    stmt->var_type = var_type;
    copy_name(stmt->target_name, target_name, sizeof(stmt->target_name));
    stmt->expr = expr;
    return stmt;
}

CGStmt *cg_stmt_var_decl(const char *name, CGDataType type, CGExpr *init_expr)
{
    if (name == NULL) {
        return NULL;
    }
    return alloc_stmt(CG_STMT_VAR_DECL, type, name, init_expr);
}

CGStmt *cg_stmt_assign(const char *name, CGExpr *expr)
{
    if (name == NULL || expr == NULL) {
        return NULL;
    }
    return alloc_stmt(CG_STMT_ASSIGN, CG_TYPE_INT, name, expr);
}

CGStmt *cg_stmt_print(CGExpr *expr)
{
    if (expr == NULL) {
        return NULL;
    }
    return alloc_stmt(CG_STMT_PRINT, expr->data_type, NULL, expr);
}

CGStmt *cg_stmt_return(CGExpr *expr)
{
    return alloc_stmt(CG_STMT_RETURN,
                      (expr != NULL) ? expr->data_type : CG_TYPE_INT,
                      NULL,
                      expr);
}

CGStmt *cg_stmt_expr(CGExpr *expr)
{
    if (expr == NULL) {
        return NULL;
    }
    return alloc_stmt(CG_STMT_EXPR, expr->data_type, NULL, expr);
}

void cg_stmt_free(CGStmt *stmt)
{
    if (stmt == NULL) {
        return;
    }
    cg_expr_free(stmt->expr);
    free(stmt);
}

CGFunction *cg_func_create(const char *name, CGDataType return_type)
{
    CGFunction *func;
    if (name == NULL) {
        return NULL;
    }
    func = calloc(1, sizeof(CGFunction));
    if (func == NULL) {
        return NULL;
    }
    copy_name(func->name, name, sizeof(func->name));
    func->return_type = return_type;
    return func;
}

int cg_func_add_param(CGFunction *func, const char *name, CGDataType type)
{
    CGParam *resized;
    size_t new_count;

    if (func == NULL || name == NULL) {
        return 0;
    }
    new_count = func->param_count + 1;
    if (new_count > SIZE_MAX / sizeof(CGParam)) {
        return 0;
    }

    resized = realloc(func->params, new_count * sizeof(CGParam));
    if (resized == NULL) {
        return 0;
    }

    func->params = resized;
    copy_name(func->params[func->param_count].name,
              name,
              sizeof(func->params[func->param_count].name));
    func->params[func->param_count].type = type;
    func->param_count = new_count;
    return 1;
}

int cg_func_add_stmt(CGFunction *func, CGStmt *stmt)
{
    if (func == NULL) {
        return 0;
    }
    return append_pointer((void ***)&func->body, &func->body_count, stmt);
}

void cg_func_free(CGFunction *func)
{
    size_t i;
    if (func == NULL) {
        return;
    }
    free(func->params);
    for (i = 0; i < func->body_count; i++) {
        cg_stmt_free(func->body[i]);
    }
    free(func->body);
    free(func);
}

CGProgram *cg_program_create(void)
{
    return calloc(1, sizeof(CGProgram));
}

int cg_program_add_function(CGProgram *program, CGFunction *func)
{
    if (program == NULL) {
        return 0;
    }
    return append_pointer((void ***)&program->functions,
                          &program->function_count,
                          func);
}

int cg_program_add_main_stmt(CGProgram *program, CGStmt *stmt)
{
    if (program == NULL) {
        return 0;
    }
    return append_pointer((void ***)&program->main_stmts,
                          &program->main_stmt_count,
                          stmt);
}

void cg_program_free(CGProgram *program)
{
    size_t i;
    if (program == NULL) {
        return;
    }
    for (i = 0; i < program->function_count; i++) {
        cg_func_free(program->functions[i]);
    }
    free(program->functions);
    for (i = 0; i < program->main_stmt_count; i++) {
        cg_stmt_free(program->main_stmts[i]);
    }
    free(program->main_stmts);
    free(program);
}

/* =========================================================================
 * Sethi-Ullman Labeling
 * ========================================================================= */

/*
 * codegen_label_sethi_ullman()
 * ----------------------------
 * Assigns register-requirement labels bottom-up on an AST expression tree:
 *   - Leaves (constants and variables) require 1 register.
 *   - Function calls require max(1, max argument label) registers.
 *   - Binary nodes:
 *       if left_su == right_su -> left_su + 1
 *       else                   -> max(left_su, right_su)
 */
int codegen_label_sethi_ullman(CGExpr *expr)
{
    size_t i;
    int left_su;
    int right_su;
    int max_arg_su;

    if (expr == NULL) {
        return 0;
    }

    switch (expr->kind) {
        case CG_EXPR_INT_LIT:
        case CG_EXPR_FLOAT_LIT:
        case CG_EXPR_BOOL_LIT:
        case CG_EXPR_VAR:
            expr->su_label = 1;
            return 1;

        case CG_EXPR_CALL:
            max_arg_su = 1;
            for (i = 0; i < expr->as.call.arg_count; i++) {
                int arg_su = codegen_label_sethi_ullman(expr->as.call.args[i]);
                if (arg_su > max_arg_su) {
                    max_arg_su = arg_su;
                }
            }
            expr->su_label = max_arg_su;
            return expr->su_label;

        case CG_EXPR_BINOP:
            left_su = codegen_label_sethi_ullman(expr->as.binop.left);
            right_su = codegen_label_sethi_ullman(expr->as.binop.right);
            if (left_su <= 0 || right_su <= 0) {
                return 0;
            }
            if (left_su == right_su) {
                expr->su_label = left_su + 1;
            } else {
                expr->su_label = (left_su > right_su) ? left_su : right_su;
            }
            return expr->su_label;

        default:
            return 0;
    }
}

void codegen_print_ast_labels(const CGExpr *expr, FILE *out, int indent)
{
    int i;
    size_t j;
    if (expr == NULL || out == NULL) {
        return;
    }

    for (i = 0; i < indent; i++) {
        fputs("  ", out);
    }

    switch (expr->kind) {
        case CG_EXPR_INT_LIT:
            fprintf(out, "INT(%d) [SU=%d]\n", expr->as.int_val, expr->su_label);
            break;
        case CG_EXPR_FLOAT_LIT:
            fprintf(out, "FLOAT(%.4g) [SU=%d]\n", expr->as.float_val, expr->su_label);
            break;
        case CG_EXPR_BOOL_LIT:
            fprintf(out, "BOOL(%s) [SU=%d]\n",
                    expr->as.bool_val ? "true" : "false",
                    expr->su_label);
            break;
        case CG_EXPR_VAR:
            fprintf(out, "VAR(%s) [SU=%d]\n", expr->as.var_name, expr->su_label);
            break;
        case CG_EXPR_BINOP:
            fprintf(out, "BINOP(%s) [SU=%d]\n",
                    binop_symbol(expr->as.binop.op),
                    expr->su_label);
            codegen_print_ast_labels(expr->as.binop.left, out, indent + 1);
            codegen_print_ast_labels(expr->as.binop.right, out, indent + 1);
            break;
        case CG_EXPR_CALL:
            fprintf(out, "CALL(%s) [SU=%d]\n",
                    expr->as.call.func_name,
                    expr->su_label);
            for (j = 0; j < expr->as.call.arg_count; j++) {
                codegen_print_ast_labels(expr->as.call.args[j], out, indent + 1);
            }
            break;
    }
}

/* =========================================================================
 * Activation Frame Management
 * ========================================================================= */

void cg_frame_init(CGFrame *frame)
{
    if (frame == NULL) {
        return;
    }
    frame->slots = NULL;
    frame->slot_count = 0;
    frame->slot_capacity = 0;
    frame->param_bytes = 0;
    frame->local_bytes = 0;
}

void cg_frame_free(CGFrame *frame)
{
    if (frame == NULL) {
        return;
    }
    free(frame->slots);
    cg_frame_init(frame);
}

static int cg_frame_add_slot(CGFrame *frame,
                             const char *name,
                             CGDataType type,
                             int fp_offset,
                             int is_param)
{
    size_t new_cap;
    CGFrameSlot *resized;
    CGFrameSlot *slot;

    if (frame == NULL || name == NULL) {
        return 0;
    }

    if (frame->slot_count >= frame->slot_capacity) {
        new_cap = (frame->slot_capacity == 0) ? 8 : frame->slot_capacity * 2;
        if (new_cap > SIZE_MAX / sizeof(CGFrameSlot)) {
            return 0;
        }
        resized = realloc(frame->slots, new_cap * sizeof(CGFrameSlot));
        if (resized == NULL) {
            return 0;
        }
        frame->slots = resized;
        frame->slot_capacity = new_cap;
    }

    slot = &frame->slots[frame->slot_count];
    copy_name(slot->name, name, sizeof(slot->name));
    slot->type = type;
    slot->fp_offset = fp_offset;
    slot->is_param = is_param;
    frame->slot_count++;
    return 1;
}

const CGFrameSlot *cg_frame_lookup(const CGFrame *frame, const char *name)
{
    size_t i;
    if (frame == NULL || name == NULL) {
        return NULL;
    }
    for (i = 0; i < frame->slot_count; i++) {
        if (strcmp(frame->slots[i].name, name) == 0) {
            return &frame->slots[i];
        }
    }
    return NULL;
}

int cg_frame_build(CGFrame *frame, const CGFunction *func)
{
    size_t i;
    int local_index = 0;

    if (frame == NULL || func == NULL) {
        return 0;
    }

    cg_frame_free(frame);

    /* Parameters sit above saved FP (+0) and return address (+4) */
    for (i = 0; i < func->param_count; i++) {
        int offset = 8 + (int)i * CODEGEN_WORD_SIZE;
        if (!cg_frame_add_slot(frame,
                               func->params[i].name,
                               func->params[i].type,
                               offset,
                               1)) {
            cg_frame_free(frame);
            return 0;
        }
    }
    frame->param_bytes = (int)func->param_count * CODEGEN_WORD_SIZE;

    /* Local variable declarations sit below FP: [FP - 4], [FP - 8], ... */
    for (i = 0; i < func->body_count; i++) {
        const CGStmt *stmt = func->body[i];
        if (stmt != NULL && stmt->kind == CG_STMT_VAR_DECL) {
            if (cg_frame_lookup(frame, stmt->target_name) == NULL) {
                int offset = -((local_index + 1) * CODEGEN_WORD_SIZE);
                if (!cg_frame_add_slot(frame,
                                       stmt->target_name,
                                       stmt->var_type,
                                       offset,
                                       0)) {
                    cg_frame_free(frame);
                    return 0;
                }
                local_index++;
            }
        }
    }
    frame->local_bytes = local_index * CODEGEN_WORD_SIZE;

    return 1;
}

/* =========================================================================
 * Target Pseudo-Assembly Emission (Expressions)
 * ========================================================================= */

static const char *binop_mnemonic(CGBinOp op)
{
    switch (op) {
        case CG_OP_ADD: return "ADD";
        case CG_OP_SUB: return "SUB";
        case CG_OP_MUL: return "MUL";
        case CG_OP_DIV: return "DIV";
        case CG_OP_EQ:  return "CMP_EQ";
        case CG_OP_LT:  return "CMP_LT";
        case CG_OP_GT:  return "CMP_GT";
        default:        return "OP_UNKNOWN";
    }
}

static void format_var_operand(const CGFrame *frame,
                               const char *name,
                               char *buf,
                               size_t buf_size,
                               int *in_frame)
{
    const CGFrameSlot *slot = cg_frame_lookup(frame, name);
    if (slot != NULL) {
        if (in_frame != NULL) {
            *in_frame = 1;
        }
        if (slot->fp_offset >= 0) {
            snprintf(buf, buf_size, "[FP+%d]", slot->fp_offset);
        } else {
            snprintf(buf, buf_size, "[FP%d]", slot->fp_offset);
        }
    } else {
        if (in_frame != NULL) {
            *in_frame = 0;
        }
        snprintf(buf, buf_size, "%s", (name != NULL) ? name : "");
    }
}

static int emit_leaf(const CGExpr *expr,
                     const CGFrame *frame,
                     FILE *out,
                     int target_reg)
{
    char operand[CODEGEN_MAX_NAME + 16];
    int in_frame = 0;

    switch (expr->kind) {
        case CG_EXPR_INT_LIT:
            fprintf(out, "    LOAD R%d, #%d\n", target_reg, expr->as.int_val);
            return target_reg;

        case CG_EXPR_FLOAT_LIT:
            fprintf(out, "    LOAD R%d, #%.6g\n", target_reg, expr->as.float_val);
            return target_reg;

        case CG_EXPR_BOOL_LIT:
            fprintf(out, "    LOAD R%d, #%d\n", target_reg, expr->as.bool_val ? 1 : 0);
            return target_reg;

        case CG_EXPR_VAR:
            format_var_operand(frame,
                               expr->as.var_name,
                               operand,
                               sizeof(operand),
                               &in_frame);
            if (in_frame) {
                fprintf(out,
                        "    LOAD R%d, %s      ; %s\n",
                        target_reg,
                        operand,
                        expr->as.var_name);
            } else {
                fprintf(out, "    LOAD R%d, %s\n", target_reg, operand);
            }
            return target_reg;

        default:
            return -1;
    }
}

static int emit_call(const CGExpr *expr,
                     const CGFrame *frame,
                     FILE *out,
                     int num_regs,
                     int base_reg)
{
    int r;
    size_t i;

    /* Preserve any live registers [0..base_reg-1] across the call */
    for (r = 0; r < base_reg; r++) {
        fprintf(out, "    PUSH R%d          ; save live register\n", r);
    }

    /* Push arguments right-to-left so arg 0 ends up at [FP+8] */
    for (i = expr->as.call.arg_count; i > 0; i--) {
        int arg_reg = codegen_emit_expr(expr->as.call.args[i - 1],
                                        frame,
                                        out,
                                        num_regs,
                                        0);
        if (arg_reg < 0) {
            return -1;
        }
        fprintf(out, "    PUSH R%d          ; arg %zu\n", arg_reg, i - 1);
    }

    fprintf(out,
            "    CALL %s, %zu\n",
            expr->as.call.func_name,
            expr->as.call.arg_count);

    if (expr->as.call.arg_count > 0) {
        fprintf(out,
                "    ADD SP, SP, #%zu  ; clean pushed args\n",
                expr->as.call.arg_count * (size_t)CODEGEN_WORD_SIZE);
    }

    if (base_reg > 0) {
        fprintf(out, "    MOV R%d, R0\n", base_reg);
        for (r = base_reg - 1; r >= 0; r--) {
            fprintf(out, "    POP R%d           ; restore live register\n", r);
        }
    }

    return base_reg;
}

static int emit_binop(const CGExpr *expr,
                      const CGFrame *frame,
                      FILE *out,
                      int num_regs,
                      int base_reg)
{
    CGExpr *left = expr->as.binop.left;
    CGExpr *right = expr->as.binop.right;
    int avail = num_regs - base_reg;
    int l_su = left->su_label;
    int r_su = right->su_label;
    int l_reg;
    int r_reg;
    const char *op = binop_mnemonic(expr->as.binop.op);

    if (avail < 2) {
        return -1;
    }

    if (expr->su_label > avail) {
        /* Not enough free registers: evaluate right, spill it, then left */
        r_reg = codegen_emit_expr(right, frame, out, num_regs, base_reg);
        if (r_reg < 0) {
            return -1;
        }
        fprintf(out, "    PUSH R%d          ; spill intermediate\n", r_reg);

        l_reg = codegen_emit_expr(left, frame, out, num_regs, base_reg);
        if (l_reg < 0) {
            return -1;
        }
        fprintf(out, "    POP R%d           ; restore spilled value\n", base_reg + 1);
        fprintf(out, "    %s R%d, R%d, R%d\n", op, base_reg, l_reg, base_reg + 1);
    } else if (r_su > l_su) {
        /* Sethi-Ullman: evaluate the subtree needing more registers first */
        r_reg = codegen_emit_expr(right, frame, out, num_regs, base_reg);
        if (r_reg < 0) {
            return -1;
        }
        l_reg = codegen_emit_expr(left, frame, out, num_regs, base_reg + 1);
        if (l_reg < 0) {
            return -1;
        }
        fprintf(out, "    %s R%d, R%d, R%d\n", op, base_reg, l_reg, r_reg);
    } else {
        /* Left needs >= registers as right: evaluate left first */
        l_reg = codegen_emit_expr(left, frame, out, num_regs, base_reg);
        if (l_reg < 0) {
            return -1;
        }
        r_reg = codegen_emit_expr(right, frame, out, num_regs, base_reg + 1);
        if (r_reg < 0) {
            return -1;
        }
        fprintf(out, "    %s R%d, R%d, R%d\n", op, base_reg, l_reg, r_reg);
    }

    return base_reg;
}

int codegen_emit_expr(CGExpr *expr,
                      const CGFrame *frame,
                      FILE *out,
                      int num_regs,
                      int base_reg)
{
    if (expr == NULL || out == NULL || num_regs < 2 ||
        base_reg < 0 || base_reg >= num_regs) {
        return -1;
    }

    if (expr->su_label <= 0 && codegen_label_sethi_ullman(expr) <= 0) {
        return -1;
    }

    switch (expr->kind) {
        case CG_EXPR_INT_LIT:
        case CG_EXPR_FLOAT_LIT:
        case CG_EXPR_BOOL_LIT:
        case CG_EXPR_VAR:
            return emit_leaf(expr, frame, out, base_reg);

        case CG_EXPR_CALL:
            return emit_call(expr, frame, out, num_regs, base_reg);

        case CG_EXPR_BINOP:
            return emit_binop(expr, frame, out, num_regs, base_reg);

        default:
            return -1;
    }
}

/* =========================================================================
 * Target Pseudo-Assembly Emission (Activation Frames, Statements, Program)
 * ========================================================================= */

static const char *type_label(CGDataType type)
{
    switch (type) {
        case CG_TYPE_INT:   return "int";
        case CG_TYPE_FLOAT: return "float";
        case CG_TYPE_BOOL:  return "bool";
        default:            return "unknown";
    }
}

static void emit_store_var(const char *name,
                           int src_reg,
                           const CGFrame *frame,
                           FILE *out)
{
    char operand[CODEGEN_MAX_NAME + 16];
    int in_frame = 0;

    format_var_operand(frame, name, operand, sizeof(operand), &in_frame);
    if (in_frame) {
        fprintf(out, "    STORE %s, R%d      ; %s\n", operand, src_reg, name);
    } else {
        fprintf(out, "    STORE %s, R%d\n", operand, src_reg);
    }
}

static void emit_frame_prologue(const CGFunction *func,
                                const CGFrame *frame,
                                FILE *out)
{
    fprintf(out,
            "; --- Function %s (params: %zu, locals: %d bytes) ---\n",
            func->name,
            func->param_count,
            frame->local_bytes);
    fprintf(out, "FUNC %s:\n", func->name);
    fprintf(out, "    PUSH FP           ; save caller frame pointer\n");
    fprintf(out, "    MOV FP, SP        ; establish activation frame\n");
    if (frame->local_bytes > 0) {
        fprintf(out,
                "    SUB SP, SP, #%d   ; allocate local variables\n",
                frame->local_bytes);
    }
}

static void emit_frame_epilogue(const CGFrame *frame, FILE *out)
{
    if (frame != NULL && frame->local_bytes > 0) {
        fprintf(out, "    MOV SP, FP        ; release local variables\n");
    }
    fprintf(out, "    POP FP            ; restore caller frame pointer\n");
    fprintf(out, "    RET\n");
}

static int emit_stmt(const CGStmt *stmt,
                     const CGFrame *frame,
                     FILE *out,
                     int num_regs,
                     int in_function)
{
    int reg;

    if (stmt == NULL) {
        return 0;
    }

    switch (stmt->kind) {
        case CG_STMT_VAR_DECL:
            if (stmt->expr != NULL) {
                reg = codegen_emit_expr(stmt->expr, frame, out, num_regs, 0);
                if (reg < 0) {
                    return 0;
                }
                emit_store_var(stmt->target_name, reg, frame, out);
            }
            return 1;

        case CG_STMT_ASSIGN:
            reg = codegen_emit_expr(stmt->expr, frame, out, num_regs, 0);
            if (reg < 0) {
                return 0;
            }
            emit_store_var(stmt->target_name, reg, frame, out);
            return 1;

        case CG_STMT_PRINT:
            reg = codegen_emit_expr(stmt->expr, frame, out, num_regs, 0);
            if (reg < 0) {
                return 0;
            }
            fprintf(out,
                    "    SYSCALL_PRINT R%d ; %s\n",
                    reg,
                    type_label(stmt->expr->data_type));
            return 1;

        case CG_STMT_RETURN:
            if (stmt->expr != NULL) {
                reg = codegen_emit_expr(stmt->expr, frame, out, num_regs, 0);
                if (reg < 0) {
                    return 0;
                }
                if (reg != 0) {
                    fprintf(out, "    MOV R0, R%d\n", reg);
                }
            }
            if (in_function) {
                emit_frame_epilogue(frame, out);
            } else {
                fprintf(out, "    RET\n");
            }
            return 1;

        case CG_STMT_EXPR:
            reg = codegen_emit_expr(stmt->expr, frame, out, num_regs, 0);
            return (reg >= 0) ? 1 : 0;

        default:
            return 0;
    }
}

int codegen_emit_function(const CGFunction *func, FILE *out, int num_regs)
{
    CGFrame frame;
    size_t i;
    int has_explicit_return = 0;

    if (func == NULL || out == NULL || num_regs < 2) {
        return 0;
    }

    cg_frame_init(&frame);
    if (!cg_frame_build(&frame, func)) {
        return 0;
    }

    emit_frame_prologue(func, &frame, out);

    for (i = 0; i < func->body_count; i++) {
        if (!emit_stmt(func->body[i], &frame, out, num_regs, 1)) {
            cg_frame_free(&frame);
            return 0;
        }
    }

    if (func->body_count > 0 && func->body[func->body_count - 1] != NULL &&
        func->body[func->body_count - 1]->kind == CG_STMT_RETURN) {
        has_explicit_return = 1;
    }
    if (!has_explicit_return) {
        emit_frame_epilogue(&frame, out);
    }

    cg_frame_free(&frame);
    return 1;
}

int codegen_generate_program(const CGProgram *program, FILE *out, int num_regs)
{
    size_t i;
    int has_main_return = 0;

    if (program == NULL || out == NULL || num_regs < 2) {
        return 0;
    }

    fprintf(out,
            "; ============================================================\n"
            "; CALC+ Target Pseudo-Assembly (Sethi-Ullman, %d registers)\n"
            "; ============================================================\n\n",
            num_regs);

    for (i = 0; i < program->function_count; i++) {
        if (!codegen_emit_function(program->functions[i], out, num_regs)) {
            return 0;
        }
        fprintf(out, "\n");
    }

    if (program->main_stmt_count > 0) {
        fprintf(out, "MAIN:\n");
        for (i = 0; i < program->main_stmt_count; i++) {
            if (!emit_stmt(program->main_stmts[i], NULL, out, num_regs, 0)) {
                return 0;
            }
        }
        if (program->main_stmts[program->main_stmt_count - 1] != NULL &&
            program->main_stmts[program->main_stmt_count - 1]->kind == CG_STMT_RETURN) {
            has_main_return = 1;
        }
        if (!has_main_return) {
            fprintf(out, "    RET\n");
        }
    }

    return 1;
}

int codegen_generate_to_file(const CGProgram *program,
                             const char *filename,
                             int num_regs)
{
    FILE *out;
    int ok;

    if (program == NULL || filename == NULL) {
        return 0;
    }

    out = fopen(filename, "w");
    if (out == NULL) {
        return 0;
    }

    ok = codegen_generate_program(program, out, num_regs);
    if (ferror(out)) {
        ok = 0;
    }
    if (fclose(out) != 0) {
        ok = 0;
    }
    return ok;
}
