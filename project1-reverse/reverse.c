/*
 * reverse.c - Project 1: Warmup to C and Unix programming
 *
 * Reads lines from an input stream and prints them in reverse order.
 *
 * Usage:
 *   ./reverse                      read stdin,  write stdout
 *   ./reverse input.txt            read file,   write stdout
 *   ./reverse input.txt output.txt read file,   write file
 *
 * Design:
 *   - Lines are read with getline(), so a line can be arbitrarily long
 *     (getline grows its buffer as needed).
 *   - Every line is stored in a dynamically growing array of pointers.
 *     The array doubles its capacity when full, so the file can be
 *     arbitrarily long (limited only by available memory).
 *   - After reading, the array is printed from the last element to the
 *     first.
 *
 * Error handling (all errors go to stderr, exit code 1):
 *   - too many arguments             -> "usage: reverse <input> <output>"
 *   - file cannot be opened          -> "error: cannot open file '<name>'"
 *   - input and output are same file -> "Input and output file must differ"
 *     (checked both by name AND by device/inode number, so that e.g.
 *      "a.txt" and "./a.txt" or a hard link are also detected)
 *   - malloc/realloc fails           -> "malloc failed"
 */

#define _GNU_SOURCE /* for getline() on older glibc */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define INITIAL_CAPACITY 16

/* Print an error message to stderr and terminate with exit code 1. */
static void die(const char *msg)
{
    fprintf(stderr, "%s\n", msg);
    exit(1);
}

/* Print the standard "cannot open file" error and exit. */
static void die_open(const char *filename)
{
    fprintf(stderr, "error: cannot open file '%s'\n", filename);
    exit(1);
}

/*
 * Returns 1 if the two paths refer to the same file on disk.
 * The output file does not have to exist yet: if stat() fails for it,
 * the files cannot be the same.
 */
static int same_file(const char *a, const char *b)
{
    struct stat sa, sb;

    if (strcmp(a, b) == 0)
        return 1;
    if (stat(a, &sa) != 0 || stat(b, &sb) != 0)
        return 0;
    return sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

int main(int argc, char *argv[])
{
    FILE *in = stdin;
    FILE *out = stdout;

    /* ---- 1. Parse arguments ---- */
    if (argc > 3)
        die("usage: reverse <input> <output>");

    if (argc >= 2) {
        in = fopen(argv[1], "r");
        if (in == NULL)
            die_open(argv[1]);
    }

    if (argc == 3) {
        /* Check BEFORE opening the output, because fopen("w")
         * would truncate the input file if they are the same. */
        if (same_file(argv[1], argv[2]))
            die("Input and output file must differ");
        out = fopen(argv[2], "w");
        if (out == NULL)
            die_open(argv[2]);
    }

    /* ---- 2. Read all lines into a growing array ---- */
    size_t capacity = INITIAL_CAPACITY;
    size_t count = 0;
    char **lines = malloc(capacity * sizeof(char *));
    if (lines == NULL)
        die("malloc failed");

    char *buf = NULL; /* getline allocates/grows this buffer */
    size_t bufsize = 0;
    ssize_t len;

    while ((len = getline(&buf, &bufsize, in)) != -1) {
        /* Grow the array if it is full (doubling strategy). */
        if (count == capacity) {
            capacity *= 2;
            char **tmp = realloc(lines, capacity * sizeof(char *));
            if (tmp == NULL)
                die("malloc failed");
            lines = tmp;
        }
        /* Store the line; getline's buffer is handed over and a new
         * one will be allocated for the next line. */
        lines[count++] = buf;
        buf = NULL;
        bufsize = 0;
    }
    free(buf);

    /* ---- 3. Print lines in reverse order ---- */
    for (size_t i = count; i > 0; i--) {
        char *line = lines[i - 1];
        size_t l = strlen(line);
        fputs(line, out);
        /* The last line of a file may lack a newline; add one so that
         * it does not get glued to the next printed line. */
        if (l == 0 || line[l - 1] != '\n')
            fputc('\n', out);
        free(line);
    }
    free(lines);

    /* ---- 4. Clean up ---- */
    if (in != stdin)
        fclose(in);
    if (out != stdout)
        fclose(out);
    return 0;
}
