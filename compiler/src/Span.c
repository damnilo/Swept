
#include "Span.h"


Span span_make(const char *file, int line, int col, int len) 
{
    Span span;

    span.file = file;
    span.line = line;
    span.col = col;
    span.len = len;

    return span;
}