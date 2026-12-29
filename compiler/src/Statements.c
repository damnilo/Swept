#include "Statements.h"


static Stmt *parse_stmt(Parser *p);
static Stmt *parse_let(Parser *p);
static Stmt *parse_if(Parser *p);
static Stmt *parse_while(Parser *p);
static Stmt *parse_for(Parser *p);
static Stmt *parse_foreach(Parser *p);
static Stmt *parse_func(Parser *p);
static Stmt *parse_return(Parser *p);
static Stmt *parse_block(Parser *p);
static Stmt *parse_print(Parser *p);
static Stmt *parse_assign(Parser *p);
static Stmt *parse_shape(Parser *p);
static int parse_type(Parser *p, TypeName *type);
static bool expect(Parser *p, TokenType type, const char *text);
static bool token_is(Token token, const char *text);

Stmt *parse_program(Parser *p)
{
    Stmt *head = NULL;
    Stmt **tail = &head;

    while (!is_end(p)) {
        Stmt *stmt = parse_stmt(p);

        if (stmt == NULL) return NULL;
        *tail = stmt;
        tail = &stmt->next;
    }

    return head;
}

static Stmt *new_stmt(Parser *p, StmtType type, Span span)
{
    Stmt *stmt = arena_alloc(p->arena, sizeof(*stmt));
    stmt->type = type;
    stmt->span = span;

    return stmt;
}

static Stmt *parse_stmt(Parser *p)
{
    if (match(LET, p) || match(CONST, p)) return parse_let(p);
    if (match(L_BRACE, p)) return parse_block(p);
    if (match(IF, p)) return parse_if(p);
    if (match(WHILE, p)) return parse_while(p);
    if (match(FOR, p)) return parse_for(p);
    if (match(FOR_EACH, p)) return parse_foreach(p);
    if (match(FUNC, p)) return parse_func(p);
    if (match(RETURN, p)) return parse_return(p);
    if (match(SHAPE, p)) return parse_shape(p);
    if (check(IDENTIFIER, p) && token_is(peek(p), "print") && peek_next(p).type == L_PAREN) {
        advance(p);

        return parse_print(p);
    }
    if (check(IDENTIFIER, p) && peek_next(p).type == EQUAL) {
        advance(p);

        return parse_assign(p);
    }

    Token t = peek(p);
    diag_error(p->diag, &t.span, "expected statement");

    return NULL;
}

static Stmt *parse_let(Parser *p)
{
    Token keyword = previous(p);
    Name *head = NULL;
    Name **tail = &head;
    Stmt *stmt;
    Expr *value;

    do {
        Name *name;

        if (!expect(p, IDENTIFIER, "expected name")) return NULL;

        name = arena_alloc(p->arena, sizeof(*name));
        name->token = previous(p);

        *tail = name;
        tail = &name->next;
    } while (match(COMMA, p));

    if (!expect(p, EQUAL, "expected '='")) return NULL;

    value = parse_or(p);
    if (value == NULL) return NULL;

    if (!expect(p, SEMICOLON, "expected ';'")) return NULL;

    stmt = new_stmt(p, STMT_LET, keyword.span);
    stmt->as.let.is_const = keyword.type == CONST ? 1 : 0;
    stmt->as.let.names = head;
    stmt->as.let.value = value;

    return stmt;
}

static Stmt *parse_block(Parser *p)
{
    Token open = previous(p);
    Stmt *stmt;
    Stmt *body = NULL;
    Stmt **tail = &body;

    while (!check(R_BRACE, p) && !is_end(p)) {
        Stmt *next = parse_stmt(p);
        if (next == NULL) return NULL;

        *tail = next;
        tail = &next->next;
    }

    if (!expect(p, R_BRACE, "expected '}'")) return NULL;

    stmt = new_stmt(p, STMT_BLOCK, open.span);
    stmt->as.block.body = body;

    return stmt;
}

