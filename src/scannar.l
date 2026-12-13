
%option yylineno
%option noinput nounput

%{
#include "parser.tab.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
%}

%%

[0-9]+\.[0-9]+ {
    yylval.float_value = atof(yytext);
    return FLOAT;
}

[0-9]+ {
    yylval.int_value = atoi(yytext);
    return INTEGER;
}

"true" {
    yylval.int_value = 1;
    return BOOLEAN;
}

"false" {
    yylval.int_value = 0;
    return BOOLEAN;
}

[a-zA-Z_][a-zA-Z0-9_]* {
    yylval.identifier = malloc(yyleng + 1);

    if (yylval.identifier == NULL) {
        fprintf(stderr, "Memory allocation failed\n");
        exit(EXIT_FAILURE);
    }

    strcpy(yylval.identifier, yytext);
    return IDENTIFIER;
}

[+\-*/()] {
    return yytext[0];
}

[ \t\r]+ {
    /* Ignore spaces, tabs and carriage returns */
}

\n {
    return '\n';
}

. {
    fprintf(stderr,
            "Lexical error at line %d: unexpected character '%s'\n",
            yylineno, yytext);
    return yytext[0];
}

%%

int yywrap(void)
{
    return 1;
}
