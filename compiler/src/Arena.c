
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Arena.h"


enum { ARENA_CAP = 4 * 1024 * 1024 };

void arena_init(Arena *arena) 
{

    arena->base = malloc(ARENA_CAP);
    arena->used = 0;
    arena->cap = ARENA_CAP;

    if (arena->base == NULL) 
    {
        fprintf(stderr, "Error: arena allocation failed\n");
        exit(1);
    }

}

void *arena_alloc(Arena *arena, size_t size) 
{
    size_t aligned = (size + 7u) & ~(size_t)7u;

    if (aligned < size || aligned > arena->cap - arena->used)
    {
        fprintf(stderr, "Error: arena exhausted\n");
        exit(1);
    }

    void *ptr = arena->base + arena->used;
    arena->used += aligned;
    memset(ptr, 0, aligned);

    return ptr;
}

void arena_free(Arena *arena) 
{
    free(arena->base);
    arena->base = NULL;
    arena->used = 0;
    arena->cap = 0;
}