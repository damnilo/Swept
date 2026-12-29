#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "Parser.h"

static int parse_long(Token token, long *out);
static int parse_double(Token token, double *out);
static int parse_char(Token token, char *out);
static Expr *parse_fstring(Parser *p);
static Expr *parse_list(Parser *p);
static Expr *finish_call(Parser *p, Expr *called, Token token);

Expr *parse_or(Parser *p)
{   
    Expr *left = parse_and(p);
    if (left == NULL) return NULL;

    while (match(OR, p)) {
        Token op_tok = previous(p);
        Expr *right = parse_and(p);

        if (right == NULL) return NULL;
        left = expr_binary(p->arena, BIN_OR, op_tok, left, right);
    }

    return left;
}

Expr *parse_and(Parser *p)
{
    Expr *left = parse_cmp(p);
    if (left == NULL) return NULL;

    while (match(AND, p)) {
        Token op_tok = previous(p);
        Expr *right = parse_cmp(p);

        if (right == NULL) return NULL;
        left = expr_binary(p->arena, BIN_AND, op_tok, left, right);
    }

    return left;
}

Expr *parse_cmp(Parser *p)
{
    Expr *left = parse_term(p);
    if (left == NULL) return left;

    while (match(GREATER, p) || match(GREATER_EQUAL, p) 
        ||  match(LESS, p) || match(LESS_EQUAL, p)
        || match(EQUAL_EQUAL, p) || match(BANG_EQUAL, p)) {

        Token op_tok = previous(p);
        BinaryOp op = BIN_EQ;
        Expr *right = parse_term(p);

        if (op_tok.type == GREATER) op = BIN_GT;
        else if (op_tok.type == GREATER_EQUAL) op = BIN_GEQ;
        else if (op_tok.type == LESS) op = BIN_LT;
        else if (op_tok.type == LESS_EQUAL) op = BIN_LEQ;
        else if (op_tok.type == BANG_EQUAL) op = BIN_NEQ;

        if (right == NULL) return NULL;
        left = expr_binary(p->arena, op, op_tok, left, right);
    }

    return left;
}

Expr *parse_term(Parser *p)
{
    Expr *left = parse_factor(p);
    if (left == NULL) return NULL;

    while (match(MINUS, p) || match(PLUS, p)) {
        Token op_tok = previous(p);
        BinaryOp op = op_tok.type == PLUS ? BIN_ADD : BIN_SUB;
        Expr *right = parse_factor(p);

        if (right == NULL) return NULL;
        left = expr_binary(p->arena, op, op_tok, left, right);
    }

    return left;
}

Expr *parse_factor(Parser *p)
{
    Expr *left = parse_unary(p);
    if (left == NULL) return NULL;

    while (match(STAR, p) || match(SLASH, p) || match(MOD, p) || match(MATMUL, p)) {
        Token op_tok = previous(p);
        BinaryOp op = BIN_MUL;

        if (op_tok.type == SLASH) op = BIN_DIV;
        else if (op_tok.type == MOD) op = BIN_MOD;
        else if (op_tok.type == MATMUL) op = BIN_MATMUL;

        Expr *right = parse_unary(p);

        if (right == NULL) return NULL;
        left = expr_binary(p->arena, op, op_tok, left, right);
    }

    return left;
}

Expr *parse_unary(Parser *p)
{
    if (match(BANG, p) || match(MINUS, p)) {
        Token op_tok = previous(p);
        UnaryOp op = op_tok.type == BANG ? NOT : NEG; 
        Expr *right = parse_unary(p);

        if (right == NULL) return NULL;
        return expr_unary(p->arena, op, op_tok, right);
    }

    return parse_primary(p);
}

