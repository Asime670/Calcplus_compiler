#ifndef ERRORS_H
#define ERRORS_H

/* Shared by the scanner (bad characters) and the parser (bad grammar). */

typedef enum {
    ERR_LEXICAL,
    ERR_SYNTAX,
    ERR_SEMANTIC
} ErrorKind;

void err_report(ErrorKind kind, int line, const char *fmt, ...);
int err_count(void);
void err_reset(void);

#endif
