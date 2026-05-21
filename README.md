# c_primes

C implementation of a segmented Sieve of Eratosthenes, built as a learning project.

## What it does

Finds all primes up to a configurable `LIMIT` using a two-phase segmented sieve:

1. **Seed sieve** — plain sieve up to √LIMIT to find seed primes
2. **Segmented sweep** — processes the full range in 64KB chunks that fit in L2 cache

## Results

| LIMIT | Primes found | Time (optimised) |
|---|---|---|
| 10,000,000 | 664,579 | 31ms |
| 4,294,967,295 (full uint32) | 203,280,221 | 10s |
| 1,000,000,000,000 (1 trillion) | 37,607,912,018 | 41 min |

Last prime below 2³²: **4,294,967,291**  
Last prime below 10¹²: **999,999,999,989**

## Build

```sh
make          # debug + ASan/UBSan
make clean

# optimised (for timing):
clang -std=c99 -O2 -o main_fast main.c -lm
```

## Configuration

Edit these defines at the top of `main.c`:

```c
#define LIMIT      4294967295ULL   // upper bound
#define NUM_LAST   10              // how many trailing primes to print
```

## Environment

- macOS / Apple clang
- C99, ARM64
