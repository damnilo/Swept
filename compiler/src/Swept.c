
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Arena.h"
#include "Diag.h"

int main(int argc, char *argv[]) 
{

    Arena arena;
    Diag diag;
    arena_init(&arena);
    diag.error_count = 0;

    if (argc < 2) {
        diag_error(&diag, NULL, "Expected: 'compile' or 'run'");
        goto done;
    }

    if (strcmp(argv[1], "compile") == 0) 
    {

        if (argc != 3) 
        {   
            diag_error(&diag, NULL, "Expected: file route ending in .sw");
            goto done;
        } else 
        {
            diag_error(&diag, NULL, "Error: compile not implemented yet");
            goto done;
        }

    } else if (strcmp(argv[1], "run") == 0)  
    {
        if (argc != 3) 
        {
            diag_error(&diag, NULL, "Expected: file route ending in .sw");
            goto done;
        } else 
        {
            diag_error(&diag, NULL, "Error: run not implemented yet");
            goto done;
        }
    } else 
    {
        diag_error(&diag, NULL, "Expected: 'compile' or 'run'");
        goto done;
    }

done:
    arena_free(&arena);
    
    if (diag.error_count > 0) return 1;

    return 0;
}