Expr *parse_primary(Parser *p)
{
    if (match(FALSE, p)) return expr_bool(p->arena, previous(p), 0);
    if (match(TRUE, p)) return expr_bool(p->arena, previous(p), 1);
    if (match(TOK_NULL, p)) return new_expr(p->arena, EXPR_NULL, previous(p).span);
    if (match(INT, p)) {
        Token token = previous(p);
        long value = 0;

        if (!parse_long(token, &value)) {
            diag_error(p->diag, &token.span, "invalid integer");
            return NULL;
        }

        return expr_int(p->arena, token, value);
    }

    if (match(FLOAT, p)) {
        Token token = previous(p);
        double value = 0;

        if (!parse_double(token, &value)) {
            diag_error(p->diag, &token.span, "invalid float");

            return NULL;
        }

        return expr_float(p->arena, token, value);
    }

    if (match(CHAR, p)) {	
        Token token = previous(p);
        char value;

        if (!parse_char(token, &value)) {
            diag_error(p->diag, &token.span, "invalid char");

            return NULL;
        }

        return expr_char(p->arena, token, value); 
    }

    if (match(STRING, p)) return expr_string(p->arena, previous(p));

    if (match(FSTRING_START, p)) return parse_fstring(p);

    if (match(L_SQUARED, p)) return parse_list(p);

    if (match(IF, p)) {
        Token keyword = previous(p);
        Expr *cond;
        Expr *then_expr;
        Expr *else_expr = NULL;

        cond = parse_or(p);
        if (cond == NULL) return NULL;

        if (!match(L_BRACE, p)) {
            Token token = peek(p);
            diag_error(p->diag, &token.span, "expected '{'");

            return NULL;
        }

        then_expr = parse_or(p);
        if (then_expr == NULL) return NULL;

        if (!match(R_BRACE, p)) {
            Token token = peek(p);
            diag_error(p->diag, &token.span, "expected '}'");


            return NULL;
        }

        if (!match(ELSE, p)) {
            Token token = peek(p);
            diag_error(p->diag, &token.span, "expected 'else'");

            return NULL;
        }

        if (!match(L_BRACE, p)) {
            Token token = peek(p);
            diag_error(p->diag, &token.span, "expected '{'");

            return NULL;
        }

        else_expr = parse_or(p);
        if (else_expr == NULL) return NULL;

        if (!match(R_BRACE, p)) {
            Token token = peek(p);
            diag_error(p->diag, &token.span, "expected '}'");

            return NULL;
        }

        return expr_if(p->arena, keyword, cond, then_expr, else_expr);
    }

    if (match(IDENTIFIER, p)) {
        Expr *expr = expr_name(p->arena, previous(p));

        while (match(L_PAREN, p)) {
            expr = finish_call(p, expr, previous(p));

            if (expr == NULL) return NULL;
        }

        return expr;
    }

    if (match(L_PAREN, p)) {
        Expr *expr = parse_or(p);

        if (expr == NULL) return NULL;
        if (!match(R_PAREN, p)) {
            Token token = peek(p);
            diag_error(p->diag, &token.span, "expected ')'");

            return NULL;
        }

        return expr;
    }

    {
        Token token = peek(p);
        diag_error(p->diag, &token.span, "expected expression");

        return NULL;
    }
}

static Expr *finish_call(Parser *p, Expr *called, Token paren) 
{
    Arg *head = NULL;
    Arg **tail = &head;

    if (!check(R_PAREN, p)) {
        do {
            Arg *arg = arena_alloc(p->arena, sizeof(*arg));

            if (check(IDENTIFIER, p) && peek_next(p).type == EQUAL) {
                Token name = advance(p);
                advance(p);

                arg->name = name.text;
                arg->name_len = name.span.len;
            }

            arg->value = parse_or(p);
            if (arg->value == NULL) return NULL;

            *tail = arg;
            tail = &arg->next;
        } while (match(COMMA, p));
    }

    if (!match(R_PAREN, p)) {
        Token token = peek(p);
        diag_error(p->diag, &token.span, "expected ')'");

        return NULL;
    }

    return expr_call(p->arena, paren, called, head);
}

bool match(TokenType type, Parser *p)
{
    if (!check(type, p)) return false;
    advance(p);

    return true;
}

bool check(TokenType type, Parser *p) 
{
    if (is_end(p)) return false;

    return peek(p).type == type;
}

