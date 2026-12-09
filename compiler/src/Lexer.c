#include <stdbool.h>
#include <string.h>

#include "Lexer.h"

#define MAP_ENTRIES 100

static void put(const char *key, TokenType value);
static int get_value(const char *key, size_t len, TokenType *out);
static void fill_map(void);

static char next_char(Lexer *lex);
static char peek_char(Lexer *lex);
static char peek_next(Lexer *lex);
static bool match(Lexer *lex, char expected);
static bool is_digit(char c);
static bool is_alpha(char c);
static bool is_alpha_numeric(char c);
static bool is_end(Lexer *lex);
static Token make_token(Lexer *lex, TokenType type, int line, int col, size_t start);
static Token number(Lexer *lex, size_t start, int line, int col);
static Token string(Lexer *lex, size_t start, int line, int col);
static Token character(Lexer *lex, size_t start, int line, int col);
static Token fstring_piece(Lexer *lex);
static Token identifier(Lexer *lex, size_t start, int line, int col);
static bool consume_exponent(Lexer *lex);

typedef struct Map {
    char key[50];
    TokenType value;
} Map;

static Map keywords[MAP_ENTRIES];
static int map_size = 0;

static void put(const char *key, TokenType value)
{
    for (int i = 0; i < map_size; ++i) {
        if (strcmp(keywords[i].key, key) == 0) {
            keywords[i].value = value;
            return;
        }
    }

    if (map_size < MAP_ENTRIES) {
        strcpy(keywords[map_size].key, key);
        keywords[map_size].value = value;
        ++map_size;
    }
}

static int get_value(const char *key, size_t len, TokenType *out)
{
    for (int i = 0; i < map_size; ++i) {
        if (strlen(keywords[i].key) == len && memcmp(keywords[i].key, key, len) == 0) {
            *out = keywords[i].value;
            return 1;
        }
    }

    return 0;
}

static void fill_map(void)
{
    if (map_size > 0) return;

    put("else", ELSE);
    put("func", FUNC);
    put("for", FOR);
    put("if", IF);
    put("return", RETURN);
    put("let", LET);
    put("while", WHILE);
    put("foreach", FOR_EACH);
    put("const", CONST);
    put("in", IN);
    put("shape", SHAPE);
    put("model", MODEL);
    put("include", INCLUDE);
    put("class", CLASS);
    put("this", THIS);
    put("super", SUPER);
    put("true", TRUE);
    put("false", FALSE);
    put("null", TOK_NULL);
}

void lexer_init(
    Lexer *lex, const char *file,
    const char *src, size_t length,
    Arena *arena, Diag *diag
) {
    lex->file = file;
    lex->src = src;
    lex->length = length;
    lex->pos = 0;
    lex->line = 1;
    lex->col = 1;
    lex->arena = arena;
    lex->diag = diag;
    lex->tokens = NULL;
    lex->fstring = 0;
    lex->fstring_expr = 0;
    fill_map();
}

