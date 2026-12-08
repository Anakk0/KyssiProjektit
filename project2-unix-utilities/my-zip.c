/*
 * my-zip.c - Project 2: Unix Utilities
 *
 * Run-length encoding (RLE) compressor.
 *
 *   ./my-zip file1 [file2 ...] > out.z
 *
 * Output format: a sequence of 5-byte records written to stdout:
 *   [4-byte int run length (binary, native byte order)][1 char]
 * e.g. "aaaaaaaaaabbbb" -> (10,'a')(4,'b').
 *
 * Several input files are compressed as ONE continuous stream, so a run
 * may continue across a file boundary (e.g. file1 ends with "aa" and
 * file2 starts with "aa" -> one record (4,'a')).
 *
 * No files given -> "my-zip: file1 [file2 ...]", exit 1.
 */

#include <stdio.h>
#include <stdlib.h>

/* Write one RLE record (count + character) to stdout. */
static void write_run(int count, char c)
{
    fwrite(&count, sizeof(int), 1, stdout);
    fwrite(&c, sizeof(char), 1, stdout);
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        printf("my-zip: file1 [file2 ...]\n");
        exit(1);
    }

    int current = EOF; /* character of the run being counted */
    int count = 0;     /* length of that run */

    for (int i = 1; i < argc; i++) {
        FILE *fp = fopen(argv[i], "r");
        if (fp == NULL) {
            printf("my-zip: cannot open file\n");
            exit(1);
        }
        int c;
        while ((c = fgetc(fp)) != EOF) {
            if (c == current) {
                count++;
            } else {
                if (count > 0)
                    write_run(count, (char)current);
                current = c;
                count = 1;
            }
        }
        fclose(fp);
    }
    /* Flush the last pending run. */
    if (count > 0)
        write_run(count, (char)current);

    return 0;
}
