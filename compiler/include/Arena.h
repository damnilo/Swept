
typedef struct Arena {
    char *base;
    size_t used;
    size_t cap;
} Arena;