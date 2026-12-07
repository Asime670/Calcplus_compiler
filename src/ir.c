
/*
 * ir.c
 * ----
 * Implementation of the Intermediate Representation (IR)
 * module for the Calcplus compiler.
 *
 * This file currently implements the core storage operations
 * required by the IR generator:
 *
 * 1. Initialize an IR program.
 * 2. Release allocated memory.
 * 3. Generate unique temporary variables.
 * 4. Store quadruple instructions.
 *
 * Postfix conversion and complete TAC generation will be
 * implemented in subsequent milestones.
 */

#include "ir.h"
#include <string.h>
#include <stdint.h>


/*
 * copy_field()
 * ------------
 * Safely copies a string into a fixed-size destination field.
 *
 * This helper ensures that strings do not exceed the available
 * buffer size and that the destination is null-terminated.
 *
 * destination - Field receiving the copied string.
 * source      - String to copy.
 * destination_size - Maximum capacity of the destination.
 */
static void copy_field(char *destination,
                       const char *source,
                       size_t destination_size)
{
    if (destination == NULL || destination_size == 0) {
        return;
    }

    if (source == NULL) {
        destination[0] = '\0';
        return;
    }

    snprintf(destination, destination_size, "%s", source);
}


/*
 * ir_init()
 * ---------
 * Initializes an IRProgram before instructions are generated.
 *
 * An initial capacity of eight quadruples is allocated.
 * The array can grow later when more instructions are added.
 *
 * program - IR program to initialize.
 */
void ir_init(IRProgram *program)
{
    if (program == NULL) {
        return;
    }

    program->count = 0;
    program->capacity = 8;
    program->next_temp = 1;

    program->items = malloc(program->capacity * sizeof(Quadruple));

    /*
     * If memory allocation fails, reset capacity to zero.
     * This allows the caller to detect that initialization
     * did not successfully allocate storage.
     */
    if (program->items == NULL) {
        program->capacity = 0;
    }
}


/*
 * ir_free()
 * ---------
 * Releases all dynamically allocated memory belonging to
 * the IRProgram.
 *
 * After releasing memory, the structure is reset to an empty
 * state to avoid retaining invalid pointers.
 *
 * program - IR program whose memory should be released.
 */
void ir_free(IRProgram *program)
{
    if (program == NULL) {
        return;
    }

    free(program->items);

    program->items = NULL;
    program->count = 0;
    program->capacity = 0;
    program->next_temp = 1;
}


/*
 * ir_new_temp()
 * -------------
 * Generates a unique temporary variable name.
 *
 * Temporary variables are used to store intermediate results
 * during expression translation.
 *
 * Example:
 *     t1 = a + b
 *     t2 = t1 * c
 *
 * program - IR program containing the temporary counter.
 * buffer  - Destination buffer for the generated name.
 * size    - Size of the destination buffer.
 */
void ir_new_temp(IRProgram *program, char *buffer, size_t size)
{
    if (program == NULL || buffer == NULL || size == 0) {
        return;
    }

    snprintf(buffer, size, "t%u", program->next_temp);
    program->next_temp++;
}


/*
 * ir_add_quad()
 * -------------
 * Adds one quadruple instruction to the IR program.
 *
 * Each quadruple stores:
 *     Operation | First operand | Second operand | Result
 *
 * If the allocated array becomes full, its capacity is doubled
 * using realloc() to accommodate additional instructions.
 *
 * program - IR program receiving the instruction.
 * op      - Operation to perform.
 * arg1    - First operand.
 * arg2    - Second operand.
 * result  - Destination of the operation.
 *
 * Returns:
 *     1 when the quadruple is stored successfully.
 *     0 when an invalid argument or memory error occurs.
 */
int ir_add_quad(IRProgram *program,
                const char *op,
                const char *arg1,
                const char *arg2,
                const char *result)
{
    if (program == NULL || op == NULL || arg1 == NULL ||
        arg2 == NULL || result == NULL) {
        return 0;
    }

    /*
     * Check whether additional storage is required.
     * Double the capacity instead of reallocating for every
     * new instruction, reducing repeated memory operations.
     */
    if (program->count >= program->capacity) {

        size_t new_capacity;

        if (program->capacity == 0) {
            new_capacity = 8;
        } else {
            if (program->capacity > SIZE_MAX / 2) {
                return 0;
            }

            new_capacity = program->capacity * 2;
        }

        if (new_capacity > SIZE_MAX / sizeof(Quadruple)) {
            return 0;
        }

        Quadruple *new_items = realloc(
            program->items,
            new_capacity * sizeof(Quadruple)
        );

        /*
         * Do not overwrite the original pointer if realloc()
         * fails. The existing instructions remain available.
         */
        if (new_items == NULL) {
            return 0;
        }

        program->items = new_items;
        program->capacity = new_capacity;
    }

    /*
     * Store the instruction in the next available position.
     * copy_field() safely copies each component into its field.
     */
    Quadruple *quad = &program->items[program->count];

    copy_field(quad->op, op, sizeof(quad->op));
    copy_field(quad->arg1, arg1, sizeof(quad->arg1));
    copy_field(quad->arg2, arg2, sizeof(quad->arg2));
    copy_field(quad->result, result, sizeof(quad->result));

    /* Update the number of stored instructions. */
    program->count++;

    return 1;
}
