/* jcrack: multithreaded joaat (one-at-a-time) cartesian-product cracker.
 *
 * usage: jcrack [-c] [-j N] -t targets.txt -o hits.tsv slot1.txt [slot2.txt ...]
 *   targets.txt : one hex hash per line (first token)
 *   slotK.txt   : one candidate fragment per line; a line "<e>" means empty
 *   -c          : keep case (default lowercases every fragment, as joaat_lower)
 * Candidate = slot1 . slot2 . ... . slotN (plain concatenation).
 * Prints the search-space size and hit count to stdout; hits go to -o as
 *   hash<TAB>name
 * Target membership uses a 2^32-bit bitmap (512 MiB), so lookups are exact.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <pthread.h>

#define MAXSLOT 8

typedef struct { char **s; int *len; int n; } slot_t;

static uint64_t *bitmap;
static slot_t slots[MAXSLOT];
static int nslots, keepcase, nthreads = 8;
static FILE *out;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static volatile long next_idx;
static unsigned long long hits;

static inline uint32_t step(uint32_t h, const char *s, int n)
{
    for (int i = 0; i < n; i++) {
        h += (unsigned char)s[i];
        h += h << 10;
        h ^= h >> 6;
    }
    return h;
}

static inline uint32_t fin(uint32_t h)
{
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

static void load_slot(slot_t *sl, const char *path)
{
    FILE *f = fopen(path, "r");
    char buf[4096];
    int cap = 1024;
    if (!f) { perror(path); exit(1); }
    sl->s = malloc(cap * sizeof(char *));
    sl->len = malloc(cap * sizeof(int));
    sl->n = 0;
    while (fgets(buf, sizeof buf, f)) {
        int l = strcspn(buf, "\r\n");
        buf[l] = 0;
        if (!strcmp(buf, "<e>")) { l = 0; buf[0] = 0; }
        else if (!l) continue;
        if (!keepcase) for (int i = 0; i < l; i++) buf[i] = tolower((unsigned char)buf[i]);
        if (sl->n == cap) {
            cap *= 2;
            sl->s = realloc(sl->s, cap * sizeof(char *));
            sl->len = realloc(sl->len, cap * sizeof(int));
        }
        sl->s[sl->n] = strdup(buf);
        sl->len[sl->n] = l;
        sl->n++;
    }
    fclose(f);
}

static void emit(uint32_t h, int *idx)
{
    char name[4096];
    int p = 0;
    for (int k = 0; k < nslots; k++) {
        memcpy(name + p, slots[k].s[idx[k]], slots[k].len[idx[k]]);
        p += slots[k].len[idx[k]];
    }
    name[p] = 0;
    pthread_mutex_lock(&lock);
    fprintf(out, "%08x\t%s\t", h, name);
    for (int k = 0; k < nslots; k++) fprintf(out, k ? ",%d" : "%d", idx[k]);
    fputc('\n', out);
    hits++;
    pthread_mutex_unlock(&lock);
}

static void rec(int k, uint32_t h, int *idx)
{
    slot_t *sl = &slots[k];
    if (k == nslots - 1) {
        for (int i = 0; i < sl->n; i++) {
            uint32_t f = fin(step(h, sl->s[i], sl->len[i]));
            if (bitmap[f >> 6] >> (f & 63) & 1) { idx[k] = i; emit(f, idx); }
        }
        return;
    }
    for (int i = 0; i < sl->n; i++) {
        idx[k] = i;
        rec(k + 1, step(h, sl->s[i], sl->len[i]), idx);
    }
}

static void *worker(void *arg)
{
    int idx[MAXSLOT];
    (void)arg;
    for (;;) {
        long i = __sync_fetch_and_add(&next_idx, 1);
        if (i >= slots[0].n) break;
        idx[0] = i;
        uint32_t h = step(0, slots[0].s[i], slots[0].len[i]);
        if (nslots == 1) {
            uint32_t f = fin(h);
            if (bitmap[f >> 6] >> (f & 63) & 1) emit(f, idx);
        } else rec(1, h, idx);
    }
    return NULL;
}

int main(int argc, char **argv)
{
    const char *tpath = NULL, *opath = NULL;
    int i;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-c")) keepcase = 1;
        else if (!strcmp(argv[i], "-j")) nthreads = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-t")) tpath = argv[++i];
        else if (!strcmp(argv[i], "-o")) opath = argv[++i];
        else break;
    }
    if (!tpath || !opath || i >= argc) {
        fprintf(stderr, "usage: jcrack [-c] [-j N] -t targets -o hits slot...\n");
        return 2;
    }
    bitmap = calloc((1ULL << 32) / 64, 8);
    {
        FILE *f = fopen(tpath, "r");
        char buf[256];
        unsigned long nt = 0;
        if (!f) { perror(tpath); return 1; }
        while (fgets(buf, sizeof buf, f)) {
            char *e;
            unsigned long v = strtoul(buf, &e, 16);
            if (e == buf) continue;
            bitmap[(uint32_t)v >> 6] |= 1ULL << ((uint32_t)v & 63);
            nt++;
        }
        fclose(f);
        printf("targets %lu\n", nt);
    }
    for (; i < argc && nslots < MAXSLOT; i++) load_slot(&slots[nslots++], argv[i]);
    {
        double space = 1;
        for (int k = 0; k < nslots; k++) { printf("slot%d %d\n", k, slots[k].n); space *= slots[k].n; }
        printf("space %.0f\n", space);
    }
    out = fopen(opath, "w");
    if (!out) { perror(opath); return 1; }
    {
        pthread_t th[256];
        if (nthreads > 256) nthreads = 256;
        for (int t = 0; t < nthreads; t++) pthread_create(&th[t], NULL, worker, NULL);
        for (int t = 0; t < nthreads; t++) pthread_join(th[t], NULL);
    }
    fclose(out);
    printf("hits %llu\n", hits);
    return 0;
}
