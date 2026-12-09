#include "test_ahm.h"
#include "test_framework.h"
#include "ahm.h"
#include "random.h"

#include <windows.h>
#include <limits.h>
#include <string.h>

// Sabira statistiku svih heap-ova u *total.
static void SumStats(AhmStats* total)
{
    memset(total, 0, sizeof(*total));
    int n = AHM_GetHeapCount();
    for (int i = 0; i < n; i++) {
        AhmStats s;
        if (AHM_GetStats(i, &s)) {
            total->bytesInUse   += s.bytesInUse;
            total->peakBytes    += s.peakBytes;
            total->allocCount   += s.allocCount;
            total->freeCount    += s.freeCount;
            total->failedAllocs += s.failedAllocs;
        }
    }
}

// Proverava da su svi heap-ovi prazni: nema bajtova u upotrebi i alloc == free.
static void CheckAllHeapsEmpty(void)
{
    int n = AHM_GetHeapCount();
    for (int i = 0; i < n; i++) {
        AhmStats s;
        CHECK(AHM_GetStats(i, &s) == 1);
        CHECK(s.bytesInUse == 0);
        CHECK(s.allocCount == s.freeCount);
    }
}

// ---------------------------------------------------------------------------

// Malloc, Free i GetStats pre AHM_Init ne rade ništa.
static void Test_NotInitialized(void)
{
    __declspec(align(16)) unsigned char buf[64] = { 0 };
    AhmStats s;

    CHECK(AHM_GetHeapCount() == 0);
    CHECK(Malloc(16) == NULL);
    Free(buf + 16);  // ne sme da padne ni da prijavi grešku
    CHECK(AHM_GetStats(0, &s) == 0);
    CHECK(AHM_Shutdown() == 0);
}

// Neispravni parametri AHM_Init, podrazumevan broj heap-ova i dvostruki Init.
static void Test_InitParams(void)
{
    CHECK(AHM_Init(AHM_MAX_HEAPS + 1, AHM_RR) == 0);
    CHECK(AHM_Init(4, (AhmMode)7) == 0);
    CHECK(AHM_GetHeapCount() == 0);

    SYSTEM_INFO si;
    GetSystemInfo(&si);
    int cores = (int)si.dwNumberOfProcessors;
    if (cores > AHM_MAX_HEAPS) cores = AHM_MAX_HEAPS;

    CHECK(AHM_Init(0, AHM_RR) == 1);
    CHECK(AHM_GetHeapCount() == cores);
    CHECK(AHM_Init(2, AHM_RR) == 0);  // već inicijalizovan
    CHECK(AHM_GetHeapCount() == cores);
    CHECK(AHM_Shutdown() == 0);
    CHECK(AHM_GetHeapCount() == 0);

    // Posle Shutdown Malloc vraća NULL.
    CHECK(Malloc(16) == NULL);
}

// Svaka adresa iz Malloc je poravnata na 16 B i ceo blok može da se upiše.
static void Test_Alignment(void)
{
    CHECK(AHM_Init(4, AHM_RR) == 1);

    for (int size = 1; size <= 1024; size++) {
        unsigned char* p = (unsigned char*)Malloc(size);
        CHECK(p != NULL);
        if (p == NULL) continue;
        CHECK(((uintptr_t)p % 16) == 0);
        memset(p, 0xAB, (size_t)size);
        Free(p);
    }

    const int bigSizes[] = { 4096, 8192, 65536, 1024 * 1024, 10 * 1024 * 1024 };
    for (int i = 0; i < (int)(sizeof(bigSizes) / sizeof(bigSizes[0])); i++) {
        unsigned char* p = (unsigned char*)Malloc(bigSizes[i]);
        CHECK(p != NULL);
        if (p == NULL) continue;
        CHECK(((uintptr_t)p % 16) == 0);
        memset(p, 0xCD, (size_t)bigSizes[i]);
        Free(p);
    }

    CheckAllHeapsEmpty();
    CHECK(AHM_GetFreeErrorCount() == 0);
    CHECK(AHM_Shutdown() == 0);
}

