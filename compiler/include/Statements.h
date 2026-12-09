
#ifndef STMT_H
#define STMT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Parser.h"
#include "Expressions.h"


typedef enum StmtType {
    STMT_LET, STMT_ASSIGN, STMT_PRINT, STMT_BLOCK
} StmtType;

typedef struct Name Name;
struct Name {
	Token token;
	Name *next;
};

typedef struct Stmt Stmt;
struct Stmt {
    StmtType type;
    Span span;
    Stmt *next;

    union {
        struct { int is_const; Name *names; Expr *value; } let;
        struct { Expr *target; Expr *value; } assign;
        struct { Expr *expr; } print;
        struct { Stmt *body; } block;
    } as;
};

Stmt *parse_program(Parser *p);

#endif
