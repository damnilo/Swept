
#ifndef STMT_H
#define STMT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Parser.h"
#include "Expressions.h"


typedef enum StmtType {
    STMT_LET, STMT_ASSIGN, STMT_PRINT, STMT_BLOCK,
    STMT_IF, STMT_WHILE, STMT_FOR, STMT_FOREACH,
    STMT_FUNC, STMT_RETURN, STMT_SHAPE
} StmtType;

typedef struct Name Name;
struct Name {
	Token token;
	Name *next;
};

typedef struct Dim Dim;
struct Dim {
    int value;
    int is_symbol;
    Token name;
    Dim *next;
};

typedef struct TypeName TypeName;
struct TypeName {
    Token name;
    TypeName *elem;
    Dim *dims;
};

typedef struct Param Param;
struct Param {
    Token name;
    TypeName type_name;
    int has_type;
    struct Type *type;
    Param *next;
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
        struct { Expr *cond; Stmt *then_branch; Stmt *else_branch; } if_stmt;
        struct { Expr *cond; Stmt *body; } while_stmt;
        struct { Token name; Expr *low; Expr *high; Stmt *body; } for_stmt;
        struct { Token name; Expr *seq; Stmt *body; } foreach_stmt;
        struct { Token name; Param *params; int has_ret; TypeName ret_name; struct Type *ret; Stmt *body; } func;
        struct { Expr *value; } return_stmt;
        struct { Token name; } shape;
    } as;
};

Stmt *parse_program(Parser *p);

#endif