// size <= 0 vraća NULL, postavlja ERROR_INVALID_PARAMETER i ne menja statistiku.
static void Test_InvalidSize(void)
{
    CHECK(AHM_Init(2, AHM_RR) == 1);

    AhmStats before, after;
    SumStats(&before);

    const int sizes[] = { 0, -1, -16, INT_MIN };
    for (int i = 0; i < (int)(sizeof(sizes) / sizeof(sizes[0])); i++) {
        SetLastError(ERROR_SUCCESS);
        CHECK(Malloc(sizes[i]) == NULL);
        CHECK(GetLastError() == ERROR_INVALID_PARAMETER);
    }

    SumStats(&after);
    CHECK(after.allocCount == before.allocCount);
    CHECK(after.failedAllocs == before.failedAllocs);
    CHECK(after.bytesInUse == before.bytesInUse);
    CHECK(AHM_Shutdown() == 0);
}

// Free(NULL) ne radi ništa i ne prijavljuje grešku.
static void Test_FreeNull(void)
{
    CHECK(AHM_Init(2, AHM_RR) == 1);

    AhmStats before, after;
    SumStats(&before);
    long errors = AHM_GetFreeErrorCount();

    Free(NULL);

    SumStats(&after);
    CHECK(AHM_GetFreeErrorCount() == errors);
    CHECK(after.freeCount == before.freeCount);
    CHECK(AHM_Shutdown() == 0);
}

// Drugi Free istog bloka se odbija: brojač grešaka raste, statistika se ne menja,
// a AHM i dalje radi ispravno.
static void Test_DoubleFree(void)
{
    CHECK(AHM_Init(2, AHM_RR) == 1);

    void* p = Malloc(64);
    CHECK(p != NULL);
    Free(p);

    AhmStats afterFirst;
    SumStats(&afterFirst);
    CHECK(afterFirst.allocCount == 1);
    CHECK(afterFirst.freeCount == 1);
    CHECK(afterFirst.bytesInUse == 0);

    long errors = AHM_GetFreeErrorCount();
    printf("    (ocekivana poruka o gresci:)\n"); fflush(stdout);
    Free(p);  // dvostruko oslobađanje
    CHECK(AHM_GetFreeErrorCount() == errors + 1);

    AhmStats afterSecond;
    SumStats(&afterSecond);
    CHECK(afterSecond.freeCount == 1);
    CHECK(afterSecond.bytesInUse == 0);

    // Heap je i dalje ispravan.
    void* q = Malloc(64);
    CHECK(q != NULL);
    Free(q);
    CHECK(AHM_GetFreeErrorCount() == errors + 1);
    CheckAllHeapsEmpty();
    CHECK(AHM_Shutdown() == 0);
}

// Pokazivači koji nisu iz AHM-a se odbijaju bez pada programa.
static void Test_InvalidPointers(void)
{
    CHECK(AHM_Init(2, AHM_RR) == 1);
    long errors = AHM_GetFreeErrorCount();

    printf("    (ocekivane 4 poruke o gresci:)\n"); fflush(stdout);

    // 1) Neporavnat pokazivač unutar živog bloka.
    char* p = (char*)Malloc(64);
    CHECK(p != NULL);
    Free(p + 1);
    CHECK(AHM_GetFreeErrorCount() == errors + 1);

    // 2) Poravnat pokazivač na memoriju koja nije iz AHM-a (zaglavlje su nule).
    __declspec(align(16)) unsigned char buf[64];
    memset(buf, 0, sizeof(buf));
    Free(buf + 16);
    CHECK(AHM_GetFreeErrorCount() == errors + 2);

    // 3) Lažno zaglavlje sa ispravnim magic-om, ali heapIndex >= N.
    BlockHeader* fake = (BlockHeader*)buf;
    fake->magic = AHM_MAGIC_USED;
    fake->heapIndex = 99;
    fake->size = 16;
    Free(fake + 1);
    CHECK(AHM_GetFreeErrorCount() == errors + 3);

    // 4) Zaglavlje sa magic = FREED se prijavljuje kao dvostruko oslobađanje.
    fake->magic = AHM_MAGIC_FREED;
    fake->heapIndex = 0;
    Free(fake + 1);
    CHECK(AHM_GetFreeErrorCount() == errors + 4);

    // Živ blok nije diran i može normalno da se oslobodi.
    AhmStats s;
    SumStats(&s);
    CHECK(s.allocCount == 1);
    CHECK(s.freeCount == 0);
    CHECK(s.bytesInUse == 64);
    Free(p);
    CHECK(AHM_GetFreeErrorCount() == errors + 4);
    CheckAllHeapsEmpty();
    CHECK(AHM_Shutdown() == 0);
}

