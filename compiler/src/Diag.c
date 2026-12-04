
#include <stdio.h>
#include <stdarg.h>

#include "Diag.h"


void diag_error(Diag *diag, const Span *span, const char *text, ...) 
{

    if (span != NULL && span->file != NULL) 
    {
        fprintf(stderr, "%s:%i:%i: Error: ", span->file, span->line, span->col);
    } else 
    {
        fprintf(stderr, "Error: ");
    }

    va_list args;
    va_start(args, text);
    vfprintf(stderr, text, args);
    va_end(args);

    fputc('\n', stderr);

    diag->error_count += 1; 
}