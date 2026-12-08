/*
 * pzip.c - Project 5: Parallel Zip
 *
 * Parallel run-length encoder. Produces exactly the same output as
 * my-zip from Project 2 (5-byte records: 4-byte int count + 1 char).
 *
 *   ./pzip file1 [file2 ...] > out.z
 *
 * How it works
 * ------------
 * 1. Every input file is memory-mapped with mmap(), so threads can read
 *    the bytes directly through a pointer (no read()/fread() copying).
 * 2. All files are cut into fixed-size CHUNKS (default 1 MiB). The list
 *    of chunks, in file order, forms a work queue.
 * 3. N worker threads are created, N = get_nprocs() (number of CPUs).
 *    Each worker repeatedly takes the next unprocessed chunk from the
 *    queue (protected by a mutex) and RLE-compresses it into its own
 *    private array of runs. Because workers pull work dynamically,
 *    a faster thread simply processes more chunks: load balancing.
 * 4. The main thread acts as the writer. It waits (condition variable)
 *    until chunk 0 is ready, writes it, then chunk 1, and so on. Output
 *    therefore stays in the correct order while compression continues
 *    in parallel, and finished chunks are freed immediately.
 * 5. Workers store their result already in the final 5-byte record
 *    format, so the writer does a single fwrite() per chunk.
 *    Runs that cross a chunk (or file) boundary are merged by the
 *    writer: if the last run of the previous chunk has the same
 *    character as the first run of the next chunk, the counts are added.
 *    This makes the output byte-identical to the serial my-zip.
 *
 * Errors: no arguments -> "pzip: file1 [file2 ...]", exit 1;
 *         unopenable file -> "pzip: cannot open file", exit 1.
 */

#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <unistd.h>

#define CHUNK_SIZE (1024 * 1024) /* bytes of input per work unit */

/* One run of identical characters. */
typedef struct {
    int count;
    char c;
} run_t;

/* One unit of work: a slice of one memory-mapped file. */
typedef struct {
    const char *data; /* start of the slice */
    size_t len;       /* slice length in bytes */
    char *out;        /* result: packed 5-byte records (filled by worker) */
    size_t nruns;     /* number of records in result */
    int done;         /* 1 when the worker has finished this chunk */
} chunk_t;

#define RECORD_SIZE 5 /* sizeof(int) + sizeof(char) */

/* ---- Shared state ---- */
static chunk_t *chunks;
static size_t nchunks;
static size_t next_chunk = 0; /* index of next chunk to hand out */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t chunk_done = PTHREAD_COND_INITIALIZER;

static void die(const char *msg)
{
    printf("%s\n", msg);
    exit(1);
}

static void *xmalloc(size_t n)
{
    void *p = malloc(n);
    if (p == NULL)
        die("pzip: malloc failed");
    return p;
}

/*
 * RLE-compress one chunk. The worker writes the records directly in the
 * final on-disk format (4-byte count + char), so the writer thread only
 * has to do one large fwrite() per chunk instead of one per run.
 */
static void compress_chunk(chunk_t *ch)
{
    /* Worst case: every byte is its own run. */
    char *out = xmalloc(ch->len * RECORD_SIZE);
    size_t n = 0;
    const char *p = ch->data;
    const char *end = p + ch->len;

    while (p < end) {
        char c = *p;
        const char *start = p;
        while (p < end && *p == c)
            p++;
        int count = (int)(p - start);
        memcpy(out + n * RECORD_SIZE, &count, sizeof(int));
        out[n * RECORD_SIZE + sizeof(int)] = c;
        n++;
    }
    /* Shrink to actual size to save memory while waiting for output. */
    char *shrunk = realloc(out, (n ? n : 1) * RECORD_SIZE);
    ch->out = shrunk ? shrunk : out;
    ch->nruns = n;
}

/* Decode record number i of a packed buffer. */
static run_t get_run(const char *buf, size_t i)
{
    run_t r;
    memcpy(&r.count, buf + i * RECORD_SIZE, sizeof(int));
    r.c = buf[i * RECORD_SIZE + sizeof(int)];
    return r;
}

