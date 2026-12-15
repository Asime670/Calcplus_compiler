/* Small driver so we can test the parser before main.c exists.
   Usage: ./calcplus file.calc
   Exit 0 if the file is legal, 1 if the scanner or parser reports an error. */

#include "ast.h"
#include "errors.h"
#include "parser.tab.h"

#include <stdio.h>

extern FILE *yyin;

int main(int argc, char **argv)
{
    int status;

    if (argc != 2) {
        fprintf(stderr, "usage: %s file.calc\n", argv[0]);
        return 2;
    }

    yyin = fopen(argv[1], "r");
    if (!yyin) {
        perror(argv[1]);
        return 2;
    }

    status = yyparse();
    fclose(yyin);
    ast_free(ast_root);
    ast_root = NULL;

    if (status != 0 || err_count() > 0)
        return 1;
    return 0;
}
