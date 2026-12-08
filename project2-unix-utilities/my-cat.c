/*
 * my-cat.c - Project 2: Unix Utilities
 *
 * Simplified version of cat: prints the contents of each file given on
 * the command line, in order.
 *
 *   ./my-cat file1 [file2 ...]
 *
 * - No files given        -> exit 0 without printing anything.
 * - File cannot be opened -> print "my-cat: cannot open file" and exit 1
 *   (files before the failing one have already been printed).
 */

#include <stdio.h>
#include <stdlib.h>

#define BUFSIZE 4096

int main(int argc, char *argv[])
{
    char buffer[BUFSIZE];

    for (int i = 1; i < argc; i++) {
        FILE *fp = fopen(argv[i], "r");
        if (fp == NULL) {
            printf("my-cat: cannot open file\n");
            exit(1);
        }
        /* fgets reads at most BUFSIZE-1 chars at a time; long lines are
         * simply printed in several pieces, so output stays identical. */
        while (fgets(buffer, BUFSIZE, fp) != NULL)
            printf("%s", buffer);
        fclose(fp);
    }
    return 0;
}
