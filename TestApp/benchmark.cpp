#include "benchmark.h"
#include "random.h"
#include "timer.h"
#include "ahm.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Stanje jedne radne niti. Poravnanje na 64 B: brojači dve niti ne dele keš liniju.
struct __declspec(align(64)) WorkerCtx {
    int           index;      // indeks niti, ujedno seed generatora
    AllocatorKind kind;
    uint64_t      quota;      // koliko bajtova nit treba da alocira
    HANDLE        hStart;     // manual-reset event: sve niti kreću zajedno
    HANDLE        hReady;     // semafor: nit javlja da je spremna

    // Rezultati (nit ih upisuje na kraju).
    int64_t       mallocTicks;
    int64_t       freeTicks;
    uint64_t      allocCount;
    uint64_t      bytesAllocated;
    uint64_t      failedAllocs;

    char*         slots[BENCH_WINDOW_SLOTS];  // prozor živih blokova
};

// Konteksti su statički (najviše 64 x ~8 KB), da priprema testa ne bi koristila
// alokator koji se meri.
static WorkerCtx g_workers[BENCH_MAX_THREADS];

// Alocira blok izabranim alokatorom.
static __forceinline char* BenchAlloc(AllocatorKind kind, int size)
{
    if (kind == ALLOCATOR_AHM) {
        return (char*)Malloc(size);
    }
    return (char*)malloc((size_t)size);
}

// Oslobađa blok izabranim alokatorom.
static __forceinline void BenchFree(AllocatorKind kind, void* p)
{
    if (kind == ALLOCATOR_AHM) {
        Free(p);
    } else {
        free(p);
    }
}

// Radna nit: čeka hStart, pa alocira i oslobađa dok ne potroši kvotu.
//   param - pokazivač na WorkerCtx
static DWORD WINAPI WorkerThread(LPVOID param)
{
    WorkerCtx* c = (WorkerCtx*)param;
    AllocatorKind kind = c->kind;

    Random rng;
    Random_Init(&rng, (uint32_t)c->index);

    int64_t  mallocTicks = 0;
    int64_t  freeTicks   = 0;
    uint64_t allocCount  = 0;
    uint64_t allocated   = 0;
    uint64_t failed      = 0;

    ReleaseSemaphore(c->hReady, 1, NULL);
    WaitForSingleObject(c->hStart, INFINITE);

    uint64_t quota = c->quota;  // čita se posle starta (glavna nit ga može postaviti na 0)

    while (allocated < quota) {
        // 1. Nasumičan slot u prozoru.
        uint32_t slot = Random_Range(&rng, 0, BENCH_WINDOW_SLOTS - 1);

        // 2. Ako je slot zauzet, oslobađa se stari blok.
        if (c->slots[slot] != NULL) {
            int64_t t = Timer_Now();
            BenchFree(kind, c->slots[slot]);
            freeTicks += Timer_Now() - t;
            c->slots[slot] = NULL;
        }

        // 3. Nova alokacija nasumične veličine.
        int size = (int)Random_Range(&rng, BENCH_MIN_BLOCK, BENCH_MAX_BLOCK);
        int64_t t = Timer_Now();
        char* p = BenchAlloc(kind, size);
        mallocTicks += Timer_Now() - t;

        if (p == NULL) {
            failed++;
            break;
        }

        // Upis na početak i kraj, da se stranica zaista koristi.
        p[0] = 1;
        p[size - 1] = 1;
        c->slots[slot] = p;

        allocCount++;
        allocated += (uint64_t)size;
    }

    // 5. Oslobađanje preostalih blokova iz prozora.
    for (int i = 0; i < BENCH_WINDOW_SLOTS; i++) {
        if (c->slots[i] != NULL) {
            int64_t t = Timer_Now();
            BenchFree(kind, c->slots[i]);
            freeTicks += Timer_Now() - t;
            c->slots[i] = NULL;
        }
    }

    c->mallocTicks    = mallocTicks;
    c->freeTicks      = freeTicks;
    c->allocCount     = allocCount;
    c->bytesAllocated = allocated;
    c->failedAllocs   = failed;
    return 0;
}

int Bench_RunPass(AllocatorKind kind, int threadCount, PassResult* out)
{
    memset(out, 0, sizeof(*out));
    if (threadCount < 1 || threadCount > BENCH_MAX_THREADS) {
        fprintf(stderr, "Bench_RunPass: broj niti mora biti 1..%d\n", BENCH_MAX_THREADS);
        return 0;
    }

    HANDLE hStart = CreateEventA(NULL, TRUE, FALSE, NULL);  // manual-reset, nije signaliziran
    HANDLE hReady = CreateSemaphoreA(NULL, 0, threadCount, NULL);
    if (hStart == NULL || hReady == NULL) {
        fprintf(stderr, "Bench_RunPass: CreateEvent/CreateSemaphore nije uspeo (%lu)\n", GetLastError());
        if (hStart) CloseHandle(hStart);
        if (hReady) CloseHandle(hReady);
        return 0;
    }

    uint64_t quota = BENCH_TOTAL_BYTES / (uint64_t)threadCount;
    HANDLE threads[BENCH_MAX_THREADS];
    int created = 0;

    for (int i = 0; i < threadCount; i++) {
        WorkerCtx* c = &g_workers[i];
        memset(c, 0, sizeof(*c));
        c->index  = i;
        c->kind   = kind;
        c->quota  = quota;
        c->hStart = hStart;
        c->hReady = hReady;

        threads[i] = CreateThread(NULL, 0, WorkerThread, c, 0, NULL);
        if (threads[i] == NULL) {
            fprintf(stderr, "Bench_RunPass: CreateThread nije uspeo (%lu)\n", GetLastError());
            break;
        }
        created++;
    }

    int ok = (created == threadCount);
    if (!ok) {
        // Napravljene niti puštamo sa kvotom 0, pa odmah izlaze.
        for (int i = 0; i < created; i++) {
            g_workers[i].quota = 0;
        }
    }

    // Čeka da se sve niti pripreme, da pravljenje niti ne uđe u mereno vreme.
    for (int i = 0; i < created; i++) {
        WaitForSingleObject(hReady, INFINITE);
    }

    int64_t t0 = Timer_Now();
    SetEvent(hStart);
    if (created > 0) {
        WaitForMultipleObjects((DWORD)created, threads, TRUE, INFINITE);
    }
    int64_t t1 = Timer_Now();

    int64_t mallocTicks = 0;
    int64_t freeTicks = 0;
    for (int i = 0; i < created; i++) {
        CloseHandle(threads[i]);
        mallocTicks         += g_workers[i].mallocTicks;
        freeTicks           += g_workers[i].freeTicks;
        out->allocCount     += g_workers[i].allocCount;
        out->bytesAllocated += g_workers[i].bytesAllocated;
        out->failedAllocs   += g_workers[i].failedAllocs;
    }
    CloseHandle(hStart);
    CloseHandle(hReady);

    out->totalMs  = Timer_TicksToMs(t1 - t0);
    out->mallocMs = Timer_TicksToMs(mallocTicks);
    out->freeMs   = Timer_TicksToMs(freeTicks);

    if (out->failedAllocs > 0) {
        fprintf(stderr, "Bench_RunPass: %llu alokacija nije uspelo\n",
                (unsigned long long)out->failedAllocs);
        ok = 0;
    }
    return ok;
}
