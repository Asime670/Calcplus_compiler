#include <stdio.h>
#include "ast.h"

extern int yyparse(void);
extern ASTNode *root;
extern int parse_had_error;

int main(void)
{
    int parse_result;

    printf("Enter an arithmetic expression:\n");
    parse_result = yyparse();

    if (parse_result == 0) {
        if (parse_had_error) {
            printf("\nParsing completed with syntax errors.\n");
        } else {
            printf("\nParsing completed successfully.\n");
        }
    } else {
        printf("\nParsing failed.\n");
    }

    if (parse_result == 0 && root != NULL) {
        printf("\nAbstract Syntax Tree:\n");
        ast_print(root, 0);
    }

    ast_free(root);
    root = NULL;

    return 0;
}