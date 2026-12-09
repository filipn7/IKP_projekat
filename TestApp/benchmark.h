#pragma once

// Test od 4 GiB: T niti zajedno alocira i oslobađa ukupno 4 GiB, blokovi 16 B - 8 KB,
// svaka nit drži najviše 1024 živa bloka (prozor). Sve niti kreću na event hStart.

#include <stdint.h>

#define BENCH_TOTAL_BYTES  (4ull * 1024ull * 1024ull * 1024ull)  // 4 GiB
#define BENCH_MIN_BLOCK    16
#define BENCH_MAX_BLOCK    8192
#define BENCH_WINDOW_SLOTS 1024
#define BENCH_MAX_THREADS  64   // granica WaitForMultipleObjects

// Koji alokator test koristi.
typedef enum AllocatorKind {
    ALLOCATOR_AHM = 0,  // Malloc / Free iz AHM-a (AHM mora biti inicijalizovan)
    ALLOCATOR_CRT = 1   // malloc / free iz CRT-a
} AllocatorKind;

// Rezultat jednog prolaza.
typedef struct PassResult {
    double   totalMs;         // od SetEvent(hStart) do završetka svih niti
    double   mallocMs;        // vreme provedeno u Malloc, sabrano po svim nitima
    double   freeMs;          // vreme provedeno u Free, sabrano po svim nitima
    uint64_t allocCount;      // broj uspešnih alokacija, sabrano po svim nitima
    uint64_t bytesAllocated;  // zbir alociranih bajtova
    uint64_t failedAllocs;    // broj alokacija koje su vratile NULL
} PassResult;

// Izvršava jedan prolaz testa.
//   kind        - alokator
//   threadCount - broj niti T (1..BENCH_MAX_THREADS); kvota po niti je 4 GiB / T
//   out         - rezultat prolaza
// Vraća 1 ako je prolaz izvršen bez greške, 0 ako nit nije napravljena,
// parametar je neispravan ili neka alokacija nije uspela.
int Bench_RunPass(AllocatorKind kind, int threadCount, PassResult* out);
