#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Arena.h"
#include "Diag.h"
#include "Lexer.h"
#include "TokenName.h"
#include "Parser.h"
#include "Statements.h"
#include "Resolve.h"

static char *read_file(Arena *arena, Diag *diag, const char *path, size_t *out_len)
{
    FILE *fp = fopen(path, "rb");
    long size;
    char *buf;
    size_t n;

    if (fp == NULL) {
        diag_error(diag, NULL, "cannot open '%s'", path);
        return NULL;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        diag_error(diag, NULL, "cannot read '%s'", path);
        fclose(fp);
        return NULL;
    }

    size = ftell(fp);
    if (size < 0 || fseek(fp, 0, SEEK_SET) != 0) {
        diag_error(diag, NULL, "cannot read '%s'", path);
        fclose(fp);
        return NULL;
    }

    buf = arena_alloc(arena, (size_t)size);
    n = fread(buf, 1, (size_t)size, fp);
    fclose(fp);

    if (n != (size_t)size) {
        diag_error(diag, NULL, "cannot read '%s'", path);
        return NULL;
    }

    *out_len = n;
    return buf;
}

static void compile_file(Arena *arena, Diag *diag, const char *path)
{
    size_t length = 0;
    char *src = read_file(arena, diag, path, &length);
    Lexer lex;
    int count = 0;
    int i;
    Token *tokens;
    Parser parser;
    diag->src = src;
    diag->src_len = length;

    if (src == NULL) return;

    lexer_init(&lex, path, src, length, arena, diag);

    for (;;) {
        Token tok = lexer_next(&lex);
        ++count;

        if (diag->error_count > 0 || tok.type == TOK_EOF) break;

        printf("%d:%d %s - ", tok.span.line, tok.span.col, token_name(tok.type));
        fwrite(tok.text, 1, (size_t)tok.span.len, stdout);
        fputc('\n', stdout);
    }

    if (diag->error_count > 0) return;

    lexer_init(&lex, path, src, length, arena, diag);
    tokens = arena_alloc(arena, (size_t)count * sizeof(Token));

    for (i = 0; i < count; ++i) {
        tokens[i] = lexer_next(&lex);
    }

    parser.curr = 0;
    parser.tokens = tokens;
    parser.diag = diag;
    parser.arena = arena;

	Stmt *program = parse_program(&parser);
    if(diag->error_count > 0) return;

    if (parser.tokens[parser.curr].type != TOK_EOF) {
        Token tok = parser.tokens[parser.curr];

        diag_error(diag, &tok.span, "unexpected token");
		return;
    } 

	resolve_program(program, arena, diag);
}

int main(int argc, char *argv[])
{
    Arena arena;
    Diag diag;
    diag.src = NULL;
    diag.src_len = 0;

    arena_init(&arena);
    diag.error_count = 0;

    if (argc < 2) {
        diag_error(&diag, NULL, "expected 'compile' or 'run'");
        goto done;
    }

    if (strcmp(argv[1], "compile") == 0) {
        if (argc != 3) {
            diag_error(&diag, NULL, "expected a path to a .sw file");
            goto done;
        }
        compile_file(&arena, &diag, argv[2]);
        goto done;
    }

    if (strcmp(argv[1], "run") == 0) {
        if (argc != 3) {
            diag_error(&diag, NULL, "expected a path to a .sw file");
            goto done;
        }
        diag_error(&diag, NULL, "run not implemented yet");
        goto done;
    }

    diag_error(&diag, NULL, "expected 'compile' or 'run'");

done:
    arena_free(&arena);
    if (diag.error_count > 0) return 1;
    return 0;
}
