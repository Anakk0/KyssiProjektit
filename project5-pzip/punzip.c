/*
 * punzip.c - Project 5: Parallel Zip (parallel unzipping)
 *
 * Parallel decompressor for the RLE format of my-zip / pzip.
 *
 *   ./punzip file1.z [file2.z ...]
 *
 * How it works
 * ------------
 * 1. Every compressed file is memory-mapped with mmap().
 * 2. Each file is split into chunks of whole 5-byte records
 *    (RECORDS_PER_CHUNK records per chunk), so no record is ever split
 *    between two chunks. Chunks of ALL files go into one work queue, so
 *    several files are decompressed at the same time.
 * 3. get_nprocs() worker threads pull chunks from the queue (mutex
 *    protected counter) and expand them into private output buffers.
 * 4. The main thread writes the buffers to stdout strictly in order,
 *    waiting on a condition variable for the next chunk to finish,
 *    and frees each buffer right after writing it.
 *
 * Errors: no arguments -> "punzip: file1 [file2 ...]", exit 1;
 *         unopenable file -> "punzip: cannot open file", exit 1.
 * A trailing partial record (file size not a multiple of 5) is ignored,
 * same as in my-unzip.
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

#define RECORD_SIZE 5 /* sizeof(int) + sizeof(char) */
#define RECORDS_PER_CHUNK (64 * 1024)

/* Yksi muistivälitettyyn tiedostoon perustuva purkuosuus. */
typedef struct {
    const unsigned char *data;
    size_t nrecords;
    char *out;
    size_t outlen;
    int done;
} chunk_t;

static chunk_t *chunks;
static size_t nchunks;
static size_t next_chunk = 0;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t chunk_done = PTHREAD_COND_INITIALIZER;

/* Tulosta virhe, lopeta ohjelma ja anna virhekoodi 1. */
static void die(const char *msg)
{
    printf("%s\n", msg);
    exit(1);
}

static void *xmalloc(size_t n)
{
    void *p = malloc(n);
    if (p == NULL)
        die("punzip: malloc failed");
    return p;
}

/* Laske ensin tuloksen koko ja täytä sitten purkupuskuri. */
static void expand_chunk(chunk_t *ch)
{
    size_t total = 0;
    for (size_t r = 0; r < ch->nrecords; r++) {
        int count;
        memcpy(&count, ch->data + r * RECORD_SIZE, sizeof(int));
        if (count > 0)
            total += (size_t)count;
    }

    char *out = xmalloc(total ? total : 1);
    size_t pos = 0;
    for (size_t r = 0; r < ch->nrecords; r++) {
        const unsigned char *rec = ch->data + r * RECORD_SIZE;
        int count;
        memcpy(&count, rec, sizeof(int));
        if (count > 0) {
            memset(out + pos, rec[sizeof(int)], (size_t)count);
            pos += (size_t)count;
        }
    }
    ch->out = out;
    ch->outlen = total;
}

/* Työntekijäsäie purkaa aina seuraavan varatun osan. */
static void *worker(void *arg)
{
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&lock);
        size_t i = next_chunk++;
        pthread_mutex_unlock(&lock);
        if (i >= nchunks)
            break;

        expand_chunk(&chunks[i]);

        pthread_mutex_lock(&lock);
        chunks[i].done = 1;
        pthread_cond_broadcast(&chunk_done);
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    if (argc < 2)
        die("punzip: file1 [file2 ...]");

    /* Jokaiselle tiedostolle tallennetaan muistiväli ja tietuemäärä. */
    int nfiles = argc - 1;
    unsigned char **maps = xmalloc(nfiles * sizeof(unsigned char *));
    size_t *sizes = xmalloc(nfiles * sizeof(size_t));
    size_t *nrecs = xmalloc(nfiles * sizeof(size_t));
    nchunks = 0;

    for (int f = 0; f < nfiles; f++) {
        int fd = open(argv[f + 1], O_RDONLY);
        if (fd < 0)
            die("punzip: cannot open file");
        struct stat st;
        if (fstat(fd, &st) != 0)
            die("punzip: cannot open file");
        sizes[f] = (size_t)st.st_size;
        nrecs[f] = sizes[f] / RECORD_SIZE;
        maps[f] = NULL;
        if (sizes[f] > 0) {
            maps[f] = mmap(NULL, sizes[f], PROT_READ, MAP_PRIVATE, fd, 0);
            if (maps[f] == MAP_FAILED)
                die("punzip: mmap failed");
        }
        close(fd);
        nchunks += (nrecs[f] + RECORDS_PER_CHUNK - 1) / RECORDS_PER_CHUNK;
    }

    chunks = calloc(nchunks ? nchunks : 1, sizeof(chunk_t));
    if (chunks == NULL)
        die("punzip: malloc failed");
    /* Jaa koko 5-tavuinen tietue tiedostoissaan purkuosiin. */
    size_t k = 0;
    for (int f = 0; f < nfiles; f++) {
        for (size_t r = 0; r < nrecs[f]; r += RECORDS_PER_CHUNK) {
            chunks[k].data = maps[f] + r * RECORD_SIZE;
            chunks[k].nrecords = nrecs[f] - r < RECORDS_PER_CHUNK
                                     ? nrecs[f] - r
                                     : RECORDS_PER_CHUNK;
            k++;
        }
    }

    /* Käytä yhtä säiettä per suoritettava prosessori. */
    int nthreads = get_nprocs();
    if (nthreads < 1)
        nthreads = 1;
    pthread_t *tids = xmalloc(nthreads * sizeof(pthread_t));
    for (int t = 0; t < nthreads; t++)
        if (pthread_create(&tids[t], NULL, worker, NULL) != 0)
            die("punzip: pthread_create failed");

    /* Pääsäie odottaa ja kirjoittaa osuudet alkuperäisessä järjestyksessä. */
    for (size_t i = 0; i < nchunks; i++) {
        pthread_mutex_lock(&lock);
        while (!chunks[i].done)
            pthread_cond_wait(&chunk_done, &lock);
        pthread_mutex_unlock(&lock);

        fwrite(chunks[i].out, 1, chunks[i].outlen, stdout);
        free(chunks[i].out);
        chunks[i].out = NULL;
    }

    for (int t = 0; t < nthreads; t++)
        pthread_join(tids[t], NULL);
    for (int f = 0; f < nfiles; f++)
        if (maps[f] != NULL)
            munmap(maps[f], sizes[f]);
    free(tids);
    free(chunks);
    free(maps);
    free(sizes);
    free(nrecs);
    return 0;
}
