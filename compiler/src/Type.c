#include "Type.h"

#include <string.h>

static struct Type type_int = { TYPE_INT, NULL, NULL, NULL };
static struct Type type_float = { TYPE_FLOAT, NULL, NULL, NULL };
static struct Type type_bool = { TYPE_BOOL, NULL, NULL, NULL };
static struct Type type_char = { TYPE_CHAR, NULL, NULL, NULL };
static struct Type type_null = { TYPE_NULL, NULL, NULL, NULL };
static struct Type type_string = { TYPE_STRING, NULL, NULL, NULL };

static struct Type *type_list(struct Type *elem, Arena *arena);
static struct Type *type_tensor(int rank, int *shape, Arena *arena);

static struct Type *type_from_name(Token token, Diag *diag)
{
    if (token.span.len == 3 && memcmp(token.text, "int", 3) == 0) return &type_int;
    if (token.span.len == 5 && memcmp(token.text, "float", 5) == 0) return &type_float;
    if (token.span.len == 4 && memcmp(token.text, "bool", 4) == 0) return &type_bool;
    if (token.span.len == 4 && memcmp(token.text, "char", 4) == 0) return &type_char;
    if (token.span.len == 6 && memcmp(token.text, "string", 6) == 0) return &type_string;

    diag_error(diag, &token.span, "unknown type");

    return NULL;
}

static struct Type *type_from_type_name(TypeName *name, Arena *arena, Diag *diag)
{
    if (name->dims != NULL) {
        int rank = 0;
        int *shape;
        Dim *dim = name->dims;
        int i = 0;

        while (dim != NULL) {
            rank++;
            dim = dim->next;
        }

        shape = arena_alloc(arena, (size_t)rank * sizeof(*shape));
        dim = name->dims;

        while (dim != NULL) {
            shape[i] = dim->value;
            i++;
            dim = dim->next;
        }

        return type_tensor(rank, shape, arena);
    }

    if (name->elem != NULL) {
        struct Type *elem = type_from_type_name(name->elem, arena, diag);

        if (elem == NULL) return NULL;

        return type_list(elem, arena);
    }

    return type_from_name(name->name, diag);
}

static struct Type *type_func(struct Type *ret, Param *params, Arena *arena)
{
    struct Type *type = arena_alloc(arena, sizeof(*type));

    type->kind = TYPE_FUNC;
    type->ret = ret;
    type->params = params;

    return type;
}

static struct Type *type_list(struct Type *elem, Arena *arena)
{
    struct Type *type = arena_alloc(arena, sizeof(*type));
    type->kind = TYPE_LIST;
    type->elem = elem;

    return type;
}

static struct Type *type_tensor(int rank, int *shape, Arena *arena)
{
    struct Type *type = arena_alloc(arena, sizeof(*type));
    type->kind = TYPE_TENSOR;
    type->rank = rank;
    type->shape = shape;

    return type;
}

