#include "Codegen.h"
#include "Runtime.h"

#include <stdio.h>

static void emit_name(FILE *out, const char *text, int len)
{
    fwrite(text, 1, (size_t)len, out);
}

static void emit_float(FILE *out, double value)
{
    char buf[64];
    int n;
    int i;
    int floating = 0;

    n = snprintf(buf, sizeof(buf), "%.17g", value);
    if (n < 0 || n >= (int)sizeof(buf)) {
        fprintf(out, "%.17g", value);
        return;
    }

    for (i = 0; i < n; i++) {
        if (buf[i] == '.' || buf[i] == 'e' || buf[i] == 'E') floating = 1;
    }

    fputs(buf, out);
    if (!floating) fputs(".0", out);
}

static void emit_char(FILE *out, char c)
{
    fputc('\'', out);

    if (c == '\\' || c == '\'') {
        fputc('\\', out);
        fputc(c, out);
    } else if (c == '\n') {
        fputs("\\n", out);
    } else if (c == '\t') {
        fputs("\\t", out);
    } else if (c == '\0') {
        fputs("\\0", out);
    } else {
        fputc(c, out);
    }

    fputc('\'', out);
}

static void emit_string(FILE *out, const char *text, int len)
{
    int i;

    fputc('"', out);

    for (i = 0; i < len; ++i) {
        char c = text[i];

        if (c == '\\' || c == '"') {
            fputc('\\', out);
            fputc(c, out);
        } else if (c == '\n') {
            fputs("\\n", out);
        } else if (c == '\t') {
            fputs("\\t", out);
        } else if (c == '\0') {
            fputs("\\0", out);
        }
        else fputc(c, out);
    }

    fputc('"', out);
}

static void emit_type(FILE *out, struct Type *type)
{
    if (type->kind == TYPE_INT) fputs("int", out);
    if (type->kind == TYPE_FLOAT) fputs("float", out);
    if (type->kind == TYPE_BOOL) fputs("_Bool", out);
    if (type->kind == TYPE_CHAR) fputs("char", out);
    if (type->kind == TYPE_NULL) fputs("int", out);
    if (type->kind == TYPE_STRING) fputs("const char *", out);
    if (type->kind == TYPE_LIST) fputs("SweptList", out);
    if (type->kind == TYPE_TENSOR) fputs("SweptTensor", out);
}

static const char *c_op(BinaryOp op)
{
    if (op == BIN_ADD) return "+";
    if (op == BIN_SUB) return "-";
    if (op == BIN_MUL) return "*";
    if (op == BIN_DIV) return "/";
    if (op == BIN_MOD) return "%";
    if (op == BIN_EQ) return "==";
    if (op == BIN_NEQ) return "!=";
    if (op == BIN_LT) return "<";
    if (op == BIN_LEQ) return "<=";
    if (op == BIN_GT) return ">";
    if (op == BIN_GEQ) return ">=";
    if (op == BIN_AND) return "&&";
    return "||";
}

static int text_eq(const char *a, int a_len, const char *b, int b_len)
{
    int i;

    if (a_len != b_len) return 0;

    for (i = 0; i < a_len; i++) {
        if (a[i] != b[i]) return 0;
    }

    return 1;
}

static Expr *call_arg(Arg *args, int index, Param *param)
{
    Arg *arg = args;
    int seen = 0;

    while (arg != NULL && arg->name_len == 0) {
        if (seen == index) return arg->value;
        seen++;
        arg = arg->next;
    }

    while (arg != NULL) {
        if (text_eq(arg->name, arg->name_len, param->name.text, param->name.span.len)) {
            return arg->value;
        }
        arg = arg->next;
    }

    return NULL;
}

static void emit_pieces(FILE *out, Piece *piece);
static void emit_list(FILE *out, Expr *item);
static void emit_tensor(FILE *out, Expr *item);
static void emit_items(FILE *out, struct Type *elem);
static void emit_list_items(FILE *out, struct Type *elem, int depth);
static void emit_loaded(FILE *out, struct Type *elem, int depth);

