/*
 * pzip.c - Project 5: rinnakkaistiedostojen pakkaus
 *
 * Käyttö: ./pzip tiedosto1 [tiedosto2 ...] > tulos.z
 *
 * Jokainen tiedosto jaetaan muistissa 1 Mt osiin. Työntekijäsäikeet
 * pakkaavat osat erikseen, ja pääsäie kirjoittaa tuloksen järjestyksessä.
 * Tiedostojen väliset samanmerkkiset ajat yhdistetään yhdeksi riviksi.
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

/* Yksi pakattu merkkijono (määrä ja merkki). */
typedef struct {
    int count;
    char c;
} run_t;

/* Yksi pakattava tiedostoalue. */
typedef struct {
    const char *data;
    size_t len;
    char *out;
    size_t nruns;
    int done;
} chunk_t;

#define RECORD_SIZE 5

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
        die("pzip: malloc failed");
    return p;
}


/* Pakkaa yksi 1 Mt:n kokoinen tiedostoalue RLE-muotoon. */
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
    char *shrunk = realloc(out, (n ? n : 1) * RECORD_SIZE);
    ch->out = shrunk ? shrunk : out;
    ch->nruns = n;
}

static run_t get_run(const char *buf, size_t i)
{
    run_t r;
    memcpy(&r.count, buf + i * RECORD_SIZE, sizeof(int));
    r.c = buf[i * RECORD_SIZE + sizeof(int)];
    return r;
}

/* Työntekijäsäie ottaa aina seuraavan pakkaamattoman osan. */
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
        pthread_cond_broadcast(&chunk_done);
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

    /* Muistivälit ja niiden koot säilytetään tiedostokohtaisesti. */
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
        if (sizes[f] > 0) {
            maps[f] = mmap(NULL, sizes[f], PROT_READ, MAP_PRIVATE, fd, 0);
            if (maps[f] == MAP_FAILED)
                die("pzip: mmap failed");
        }
        close(fd);
        nchunks += (sizes[f] + CHUNK_SIZE - 1) / CHUNK_SIZE;
    }

    chunks = calloc(nchunks ? nchunks : 1, sizeof(chunk_t));
    if (chunks == NULL)
        die("pzip: malloc failed");
    /* Jaa jokainen muistivälitettu tiedosto työntekijöille osiksi. */
    size_t k = 0;
    for (int f = 0; f < nfiles; f++) {
        for (size_t off = 0; off < sizes[f]; off += CHUNK_SIZE) {
            chunks[k].data = maps[f] + off;
            chunks[k].len = sizes[f] - off < CHUNK_SIZE ? sizes[f] - off
                                                         : CHUNK_SIZE;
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
            die("pzip: pthread_create failed");

    /* pending sisältää viimeisen ajon, kunnes tiedoston rajat on käsitelty. */
    int have_pending = 0;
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
            if (have_pending && pending.c == first.c) {
                pending.count += first.count;
                start = 1;
            }
            if (start < n) {
                if (have_pending)
                    write_run(pending.count, pending.c);
                fwrite(buf + start * RECORD_SIZE, RECORD_SIZE,
                       n - 1 - start, stdout);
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
