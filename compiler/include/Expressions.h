#ifndef SWEPT_EXPRESSIONS_H
#define SWEPT_EXPRESSIONS_H

#include "Arena.h"
#include "Token.h"

typedef enum ExprType {
    EXPR_INT, EXPR_FLOAT, EXPR_BOOL, EXPR_CHAR, EXPR_NULL,
    EXPR_NAME, EXPR_UNARY, EXPR_BINARY, EXPR_CALL, EXPR_IF,
    EXPR_STRING, EXPR_FSTRING, EXPR_LIST
} ExprType;

typedef enum UnaryOp { NOT, NEG } UnaryOp;

typedef enum BinaryOp {
    BIN_ADD, BIN_SUB, BIN_MUL, BIN_DIV, BIN_MOD, BIN_MATMUL,
    BIN_EQ, BIN_NEQ, BIN_LT, BIN_LEQ, BIN_GT, BIN_GEQ,
    BIN_AND, BIN_OR
} BinaryOp;

typedef struct Expr Expr;
typedef struct Arg Arg;
typedef struct Piece Piece;
typedef struct Item Item;

struct Arg {
    const char *name;
    int name_len;
    Expr *value;
    Arg *next;
};

struct Piece {
    const char *text;
    int len;
    Expr *expr;
    Piece *next;
};

struct Item {
    Expr *value;
    Item *next;
};

struct Expr {
    ExprType kind;
    Span span;
    struct Type *type;

    union {
        long ival;
        double fval;
        int bval;
        char cval;

        struct { const char *text; int len; } name;
        struct { UnaryOp op; Expr *expr; } unary;
        struct { BinaryOp op; Expr *left; Expr *right; } binary;
        struct { Expr *called; Arg *args; } call;
        struct { Expr *cond; Expr *then_expr; Expr *else_expr; } if_expr;
        struct { const char *text; int len; } string_expr;
        struct { Piece *head; } fstring_expr;
        struct { Item *item; } list_expr;
    } as;
};

Expr *new_expr(Arena *arena, ExprType kind, Span span);
Expr *expr_int(Arena *arena, Token token, long value);
Expr *expr_float(Arena *arena, Token token, double value);
Expr *expr_bool(Arena *arena, Token token, int value);
Expr *expr_char(Arena *arena, Token token, char value);
Expr *expr_name(Arena *arena, Token token);
Expr *expr_string(Arena *arena, Token token);
Expr *expr_fstring(Arena *arena, Token token, Piece *piece);
Expr *expr_list(Arena *arena, Token token, Item *item);
Expr *expr_binary(Arena *arena, BinaryOp op, Token token, Expr *left, Expr *right);
Expr *expr_unary(Arena *arena, UnaryOp op, Token token, Expr *right);
Expr *expr_call(Arena *arena, Token token, Expr *called, Arg *args);
Expr *expr_if(Arena *arena, Token token, Expr *cond, Expr *then_expr, Expr *else_expr);

#endif
