
#include <stdio.h>
#include <stdarg.h>

#include "Diag.h"


static void diag_snippet(Diag *diag, const Span *span);

void diag_error(Diag *diag, const Span *span, const char *text, ...) 
{

    if (span != NULL && span->file != NULL) 
    {
        fprintf(stderr, "\n%s:%i:%i: Error: ", span->file, span->line, span->col);
    } else 
    {
        fprintf(stderr, "Error: ");
    }

    va_list args;
    va_start(args, text);
    vfprintf(stderr, text, args);
    va_end(args);

    fputc('\n', stderr);
    if (span != NULL) diag_snippet(diag, span);
    diag->error_count += 1; 
}

static void diag_snippet(Diag *diag, const Span *span)
{
    const char *p = diag->src;
    const char *end = diag->src + diag->src_len;
    const char *line_start;
    const char *line_end;
    int line = 1;
    int i;
    int col;
    int n;
    int line_len;

    if (diag->src == NULL || span->line < 1 || span->col < 1) return;

    while (p < end && line < span->line) {
        if (*p == '\n') line += 1;
        p += 1;
    }

    if (line != span->line) return;

    line_start = p;
    while (p < end && *p != '\n') p += 1;
    line_end = p;

    if (line_end > line_start && line_end[-1] == '\r') line_end -= 1;

    line_len = (int)(line_end - line_start);
    fwrite(line_start, 1, (size_t)line_len, stderr);
    fputc('\n', stderr);

    col = span->col - 1;

    if (col > line_len) col = line_len;

    for (i = 0; i < col; ++i) fputc(line_start[i] == '\t' ? '\t' : ' ', stderr);

    n = span->len > 0 ? span->len : 1;

    for (i = 0; i < n; ++i) fputc('^', stderr);
    fputc('\n', stderr);
}