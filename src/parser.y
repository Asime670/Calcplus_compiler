
%code requires {
    #include "ast.h"
}

%{
#include <stdio.h>
#include <stdlib.h>
#include "ast.h"

int yylex(void);
void yyerror(const char *s);

extern int yylineno;

ASTNode *root = NULL;
int parse_had_error = 0;
%}

%define parse.error verbose
%define parse.trace

%union {
    int int_value;
    float float_value;
    char *identifier;
    ASTNode *node;
}

%token <int_value> INTEGER
%token <float_value> FLOAT
%token <int_value> BOOLEAN
%token <identifier> IDENTIFIER

%type <node> expression
%destructor { ast_free($$); } <node>
%destructor { free($$); } <identifier>

%left '+' '-'
%left '*' '/'
%right UMINUS

%start program

%%

program:
      %empty
    | program expression '\n'
      {
          ast_free(root);
          root = $2;
      }
    | program error '\n'
      {
          fprintf(stderr,
                  "Recovered from syntax error near line %d\n",
                  yylineno);
          yyerrok;
      }
    ;

expression:
      INTEGER
      {
          $$ = make_int_literal($1, yylineno);
      }
    | FLOAT
      {
          $$ = make_float_literal($1, yylineno);
      }
    | BOOLEAN
      {
          $$ = make_bool_literal($1, yylineno);
      }
    | IDENTIFIER
      {
          $$ = make_identifier($1, yylineno);
          free($1);
      }
    | expression '+' expression
      {
          $$ = make_binop("+", $1, $3, yylineno);
      }
    | expression '-' expression
      {
          $$ = make_binop("-", $1, $3, yylineno);
      }
    | expression '*' expression
      {
          $$ = make_binop("*", $1, $3, yylineno);
      }
    | expression '/' expression
      {
          $$ = make_binop("/", $1, $3, yylineno);
      }
    | '-' expression %prec UMINUS
      {
          $$ = make_unop("-", $2, yylineno);
      }
    | '(' expression ')'
      {
          $$ = $2;
      }
    ;

%%

void yyerror(const char *s)
{
  parse_had_error = 1;
    fprintf(stderr, "Syntax error at line %d: %s\n",
            yylineno, s);
}
