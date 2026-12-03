
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Arena.h"

int main(int argc, char *argv[]) {

    Arena arena;
    int status = 1;
    arena_init(&arena);

    if (argc < 2) {
        fprintf(stderr, "Usage: swp <command> [route-to-file]\n\n");
        goto done;
    }

    if (strcmp(argv[1], "compile") == 0) 
    {

        if (argc != 3) 
        {
            fprintf(stderr, "Usage: swp compile [route-to-file]\n");
            goto done;
        } else 
        {
            fprintf(stderr, "Error: compile not implemented yet\n");
            goto done;
        }

    } else if (strcmp(argv[1], "run") == 0)  
    {
        if (argc != 3) 
        {
            fprintf(stderr, "Usage: swp run [route-to-file]\n");
            goto done;
        } else 
        {
            fprintf(stderr, "Error: run not implemented yet\n");
            goto done;
        }
    } else 
    {
        fprintf(stderr, "Error: unrecognized command\n");
        goto done;
    }

    status = 0;

done:
    arena_free(&arena);
    return status;
}