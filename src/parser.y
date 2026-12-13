/* parser.y — CALC+ grammar (Bison).
   Reads the tokens from scanner.l and checks that they form a legal program.
   Expressions are saved with the constructors in ast.c.
   Anything that is not an expression is only checked, not stored.

   The three precedence tricks below are what remove the conflicts:
   1. '=' is %right, so a = b = 1 groups as a = (b = 1).
   2. LOW_CALL sits just under '(', so f(1) is a call and not a conflict.
   3. KW_IFX sits under KW_ELSE, so else binds to the nearest if.
*/

%code requires {
#include "ast.h"
}

%code {
#include "errors.h"
#include <stddef.h>

/* Means "this name is not a call". f() has no arguments, which is
   also NULL, so NULL cannot mean both things. */
static Node no_call_sentinel;

extern int yylex(void);
void yyerror(const char *s);
}

%define parse.error verbose   /* "unexpected X, expecting Y" */
%locations                    /* so errors can name a line */
%expect 0                     /* stop if Bison reports any conflict */

%union {
    int ival;
    double fval;
    char *sval;
    Node *node;
}

%token <ival> INT_LIT
%token <fval> FLOAT_LIT
%token <sval> ID
%token KW_INT KW_FLOAT KW_BOOL
%token KW_FUNC KW_RETURN KW_PRINT
%token KW_IF KW_WHILE KW_TRUE KW_FALSE

%type <node> program items item func
%type <node> block stmts stmt
%type <node> expr primary call_tail arg_list args

/* Lowest operators first, tightest last.
   %left  -> a-b-c is (a-b)-c
   %right -> a=b=c is a=(b=c) */
%right '='
%left OR
%left AND
%left EQ NE '<' '>' LE GE
%left '+' '-'
%left '*' '/' '%'
%right '!' UMINUS
%precedence LOW_CALL
%precedence '('
%nonassoc KW_IFX
%nonassoc KW_ELSE

%%

program
    : items                         { ast_root = $1; }
    ;

items
    : %empty                        { $$ = NULL; }
    | items item                    { $$ = ast_append($1, $2); }
    ;

item
    : func
    | stmt
    ;

func
    : KW_FUNC type ID '(' param_list ')' block
        { $$ = $7; }                /* keep expressions written in the body */
    ;

type
    : KW_INT
    | KW_FLOAT
    | KW_BOOL
    ;

param_list
    : %empty
    | params
    ;

params
    : param
    | params ',' param
    ;

param
    : type ID
    ;

block
    : '{' stmts '}'                 { $$ = $2; }
    ;

stmts
    : %empty                        { $$ = NULL; }
    | stmts stmt                    { $$ = ast_append($1, $2); }
    ;

stmt
    : type ID ';'                   { $$ = NULL; }
    | type ID '=' expr ';'          { $$ = $4; }
    | KW_RETURN ';'                 { $$ = NULL; }
    | KW_RETURN expr ';'            { $$ = $2; }
    | KW_PRINT expr ';'             { $$ = $2; }
    | expr ';'                      { $$ = $1; }
    | block
    | KW_IF '(' expr ')' stmt %prec KW_IFX
        { $$ = ast_append($3, $5); }
    | KW_IF '(' expr ')' stmt KW_ELSE stmt
        { $$ = ast_append($3, ast_append($5, $7)); }
    | KW_WHILE '(' expr ')' stmt
        { $$ = ast_append($3, $5); }
    /* Panic mode: skip tokens until ';' and continue with the next statement.
       yyerrok lets the next error be reported too. */
    | error ';'
        { yyerrok; $$ = NULL; }
    ;

expr
    : primary
    | expr '=' expr                 { $$ = make_binop('=', $1, $3, @2.first_line); }
    | expr OR expr                  { $$ = make_binop(OR, $1, $3, @2.first_line); }
    | expr AND expr                 { $$ = make_binop(AND, $1, $3, @2.first_line); }
    | expr EQ expr                  { $$ = make_binop(EQ, $1, $3, @2.first_line); }
    | expr NE expr                  { $$ = make_binop(NE, $1, $3, @2.first_line); }
    | expr '<' expr                 { $$ = make_binop('<', $1, $3, @2.first_line); }
    | expr '>' expr                 { $$ = make_binop('>', $1, $3, @2.first_line); }
    | expr LE expr                  { $$ = make_binop(LE, $1, $3, @2.first_line); }
    | expr GE expr                  { $$ = make_binop(GE, $1, $3, @2.first_line); }
    | expr '+' expr                 { $$ = make_binop('+', $1, $3, @2.first_line); }
    | expr '-' expr                 { $$ = make_binop('-', $1, $3, @2.first_line); }
    | expr '*' expr                 { $$ = make_binop('*', $1, $3, @2.first_line); }
    | expr '/' expr                 { $$ = make_binop('/', $1, $3, @2.first_line); }
    | expr '%' expr                 { $$ = make_binop('%', $1, $3, @2.first_line); }
    | '!' expr                      { $$ = make_unop('!', $2, @1.first_line); }
    | '-' expr %prec UMINUS         { $$ = make_unop('-', $2, @1.first_line); }
    | '+' expr %prec UMINUS         { $$ = make_unop('+', $2, @1.first_line); }
    ;

primary
    : INT_LIT                       { $$ = make_int_lit($1, @1.first_line); }
    | FLOAT_LIT                     { $$ = make_float_lit($1, @1.first_line); }
    | KW_TRUE                       { $$ = make_bool_lit(1, @1.first_line); }
    | KW_FALSE                      { $$ = make_bool_lit(0, @1.first_line); }
    | ID call_tail
        {
            if ($2 == &no_call_sentinel)
                $$ = make_id($1, @1.first_line);
            else
                $$ = make_call($1, $2, @1.first_line);
        }
    | '(' expr ')'                  { $$ = $2; }
    ;

/* After a name, '(' may or may not follow.
   Empty tail + %prec LOW_CALL tells Bison to shift '(' (it is a call)
   instead of reducing the name too early. That is the conflict fix. */
call_tail
    : %empty %prec LOW_CALL         { $$ = &no_call_sentinel; }
    | '(' arg_list ')'              { $$ = $2; }
    ;

arg_list
    : %empty                        { $$ = NULL; }
    | args                          { $$ = $1; }
    ;

args
    : expr                          { $$ = $1; }
    | args ',' expr                 { $$ = ast_append($1, $3); }
    ;

%%

/* Bison calls this on a syntax error. The scanner filled in the line. */
void yyerror(const char *s)
{
    int line = yylloc.first_line > 0 ? yylloc.first_line : 1;
    err_report(ERR_SYNTAX, line, "%s", s);
}
