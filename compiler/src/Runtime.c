
#include "Runtime.h"

#ifndef SWEPT_RUNTIME
#error "SWEPT_RUNTIME path is not set"
#endif 

int emit_runtime(FILE *out, Diag *diag)
{
    FILE *in = fopen(SWEPT_RUNTIME, "r");
    char buf[4096];
    size_t n;

    if (in == NULL) {
        diag_error(diag, NULL, "cannot read runtime");

        return 0;
    }

    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        fwrite(buf, 1, n, out);
    }

    fputc('\n', out);
    fclose(in);

    return 1;
}
