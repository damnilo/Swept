
#ifndef SWEPT_LEXER_H
#define SWEPT_LEXER_H

#include "Arena.h"
#include "Diag.h"
#include "Token.h"

typedef struct Lexer 
{
    const char *file;
    const char *src;
    size_t length;
    size_t pos;
    int line;
    int col;
    Arena *arena;
    Diag *diag;
    Token *tokens;
    int fstring;
    int fstring_expr;
} Lexer;

void lexer_init(Lexer *lex, const char *file, const char *src, size_t length, Arena *arena, Diag *diag);

Token lexer_next(Lexer *lex);

#endif