#ifndef SWEPT_PARSER_H
#define SWEPT_PARSER_H

#include "Diag.h"
#include "Expressions.h"

typedef struct Parser {
    int curr;
    Token *tokens;
    Arena *arena;
    Diag *diag;
} Parser;

Expr *parse_or(Parser *p);
Expr *parse_and(Parser *p);
Expr *parse_cmp(Parser *p);
Expr *parse_term(Parser *p);
Expr *parse_factor(Parser *p);
Expr *parse_unary(Parser *p);
Expr *parse_primary(Parser *p);

#endif