static Stmt *parse_if(Parser *p)
{
    Token keyword = previous(p);
    Expr *cond;
    Stmt *then_branch;
    Stmt *else_branch = NULL;
    Stmt *stmt;

    cond = parse_or(p);
    if (cond == NULL) return NULL;

    if (!expect(p, L_BRACE, "expected '{'")) return NULL;

    then_branch = parse_block(p);
    if (then_branch == NULL) return NULL;

    if (match(ELSE, p)) {
        if (!match(L_BRACE, p)) {
            Token t = peek(p);
            diag_error(p->diag, &t.span, "expected '{'");

            return NULL;
        }

        else_branch = parse_block(p);
        if (else_branch == NULL) return NULL;

    }

    stmt = new_stmt(p, STMT_IF, keyword.span);
    stmt->as.if_stmt.cond = cond;
    stmt->as.if_stmt.then_branch = then_branch;
    stmt->as.if_stmt.else_branch = else_branch;

    return stmt;
}

static Stmt *parse_while(Parser *p)
{
    Token keyword = previous(p);
    Expr *cond;
    Stmt *block;
    Stmt *stmt;

    cond = parse_or(p);
    if (cond == NULL) return NULL;

    if (!expect(p, L_BRACE, "expected '{'")) return NULL;

    block = parse_block(p);
    if (block == NULL) return NULL;

    stmt = new_stmt(p, STMT_WHILE, keyword.span);
    stmt->as.while_stmt.cond = cond;
    stmt->as.while_stmt.body = block;

    return stmt;
}

static Stmt *parse_for(Parser *p) 
{
    Token keyword = previous(p);
    Token name;
    Expr *low;
    Expr *high;
    Stmt *block;
    Stmt *stmt;

    if (!expect(p, IDENTIFIER, "expected name")) return NULL;
    name = previous(p);

    if (!expect(p, IN, "expected 'in'")) return NULL;

    low = parse_or(p);
    if (low == NULL) return NULL;
    
    if (!expect(p, DOT, "expected '..'")) return NULL;
    if (!expect(p, DOT, "expected '..'")) return NULL;

    high = parse_or(p);
    if (high == NULL) return NULL;

    if (!expect(p, L_BRACE, "expected '{'")) return NULL;

    block = parse_block(p);
    if (block == NULL) return NULL;

    stmt = new_stmt(p, STMT_FOR, keyword.span);
    stmt->as.for_stmt.name = name;
    stmt->as.for_stmt.low = low;
    stmt->as.for_stmt.high = high;
    stmt->as.for_stmt.body = block;

    return stmt;
}

static Stmt *parse_foreach(Parser *p)
{
    Token keyword = previous(p);
    Token name;
    Expr *seq;
    Stmt *block;
    Stmt *stmt;

    if (!expect(p, IDENTIFIER, "expected name")) return NULL;
    name = previous(p);

    if (!expect(p, IN, "expected 'in'")) return NULL;

    seq = parse_or(p);
    if (seq == NULL) return NULL;

    if (!expect(p, L_BRACE, "expected '{'")) return NULL;

    block = parse_block(p);
    if (block == NULL) return NULL;

    stmt = new_stmt(p, STMT_FOREACH, keyword.span);
    stmt->as.foreach_stmt.name = name;
    stmt->as.foreach_stmt.seq = seq;
    stmt->as.foreach_stmt.body = block;

    return stmt;
}

static Stmt *parse_func(Parser *p)
{
    Token keyword = previous(p);
    Token name;
    Param *head = NULL;
    Param **tail = &head;
    Stmt *body;
    Stmt *stmt;

    if (!expect(p, IDENTIFIER, "expected name")) return NULL;
    name = previous(p);

    if (!expect(p, L_PAREN, "expected '('")) return NULL;
   
    if (!check(R_PAREN, p)) {
        do {
            Param *param;

            if (!expect(p, IDENTIFIER, "expected name")) return NULL;

            param = arena_alloc(p->arena, sizeof(*param));
            param->name = previous(p);

            if (match(COLON, p)) {
                if (!parse_type(p, &param->type_name)) return NULL;

                param->has_type = 1;
            }

            *tail = param;
            tail = &param->next;
        } while (match(COMMA, p));
    }

    if (!expect(p, R_PAREN, "expected ')'")) return NULL;

    stmt = new_stmt(p, STMT_FUNC, keyword.span);
    stmt->as.func.name = name;
    stmt->as.func.params = head;

    if (match(COLON, p)) {
        if (!parse_type(p, &stmt->as.func.ret_name)) return NULL;

        stmt->as.func.has_ret = 1;
    }

    if (!expect(p, L_BRACE, "expected '{'")) return NULL;

    body = parse_block(p);
    if (body == NULL) return NULL;

    stmt->as.func.body = body;
    return stmt;
}

