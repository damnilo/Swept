
#ifndef SWEPT_DIAG_H
#define SWEPT_DIAG_H

#include "Arena.h"
#include "Span.h"

typedef struct Diag 
{
    size_t error_count;
    const char *src;
    size_t src_len;
} Diag;


void diag_error(Diag *diag, const Span *span, const char *text, ...);

#endif