static void emit_expr(FILE *out, Expr *expr)
{
    if (expr->kind == EXPR_INT) {
        fprintf(out, "%ld", expr->as.ival);
        return;
    }
    if (expr->kind == EXPR_FLOAT) {
        emit_float(out, expr->as.fval);
        return;
    }
    if (expr->kind == EXPR_BOOL) {
        fputs(expr->as.bval ? "1" : "0", out);
        return;
    }
    if (expr->kind == EXPR_CHAR) {
        emit_char(out, expr->as.cval);
        return;
    }
    if (expr->kind == EXPR_NULL) {
        fputc('0', out);
        return;
    }
    if (expr->kind == EXPR_NAME) {
        emit_name(out, expr->as.name.text, expr->as.name.len);
        return;
    }
    if (expr->kind == EXPR_STRING) {
        emit_string(out, expr->as.string_expr.text, expr->as.string_expr.len);
        return;
    }
    if (expr->kind == EXPR_FSTRING) {
        emit_pieces(out, expr->as.fstring_expr.head);
        return;
    }
    if (expr->kind == EXPR_LIST) {
        if (expr->type->kind == TYPE_TENSOR) {
            emit_tensor(out, expr);
            return;
        }
        emit_list(out, expr);
        return;
    }

    if (expr->kind == EXPR_IF) {
        fputs("(", out);
        emit_expr(out, expr->as.if_expr.cond);
        fputs(" ? ", out);
        emit_expr(out, expr->as.if_expr.then_expr);
        fputs(" : ", out);
        emit_expr(out, expr->as.if_expr.else_expr);
        fputs(")", out);

        return;
    }

    if (expr->kind == EXPR_CALL) {
        Expr *called = expr->as.call.called;
        Arg *args = expr->as.call.args;
        int first = 1;

        emit_expr(out, called);
        fputc('(', out);

        if (called->type != NULL && called->type->kind == TYPE_FUNC) {
            Param *param = called->type->params;
            int index = 0;

            while (param != NULL) {
                Expr *value = call_arg(args, index, param);

                if (!first) fputs(", ", out);
                first = 0;
                if (value != NULL) emit_expr(out, value);
                param = param->next;
                index++;
            }
        } else {
            while (args != NULL) {
                if (!first) fputs(", ", out);
                first = 0;
                emit_expr(out, args->value);
                args = args->next;
            }
        }

        fputc(')', out);
        return;
    }

    if (expr->kind == EXPR_UNARY) {
        fputs(expr->as.unary.op == NOT ? "(!" : "(-", out);
        emit_expr(out, expr->as.unary.expr);
        fputc(')', out);
        return;
    }

    if (expr->kind == EXPR_BINARY) {
        if (expr->as.binary.op == BIN_MATMUL || (expr->as.binary.op == BIN_ADD && expr->type->kind == TYPE_TENSOR)){
            fputs(expr->as.binary.op == BIN_MATMUL ? "swept_matmul(" : "swept_add(", out);
            emit_expr(out, expr->as.binary.left);
            fputs(", ", out);
            emit_expr(out, expr->as.binary.right);
            fputc(')', out);

            return;
        }
        if (expr->as.binary.op == BIN_ADD && expr->type->kind == TYPE_STRING) {
            fputs("swept_concat(", out);
            emit_expr(out, expr->as.binary.left);
            fputs(", ", out);
            emit_expr(out, expr->as.binary.right);
            fputc(')', out);

            return;
        }
        if (expr->as.binary.op == BIN_MOD && expr->type->kind == TYPE_FLOAT) {
            fputs("fmodf(", out);
            emit_expr(out, expr->as.binary.left);
            fputs(", ", out);
            emit_expr(out, expr->as.binary.right);
            fputc(')', out);
            return;
        }

        fputc('(', out);
        emit_expr(out, expr->as.binary.left);
        fputc(' ', out);
        fputs(c_op(expr->as.binary.op), out);
        fputc(' ', out);
        emit_expr(out, expr->as.binary.right);
        fputc(')', out);
    }
}

static void emit_hole(FILE *out, Expr *expr)
{
    if (expr->type->kind == TYPE_INT) {
        fputs("swept_fmt_int(", out);
        emit_expr(out, expr);
        fputc(')', out);

        return;
    }
    if (expr->type->kind == TYPE_FLOAT) {
        fputs("swept_fmt_float(", out);
        emit_expr(out, expr);
        fputc(')', out);

        return;
    }
    if (expr->type->kind == TYPE_CHAR) {
        fputs("swept_fmt_char(", out);
        emit_expr(out, expr);
        fputc(')', out);

        return;
    }
    if (expr->type->kind == TYPE_BOOL) {
        fputs("swept_fmt_bool(", out);
        emit_expr(out, expr);
        fputc(')', out);

        return;
    }

    emit_expr(out, expr);
}