/* Worker thread: take chunks from the queue until none are left. */
static void *worker(void *arg)
{
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&lock);
        size_t i = next_chunk++;
        pthread_mutex_unlock(&lock);
        if (i >= nchunks)
            break;

        compress_chunk(&chunks[i]);

        pthread_mutex_lock(&lock);
        chunks[i].done = 1;
        pthread_cond_broadcast(&chunk_done); /* wake the writer */
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

static void write_run(int count, char c)
{
    fwrite(&count, sizeof(int), 1, stdout);
    fwrite(&c, sizeof(char), 1, stdout);
}

int main(int argc, char *argv[])
{
    if (argc < 2)
        die("pzip: file1 [file2 ...]");

    /* ---- 1. Map all files and count chunks ---- */
    int nfiles = argc - 1;
    char **maps = xmalloc(nfiles * sizeof(char *));
    size_t *sizes = xmalloc(nfiles * sizeof(size_t));
    nchunks = 0;

    for (int f = 0; f < nfiles; f++) {
        int fd = open(argv[f + 1], O_RDONLY);
        if (fd < 0)
            die("pzip: cannot open file");
        struct stat st;
        if (fstat(fd, &st) != 0)
            die("pzip: cannot open file");
        sizes[f] = (size_t)st.st_size;
        maps[f] = NULL;
        if (sizes[f] > 0) { /* mmap of length 0 is not allowed */
            maps[f] = mmap(NULL, sizes[f], PROT_READ, MAP_PRIVATE, fd, 0);
            if (maps[f] == MAP_FAILED)
                die("pzip: mmap failed");
        }
        close(fd); /* the mapping stays valid after close */
        nchunks += (sizes[f] + CHUNK_SIZE - 1) / CHUNK_SIZE;
    }

    /* ---- 2. Build the chunk list (in output order) ---- */
    chunks = calloc(nchunks ? nchunks : 1, sizeof(chunk_t));
    if (chunks == NULL)
        die("pzip: malloc failed");
    size_t k = 0;
    for (int f = 0; f < nfiles; f++) {
        for (size_t off = 0; off < sizes[f]; off += CHUNK_SIZE) {
            chunks[k].data = maps[f] + off;
            chunks[k].len = sizes[f] - off < CHUNK_SIZE ? sizes[f] - off
                                                         : CHUNK_SIZE;
            k++;
        }
    }

    /* ---- 3. Start one worker per CPU ---- */
    int nthreads = get_nprocs();
    if (nthreads < 1)
        nthreads = 1;
    pthread_t *tids = xmalloc(nthreads * sizeof(pthread_t));
    for (int t = 0; t < nthreads; t++)
        if (pthread_create(&tids[t], NULL, worker, NULL) != 0)
            die("pzip: pthread_create failed");

    /* ---- 4. Write results in order, merging boundary runs ---- */
    int have_pending = 0; /* is there a run not yet written? */
    run_t pending = {0, 0};

    for (size_t i = 0; i < nchunks; i++) {
        pthread_mutex_lock(&lock);
        while (!chunks[i].done)
            pthread_cond_wait(&chunk_done, &lock);
        pthread_mutex_unlock(&lock);

        const char *buf = chunks[i].out;
        size_t n = chunks[i].nruns;
        if (n > 0) {
            size_t start = 0;
            run_t first = get_run(buf, 0);
            /* Run continues over the chunk/file boundary: merge. */
            if (have_pending && pending.c == first.c) {
                pending.count += first.count;
                start = 1;
            }
            if (start < n) {
                if (have_pending)
                    write_run(pending.count, pending.c);
                /* Middle records can't be merged: write them in one go. */
                fwrite(buf + start * RECORD_SIZE, RECORD_SIZE,
                       n - 1 - start, stdout);
                /* Keep the last record: the next chunk may extend it. */
                pending = get_run(buf, n - 1);
                have_pending = 1;
            }
        }
        free(chunks[i].out);
        chunks[i].out = NULL;
    }
    if (have_pending)
        write_run(pending.count, pending.c);

    /* ---- 5. Clean up ---- */
    for (int t = 0; t < nthreads; t++)
        pthread_join(tids[t], NULL);
    for (int f = 0; f < nfiles; f++)
        if (maps[f] != NULL)
            munmap(maps[f], sizes[f]);
    free(tids);
    free(chunks);
    free(maps);
    free(sizes);
    return 0;
}
