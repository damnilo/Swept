
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[]) {

    if (argc < 2) {
        printf("\nUsage: swp <command> [route-to-file]\n\n");
        return 1;
    }

    if (strcmp(argv[1], "compile") == 0) 
    {

        if (argc != 3) 
        {
            printf("\nUsage: swp compile [route-to-file]\n\n");
            return 1;
        } else 
        {
            printf("\nError: compile not implemented yet\n\n");
            return 1;
        }

    } else if (strcmp(argv[1], "run") == 0)  
    {
        if (argc != 3) 
        {
            printf("\nUsage: swp run [route-to-file]\n\n");
            return 1;
        } else 
        {
            printf("\nError: run not implemented yet\n\n");
            return 1;
        }
    } else 
    {
        printf("\nError: unrecognized command\n\n");
        return 1;
    }

    return 0;
}