static void emit_piece(FILE *out, Piece *piece)
{
    if (piece->expr != NULL) {
        emit_hole(out, piece->expr);

        return;
    }

    emit_string(out, piece->text, piece->len);
}

static void emit_pieces(FILE *out, Piece *piece)
{
    if (piece == NULL) {
        fputs("\"\"", out);

        return;
    }
    if (piece->next == NULL) {
        emit_piece(out, piece);

        return;
    }

    fputs("swept_concat(", out);
    emit_piece(out, piece);
    fputs(", ", out);
    emit_pieces(out, piece->next);
    fputc(')', out);
}

static void emit_list(FILE *out, Expr *expr)
{
    Item *item = expr->as.list_expr.item;
    int count = 0;
    int first = 1;

    while (item != NULL) {
        count++;
        item = item->next;
    }

    fprintf(out, "swept_list(%d, (", count);
    emit_type(out, expr->type->elem);
    fputs("[]){", out);

    item = expr->as.list_expr.item;

    while (item != NULL) {
        if (!first) fputs(", ", out);
        first = 0;
        emit_expr(out, item->value);
        item = item->next;
    }

    fputs("})", out);
}

static void emit_tensor_data(FILE *out, Expr *expr, int *first)
{
    if (expr->kind == EXPR_LIST) {
        Item *item = expr->as.list_expr.item;

        while (item != NULL) {
            emit_tensor_data(out, item->value, first);
            item = item->next;
        }

        return;
    }

    if (!*first) fputs(", ", out);
    *first = 0;

    emit_expr(out, expr);
}

static void emit_tensor(FILE *out, Expr *expr)
{
    int i;
    int count = 1;
    int first = 1;

    for (i = 0; i < expr->type->rank; i++) count *= expr->type->shape[i];

    fprintf(out, "swept_tensor(%d, (int[]){", expr->type->rank);
    for (i = 0; i < expr->type->rank; i++) {
        if (i > 0) fputs(", ", out);
        fprintf(out, "%d", expr->type->shape[i]);
    }

    fprintf(out, "}, %d, (float[]){", count);
    emit_tensor_data(out, expr, &first);
    fputs("})", out);
}

static void emit_loaded(FILE *out, struct Type *elem, int depth)
{
    if (depth == 0) {
        emit_items(out, elem);
        return;
    }

    if (elem->kind == TYPE_STRING) {
        fprintf(out, "((const char **)swept_sub%d.items)[swept_k%d]", depth-1, depth-1);
        return;
    }

    fputs("((const ", out);
    emit_type(out, elem);
    fprintf(out, " *)swept_sub%d.items)[swept_k%d]", depth-1, depth-1);
}

static void emit_items(FILE *out, struct Type *elem)
{
    if (elem->kind == TYPE_STRING) {
        fputs("((const char **)swept_seq.items)[swept_i]", out);
        return;
    }

    fputs("((const ", out);
    emit_type(out, elem);
    fputs(" *)swept_seq.items)[swept_i]", out);
}

static void emit_list_items(FILE *out, struct Type *elem, int depth)
{
    if (elem->kind == TYPE_LIST) {
        fprintf(out, "{\nSweptList swept_sub%d = ", depth);
        emit_loaded(out, elem, depth);
        fprintf(out, ";\nint swept_k%d;\nprintf(\"[\");\n", depth);
        fprintf(out, "for (swept_k%d = 0; swept_k%d < swept_sub%d.count; swept_k%d++) {\n", depth, depth, depth, depth);
        fprintf(out, "if (swept_k%d) printf(\", \");\n", depth);
        emit_list_items(out, elem->elem, depth + 1);
        fputs("}\nprintf(\"]\");\n}\n", out);
        return;
    }
    if (elem->kind == TYPE_INT) {
        fputs("printf(\"%d\", ", out);
        emit_loaded(out, elem, depth);
        fputs(");\n", out);
        return;
    }
    if (elem->kind == TYPE_FLOAT) {
        fputs("printf(\"%g\", ", out);
        emit_loaded(out, elem, depth);
        fputs(");\n", out);
        return;
    }
    if (elem->kind == TYPE_CHAR) {
        fputs("printf(\"%c\", ", out);
        emit_loaded(out, elem, depth);
        fputs(");\n", out);
        return;
    }
    if (elem->kind == TYPE_STRING) {
        fputs("printf(\"%s\", ", out);
        emit_loaded(out, elem, depth);
        fputs(");\n", out);
        return;
    }
    if (elem->kind == TYPE_BOOL) {
        fputs("if (", out);
        emit_loaded(out, elem, depth);
        fputs(") printf(\"true\"); else printf(\"false\");\n", out);
        return;
    }
    if (elem->kind == TYPE_NULL) fputs("printf(\"null\");\n", out);
}

