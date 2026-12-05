
#ifndef SWEPT_TOKEN_H
#define SWEPT_TOKEN_H

#include "Span.h"


typedef enum TokenType 
{

    L_PAREN, R_PAREN, L_BRACE, R_BRACE,
    COMMA, DOT, MINUS, PLUS, SEMICOLON, SLASH, STAR,
    COMMENT, ML_COMMENT,

    BANG, BANG_EQUAL,
    EQUAL, EQUAL_EQUAL,
    LESS, LESS_EQUAL,
    GREATER, GREATER_EQUAL,

    IDENTIFIER, STRING, CHAR, FLOAT, INT,

    AND, CLASS, ELSE, FALSE, FUNC, FOR, IF, TOK_NULL, OR,
    RETURN, SUPER, THIS, TRUE, LET, WHILE, FOR_EACH,
    CONST, IN, SHAPE, MODEL, INCLUDE,

    TOK_EOF

} TokenType;

typedef struct Token 
{
    TokenType type;
    const char *text;
    Span span;
} Token;

#endif