// Round-robin raspoređuje blokove redom po heap-ovima, a Free vraća blok
// u heap iz kog je uzet (menja se samo statistika tog heap-a).
static void Test_SameHeap(void)
{
    const int heaps = 4;
    const int blocks = 400;
    void* ptrs[400];

    for (int m = 0; m < 2; m++) {
        AhmMode mode = (m == 0) ? AHM_RR : AHM_RR_TRY;
        CHECK(AHM_Init(heaps, mode) == 1);

        // Jedna nit, nijedan lock nije zauzet: i RR_TRY uzima heap koji je brojač izabrao.
        for (int i = 0; i < blocks; i++) {
            ptrs[i] = Malloc(32 + i);
            CHECK(ptrs[i] != NULL);
            if (ptrs[i] == NULL) continue;
            BlockHeader* hdr = (BlockHeader*)ptrs[i] - 1;
            CHECK(hdr->magic == AHM_MAGIC_USED);
            CHECK(hdr->heapIndex == (uint32_t)(i % heaps));
            CHECK(hdr->size == (uint64_t)(32 + i));
        }
        for (int h = 0; h < heaps; h++) {
            AhmStats s;
            CHECK(AHM_GetStats(h, &s) == 1);
            CHECK(s.allocCount == (uint64_t)(blocks / heaps));
        }

        // Oslobađanje obrnutim redom; posle svakog Free menja se samo heap iz zaglavlja.
        for (int i = blocks - 1; i >= 0; i--) {
            if (ptrs[i] == NULL) continue;
            int owner = (int)((BlockHeader*)ptrs[i] - 1)->heapIndex;

            AhmStats before[4], after[4];
            for (int h = 0; h < heaps; h++) AHM_GetStats(h, &before[h]);
            Free(ptrs[i]);
            for (int h = 0; h < heaps; h++) AHM_GetStats(h, &after[h]);

            for (int h = 0; h < heaps; h++) {
                if (h == owner) {
                    CHECK(after[h].freeCount == before[h].freeCount + 1);
                    CHECK(after[h].bytesInUse == before[h].bytesInUse - (uint64_t)(32 + i));
                } else {
                    CHECK(after[h].freeCount == before[h].freeCount);
                    CHECK(after[h].bytesInUse == before[h].bytesInUse);
                }
            }
        }

        CheckAllHeapsEmpty();
        CHECK(AHM_Shutdown() == 0);
    }
}

