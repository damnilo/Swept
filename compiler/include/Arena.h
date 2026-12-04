
#ifndef SWEPT_ARENA_H
#define SWEPT_ARENA_H

#include <stddef.h>


typedef struct Arena 
{
    char *base;
    size_t used;
    size_t cap;
} Arena;


void arena_init(Arena *arena);
void *arena_alloc(Arena *arena, size_t size);
void arena_free(Arena *arena);

#endif