Token lexer_next(Lexer *lex)
{
    for (;;) {
        if (lex->fstring && !lex->fstring_expr) {
            return fstring_piece(lex);
        }

        if (is_end(lex)) {
            return make_token(lex, TOK_EOF, lex->line, lex->col, lex->pos);
        }

        size_t start = lex->pos;
        int line = lex->line;
        int col = lex->col;
        char c = next_char(lex);

        switch (c) {
        case ' ':
        case '\r':
        case '\t':
        case '\n':
            break;

        case '(': return make_token(lex, L_PAREN, line, col, start);
        case ')': return make_token(lex, R_PAREN, line, col, start);
        case '{': return make_token(lex, L_BRACE, line, col, start);
        case '}':
            if (lex->fstring_expr) lex->fstring_expr = 0;
            return make_token(lex, R_BRACE, line, col, start);
        case '[': return make_token(lex, L_SQUARED, line, col, start);
        case ']': return make_token(lex, R_SQUARED, line, col, start);
        case ',': return make_token(lex, COMMA, line, col, start);
        case '.': return make_token(lex, DOT, line, col, start);
        case '-': 
            if (match(lex, '>')) { return make_token(lex, ARROW, line, col, start); }
            else { return make_token(lex, MINUS, line, col, start); }
        case '+': return make_token(lex, PLUS, line, col, start);
        case ';': return make_token(lex, SEMICOLON, line, col, start);
        case '*': return make_token(lex, STAR, line, col, start);
        case '@': return make_token(lex, MATMUL, line, col, start);
        case '%': return make_token(lex, MOD, line, col, start);
        case ':': return make_token(lex, COLON, line, col, start);
        case '/':
            if (match(lex, '/')) {
                while (!is_end(lex) && peek_char(lex) != '\n') next_char(lex);
                break;
            }
            if (match(lex, '*')) {
                for (;;) {
                    if (is_end(lex)) {
                        Span span = span_make(lex->file, line, col, 2);
                        diag_error(lex->diag, &span, "unterminated comment");
                        return make_token(lex, TOK_EOF, line, col, start);
                    }
                    if (peek_char(lex) == '*' && peek_next(lex) == '/') {
                        next_char(lex);
                        next_char(lex);
                        break;
                    }
                    next_char(lex);
                }
                break;
            }
            return make_token(lex, SLASH, line, col, start);

        case '!': return make_token(lex, match(lex, '=') ? BANG_EQUAL : BANG, line, col, start);
        case '=': return make_token(lex, match(lex, '=') ? EQUAL_EQUAL : EQUAL, line, col, start);
        case '<': return make_token(lex, match(lex, '=') ? LESS_EQUAL : LESS, line, col, start);
        case '>': return make_token(lex, match(lex, '=') ? GREATER_EQUAL : GREATER, line, col, start);
        case '|':
            if (match(lex, '|')) return make_token(lex, OR, line, col, start);
            {
                Span span = span_make(lex->file, line, col, 1);
                diag_error(lex->diag, &span, "unrecognized operator");
                return make_token(lex, TOK_EOF, line, col, start);
            }
        case '&':
            if (match(lex, '&')) return make_token(lex, AND, line, col, start);
            {
                Span span = span_make(lex->file, line, col, 1);
                diag_error(lex->diag, &span, "unrecognized operator");
                return make_token(lex, TOK_EOF, line, col, start);
            }
        case '"': return string(lex, start, line, col);
        case '\'': return character(lex, start, line, col);
        default:
            if (is_digit(c)) {
                return number(lex, start, line, col);
            }
            if (is_alpha(c)) {
                return identifier(lex, start, line, col);
            }

            {
                Span span = span_make(lex->file, line, col, 1);
                diag_error(lex->diag, &span, "unrecognized operator");
                return make_token(lex, TOK_EOF, line, col, start);
            }
        }
    }
}

static Token make_token(
    Lexer *lex, TokenType type,
    int line, int col, size_t start
) {
    Token tok;

    tok.type = type;
    tok.text = lex->src + start;
    tok.span = span_make(lex->file, line, col, (int)(lex->pos - start));

    return tok;
}

static char next_char(Lexer *lex)
{
    char c = lex->src[lex->pos];
    lex->pos += 1;

    if (c == '\n') {
        lex->line += 1;
        lex->col = 1;
    } else {
        lex->col += 1;
    }

    return c;
}

static char peek_char(Lexer *lex)
{
    if (is_end(lex)) return '\0';

    return lex->src[lex->pos];
}

static char peek_next(Lexer *lex)
{
    if (lex->pos + 1 >= lex->length) return '\0';

    return lex->src[lex->pos + 1];
}

static bool consume_exponent(Lexer *lex)
{
    if (peek_char(lex) != 'e' && peek_char(lex) != 'E') return false;

    size_t saved_pos = lex->pos;
    int saved_line = lex->line;
    int saved_col = lex->col;
    next_char(lex);

    if (peek_char(lex) == '+' || peek_char(lex) == '-') next_char(lex);

    if (!is_digit(peek_char(lex))) {
        lex->pos = saved_pos;
        lex->line = saved_line;
        lex->col = saved_col;
        return false;
    }

    while (is_digit(peek_char(lex))) next_char(lex);
    return true;
}

static Token number(Lexer *lex, size_t start, int line, int col)
{
    int is_float = 0;

    while (is_digit(peek_char(lex))) next_char(lex);

    if (peek_char(lex) == '.' && is_digit(peek_next(lex))) {
        next_char(lex);
        is_float = 1;
        while (is_digit(peek_char(lex))) next_char(lex);
    }

    if (consume_exponent(lex)) is_float = 1;

    if (is_alpha(peek_char(lex))) {
        Span span = span_make(lex->file, lex->line, lex->col, 1);
        diag_error(lex->diag, &span, "invalid number");
        return make_token(lex, TOK_EOF, line, col, start);
    }

    return make_token(lex, is_float ? FLOAT : INT, line, col, start);
}

static Token string(Lexer *lex, size_t start, int line, int col)
{
    while (!is_end(lex) && peek_char(lex) != '"') {
        next_char(lex);
    }

    if (is_end(lex)) {
        Span span = span_make(lex->file, line, col, 1);
        diag_error(lex->diag, &span, "unterminated string");
        return make_token(lex, STRING, line, col, start);
    }

    next_char(lex);
    return make_token(lex, STRING, line, col, start);
}