static void emit_print(FILE *out, Expr *expr)
{
    if (expr->type->kind == TYPE_STRING) {
        fputs("printf(\"%s\\n\", ", out);
        emit_expr(out, expr);
        fputs(");\n", out);
    } else if (expr->type->kind == TYPE_INT) {
        fputs("printf(\"%d\\n\", ", out);
        emit_expr(out, expr);
        fputs(");\n", out);
    } else if (expr->type->kind == TYPE_FLOAT) {
        fputs("printf(\"%g\\n\", ", out);
        emit_expr(out, expr);
        fputs(");\n", out);
    } else if (expr->type->kind == TYPE_BOOL) {
        fputs("if (", out);
        emit_expr(out, expr);
        fputs(") printf(\"true\\n\"); else printf(\"false\\n\");\n", out);
    } else if (expr->type->kind == TYPE_CHAR) {
        fputs("printf(\"%c\\n\", ", out);
        emit_expr(out, expr);
        fputs(");\n", out);
    } else if (expr->type->kind == TYPE_NULL) {
        fputs("printf(\"null\\n\");\n", out);
    } else if (expr->type->kind == TYPE_LIST) {
        fputs("{\nSweptList swept_seq = ", out);
        emit_expr(out, expr);
        fputs(";\nint swept_i;\nprintf(\"[\");\n", out);
        fputs("for (swept_i = 0; swept_i < swept_seq.count; swept_i++) {\n", out);
        fputs("if (swept_i) printf(\", \");\n", out);
        emit_list_items(out, expr->type->elem, 0);
        fputs("}\nprintf(\"]\\n\");\n}\n", out);
    } else if (expr->type->kind == TYPE_TENSOR) {
        fputs("swept_print_tensor(", out);
        emit_expr(out, expr);
        fputs(");\n", out);
    }
}

static void emit_stmt(FILE *out, Stmt *stmt, Diag *diag);
static void emit_stmts(FILE *out, Stmt *stmt, Diag *diag);

typedef struct FuncNode FuncNode;
struct FuncNode {
    Stmt *func;
    FuncNode *next;
};

typedef struct FuncList FuncList;
struct FuncList {
    FuncNode *head;
    FuncNode **tail;
};

static void append(FuncList *list, Arena *arena, Stmt *stmt)
{
    FuncNode *node = arena_alloc(arena, sizeof(*node));

    node->func = stmt;
    node->next = NULL;
    *list->tail = node;
    list->tail = &node->next;
}

static void collect_list(Stmt *stmt, FuncList *list, Arena *arena);

static void collect_one(Stmt *stmt, FuncList *list, Arena *arena)
{
    if (stmt->type == STMT_FUNC) {
        append(list, arena, stmt);
        collect_one(stmt->as.func.body, list, arena);
        return;
    }

    if (stmt->type == STMT_BLOCK) {
        collect_list(stmt->as.block.body, list, arena);
        return;
    }

    if (stmt->type == STMT_IF) {
        collect_one(stmt->as.if_stmt.then_branch, list, arena);
        if (stmt->as.if_stmt.else_branch != NULL) {
            collect_one(stmt->as.if_stmt.else_branch, list, arena);
        }
        return;
    }

    if (stmt->type == STMT_WHILE) {
        collect_one(stmt->as.while_stmt.body, list, arena);
        return;
    }

    if (stmt->type == STMT_FOR) {
        collect_one(stmt->as.for_stmt.body, list, arena);
        return;
    }

    if (stmt->type == STMT_FOREACH) {
        collect_one(stmt->as.foreach_stmt.body, list, arena);
        return;
    }
}

static void collect_list(Stmt *stmt, FuncList *list, Arena *arena)
{
    while (stmt != NULL) {
        collect_one(stmt, list, arena);
        stmt = stmt->next;
    }
}

static void collect_funcs(Stmt *program, FuncList *list, Arena *arena)
{
    list->head = NULL;
    list->tail = &list->head;
    collect_list(program, list, arena);
}

