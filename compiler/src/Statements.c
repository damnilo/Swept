#include "Statements.h"


static Stmt *parse_stmt(Parser *p);
static Stmt *parse_let(Parser *p);
static Stmt *parse_block(Parser *p);
static Stmt *parse_print(Parser *p);
static Stmt *parse_assign(Parser *p);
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