static Token character(Lexer *lex, size_t start, int line, int col)
{
    int ok = 1;
    char esc;
    Span span;

    if (is_end(lex) || peek_char(lex) == '\n') {
        span = span_make(lex->file, line, col, 1);
        diag_error(lex->diag, &span, "unterminated char");

        return make_token(lex, CHAR, line, col, start);
    }

    if (peek_char(lex) == '\'') {
        next_char(lex);
        span = span_make(lex->file, line, col, (int)(lex->pos - start));
        diag_error(lex->diag, &span, "invalid char");

        return make_token(lex, CHAR, line, col, start);
    }

	if (peek_char(lex) == '\\') {
		next_char(lex);

		if (is_end(lex) || peek_char(lex) == '\n') {
			span = span_make(lex->file, line, col, (int)(lex->pos - start));
			diag_error(lex->diag, &span, "unterminated char");

			return make_token(lex, CHAR, line, col, start);
		}

		esc = next_char(lex);
		if (esc != '\\' 
			&& esc != '\'' 
			&& esc != 'n' 
			&& esc != 't' 
			&& esc != '0'
		) {
			ok = 0;
		}
		
	} else {
		next_char(lex);
	}

    if (peek_char(lex) != '\'') {
        size_t saved_pos = lex->pos;
        int saved_line = lex->line;
        int saved_col = lex->col;
        int closed = 0;

        while (!is_end(lex) && peek_char(lex) != '\n') {
            if (peek_char(lex) == '\'') {
               closed = 1;
                break;
            }
        
			next_char(lex);
        }

        if (!closed) {
            lex->pos = saved_pos;
            lex->line = saved_line;
            lex->col = saved_col;
            
			span = span_make(lex->file, line, col, (int)(lex->pos - start));
            diag_error(lex->diag, &span, "unterminated char");
        
			return make_token(lex, CHAR, line, col, start);
        }
   
		next_char(lex);
        span = span_make(lex->file, line, col, (int)(lex->pos - start));
        diag_error(lex->diag, &span, "invalid char");
        
		return make_token(lex, CHAR, line, col, start);
    }

    next_char(lex);
    if (!ok) {
        span = span_make(lex->file, line, col, (int)(lex->pos - start));
        diag_error(lex->diag, &span, "invalid char");
    }

    return make_token(lex, CHAR, line, col, start);
}

static Token fstring_piece(Lexer *lex)
{
    if (is_end(lex)) {
        Span span = span_make(lex->file, lex->line, lex->col, 1);
        diag_error(lex->diag, &span, "unterminated string");
        lex->fstring = 0;

        return make_token(lex, TOK_EOF, lex->line, lex->col, lex->pos);
    }

    size_t start = lex->pos;
    int line = lex->line;
    int col = lex->col;
    char c = peek_char(lex);

    if (c == '"') {
        next_char(lex);
        lex->fstring = 0;

        return make_token(lex, FSTRING_END, line, col, start);
    }

    if (c == '{') {
        next_char(lex);
        lex->fstring_expr = 1;

        return make_token(lex, L_BRACE, line, col, start);
    }

    while (!is_end(lex) && peek_char(lex) != '"' && peek_char(lex) != '{') {
        next_char(lex);
    }

    if (is_end(lex)) {
        Span span = span_make(lex->file, line, col, 1);
        diag_error(lex->diag, &span, "unterminated string");
        lex->fstring = 0;

        return make_token(lex, TOK_EOF, line, col, start);
    }

    return make_token(lex, FSTRING_TEXT, line, col, start);
}

static Token identifier(Lexer *lex, size_t start, int line, int col)
{
    while (is_alpha_numeric(peek_char(lex))) next_char(lex);

    if (lex->pos - start == 1 && lex->src[start] == 'f' && peek_char(lex) == '"') {
        next_char(lex);
        lex->fstring = 1;
		
        return make_token(lex, FSTRING_START, line, col, start);
    }

    TokenType type = IDENTIFIER;
    get_value(lex->src + start, lex->pos - start, &type);

    return make_token(lex, type, line, col, start);
}

static bool match(Lexer *lex, char expected)
{
    if (is_end(lex) || lex->src[lex->pos] != expected) return false;

    next_char(lex);
    return true;
}

static bool is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static bool is_end(Lexer *lex)
{
    return lex->pos == lex->length;
}

static bool is_alpha(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c == '_');
}

static bool is_alpha_numeric(char c)
{
    return is_alpha(c) || is_digit(c);
}
