#include "Codegen.h"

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

static void emit_type(FILE *out, struct Type *type)
{
    if (type->kind == TYPE_INT) fputs("int", out);
    if (type->kind == TYPE_FLOAT) fputs("float", out);
    if (type->kind == TYPE_BOOL) fputs("_Bool", out);
    if (type->kind == TYPE_CHAR) fputs("char", out);
    if (type->kind == TYPE_NULL) fputs("int", out);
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

    if (expr->kind == EXPR_UNARY) {
        fputs(expr->as.unary.op == NOT ? "(!" : "(-", out);
        emit_expr(out, expr->as.unary.expr);
        fputc(')', out);
        return;
    }

    if (expr->kind == EXPR_BINARY) {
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

static void emit_print(FILE *out, Expr *expr)
{
    if (expr->type->kind == TYPE_INT) {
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
    }
}

static void emit_stmt(FILE *out, Stmt *stmt)
{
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

    if (stmt->type == STMT_PRINT) {
        emit_print(out, stmt->as.print.expr);
        return;
    }

    if (stmt->type == STMT_BLOCK) {
        Stmt *body = stmt->as.block.body;

        fputs("{\n", out);
        while (body != NULL) {
            emit_stmt(out, body);
            body = body->next;
        }
        fputs("}\n", out);
    }
}

int emit_program(Stmt *program, const char *c_path, Diag *diag)
{
    FILE *out = fopen(c_path, "w");

    if (out == NULL) {
        diag_error(diag, NULL, "cannot write '%s'", c_path);
        return 0;
    }

    fputs("#include <stdio.h>\n#include <math.h>\n\n", out);
    fputs("int main(void)\n{\n", out);

    while (program != NULL) {
        emit_stmt(out, program);
        program = program->next;
    }

    fputs("return 0;\n}\n", out);
    fclose(out);
    return 1;
}
