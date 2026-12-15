#include "errors.h"

#include <stdarg.h>
#include <stdio.h>

static int error_count;

static const char *kind_name(ErrorKind kind)
{
    switch (kind) {
    case ERR_LEXICAL: return "lexical error";
    case ERR_SYNTAX: return "syntax error";
    case ERR_SEMANTIC: return "semantic error";
    default: return "error";
    }
}

/* One place for every error line. The scanner and yyerror both call this,
   so the message always looks like: "syntax error: line 2: ..." */
void err_report(ErrorKind kind, int line, const char *fmt, ...)
{
    va_list ap;

    error_count++;
    if (line < 1)
        line = 1;
    fprintf(stderr, "%s: line %d: ", kind_name(kind), line);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

int err_count(void)
{
    return error_count;
}

void err_reset(void)
{
    error_count = 0;
}