static int same_type(struct Type *a, struct Type *b)
{
    if (a == b) return 1;
    if (a == NULL || b == NULL) return 0;
    if (a->kind != b->kind) return 0;
    if (a->kind == TYPE_LIST) return same_type(a->elem, b->elem);
    if (a->kind == TYPE_TENSOR) {
        int i;

        if (a->rank != b->rank) return 0;
        for (i = 0; i < a->rank; i++) {
            if (a->shape[i] != b->shape[i]) return 0;
        }

        return 1;
    }

    return 0;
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

static int is_number(struct Type *t)
{
    return t == &type_int || t == &type_float;
}

static int tensor_count(struct Type *type)
{
    int i;
    int count = 1;

    for (i = 0; i < type->rank; i++) count *= type->shape[i];

    return count;
}

static int check_expr(Scope *scope, Expr *expr, Arena *arena, Diag *diag);
static int check_stmt(Scope *scope, Stmt *stmt, struct Type **fn_ret, Arena *arena, Diag *diag);
static int check_stmts(Scope *scope, Stmt *stmt, struct Type **fn_ret, Arena *arena, Diag *diag);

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
    if (expr->kind == EXPR_STRING) {
        expr->type = &type_string;
        return 1;
    }

    if (expr->kind == EXPR_FSTRING) {
        Piece *piece = expr->as.fstring_expr.head;

        while (piece != NULL) {
            if (piece->expr != NULL) {
                struct Type *hole;

                if (check_expr(scope, piece->expr, arena, diag) == 0) return 0;

                hole = piece->expr->type;
                if (hole != &type_int 
                    && hole != &type_float 
                    && hole != &type_char
                    && hole != &type_bool
                    && hole != &type_string
                ) {
                    diag_error(diag, &piece->expr->span, "expected int, float, char, bool or string");

                    return 0;
                }
            }

            piece = piece->next;
        }

        expr->type = &type_string;

        return 1;
    }

    if (expr->kind == EXPR_LIST) {
        Item *item = expr->as.list_expr.item;
        struct Type *elem;

        if (item == NULL) {
            diag_error(diag, &expr->span, "cannot infer element type");

            return 0;
        }

        if (check_expr(scope, item->value, arena, diag) == 0) return 0;

        elem = item->value->type;
        item = item->next;

        while (item != NULL) {
            if (check_expr(scope, item->value, arena, diag) == 0) return 0;
            if (elem->kind == TYPE_TENSOR && item->value->type->kind == TYPE_TENSOR) {
                if (!same_type(item->value->type, elem)) {
                    diag_error(diag, &item->value->span, "shape mismatch");

                    return 0;
                }
            } else if (!same_type(item->value->type, elem) && !(is_number(item->value->type) && is_number(elem))) {
                diag_error(diag, &item->value->span, "type mismatch");

                return 0;
            }
 
            item = item->next;
        }

        item = expr->as.list_expr.item;

        if (is_number(item->value->type) || item->value->type->kind == TYPE_TENSOR) {
            int rank;
            int *shape;
            int i;
            Item *walk = item;

            while (walk != NULL) {
                if (walk->value->type->kind != TYPE_TENSOR && !is_number(walk->value->type)) {
                    diag_error(diag, &walk->value->span, "type mismatch");

                    return 0;
                }
                if (walk != item && is_number(item->value->type) && !is_number(walk->value->type)) {
                    diag_error(diag, &walk->value->span, "type mismatch");

                    return 0;
                }
                if (walk != item && !is_number(item->value->type) && !same_type(walk->value->type, item->value->type)) {
                    diag_error(diag, &walk->value->span, "shape mismatch");

                    return 0;
                }

                walk = walk->next;
            }

            if (is_number(item->value->type)) rank = 1;
            else rank = item->value->type->rank + 1;

            shape = arena_alloc(arena, (size_t)rank * sizeof(*shape));
            shape[0] = 0;
            walk = item;

            while (walk != NULL) {
                shape[0]++;
                walk = walk->next;
            }

            if (rank > 1) {
                for (i = 1; i < rank; i++) shape[i] = item->value->type->shape[i-1];
            }

            expr->type = type_tensor(rank, shape, arena);
            return 1;
        }

        expr->type = type_list(elem, arena);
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
            if (left == &type_string && right == &type_string && op == BIN_ADD) {
                expr->type = &type_string;
                return 1;
            }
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

    if (expr->kind == EXPR_IF) {
        if (check_expr(scope, expr->as.if_expr.cond, arena, diag) == 0) return 0;
        if (check_expr(scope, expr->as.if_expr.then_expr, arena, diag) == 0) return 0;
        if (check_expr(scope, expr->as.if_expr.else_expr, arena, diag) == 0) return 0;

        if (expr->as.if_expr.cond->type != &type_bool) {
            diag_error(diag, &expr->as.if_expr.cond->span, "expected bool");

            return 0;
        }

        if (expr->as.if_expr.then_expr->type != expr->as.if_expr.else_expr->type) {
            diag_error(diag, &expr->as.if_expr.else_expr->span, "type mismatch");

            return 0;
        }

        expr->type = expr->as.if_expr.then_expr->type;

        return 1;
    }

    if (expr->kind == EXPR_CALL) {
        Expr *called;
        Param *params;
        Param *param;
        Arg *arg;
        int count;
        int index;
        int *seen;

        if (check_expr(scope, expr->as.call.called, arena, diag) == 0) return 0;

        called = expr->as.call.called;
        if (called->type == NULL || called->type->kind != TYPE_FUNC) {
            diag_error(diag, &called->span, "not a function");

            return 0;
        }

        params = called->type->params;
        count = 0;
        for (param = params; param != NULL; param = param->next) count++;

        seen = NULL;
        if (count > 0) seen = arena_alloc(arena, (size_t)count * sizeof(*seen));

        arg = expr->as.call.args;
        param = params;
        index = 0;

        while (arg != NULL && arg->name_len == 0) {
            if (param == NULL) {
                diag_error(diag, &arg->value->span, "wrong number of arguments");

                return 0;
            }
            if (check_expr(scope, arg->value, arena, diag) == 0) return 0;
            if (!same_type(arg->value->type, param->type)) {
                diag_error(diag, &arg->value->span, "type mismatch");

                return 0;
            }

            seen[index] = 1;
            param = param->next;
            arg = arg->next;
            index++;
        }

        while (arg != NULL) {
            Param *found = NULL;
            int found_index = 0;

            if (arg->name_len == 0) {
                diag_error(diag, &arg->value->span, "positional argument after named argument");

                return 0;
            }

            param = params;
            while (param != NULL) {
                if (same_name(param->name.text, param->name.span.len, arg->name, arg->name_len)) {
                    found = param;
                    break;
                }

                param = param->next;
                found_index++;
            }

            if (found == NULL) {
                diag_error(diag, &arg->value->span, "unknown argument");

                return 0;
            }
            if (seen[found_index]) {
                diag_error(diag, &arg->value->span, "wrong number of arguments");

                return 0;
            }
            if (check_expr(scope, arg->value, arena, diag) == 0) return 0;
            if (!same_type(arg->value->type, found->type)) {
                diag_error(diag, &arg->value->span, "type mismatch");

                return 0;
            }

            seen[found_index] = 1;
            arg = arg->next;
        }

        index = 0;
        param = params;
        while (param != NULL) {
            if (!seen[index]) {
                diag_error(diag, &called->span, "wrong number of arguments");

                return 0;
            }

            param = param->next;
            index++;
        }

        expr->type = called->type->ret;

        return 1;
    }

    diag_error(diag, &expr->span, "call is not supported yet");
    return 0;
}

static int check_stmt(Scope *scope, Stmt *stmt, struct Type **fn_ret, Arena *arena, Diag *diag)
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

    if (stmt->type == STMT_IF) {
        if (check_expr(scope, stmt->as.if_stmt.cond, arena, diag) == 0) return 0;
        if (stmt->as.if_stmt.cond->type != &type_bool) {
            diag_error(diag, &stmt->as.if_stmt.cond->span, "expected bool");

            return 0;
        }
        if (check_stmt(scope, stmt->as.if_stmt.then_branch, fn_ret, arena, diag) == 0) return 0;
        if (stmt->as.if_stmt.else_branch != NULL) {
            return check_stmt(scope, stmt->as.if_stmt.else_branch, fn_ret, arena, diag);
        }

        return 1;
    }

    if (stmt->type == STMT_WHILE) {
        if (check_expr(scope, stmt->as.while_stmt.cond, arena, diag) == 0) return 0;
        if (stmt->as.while_stmt.cond->type != &type_bool) {
            diag_error(diag, &stmt->as.while_stmt.cond->span, "expected bool");

            return 0;
        }

        return check_stmt(scope, stmt->as.while_stmt.body, fn_ret, arena, diag);
    }

    if (stmt->type == STMT_FOR) {
        if (check_expr(scope, stmt->as.for_stmt.low, arena, diag) == 0) return 0;
        if (check_expr(scope, stmt->as.for_stmt.high, arena, diag) == 0) return 0;

        if (stmt->as.for_stmt.low->type != &type_int) {
            diag_error(diag, &stmt->as.for_stmt.low->span, "expected int");

            return 0;
        }

        if (stmt->as.for_stmt.high->type != &type_int) {
            diag_error(diag, &stmt->as.for_stmt.high->span, "expected int");

            return 0;
        }

        Scope inner;
        inner.bindings = NULL;
        inner.parent = scope;
        declare(&inner, stmt->as.for_stmt.name, 0, &type_int, arena);
        return check_stmt(&inner, stmt->as.for_stmt.body, fn_ret, arena, diag);
    }

    if (stmt->type == STMT_FOREACH) {
        Scope inner;
        struct Type *elem;

        if (check_expr(scope, stmt->as.foreach_stmt.seq, arena, diag) == 0) return 0;

        if (stmt->as.foreach_stmt.seq->type->kind == TYPE_TENSOR) {
            struct Type *seq = stmt->as.foreach_stmt.seq->type;
            struct Type *elem;

            if (seq->rank == 1) elem = &type_float;
            else {
                elem = type_tensor(seq->rank - 1, seq->shape + 1, arena);
            }

            inner.bindings = NULL;
            inner.parent = scope;
            declare(&inner, stmt->as.foreach_stmt.name, 0, elem, arena);

            return check_stmt(&inner, stmt->as.foreach_stmt.body, fn_ret, arena, diag);
        }

        if (stmt->as.foreach_stmt.seq->type->kind != TYPE_LIST) {
            diag_error(diag, &stmt->as.foreach_stmt.seq->span, "expected list");

            return 0;
        }

        elem = stmt->as.foreach_stmt.seq->type->elem;
        inner.bindings = NULL;
        inner.parent = scope;

        declare(&inner, stmt->as.foreach_stmt.name, 0, elem, arena);

        return check_stmt(&inner, stmt->as.foreach_stmt.body, fn_ret, arena, diag);
    }

    if (stmt->type == STMT_FUNC) {
        Scope *global = scope;
        Scope fn;
        Param *param;
        struct Type *fn_type;

        while (global->parent != NULL) global = global->parent;

        fn.bindings = NULL;
        fn.parent = global;

        param = stmt->as.func.params;
        while (param != NULL) {
            if (param->has_type == 1) {
                param->type = type_from_type_name(&param->type_name, arena, diag);

                if (param->type == NULL) return 0;
            }

            declare(&fn, param->name, 0, param->type, arena);
            param = param->next;
        }

        if (stmt->as.func.has_ret == 1) {
            stmt->as.func.ret = type_from_type_name(&stmt->as.func.ret_name, arena, diag);

            if (stmt->as.func.ret == NULL) return 0;

            fn_type = type_func(stmt->as.func.ret, stmt->as.func.params, arena);
            declare(global, stmt->as.func.name, 1, fn_type, arena);

            return check_stmt(&fn, stmt->as.func.body, &stmt->as.func.ret, arena, diag);
        }

        if (check_stmt(&fn, stmt->as.func.body, &stmt->as.func.ret, arena, diag) == 0) return 0;
        if (stmt->as.func.ret == NULL) {
            diag_error(diag, &stmt->as.func.name.span, "cannot infer type");

            return 0;
        }

        fn_type = type_func(stmt->as.func.ret, stmt->as.func.params, arena);
        declare(global, stmt->as.func.name, 1, fn_type, arena);

        return 1;
    }

    if (stmt->type == STMT_RETURN) {
        Expr *value;

        if (fn_ret == NULL) {
            diag_error(diag, &stmt->span, "return outside of function");

            return 0;
        }
        if (check_expr(scope, stmt->as.return_stmt.value, arena, diag) == 0) return 0;

        value = stmt->as.return_stmt.value;
        if (*fn_ret == NULL) {
            *fn_ret = value->type;

            return 1;
        }

        if (!same_type(value->type, *fn_ret)) {
            diag_error(diag, &value->span, "type mismatch");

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
        return check_stmts(&inner, stmt->as.block.body, fn_ret, arena, diag);
    }

    return 0;
}

static int check_stmts(Scope *scope, Stmt *stmt, struct Type **fn_ret, Arena *arena, Diag *diag)
{
    while (stmt != NULL) {
        if (check_stmt(scope, stmt, fn_ret, arena, diag) == 0) return 0;

        stmt = stmt->next;
    }

    return 1;
}

int check_program(Stmt *program, Arena *arena, Diag *diag)
{
    Scope global;

    global.bindings = NULL;
    global.parent = NULL;

    return check_stmts(&global, program, NULL, arena, diag);
}
