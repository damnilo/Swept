
#include <stddef.h>
#include <stdio.h>
#include <string.h>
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

typedef struct SweptTensor {
    int rank;
    const int *shape;
    int count;
    const float *data;
} SweptTensor;

static SweptTensor swept_tensor(int rank, const int *shape, int count, const float *data)
{
    SweptTensor tensor;

    tensor.rank = rank;
    tensor.shape = shape;
    tensor.count = count;
    tensor.data = data;

    return tensor;
}

static void swept_print_tensor_at(SweptTensor tensor, int axis, int offset)
{
    int i;
    int stride = 1;
    int dim;

    if (axis == tensor.rank) {
        printf("%g", tensor.data[offset]);
        return;
    }

    for (dim = axis + 1; dim < tensor.rank; dim++) stride *= tensor.shape[dim];

    printf("[");
    for (i = 0; i < tensor.shape[axis]; i++) {
        if (i) printf(", ");
        swept_print_tensor_at(tensor, axis + 1, offset + i * stride);
    }
    printf("]");
}

static void swept_print_tensor(SweptTensor tensor)
{
    swept_print_tensor_at(tensor, 0, 0);
    printf("\n");
}

static SweptTensor swept_matmul(SweptTensor a, SweptTensor b)
{
    int m = a.shape[0];
    int k = a.shape[1];
    int n = b.shape[1];
    int *shape = malloc(2 * sizeof(*shape));
    float *data = malloc((size_t)m * (size_t)n * sizeof(*data));

    if (shape == NULL || data == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }

    shape[0] = m;
    shape[1] = n;

    cblas_sgemm(CblasRowMajor, CblasNoTrans, CblasNoTrans,
                m, n, k,
                1.0f, a.data, k,
                b.data, n,
                0.0f, data, n);

    return swept_tensor(2, shape, m * n, data);
}

static SweptTensor swept_add(SweptTensor a, SweptTensor b)
{
    int i;
    int *shape = malloc((size_t)a.rank * sizeof(*shape));
    float *data = malloc((size_t)a.count * sizeof(*data));

    if (shape == NULL || data == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }

    memcpy(shape, a.shape, (size_t)a.rank * sizeof(*shape));
    for (i = 0; i < a.count; i++) data[i] = a.data[i] + b.data[i % b.count];

    return swept_tensor(a.rank, shape, a.count, data);
}
