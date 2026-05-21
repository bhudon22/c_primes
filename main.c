#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <stdint.h>

#define LIMIT     1000000000000ULL
#define SEG_BITS  (1 << 19)       /* 524288 numbers per segment              */
#define SEG_BYTES (SEG_BITS / 8)  /* 64KB per segment — fits in L2 cache     */
#define NUM_LAST  10

#define SEG_CLEAR(seg, k)  ((seg)[(k)/8] &= ~(1 << ((k)%8)))
#define SEG_TEST(seg, k)   ((seg)[(k)/8] &   (1 << ((k)%8)))

static long elapsed_ns(struct timespec a, struct timespec b) {
    return (b.tv_sec - a.tv_sec) * 1000000000L + (b.tv_nsec - a.tv_nsec);
}

int main(void) {
    struct timespec t0, t1, t2;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    /* ------------------------------------------------------------------
     * PHASE 1 — seed sieve (plain sieve up to sqrt(LIMIT))
     *
     * Key fact: if n is composite, it has a prime factor <= sqrt(n).
     * Therefore, to mark every composite up to LIMIT we only need the
     * primes up to sqrt(LIMIT).
     *
     *   sqrt(4 294 967 295) = 65 535
     *
     * A byte-per-number array for 0..65535 costs 64 KB — tiny.
     * The plain sieve here finds the 6542 "seed primes" we'll reuse
     * for every segment in phase 2.
     * ------------------------------------------------------------------ */
    uint32_t sqrt_lim = (uint32_t)sqrt((double)LIMIT);
    /* nudge up in case floating-point rounded down */
    while ((uint64_t)(sqrt_lim + 1) * (sqrt_lim + 1) <= LIMIT) sqrt_lim++;

    unsigned char *small = malloc(sqrt_lim + 1);  /* 1 byte per number */
    if (!small) { fprintf(stderr, "malloc failed\n"); return 1; }
    memset(small, 1, sqrt_lim + 1);               /* 1 = prime          */
    small[0] = small[1] = 0;

    for (uint32_t i = 2; i * i <= sqrt_lim; i++)
        if (small[i])
            for (uint32_t j = i * i; j <= sqrt_lim; j += i)
                small[j] = 0;

    /* pack seed primes into a flat array for fast access in phase 2 */
    uint32_t  seed_count = 0;
    uint32_t *seeds = malloc((sqrt_lim + 1) * sizeof(uint32_t));
    if (!seeds) { fprintf(stderr, "malloc failed\n"); return 1; }
    for (uint32_t i = 2; i <= sqrt_lim; i++)
        if (small[i]) seeds[seed_count++] = i;
    free(small);

    printf("seed primes up to %u: %u found\n", sqrt_lim, seed_count);

    /* ------------------------------------------------------------------
     * PHASE 2 — segmented sieve
     *
     * The full range [0, LIMIT] is swept in chunks of SEG_BITS numbers.
     * Each chunk is a fresh 64 KB bit array — small enough to stay in
     * L2 cache, so memory accesses are fast.
     *
     * For each segment [low, high):
     *   1. Fill the bit array with 1s — every number assumed prime.
     *   2. For each seed prime p, find the first multiple of p that
     *      lands inside [low, high) and clear every multiple from there.
     *   3. Scan the bit array — every remaining 1-bit is a prime.
     *
     * When the segment is done, low advances by SEG_BITS and we start
     * again with a freshly reset segment, using the same seed primes.
     * ------------------------------------------------------------------ */
    unsigned char *seg = malloc(SEG_BYTES);
    if (!seg) { fprintf(stderr, "malloc failed\n"); return 1; }

    uint64_t last[NUM_LAST];   /* circular buffer for the last NUM_LAST primes */
    uint64_t total = 0;

    for (uint64_t low = 0; low <= LIMIT; low += SEG_BITS) {

        /* clamp the final segment so we don't go past LIMIT */
        uint64_t high    = low + SEG_BITS;
        if (high > LIMIT + 1) high = LIMIT + 1;
        uint32_t seg_len = (uint32_t)(high - low);

        /* step 1 — reset: every number in this segment starts as prime */
        memset(seg, 0xFF, (seg_len + 7) / 8);

        /* 0 and 1 are not prime — clear them in the very first segment */
        if (low == 0) {
            SEG_CLEAR(seg, 0);
            SEG_CLEAR(seg, 1);
        }

        /* step 2 — cross off composites using each seed prime */
        for (uint32_t si = 0; si < seed_count; si++) {
            uint64_t p = seeds[si];

            /* find the first multiple of p >= low:
             *   ceil(low / p) * p
             * for the segment that contains p itself this formula gives p,
             * but we must not clear p — it's prime.  The fix: for those
             * early segments we start at p*p instead.
             *
             * Why p*p?  Every composite multiple k*p where k < p has a
             * prime factor < p, so it was already cleared by that smaller
             * prime's pass.  p*p is the first multiple that no smaller
             * prime has handled yet. */
            uint64_t start = ((low + p - 1) / p) * p;
            if (p * p > start) start = p * p;

            /* clear multiples of p within [low, high)
             * (j - low) maps absolute position to segment-relative index */
            for (uint64_t j = start; j < high; j += p)
                SEG_CLEAR(seg, (uint32_t)(j - low));
        }

        /* step 3 — collect primes: every set bit is prime */
        for (uint32_t k = 0; k < seg_len; k++) {
            if (SEG_TEST(seg, k)) {
                last[total % NUM_LAST] = low + k;
                total++;
            }
        }
        /* ---- segment done — low += SEG_BITS, repeat with fresh segment ---- */
    }

    clock_gettime(CLOCK_MONOTONIC, &t1);
    long sieve_ns = elapsed_ns(t0, t1);

    printf("last %d primes (of %llu found):\n", NUM_LAST, (unsigned long long)total);
    for (int k = 0; k < NUM_LAST; k++)
        printf("%llu ", (unsigned long long)last[(total - NUM_LAST + k) % NUM_LAST]);
    printf("\n");

    clock_gettime(CLOCK_MONOTONIC, &t2);

    printf("sieve : %.3f ms\n", sieve_ns / 1e6);
    printf("print : %.3f ms\n", elapsed_ns(t1, t2) / 1e6);
    printf("total : %.3f ms\n", (sieve_ns + elapsed_ns(t1, t2)) / 1e6);

    free(seeds);
    free(seg);
    return 0;
}
