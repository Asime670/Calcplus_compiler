/* src/parser.y */

%code requires {
    #include "ast.h"
}

%{
#include <stdio.h>
#include <stdlib.h>
#include "ast.h"

int yylex(void);
void yyerror(const char *message);

int parse_had_error = 0;

static void record_expression(Node *expression)
{
    if (expression != NULL)
        ast_root = ast_append(ast_root, expression);
}
%}

%code provides {
    extern int parse_had_error;
}

%define parse.error verbose
%define parse.trace
%locations

%union {
    int ival;
    double fval;
    char *sval;
    Node *node;
}

/* Tokens returned by scanner.l */
%token <ival> INT_LIT "integer literal"
%token <fval> FLOAT_LIT "floating-point literal"
%token <sval> ID "identifier"

%token KW_INT "int"
%token KW_FLOAT "float"
%token KW_BOOL "bool"
%token KW_FUNC "func"
%token KW_RETURN "return"
%token KW_PRINT "print"
%token KW_IF "if"
%token KW_ELSE "else"
%token KW_WHILE "while"
%token KW_TRUE "true"
%token KW_FALSE "false"

%token EQ "=="
%token NE "!="
%token LE "<="
%token GE ">="
%token AND "&&"
%token OR "||"

%destructor { free($$); } <sval>
%destructor { ast_free($$); } <node>

/* Precedence declarations, from lowest to highest. */
%right '='
%left OR
%left AND
%nonassoc EQ NE
%nonassoc '<' LE '>' GE
%left '+' '-'
%left '*' '/' '%'
%precedence UMINUS UNOT

/* Used to resolve the dangling-else ambiguity. */
%precedence IF_WITHOUT_ELSE
%precedence KW_ELSE

%type <node> initializer_opt
%type <node> expression
%type <node> primary
%type <node> argument_list_opt
%type <node> argument_list

%start program

%expect 0

%%

program
    : reset_state external_list
      {
      }
    ;

reset_state
    : %empty
      {
          ast_free(ast_root);
          ast_root = NULL;
          parse_had_error = 0;
      }
    ;

external_list
    : %empty
      {
      }
    | external_list external
      {
      }
    ;

external
    : variable_declaration
      {
      }
    | function_definition
      {
      }
    ;

type_spec
    : KW_INT
      {
      }
    | KW_FLOAT
      {
      }
    | KW_BOOL
      {
      }
    ;

variable_declaration
    : type_spec ID initializer_opt ';'
      {
          free($2);
          record_expression($3);
      }
    ;

initializer_opt
    : %empty
      {
          $$ = NULL;
      }
    | '=' expression
      {
          $$ = $2;
      }
    ;

function_definition
    : KW_FUNC type_spec ID '(' parameter_list_opt ')' block
      {
          free($3);
      }
    ;

parameter_list_opt
    : %empty
      {
      }
    | parameter_list
      {
      }
    ;

parameter_list
    : parameter
      {
      }
    | parameter_list ',' parameter
      {
      }
    ;

parameter
    : type_spec ID
      {
          free($2);
      }
    ;

block
    : '{' statement_list '}'
      {
      }
    ;

statement_list
    : %empty
      {
      }
    | statement_list statement
      {
      }
    ;

statement
    : block
      {
      }
    | variable_declaration
      {
      }
    | expression ';'
      {
          record_expression($1);
      }
    | KW_PRINT '(' expression ')' ';'
      {
          record_expression($3);
      }
    | KW_RETURN expression ';'
      {
          record_expression($2);
      }
    | KW_IF condition statement %prec IF_WITHOUT_ELSE
      {
      }
    | KW_IF condition statement KW_ELSE statement
      {
      }
    | KW_WHILE condition statement
      {
      }
    | ';'
      {
      }
    ;

condition
    : '(' expression ')'
      {
          record_expression($2);
      }
    ;

expression
    : primary
      {
          $$ = $1;
      }
    | expression '=' expression
      {
          $$ = make_binop('=', $1, $3, @2.first_line);
      }
    | expression OR expression
      {
          $$ = make_binop(OR, $1, $3, @2.first_line);
      }
    | expression AND expression
      {
          $$ = make_binop(AND, $1, $3, @2.first_line);
      }
    | expression EQ expression
      {
          $$ = make_binop(EQ, $1, $3, @2.first_line);
      }
    | expression NE expression
      {
          $$ = make_binop(NE, $1, $3, @2.first_line);
      }
    | expression '<' expression
      {
          $$ = make_binop('<', $1, $3, @2.first_line);
      }
    | expression LE expression
      {
          $$ = make_binop(LE, $1, $3, @2.first_line);
      }
    | expression '>' expression
      {
          $$ = make_binop('>', $1, $3, @2.first_line);
      }
    | expression GE expression
      {
          $$ = make_binop(GE, $1, $3, @2.first_line);
      }
    | expression '+' expression
      {
          $$ = make_binop('+', $1, $3, @2.first_line);
      }
    | expression '-' expression
      {
          $$ = make_binop('-', $1, $3, @2.first_line);
      }
    | expression '*' expression
      {
          $$ = make_binop('*', $1, $3, @2.first_line);
      }
    | expression '/' expression
      {
          $$ = make_binop('/', $1, $3, @2.first_line);
      }
    | expression '%' expression
      {
          $$ = make_binop('%', $1, $3, @2.first_line);
      }
    | '-' expression %prec UMINUS
      {
          $$ = make_unop('-', $2, @1.first_line);
      }
    | '!' expression %prec UNOT
      {
          $$ = make_unop('!', $2, @1.first_line);
      }
    ;

primary
    : INT_LIT
      {
          $$ = make_int_lit($1, @1.first_line);
      }
    | FLOAT_LIT
      {
          $$ = make_float_lit($1, @1.first_line);
      }
    | KW_TRUE
      {
          $$ = make_bool_lit(1, @1.first_line);
      }
    | KW_FALSE
      {
          $$ = make_bool_lit(0, @1.first_line);
      }
    | ID '(' argument_list_opt ')'
      {
          $$ = make_call($1, $3, @1.first_line);
      }
    | ID
      {
          $$ = make_id($1, @1.first_line);
      }
    | '(' expression ')'
      {
          $$ = $2;
      }
    ;

argument_list_opt
    : %empty
      {
          $$ = NULL;
      }
    | argument_list
      {
          $$ = $1;
      }
    ;

argument_list
    : expression
      {
          $$ = $1;
      }
    | argument_list ',' expression
      {
          $$ = ast_append($1, $3);
      }
    ;

%%

void yyerror(const char *message)
{
    parse_had_error = 1;

    int line = yylloc.first_line;
    if (line <= 0)
        line = 1;

    fprintf(stderr, "Syntax error at line %d: %s\n", line, message);
}
