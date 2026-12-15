#include "Expressions.h"


Expr *new_expr(Arena *arena, ExprType kind, Span span)
{
    Expr *expr = arena_alloc(arena, sizeof(*expr));
    expr->kind = kind;
    expr->span = span;

    return expr;
}

Expr *expr_int(Arena *arena, Token token, long value)
{
    Expr *expr = new_expr(arena, EXPR_INT, token.span);
    expr->as.ival = value;
    
    return expr;
}

Expr *expr_float(Arena *arena, Token token, double value)
{
    Expr *expr = new_expr(arena, EXPR_FLOAT, token.span);
    expr->as.fval = value;
    
    return expr;
}

Expr *expr_bool(Arena *arena, Token token, int value)
{
    Expr *expr = new_expr(arena, EXPR_BOOL, token.span);
    expr->as.bval = value;
    
    return expr;
}

Expr *expr_char(Arena *arena, Token token, char value)
{
    Expr *expr = new_expr(arena, EXPR_CHAR, token.span);
    expr->as.cval = value;
    
    return expr;
}

Expr *expr_if(Arena *arena, Token token, Expr *cond, Expr *then_expr, Expr *else_expr)
{
    Expr *expr = new_expr(arena, EXPR_IF, token.span);
    expr->as.if_expr.cond = cond;
    expr->as.if_expr.then_expr = then_expr;
    expr->as.if_expr.else_expr = else_expr;

    return expr;
}

Expr *expr_name(Arena *arena, Token token)
{
    Expr *expr = new_expr(arena, EXPR_NAME, token.span);
    expr->as.name.text = token.text;
    expr->as.name.len = token.span.len;
    
    return expr;
}

Expr *expr_string(Arena *arena, Token token)
{
    Expr *expr = new_expr(arena, EXPR_STRING, token.span);
    expr->as.string_expr.text = token.text + 1;
    expr->as.string_expr.len = token.span.len - 2;

    return expr;
}

Expr *expr_fstring(Arena *arena, Token token, Piece *piece)
{
    Expr *expr = new_expr(arena, EXPR_FSTRING, token.span);
    expr->as.fstring_expr.head = piece;

    return expr;
}

Expr *expr_list(Arena *arena, Token token, Item *item)
{
    Expr *expr = new_expr(arena, EXPR_LIST, token.span);
    expr->as.list_expr.item = item;

    return expr;
}

Expr *expr_binary(Arena *arena, BinaryOp op, Token token, Expr *left, Expr *right)
{
    Expr *expr = new_expr(arena, EXPR_BINARY, token.span);
    expr->as.binary.op = op;
    expr->as.binary.left = left;
    expr->as.binary.right = right;
    
    return expr;
}

Expr *expr_unary(Arena *arena, UnaryOp op, Token token, Expr *right)
{
    Expr *expr = new_expr(arena, EXPR_UNARY, token.span);
    expr->as.unary.op = op;
    expr->as.unary.expr = right;
    
    return expr;
}

Expr *expr_call(Arena *arena, Token token, Expr *called, Arg *args)
{
    Expr *expr = new_expr(arena, EXPR_CALL, token.span);
    expr->as.call.called = called;
    expr->as.call.args = args;
    
    return expr;
}
