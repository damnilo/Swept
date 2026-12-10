#include "Type.h"

#include <string.h>

static struct Type type_int = { TYPE_INT };
static struct Type type_float = { TYPE_FLOAT };
static struct Type type_bool = { TYPE_BOOL };
static struct Type type_char = { TYPE_CHAR };
static struct Type type_null = { TYPE_NULL };

static int same_type(struct Type *a, struct Type *b)
{
    return a == b;
}

static int is_numeric(struct Type *t)
{
    return t == &type_int || t == &type_float;
}

typedef struct Binding Binding;
struct Binding {
    const char *text;
    int len;
    int is_const;
    Span span;
    struct Type *type;
    Binding *next;
};

typedef struct Scope Scope;
struct Scope {
    Binding *bindings;
    Scope *parent;
};

static int same_name(const char *a, int a_len, const char *b, int b_len)
{
    return a_len == b_len && memcmp(a, b, (size_t)a_len) == 0;
}

static Binding *lookup_here(Scope *scope, const char *text, int len)
{
    Binding *binding = scope->bindings;

    while (binding != NULL) {
        if (same_name(binding->text, binding->len, text, len)) {
            return binding;
        }

        binding = binding->next;
    }

    return NULL;
}

static Binding *lookup(Scope *scope, const char *text, int len)
{
    while (scope != NULL) {
        Binding *binding = lookup_here(scope, text, len);

        if (binding != NULL) return binding;

        scope = scope->parent;
    }

    return NULL;
}

static Binding *declare(Scope *scope, Token token, int is_const, struct Type *type, Arena *arena)
{
    Binding *binding = arena_alloc(arena, sizeof(*binding));

    binding->text = token.text;
    binding->len = token.span.len;
    binding->is_const = is_const;
    binding->span = token.span;
    binding->type = type;
    binding->next = scope->bindings;
    scope->bindings = binding;

    return binding;
}

static int check_expr(Scope *scope, Expr *expr, Arena *arena, Diag *diag);
static int check_stmt(Scope *scope, Stmt *stmt, Arena *arena, Diag *diag);
static int check_stmts(Scope *scope, Stmt *stmt, Arena *arena, Diag *diag);

static int check_expr(Scope *scope, Expr *expr, Arena *arena, Diag *diag)
{
    if (expr->kind == EXPR_INT) {
        expr->type = &type_int;
        return 1;
    }
    if (expr->kind == EXPR_FLOAT) {
        expr->type = &type_float;
        return 1;
    }
    if (expr->kind == EXPR_BOOL) {
        expr->type = &type_bool;
        return 1;
    }
    if (expr->kind == EXPR_CHAR) {
        expr->type = &type_char;
        return 1;
    }
    if (expr->kind == EXPR_NULL) {
        expr->type = &type_null;
        return 1;
    }

    if (expr->kind == EXPR_NAME) {
        Binding *binding = lookup(scope, expr->as.name.text, expr->as.name.len);

        expr->type = binding->type;
        return 1;
    }

    if (expr->kind == EXPR_UNARY) {
        struct Type *operand;

        if (check_expr(scope, expr->as.unary.expr, arena, diag) == 0) return 0;

        operand = expr->as.unary.expr->type;
        if (expr->as.unary.op == NOT) {
            if (!same_type(operand, &type_bool)) {
                diag_error(diag, &expr->span, "expected bool");
                return 0;
            }

            expr->type = &type_bool;
            return 1;
        }

        if (!same_type(operand, &type_int) && !same_type(operand, &type_float)) {
            diag_error(diag, &expr->span, "expected int or float");
            return 0;
        }

        expr->type = operand;
        return 1;
    }

    if (expr->kind == EXPR_BINARY) {
        struct Type *left;
        struct Type *right;
        BinaryOp op;

        if (check_expr(scope, expr->as.binary.left, arena, diag) == 0) return 0;
        if (check_expr(scope, expr->as.binary.right, arena, diag) == 0) return 0;

        left = expr->as.binary.left->type;
        right = expr->as.binary.right->type;
        op = expr->as.binary.op;

        if (op == BIN_ADD || op == BIN_SUB || op == BIN_MUL || op == BIN_DIV || op == BIN_MOD) {
            if (!same_type(left, right) || !is_numeric(left)) {
                diag_error(diag, &expr->span, "operands have different types");
                return 0;
            }

            expr->type = left;
            return 1;
        }

        if (op == BIN_EQ || op == BIN_NEQ) {
            if (!same_type(left, right)) {
                diag_error(diag, &expr->span, "operands have different types");
                return 0;
            }

            expr->type = &type_bool;
            return 1;
        }

        if (op == BIN_LT || op == BIN_LEQ || op == BIN_GT || op == BIN_GEQ) {
            if (!same_type(left, right) || !is_numeric(left)) {
                diag_error(diag, &expr->span, "expected int or float");
                return 0;
            }

            expr->type = &type_bool;
            return 1;
        }

        if (!same_type(left, &type_bool) || !same_type(right, &type_bool)) {
            diag_error(diag, &expr->span, "expected bool");
            return 0;
        }

        expr->type = &type_bool;
        return 1;
    }

    diag_error(diag, &expr->span, "call is not supported yet");
    return 0;
}

static int check_stmt(Scope *scope, Stmt *stmt, Arena *arena, Diag *diag)
{
    if (stmt->type == STMT_LET) {
        if (check_expr(scope, stmt->as.let.value, arena, diag) == 0) return 0;

        declare(scope, stmt->as.let.names->token, stmt->as.let.is_const, stmt->as.let.value->type, arena);
        return 1;
    }

    if (stmt->type == STMT_ASSIGN) {
        Expr *target = stmt->as.assign.target;
        Binding *binding = lookup(scope, target->as.name.text, target->as.name.len);

        if (check_expr(scope, stmt->as.assign.value, arena, diag) == 0) return 0;

        if (!same_type(binding->type, stmt->as.assign.value->type)) {
            diag_error(diag, &stmt->as.assign.value->span, "type mismatch");
            return 0;
        }

        return 1;
    }

    if (stmt->type == STMT_PRINT) {
        return check_expr(scope, stmt->as.print.expr, arena, diag);
    }

    if (stmt->type == STMT_BLOCK) {
        Scope inner;

        inner.bindings = NULL;
        inner.parent = scope;
        return check_stmts(&inner, stmt->as.block.body, arena, diag);
    }

    return 0;
}

static int check_stmts(Scope *scope, Stmt *stmt, Arena *arena, Diag *diag)
{
    while (stmt != NULL) {
        if (check_stmt(scope, stmt, arena, diag) == 0) return 0;

        stmt = stmt->next;
    }

    return 1;
}

int check_program(Stmt *program, Arena *arena, Diag *diag)
{
    Scope global;

    global.bindings = NULL;
    global.parent = NULL;

    return check_stmts(&global, program, arena, diag);
}