static int emit_signature(FILE *out, Stmt *stmt, Diag *diag)
{
    struct Type *ret = stmt->as.func.ret;
    Param *param = stmt->as.func.params;

    if (ret == NULL) fputs("void ", out);
    else {
        emit_type(out, ret);
        fputc(' ', out);
    }

    emit_name(out, stmt->as.func.name.text, stmt->as.func.name.span.len);
    fputc('(', out);

    if (param == NULL) fputs("void", out);

    while (param != NULL) {
        if (param->type == NULL) {
            diag_error(diag, &param->name.span, "cannot emit parameter");
            return 0;
        }

        emit_type(out, param->type);
        fputc(' ', out);
        emit_name(out, param->name.text, param->name.span.len);
        if (param->next != NULL) fputs(", ", out);
        param = param->next;
    }

    fputc(')', out);
    return 1;
}

static int emit_prototype(FILE *out, Stmt *stmt, Diag *diag)
{
    if (!emit_signature(out, stmt, diag)) return 0;
    fputs(";\n", out);
    return 1;
}

static int emit_function(FILE *out, Stmt *stmt, Diag *diag)
{
    if (!emit_signature(out, stmt, diag)) return 0;
    fputc(' ', out);
    emit_stmt(out, stmt->as.func.body, diag);
    return 1;
}

