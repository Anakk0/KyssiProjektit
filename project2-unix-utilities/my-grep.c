/*
 * my-grep.c - Project 2: Unix Utilities
 *
 * Simplified grep: prints every line that contains the search term
 * (case sensitive, plain substring match).
 *
 *   ./my-grep searchterm [file ...]
 *
 * - No arguments           -> "my-grep: searchterm [file ...]", exit 1
 * - File cannot be opened  -> "my-grep: cannot open file", exit 1
 * - Search term, no files  -> read from standard input
 * - Empty search term      -> matches every line (strstr(x, "") != NULL)
 *
 * Lines are read with getline(), so they can be arbitrarily long.
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Print all lines of stream fp that contain term. */
static void grep_stream(const char *term, FILE *fp)
{
    char *line = NULL;
    size_t cap = 0;

    while (getline(&line, &cap, fp) != -1) {
        if (strstr(line, term) != NULL)
            printf("%s", line);
    }
    free(line);
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        printf("my-grep: searchterm [file ...]\n");
        exit(1);
    }

    const char *term = argv[1];

    /* Only a search term: read standard input. */
    if (argc == 2) {
        grep_stream(term, stdin);
        return 0;
    }

    for (int i = 2; i < argc; i++) {
        FILE *fp = fopen(argv[i], "r");
        if (fp == NULL) {
            printf("my-grep: cannot open file\n");
            exit(1);
        }
        grep_stream(term, fp);
        fclose(fp);
    }
    return 0;
}