static Stmt *parse_return(Parser *p)
{
    Token keyword = previous(p);
    Expr *value;
    Stmt *stmt;

    value = parse_or(p);
    if (value == NULL) return NULL;
    if (!expect(p, SEMICOLON, "expected ';'")) return NULL;

    stmt = new_stmt(p, STMT_RETURN, keyword.span);
    stmt->as.return_stmt.value = value;

    return stmt;
}

static Stmt *parse_print(Parser *p)
{
    Token keyword = previous(p);
    Stmt *stmt;

    if (!expect(p, L_PAREN, "expected '('")) return NULL;

    Expr *value = parse_or(p);
    if (value == NULL) return NULL;

    if (!expect(p, R_PAREN, "expected ')'")) return NULL;
    if (!expect(p, SEMICOLON, "expected ';'")) return NULL;

    stmt = new_stmt(p, STMT_PRINT, keyword.span);
    stmt->as.print.expr = value;

    return stmt;
}

static Stmt *parse_assign(Parser *p)
{
    Token id = previous(p);
    Stmt *stmt;

    if (!expect(p, EQUAL, "expected '='")) return NULL;

    Expr *value = parse_or(p);

    if (value == NULL) return NULL;
    if (!expect(p, SEMICOLON, "expected ';'")) return NULL;

    stmt = new_stmt(p, STMT_ASSIGN, id.span);
    stmt->as.assign.target = expr_name(p->arena, id);
    stmt->as.assign.value = value;

    return stmt;
}

static Stmt *parse_shape(Parser *p)
{
    Token keyword = previous(p);
    Token name;
    Stmt *stmt;

    if (!expect(p, IDENTIFIER, "expected name")) return NULL;
    name = previous(p);

    if (!expect(p, SEMICOLON, "expected ';'")) return NULL;

    stmt = new_stmt(p, STMT_SHAPE, keyword.span);
    stmt->as.shape.name = name;

    return stmt;
}

static int parse_dim(Parser *p, Dim *dim)
{
    Token token;
    int i;
    int value = 0;

    if (match(IDENTIFIER, p)) {
        dim->name = previous(p);
        dim->is_symbol = 1;

        return 1;
    }

    if (!expect(p, INT, "expected integer or shape")) return 0;

    token = previous(p);
    for (i = 0; i < token.span.len; i++) {
        value = value * 10 + (token.text[i] - '0');
    }

    if (value == 0) {
        diag_error(p->diag, &token.span, "dimension must be positive");

        return 0;
    }

    dim->value = value;
    return 1;
}

static int parse_type(Parser *p, TypeName *type)
{
    if (!expect(p, IDENTIFIER, "expected type")) return 0;

    type->name = previous(p);
    type->elem = NULL;
    type->dims = NULL;

    if (token_is(type->name, "Tensor")) {
        Dim *head = NULL;
        Dim **tail = &head;

        if (!expect(p, L_SQUARED, "expected '['")) return 0;

        do {
            Dim *dim = arena_alloc(p->arena, sizeof(*dim));

            if (!parse_dim(p, dim)) return 0;

            *tail = dim;
            tail = &dim->next;
        } while (match(COMMA, p));

        if (!expect(p, R_SQUARED, "expected ']'")) return 0;

        type->dims = head;
        return 1;
    }

    if (!token_is(type->name, "list")) return 1;

    if (!expect(p, L_SQUARED, "expected '['")) return 0;

    type->elem = arena_alloc(p->arena, sizeof(*type->elem));
    if (!parse_type(p, type->elem)) return 0;

    if (!expect(p, R_SQUARED, "expected ']'")) return 0;

    return 1;
}

static bool expect(Parser *p, TokenType type, const char *text)
{
    if (peek(p).type != type) {
        Token t = peek(p);
        diag_error(p->diag, &t.span, text);

        return false;
    }

    advance(p);
    return true;
}

static bool token_is(Token token, const char *text)
{
    size_t len = strlen(text);

    return token.span.len == (int)len && memcmp(token.text, text, len) == 0;
}
