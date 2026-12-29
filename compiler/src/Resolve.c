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
    int is_shape;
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
static int resolve_stmt(Scope *scope, Stmt *stmt, int in_func, Arena *arena, Diag *diag);
static int resolve_stmts(Scope *scope, Stmt *stmt, int in_func, Arena *arena, Diag *diag);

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
        || expr->kind == EXPR_NULL
        || expr->kind == EXPR_STRING) {
        return 1;
    }

    if (expr->kind == EXPR_NAME) {
        Binding *binding = lookup(scope, expr->as.name.text, expr->as.name.len);

        if (binding == NULL) {
            diag_error(diag, &expr->span, "undeclared name");

            return 0;
        }

        if (binding->is_shape) {
            diag_error(diag, &expr->span, "shape is not valid");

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

    if (expr->kind == EXPR_IF) {
        if (resolve_expr(scope, expr->as.if_expr.cond, arena, diag) == 0) return 0;
        if (resolve_expr(scope, expr->as.if_expr.then_expr, arena, diag) == 0) return 0;

        return resolve_expr(scope, expr->as.if_expr.else_expr, arena, diag);
    }

    if (expr->kind == EXPR_FSTRING) {
        Piece *piece = expr->as.fstring_expr.head;

        while (piece != NULL) {
            if (piece->expr != NULL) {
                if (resolve_expr(scope, piece->expr, arena, diag) == 0) return 0;
            }

            piece = piece->next;
        }

        return 1;
    }

    if (expr->kind == EXPR_LIST) {
        Item *item = expr->as.list_expr.item;

        while (item != NULL) {
            if (resolve_expr(scope, item->value, arena, diag) == 0) return 0;

            item = item->next;
        }

        return 1;
    }

    return 0;
}

static int resolve_type_name(Scope *scope, TypeName *type, Diag *diag)
{
    Dim *dim = type->dims;

    while (dim != NULL) {
        if (dim->is_symbol) {
            Binding *binding = lookup(scope, dim->name.text, dim->name.span.len);

            if (binding == NULL || !binding->is_shape) {
                diag_error(diag, &dim->name.span, "undeclared shape");

                return 0;
            }
        }

        dim = dim->next;
    }

    if (type->elem) return resolve_type_name(scope, type->elem, diag);

    return 1;
}

static int resolve_stmt(Scope *scope, Stmt *stmt, int in_func, Arena *arena, Diag *diag)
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

        if (binding->is_shape) {
            diag_error(diag, &target->span, "shape is not a value");

            return 0;
        }

        if (binding->is_const == 1) {
            diag_error(diag, &target->span, "cannot assign to const");

            return 0;
        }

        return resolve_expr(scope, stmt->as.assign.value, arena, diag);
    }

    if (stmt->type == STMT_IF) {
        if (resolve_expr(scope, stmt->as.if_stmt.cond, arena, diag) == 0) return 0;
        if (resolve_stmt(scope, stmt->as.if_stmt.then_branch, in_func, arena, diag) == 0) return 0;
        if (stmt->as.if_stmt.else_branch != NULL) {
            if (resolve_stmt(scope, stmt->as.if_stmt.else_branch, in_func, arena, diag) == 0) return 0;
        }

        return 1;
    }

    if (stmt->type == STMT_WHILE) {
        if (resolve_expr(scope, stmt->as.while_stmt.cond, arena, diag) == 0) return 0;

        return resolve_stmt(scope, stmt->as.while_stmt.body, in_func, arena, diag);
    }

    if (stmt->type == STMT_FOR) {
        Scope inner;

        if (resolve_expr(scope, stmt->as.for_stmt.low, arena, diag) == 0) return 0;
        if (resolve_expr(scope, stmt->as.for_stmt.high, arena, diag) == 0) return 0;

        inner.bindings = NULL;
        inner.parent = scope;

        if (declare(&inner, stmt->as.for_stmt.name, 0, arena, diag) == 0) return 0;

        return resolve_stmt(&inner, stmt->as.for_stmt.body, in_func, arena, diag);
    }

    if (stmt->type == STMT_FOREACH) {
        Scope inner;

        if (resolve_expr(scope, stmt->as.foreach_stmt.seq, arena, diag) == 0) return 0;

        inner.bindings = NULL;
        inner.parent = scope;

        if (declare(&inner, stmt->as.foreach_stmt.name, 0, arena, diag) == 0) return 0;

        return resolve_stmt(&inner, stmt->as.foreach_stmt.body, in_func, arena, diag);
    }

    if (stmt->type == STMT_FUNC) {
        Scope *global = scope;
        Scope fn;
        Param *param;

        while (global->parent != NULL) global = global->parent;

        fn.bindings = NULL;
        fn.parent = global;

        param = stmt->as.func.params;

        for (param = stmt->as.func.params; param != NULL; param = param->next) {
            if (param->has_type && resolve_type_name(global, &param->type_name, diag) == 0) return 0;
        }
        if (stmt->as.func.has_ret && resolve_type_name(global, &stmt->as.func.ret_name, diag) == 0) return 0;

        param = stmt->as.func.params;
        while (param != NULL) {
            if (declare(&fn, param->name, 0, arena, diag) == 0) return 0;

            param = param->next;
        }

        if (stmt->as.func.has_ret == 1) {
            if (declare(global, stmt->as.func.name, 1, arena, diag) == 0) return 0;

            return resolve_stmt(&fn, stmt->as.func.body, 1, arena, diag);
        }

        if (resolve_stmt(&fn, stmt->as.func.body, 1, arena, diag) == 0) return 0;

        return declare(global, stmt->as.func.name, 1, arena, diag);
    }

    if (stmt->type == STMT_RETURN) {
        if (in_func == 0) {
            diag_error(diag, &stmt->span, "return outside of function");

            return 0;
        }

        return resolve_expr(scope, stmt->as.return_stmt.value, arena, diag);
    }

    if (stmt->type == STMT_PRINT) {
        return resolve_expr(scope, stmt->as.print.expr, arena, diag);
    }

    if (stmt->type == STMT_BLOCK) {
        Scope inner;

        inner.bindings = NULL;
        inner.parent = scope;

        return resolve_stmts(&inner, stmt->as.block.body, in_func, arena, diag);
    }

    if (stmt->type == STMT_SHAPE) {
        Token name = stmt->as.shape.name;

        if (scope->parent != NULL) {
            diag_error(diag, &stmt->span, "shape must be declared at top level");

            return 0;
        }
        if (declare(scope, name, 1, arena, diag) == 0) return 0;

        lookup_here(scope, name.text, name.span.len)->is_shape = 1;
        return 1;
    }

    return 0;
}

static int resolve_stmts(Scope *scope, Stmt *stmt, int in_func, Arena *arena, Diag *diag)
{
    while (stmt != NULL) {
        if (resolve_stmt(scope, stmt, in_func, arena, diag) == 0) return 0;

        stmt = stmt->next;
    }

    return 1;
}

int resolve_program(Stmt *program, Arena *arena, Diag *diag)
{
	Scope global;

	global.bindings = NULL;
	global.parent = NULL;

	return resolve_stmts(&global, program, 0, arena, diag);
}
