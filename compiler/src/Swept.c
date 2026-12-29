#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
#include <sys/wait.h>
#endif

#ifdef _WIN32
#define SWEPT_BUILD_DIR "build\\"
#define SWEPT_EXE_EXT ".exe"
#else
#define SWEPT_BUILD_DIR "build/"
#define SWEPT_EXE_EXT ""
#endif

#include "Arena.h"
#include "Diag.h"
#include "Lexer.h"
#include "Parser.h"
#include "Statements.h"
#include "Resolve.h"
#include "Type.h"
#include "Codegen.h"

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

static char *output_path(Arena *arena, const char *path, const char *ext)
{
    const char *base = path;
    const char *p;
    size_t stem_len;
    size_t ext_len;
    char *out;

    for (p = path; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\') base = p + 1;
    }

    stem_len = strlen(base);
    if (stem_len >= 3 && base[stem_len - 3] == '.' &&
        (base[stem_len - 2] == 's' || base[stem_len - 2] == 'S') &&
        (base[stem_len - 1] == 'w' || base[stem_len - 1] == 'W')) {
        stem_len -= 3;
    }

    ext_len = strlen(ext);
    out = arena_alloc(arena, 6 + stem_len + ext_len + 1);
    memcpy(out, SWEPT_BUILD_DIR, 6);
    memcpy(out + 6, base, stem_len);
    memcpy(out + 6 + stem_len, ext, ext_len + 1);
    return out;
}

static char *gcc_command(Arena *arena, const char *exe_file, const char *c_file)
{
    const char *prefix = "gcc -o \"";
    const char *mid = "\" \"";
    const char *end = "\" -lopenblas -lm";
    size_t n = strlen(prefix) + strlen(exe_file) + strlen(mid) + strlen(c_file) + strlen(end);
    char *out = arena_alloc(arena, n + 1);

    memcpy(out, prefix, strlen(prefix));
    memcpy(out + strlen(prefix), exe_file, strlen(exe_file));
    memcpy(out + strlen(prefix) + strlen(exe_file), mid, strlen(mid));
    memcpy(out + strlen(prefix) + strlen(exe_file) + strlen(mid), c_file, strlen(c_file));
    memcpy(out + (n - strlen(end)), end, strlen(end) + 1);
    return out;
}

static void make_build_dir(void)
{
#ifdef _WIN32
    system("mkdir build >nul 2>&1");
#else
    system("mkdir -p build >/dev/null 2>&1");
#endif
}

static int gcc_is_available(void)
{
#ifdef _WIN32
    return system("where gcc.exe >nul 2>&1") == 0;
#else 
    return system("command -v gcc >/dev/null 2>&1") == 0;
#endif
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
    if (diag->error_count > 0) return;

    check_program(program, arena, diag);
    if (diag->error_count > 0) return;

    {
        char *c_file = output_path(arena, path, ".c");
        char *exe_file = output_path(arena, path, SWEPT_EXE_EXT);
        char *command;
        int status;

        make_build_dir();
        if (!emit_program(program, c_file, arena, diag)) return;

        if (!gcc_is_available()) {
            diag_error(diag, NULL, "gcc was not found");

            return;
        }

        command = gcc_command(arena, exe_file, c_file);
        status = system(command);
        if (status != 0) diag_error(diag, NULL, "gcc failed");
    }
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
        char *exe_file;
        FILE *exe;
        char *command;
        int status;

        if (argc != 3) {
            diag_error(&diag, NULL, "expected a path to a .sw file");
            goto done;
        }

        exe_file = output_path(&arena, argv[2], SWEPT_EXE_EXT);
        exe = fopen(exe_file, "rb");
        if (exe == NULL) {
            diag_error(&diag, NULL, "compile the file before running it");
            goto done;
        }
        fclose(exe);

        command = arena_alloc(&arena, strlen(exe_file) + 3);
        command[0] = '"';
        memcpy(command + 1, exe_file, strlen(exe_file));
        command[strlen(exe_file) + 1] = '"';
        command[strlen(exe_file) + 2] = '\0';
        status = system(command);
        arena_free(&arena);
        #ifdef _WIN32
        return status;
        #else
        if (status == -1 || !WIFEXITED(status)) return 1;
        return WEXITSTATUS(status);
        #endif
    }

    diag_error(&diag, NULL, "expected 'compile' or 'run'");

done:
    arena_free(&arena);
    if (diag.error_count > 0) return 1;
    return 0;
}