// bytesInUse i peakBytes prate alokacije; posle oslobađanja svega statistika je 0.
static void Test_StatsZeroAfterFree(void)
{
    CHECK(AHM_Init(3, AHM_RR) == 1);

    void* ptrs[300];
    uint64_t expected = 0;
    for (int i = 0; i < 300; i++) {
        ptrs[i] = Malloc(i + 1);
        CHECK(ptrs[i] != NULL);
        expected += (uint64_t)(i + 1);
    }

    AhmStats s;
    SumStats(&s);
    CHECK(s.bytesInUse == expected);        // 1 + 2 + ... + 300 = 45150
    CHECK(s.bytesInUse == 45150);
    CHECK(s.peakBytes == expected);         // do sada samo alokacije
    CHECK(s.allocCount == 300);
    CHECK(s.freeCount == 0);

    // Oslobađa svaki drugi blok.
    for (int i = 0; i < 300; i += 2) {
        Free(ptrs[i]);
        expected -= (uint64_t)(i + 1);
    }
    SumStats(&s);
    CHECK(s.bytesInUse == expected);
    CHECK(s.peakBytes == 45150);            // peak se ne smanjuje
    CHECK(s.freeCount == 150);

    for (int i = 1; i < 300; i += 2) {
        Free(ptrs[i]);
    }
    SumStats(&s);
    CHECK(s.bytesInUse == 0);
    CHECK(s.allocCount == 300);
    CHECK(s.freeCount == 300);
    CHECK(s.failedAllocs == 0);
    CheckAllHeapsEmpty();
    CHECK(AHM_Shutdown() == 0);
}

// AHM_Shutdown prijavljuje bajtove koji nisu oslobođeni.
static void Test_LeakReport(void)
{
    CHECK(AHM_Init(2, AHM_RR) == 1);
    void* a = Malloc(100);
    void* b = Malloc(28);
    CHECK(a != NULL && b != NULL);
    printf("    (ocekivano curenje od 128 B:)\n"); fflush(stdout);
    CHECK(AHM_Shutdown() == 128);  // HeapDestroy ipak vraća memoriju sistemu
}

// Kada HeapAlloc ne uspe, Malloc vraća NULL i povećava failedAllocs.
static void Test_FailedAlloc(void)
{
    CHECK(AHM_Init(1, AHM_RR) == 1);

    // INT_MAX bajtova (~2 GB) može i da uspe ako sistem ima dovoljno memorije.
    void* p = Malloc(INT_MAX);
    AhmStats s;
    CHECK(AHM_GetStats(0, &s) == 1);
    if (p == NULL) {
        CHECK(s.failedAllocs == 1);
        CHECK(s.allocCount == 0);
        CHECK(s.bytesInUse == 0);
    } else {
        printf("    (Malloc(INT_MAX) je uspeo na ovom racunaru, proverava se statistika uspeha)\n");
        CHECK(s.failedAllocs == 0);
        CHECK(s.bytesInUse == (uint64_t)INT_MAX);
        Free(p);
    }
    CheckAllHeapsEmpty();
    CHECK(AHM_Shutdown() == 0);
}

// ---------------------------------------------------------------------------
// Više niti istovremeno.

#define MT_THREADS    8
#define MT_ITERATIONS 20000
#define MT_SLOTS      64

typedef struct MtCtx {
    int    index;
    HANDLE hStart;
    int    corrupted;   // broj blokova čiji sadržaj nije bio očekivan
    int    misaligned;  // broj neporavnatih adresa
    int    failed;      // broj Malloc poziva koji su vratili NULL
} MtCtx;

// Nit: nasumično alocira i oslobađa, puni blok svojim uzorkom i pre Free
// proverava da ga niko drugi nije prepisao (dva bloka se ne preklapaju).
static DWORD WINAPI MtWorker(LPVOID param)
{
    MtCtx* c = (MtCtx*)param;
    unsigned char* slots[MT_SLOTS];
    int sizes[MT_SLOTS];
    memset(slots, 0, sizeof(slots));

    Random rng;
    Random_Init(&rng, (uint32_t)(1000 + c->index));

    WaitForSingleObject(c->hStart, INFINITE);

    for (int it = 0; it < MT_ITERATIONS; it++) {
        int slot = (int)Random_Range(&rng, 0, MT_SLOTS - 1);
        unsigned char pattern = (unsigned char)(c->index * 31 + slot + 1);

        if (slots[slot] != NULL) {
            for (int k = 0; k < sizes[slot]; k++) {
                if (slots[slot][k] != pattern) {
                    c->corrupted++;
                    break;
                }
            }
            Free(slots[slot]);
            slots[slot] = NULL;
        }

        int size = (int)Random_Range(&rng, 1, 4096);
        unsigned char* p = (unsigned char*)Malloc(size);
        if (p == NULL) {
            c->failed++;
            continue;
        }
        if (((uintptr_t)p % 16) != 0) {
            c->misaligned++;
        }
        memset(p, pattern, (size_t)size);
        slots[slot] = p;
        sizes[slot] = size;
    }

    for (int i = 0; i < MT_SLOTS; i++) {
        Free(slots[i]);  // NULL se ignoriše
    }
    return 0;
}

