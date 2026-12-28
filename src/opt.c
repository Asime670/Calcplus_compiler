
#include "opt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>

/* -------------------------------------------------
   HELPER FUNCTIONS
   ------------------------------------------------- */

/* Case-insensitive string comparison. */
static int str_equal(const char *a, const char *b)
{
    if (a == NULL || b == NULL)
        return 0;

    while (*a && *b) {
        if (tolower((unsigned char)*a) !=
            tolower((unsigned char)*b))
            return 0;

        a++;
        b++;
    }

    return *a == '\0' && *b == '\0';
}

/* Check whether a string represents a number. */
static int is_number(const char *text, double *value)
{
    char *end;
    double number;

    if (text == NULL || text[0] == '\0')
        return 0;

    errno = 0;
    number = strtod(text, &end);

    if (end == text || *end != '\0' || errno == ERANGE)
        return 0;

    if (!isfinite(number))
        return 0;

    if (value != NULL)
        *value = number;

    return 1;
}

/* Replace an instruction with an assignment. */
static void make_assignment(Quadruple *q, const char *value)
{
    snprintf(q->op, sizeof(q->op), "=");
    snprintf(q->arg1, sizeof(q->arg1), "%s", value);
    q->arg2[0] = '\0';
}