bool is_end(Parser *p) 
{
    return peek(p).type == TOK_EOF;
}

Token advance(Parser *p) 
{
    if (!is_end(p)) ++p->curr;

    return previous(p);
}

Token peek(Parser *p) 
{
    return p->tokens[p->curr];
}

Token peek_next(Parser *p) 
{
    if (is_end(p)) return peek(p);

    return p->tokens[p->curr + 1];
}

Token previous(Parser *p) 
{
    return p->tokens[p->curr - 1];
}

static int copy_token(Token token, char *buf, int cap)
{
    if (token.span.len < 0 || token.span.len >= cap) return 0;

    memcpy(buf, token.text, (size_t)token.span.len);
    buf[token.span.len] = '\0';

    return 1;
}

static int parse_long(Token token, long *out) 
{
    char buf[64];
    char *end = NULL;
    long value;

    if (!copy_token(token, buf, (int)sizeof(buf))) return 0;

    errno = 0;
    value = strtol(buf, &end, 10);

    if (end == buf || *end != '\0' || errno == ERANGE) return 0;

    *out = value;
    return 1;
}

static int parse_double(Token token, double *out) 
{
    char buf[64];
    char *end = NULL;
    double value;

    if (!copy_token(token, buf, (int)sizeof(buf))) return 0;

    errno = 0;
    value = strtod(buf, &end);

    if (end == buf || *end != '\0' || errno == ERANGE) return 0;

    *out = value;
    return 1;
}

static int parse_char(Token token, char *out)
{
    const char *s = token.text;
    int len = token.span.len;
    char value;

    if (len < 3 || s[0] != '\'' || s[len - 1] != '\'') return 0;

    if (s[1] != '\\') {
        if (len != 3) return 0;
        value = s[1];
    } else {
        if (len != 4) return 0;
        switch (s[2]) {
            case '\\': value = '\\'; break;
            case '\'': value = '\''; break;
            case 'n':  value = '\n'; break;
            case 't':  value = '\t'; break;
            case '0':  value = '\0'; break;
            default:   return 0;
        }
    }

    *out = value;
    return 1;
}

static Expr *parse_fstring(Parser *p)
{
    Token start = previous(p);
    Piece *head = NULL;
    Piece **tail = &head;

    while (!check(FSTRING_END, p) && !is_end(p)) {
        if (match(FSTRING_TEXT, p)) {
            Token token = previous(p);
            Piece *piece = arena_alloc(p->arena, sizeof(*piece));

            piece->text = token.text;
            piece->len = token.span.len;

            *tail = piece;
            tail = &piece->next;
        } else if (match(L_BRACE, p)) {
            Expr *expr = parse_or(p);
            Piece *piece;

            if (expr == NULL) return NULL;

            if (!match(R_BRACE, p)) {
                Token token = peek(p);
                diag_error(p->diag, &token.span, "expected '}'");

                return NULL;
            }

            piece = arena_alloc(p->arena, sizeof(*piece));
            piece->expr = expr;

            *tail = piece;
            tail = &piece->next;
        } else {
            Token token = peek(p);
            diag_error(p->diag, &token.span, "expected string piece");

            return NULL;
        }
    }

    if (!match(FSTRING_END, p)) {
        Token token = peek(p);
        diag_error(p->diag, &token.span, "unterminated string");

        return NULL;
    }

    return expr_fstring(p->arena, start, head);
}

static Expr *parse_list(Parser *p)
{
    Token start = previous(p);
    Item *head = NULL;
    Item **tail = &head;

    if (!check(R_SQUARED, p)) {
        do {
            Expr *value = parse_or(p);
            Item *item;

            if (value == NULL) return NULL;

            item = arena_alloc(p->arena, sizeof(*item));
            item->value = value;

            *tail = item;
            tail = &item->next;
        } while (match(COMMA, p));
    }

    if (!match(R_SQUARED, p)) {
        Token token = peek(p);
        diag_error(p->diag, &token.span, "expected ']'");

        return NULL;
    }

    return expr_list(p->arena, start, head);
}
