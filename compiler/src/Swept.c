#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Arena.h"
#include "Diag.h"
#include "Lexer.h"
#include "TokenName.h"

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

    if (src == NULL) return;

    lexer_init(&lex, path, src, length, arena, diag);

    for (;;) {
        Token tok = lexer_next(&lex);

        if (diag->error_count > 0 || tok.type == TOK_EOF) break;

        printf("%d:%d %s - ", tok.span.line, tok.span.col, token_name(tok.type));
        fwrite(tok.text, 1, (size_t)tok.span.len, stdout);
        fputc('\n', stdout);
    }
}

int main(int argc, char *argv[])
{
    Arena arena;
    Diag diag;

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
