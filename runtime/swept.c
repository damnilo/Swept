
static char *swept_concat(const char *a, const char *b)
{
    size_t na;
    size_t nb;
    char *out;

    if (a == NULL) a = "";
    if (b == NULL) b = "";

    na = strlen(a);
    nb = strlen(b);
    out = malloc(na + nb + 1);
    if (out == NULL) return "";

    memcpy(out, a, na);
    memcpy(out + na, b, nb);
    out[na + nb] = 0;

    return out;
}

static char *swept_fmt_int(int v) 
{
    char *out = malloc(32);
    if (out == NULL) return "";
    snprintf(out, 32, "%d", v);
    
    return out;
}

static char *swept_fmt_float(float v)
{
    char *out = malloc(64);
    if (out == NULL) return "";
    snprintf(out, 64, "%g", v);

    return out;
}

static char *swept_fmt_char(char v)
{
    char *out = malloc(2);
    if (out == NULL) return "";
    out[0] = v;
    out[1] = 0;

    return out;
}

static const char *swept_fmt_bool(int v)
{
    if (v) return "true";
    return "false";
}

typedef struct SweptList {
    int count;
    const void *items;
} SweptList;

static SweptList swept_list(int count, const void *items)
{
    SweptList list;

    list.count = count;
    list.items = items;

    return list;
}
