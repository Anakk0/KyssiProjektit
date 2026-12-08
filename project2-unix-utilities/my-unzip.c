/*
 * my-unzip.c - Project 2: Unix Utilities
 *
 * Decompressor for the RLE format produced by my-zip.
 *
 *   ./my-unzip file1.z [file2.z ...]
 *
 * Reads 5-byte records ([4-byte int count][1 char]) with fread() and
 * prints the character `count` times to stdout.
 *
 * No files given -> "my-unzip: file1 [file2 ...]", exit 1.
 */

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[])
{
    if (argc < 2) {
        printf("my-unzip: file1 [file2 ...]\n");
        exit(1);
    }

    for (int i = 1; i < argc; i++) {
        FILE *fp = fopen(argv[i], "r");
        if (fp == NULL) {
            printf("my-unzip: cannot open file\n");
            exit(1);
        }
        int count;
        char c;
        /* Read one record at a time until the file ends. */
        while (fread(&count, sizeof(int), 1, fp) == 1 &&
               fread(&c, sizeof(char), 1, fp) == 1) {
            for (int k = 0; k < count; k++)
                printf("%c", c);
        }
        fclose(fp);
    }
    return 0;
}
