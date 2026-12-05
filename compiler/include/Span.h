
#ifndef SWEPT_SPAN_H
#define SWEPT_SPAN_H

typedef struct Span 
{
    const char *file;
    int line;
    int col;
    int len;
} Span;

Span span_make(const char *file, int line, int col, int len);

#endif