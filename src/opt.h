
#ifndef OPT_H
#define OPT_H

#include "ir.h"
#include <stddef.h>

/*
 * Represents a Basic Block.
 * start and end are indexes in IRProgram.items.
 * end is inclusive.
 */
typedef struct {
    size_t start;
    size_t end;

    /* Maximum two outgoing edges: branch and fall-through. */
    int successors[2];
    size_t successor_count;
} BasicBlock;

/*
 * Represents the Control Flow Graph.
 */
typedef struct {
    BasicBlock *blocks;
    size_t count;
} ControlFlowGraph;

/* Basic Block and CFG operations */
int opt_build_cfg(const IRProgram *program, ControlFlowGraph *cfg);
void opt_free_cfg(ControlFlowGraph *cfg);
void opt_print_cfg(const ControlFlowGraph *cfg);

/* Optimisation operations */
size_t opt_constant_folding(IRProgram *program);
size_t opt_algebraic_identity(IRProgram *program);

/* Runs all implemented optimisations. */
size_t opt_optimize(IRProgram *program);

#endif