static void emit_stmt(FILE *out, Stmt *stmt, Diag *diag)
{
    if (stmt->type == STMT_SHAPE) return;
    if (stmt->type == STMT_LET) {
        if (stmt->as.let.is_const) fputs("const ", out);
        emit_type(out, stmt->as.let.value->type);
        fputc(' ', out);
        emit_name(out, stmt->as.let.names->token.text, stmt->as.let.names->token.span.len);
        fputs(" = ", out);
        emit_expr(out, stmt->as.let.value);
        fputs(";\n", out);
        return;
    }

    if (stmt->type == STMT_ASSIGN) {
        Expr *target = stmt->as.assign.target;

        emit_name(out, target->as.name.text, target->as.name.len);
        fputs(" = ", out);
        emit_expr(out, stmt->as.assign.value);
        fputs(";\n", out);
        return;
    }

    if (stmt->type == STMT_IF) {
        fputs("if (", out);
        emit_expr(out, stmt->as.if_stmt.cond);
        fputs(")\n", out);
        emit_stmt(out, stmt->as.if_stmt.then_branch, diag);
        if (stmt->as.if_stmt.else_branch != NULL) {
            fputs("else\n", out);
            emit_stmt(out, stmt->as.if_stmt.else_branch, diag);
        }
        return;
    }

    if (stmt->type == STMT_WHILE) {
        fputs("while (", out);
        emit_expr(out, stmt->as.while_stmt.cond);
        fputs(")\n", out);
        emit_stmt(out, stmt->as.while_stmt.body, diag);

        return;
    }

    if (stmt->type == STMT_FOR) {
        Token name = stmt->as.for_stmt.name;

        fputs("for (int ", out);
        emit_name(out, name.text, name.span.len);
        fputs(" = ", out);
        emit_expr(out, stmt->as.for_stmt.low);
        fputs("; ", out);
        emit_name(out, name.text, name.span.len);
        fputs(" < ", out);
        emit_expr(out, stmt->as.for_stmt.high);
        fputs("; ", out);
        emit_name(out, name.text, name.span.len);
        fputs("++)\n", out);
        emit_stmt(out, stmt->as.for_stmt.body, diag);
        return;
    }

    if (stmt->type == STMT_FOREACH) {
        if (stmt->as.foreach_stmt.seq->type->kind == TYPE_TENSOR) {
            Token name = stmt->as.foreach_stmt.name;

            if (stmt->as.foreach_stmt.seq->type->rank == 1) {
                fputs("{\nSweptTensor swept_tensor_seq = ", out);
                emit_expr(out, stmt->as.foreach_stmt.seq);
                fputs(";\nint swept_i;\n", out);
                fputs("for (swept_i = 0; swept_i < swept_tensor_seq.count; swept_i++) {\n", out);
                fputs("float ", out);
                emit_name(out, name.text, name.span.len);
                fputs(" = ((const float*)swept_tensor_seq.data)[swept_i];\n", out);
                emit_stmt(out, stmt->as.foreach_stmt.body, diag);
                fputs("((float *)swept_tensor_seq.data)[swept_i] = ", out);
                emit_name(out, name.text, name.span.len);
                fputs(";\n}\n}\n", out);

                return;
            } else {
                fputs("{\nSweptTensor swept_tensor_seq = ", out);
                emit_expr(out, stmt->as.foreach_stmt.seq);
                fputs(";\nint swept_i;\n", out);
                fputs("for (swept_i = 0; swept_i < swept_tensor_seq.shape[0]; swept_i++) {\n", out);
                fputs("SweptTensor ", out);
                emit_name(out, name.text, name.span.len);
                fputs(";\n", out);
                emit_name(out, name.text, name.span.len);
                fputs(".rank = swept_tensor_seq.rank - 1;\n", out);
                emit_name(out, name.text, name.span.len);
                fputs(".shape = swept_tensor_seq.shape + 1;\n", out);
                emit_name(out, name.text, name.span.len);
                fputs(".count = swept_tensor_seq.count / swept_tensor_seq.shape[0];\n", out);
                emit_name(out, name.text, name.span.len);
                fputs(".data = swept_tensor_seq.data + swept_i * ", out);
                emit_name(out, name.text, name.span.len);
                fputs(".count;\n", out);
                emit_stmt(out, stmt->as.foreach_stmt.body, diag);
                fputs("}\n}\n", out);

                return;
            }
        }
        struct Type *elem = stmt->as.foreach_stmt.seq->type->elem;
        Token name = stmt->as.foreach_stmt.name;

        fputs("{\nSweptList swept_seq = ", out);
        emit_expr(out, stmt->as.foreach_stmt.seq);
        fputs(";\nint swept_i;\n", out);
        fputs("for (swept_i = 0; swept_i < swept_seq.count; swept_i++) {\n", out);
        emit_type(out, elem);
        fputc(' ', out);
        emit_name(out, name.text, name.span.len);
        fputs(" = ", out); 
        emit_items(out, elem);
        fputs(";\n", out);
        emit_stmt(out, stmt->as.foreach_stmt.body, diag);

        if (elem->kind == TYPE_STRING) {
            fputs("((const char **)swept_seq.items)[swept_i] = ", out);
        } else {
            fputs("((", out);
            emit_type(out, elem);
            fputs(" *)swept_seq.items)[swept_i] = ", out);
        }
        emit_name(out, name.text, name.span.len);
        fputs(";\n}\n}\n", out);
        return;
    }

    if (stmt->type == STMT_RETURN) {
        fputs("return ", out);
        emit_expr(out, stmt->as.return_stmt.value);
        fputs(";\n", out);
        return;
    }

    if (stmt->type == STMT_PRINT) {
        emit_print(out, stmt->as.print.expr);
        return;
    }

    if (stmt->type == STMT_BLOCK) {
        fputs("{\n", out);
        emit_stmts(out, stmt->as.block.body, diag);
        fputs("}\n", out);
        return;
    }

    diag_error(diag, &stmt->span, "cannot emit statement");
}

static void emit_stmts(FILE *out, Stmt *stmt, Diag *diag)
{
    while (stmt != NULL) {
        if (stmt->type != STMT_FUNC) emit_stmt(out, stmt, diag);
        stmt = stmt->next;
    }
}


int emit_program(Stmt *program, const char *c_path, Arena *arena, Diag *diag)
{
    FILE *out = fopen(c_path, "w");
    FuncList funcs;
    FuncNode *node;

    if (out == NULL) {
        diag_error(diag, NULL, "cannot write '%s'", c_path);
        return 0;
    }

    fputs("#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n#include <math.h>\n#include <cblas.h>\n\n", out);
    if (!emit_runtime(out, diag)) {
        fclose(out);

        return 0;
    }

    collect_funcs(program, &funcs, arena);

    for (node = funcs.head; node != NULL; node = node->next) {
        if (!emit_prototype(out, node->func, diag)) {
            fclose(out);
            return 0;
        }
    }

    if (funcs.head != NULL) fputc('\n', out);

    for (node = funcs.head; node != NULL; node = node->next) {
        if (!emit_function(out, node->func, diag)) {
            fclose(out);
            return 0;
        }
    }

    fputs("int main(void)\n{\n", out);
    emit_stmts(out, program, diag);
    fputs("return 0;\n}\n", out);
    fclose(out);
    return diag->error_count == 0;
}
