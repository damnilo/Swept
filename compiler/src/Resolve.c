#include "Resolve.h"

#include <string.h>

static int same_name(const char *a, int a_len, const char *b, int b_len)
{
    return a_len == b_len && memcmp(a, b, (size_t)a_len) == 0;
}

typedef struct Binding Binding;
struct Binding {
    const char *text;
    int len;
    int is_const;
    Span span;
    Binding *next;
};

typedef struct Scope {
    Binding *bindings;
    struct Scope *parent;
} Scope;

static Binding *lookup_here(Scope *scope, const char *text, int len);
static Binding *lookup(Scope *scope, const char *text, int len);
static int declare(Scope *scope, Token token, int is_const, Arena *arena, Diag *diag);
static int resolve_expr(Scope *scope, Expr *expr, Arena *arena, Diag *diag);
static int resolve_stmt(Scope *scope, Stmt *stmt, Arena *arena, Diag *diag);
static int resolve_stmts(Scope *scope, Stmt *stmt, Arena *arena, Diag *diag);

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

static int declare(Scope *scope, Token token, int is_const, Arena *arena, Diag *diag)
{
    Binding *binding;

    if (lookup_here(scope, token.text, token.span.len) != NULL) {
        diag_error(diag, &token.span, "name already declared");

        return 0;
    }

    binding = arena_alloc(arena, sizeof(*binding));
    binding->text = token.text;
    binding->len = token.span.len;
    binding->is_const = is_const;
    binding->span = token.span;
    binding->next = scope->bindings;
    scope->bindings = binding;

    return 1;
}

static int resolve_expr(Scope *scope, Expr *expr, Arena *arena, Diag *diag)
{
    if (expr->kind == EXPR_INT
        || expr->kind == EXPR_FLOAT
        || expr->kind == EXPR_BOOL
        || expr->kind == EXPR_CHAR
        || expr->kind == EXPR_NULL) {
        return 1;
    }

    if (expr->kind == EXPR_NAME) {
        Binding *binding = lookup(scope, expr->as.name.text, expr->as.name.len);

        if (binding == NULL) {
            diag_error(diag, &expr->span, "undeclared name");

            return 0;
        }

        return 1;
    }

    if (expr->kind == EXPR_UNARY) {
        return resolve_expr(scope, expr->as.unary.expr, arena, diag);
    }

    if (expr->kind == EXPR_BINARY) {
        if (resolve_expr(scope, expr->as.binary.left, arena, diag) == 0) return 0;

        return resolve_expr(scope, expr->as.binary.right, arena, diag);
    }

    if (expr->kind == EXPR_CALL) {
        Arg *arg;

        if (resolve_expr(scope, expr->as.call.called, arena, diag) == 0) return 0;

        arg = expr->as.call.args;

        while (arg != NULL) {
            if (resolve_expr(scope, arg->value, arena, diag) == 0) return 0;

            arg = arg->next;
        }

        return 1;
    }

    return 0;
}

static int resolve_stmt(Scope *scope, Stmt *stmt, Arena *arena, Diag *diag)
{
    if (stmt->type == STMT_LET) {
        if (stmt->as.let.names->next != NULL) {
            diag_error(diag, &stmt->as.let.names->next->token.span, "multiple assignment is not supported yet");

            return 0;
        }

        if (resolve_expr(scope, stmt->as.let.value, arena, diag) == 0) return 0;

        return declare(scope, stmt->as.let.names->token, stmt->as.let.is_const, arena, diag);
    }

    if (stmt->type == STMT_ASSIGN) {
        Expr *target = stmt->as.assign.target;
        Binding *binding = lookup(scope, target->as.name.text, target->as.name.len);

        if (binding == NULL) {
            diag_error(diag, &target->span, "undeclared name");

            return 0;
        }

        if (binding->is_const == 1) {
            diag_error(diag, &target->span, "cannot assign to const");

            return 0;
        }

        return resolve_expr(scope, stmt->as.assign.value, arena, diag);
    }

    if (stmt->type == STMT_PRINT) {
        return resolve_expr(scope, stmt->as.print.expr, arena, diag);
    }

    if (stmt->type == STMT_BLOCK) {
        Scope inner;

        inner.bindings = NULL;
        inner.parent = scope;

        return resolve_stmts(&inner, stmt->as.block.body, arena, diag);
    }

    return 0;
}

static int resolve_stmts(Scope *scope, Stmt *stmt, Arena *arena, Diag *diag)
{
    while (stmt != NULL) {
        if (resolve_stmt(scope, stmt, arena, diag) == 0) return 0;

        stmt = stmt->next;
    }

    return 1;
}

int resolve_program(Stmt *program, Arena *arena, Diag *diag)
{
	Scope global;

	global.bindings = NULL;
	global.parent = NULL;

	return resolve_stmts(&global, program, arena, diag);
}