// Pokreće MT_THREADS niti nad AHM-om sa zadatim brojem heap-ova i režimom.
static void RunMultiThread(int heaps, AhmMode mode)
{
    printf("    N = %d, rezim %s, %d niti x %d iteracija\n",
           heaps, mode == AHM_RR_TRY ? "RR_TRY" : "RR", MT_THREADS, MT_ITERATIONS);
    CHECK(AHM_Init(heaps, mode) == 1);

    HANDLE hStart = CreateEventA(NULL, TRUE, FALSE, NULL);
    CHECK(hStart != NULL);

    MtCtx ctx[MT_THREADS];
    HANDLE threads[MT_THREADS];
    for (int i = 0; i < MT_THREADS; i++) {
        memset(&ctx[i], 0, sizeof(ctx[i]));
        ctx[i].index = i;
        ctx[i].hStart = hStart;
        threads[i] = CreateThread(NULL, 0, MtWorker, &ctx[i], 0, NULL);
        CHECK(threads[i] != NULL);
    }

    SetEvent(hStart);
    CHECK(WaitForMultipleObjects(MT_THREADS, threads, TRUE, INFINITE) == WAIT_OBJECT_0);
    for (int i = 0; i < MT_THREADS; i++) {
        CloseHandle(threads[i]);
        CHECK(ctx[i].corrupted == 0);
        CHECK(ctx[i].misaligned == 0);
        CHECK(ctx[i].failed == 0);
    }
    CloseHandle(hStart);

    AhmStats total;
    SumStats(&total);
    CHECK(total.allocCount == (uint64_t)MT_THREADS * MT_ITERATIONS);
    CHECK(total.freeCount == total.allocCount);
    CHECK(total.bytesInUse == 0);
    CHECK(total.failedAllocs == 0);
    CHECK(AHM_GetFreeErrorCount() == 0);

    // Round-robin je koristio sve heap-ove.
    for (int h = 0; h < heaps; h++) {
        AhmStats s;
        AHM_GetStats(h, &s);
        CHECK(s.allocCount > 0);
    }

    CheckAllHeapsEmpty();
    CHECK(AHM_Shutdown() == 0);
}

static void Test_MultiThread(void)
{
    RunMultiThread(4, AHM_RR);
    RunMultiThread(4, AHM_RR_TRY);
    RunMultiThread(1, AHM_RR);  // svi na jednom heap-u: najveći contention
}

void RunAhmTests(void)
{
    printf("\n--- AHM ---\n");
    Test_Run("AHM: pre AHM_Init nista ne radi", Test_NotInitialized);
    Test_Run("AHM: parametri AHM_Init", Test_InitParams);
    Test_Run("AHM: poravnanje na 16 B", Test_Alignment);
    Test_Run("AHM: size <= 0 vraca NULL", Test_InvalidSize);
    Test_Run("AHM: Free(NULL)", Test_FreeNull);
    Test_Run("AHM: dvostruko oslobadjanje se detektuje", Test_DoubleFree);
    Test_Run("AHM: neispravni pokazivaci u Free", Test_InvalidPointers);
    Test_Run("AHM: blok se vraca u isti heap (RR i RR_TRY)", Test_SameHeap);
    Test_Run("AHM: statistika je 0 posle oslobadjanja svega", Test_StatsZeroAfterFree);
    Test_Run("AHM: AHM_Shutdown prijavljuje curenje", Test_LeakReport);
    Test_Run("AHM: neuspela alokacija", Test_FailedAlloc);
    Test_Run("AHM: vise niti istovremeno", Test_MultiThread);
}
