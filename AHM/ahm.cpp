#include "ahm.h"

#include <windows.h>
#include <stdio.h>

static_assert(MEMORY_ALLOCATION_ALIGNMENT == AHM_ALIGNMENT,
              "HeapAlloc mora vracati adrese poravnate na 16 B (x64)");

// Spin count kritične sekcije: smanjuje prelaske u kernel kada je lock kratko zauzet.
#define AHM_SPIN_COUNT 4000

// Jedan heap: handle, lock i statistika. Poravnanje na 64 B (keš linija) sprečava
// da dva heap-a dele keš liniju (false sharing).
struct __declspec(align(64)) AhmHeap {
    HANDLE           handle;
    CRITICAL_SECTION cs;
    AhmStats         stats;
};

static_assert(sizeof(AhmHeap) % 64 == 0, "AhmHeap mora zauzimati cele keš linije");

// Round-robin brojač na svojoj keš liniji: svi Malloc pozivi ga menjaju,
// pa ne sme da deli liniju sa podacima koji se samo čitaju.
struct __declspec(align(64)) AhmRoundRobin {
    volatile LONG rrCounter;
};

static AhmHeap       g_heaps[AHM_MAX_HEAPS];
static AhmRoundRobin g_rr;

// Podešavanja koja se posle AHM_Init samo čitaju.
static int           g_heapCount   = 0;
static AhmMode       g_mode        = AHM_RR;
static volatile LONG g_initialized = 0;

// Broj odbijenih Free poziva (retko se menja).
static volatile LONG g_freeErrors = 0;

// Vraća sledeći indeks heap-a po round-robin redosledu (bez lock-a).
static int NextIndex(void)
{
    LONG v = InterlockedIncrement(&g_rr.rrCounter) & 0x7FFFFFFF;
    return (int)(v % g_heapCount);
}

// Bira heap za Malloc i ulazi u njegov lock. Vraća indeks zaključanog heap-a.
// AHM_RR: čeka na heap koji je izabrao brojač.
// AHM_RR_TRY: od izabranog heap-a redom proba TryEnterCriticalSection i uzima prvi
// slobodan; ako su svi zauzeti, čeka na prvi izabrani.
static int LockHeapForMalloc(void)
{
    int start = NextIndex();

    if (g_mode == AHM_RR_TRY) {
        for (int k = 0; k < g_heapCount; k++) {
            int i = (start + k) % g_heapCount;
            if (TryEnterCriticalSection(&g_heaps[i].cs)) {
                return i;
            }
        }
    }

    EnterCriticalSection(&g_heaps[start].cs);
    return start;
}

// Ispisuje grešku iz Free i povećava brojač odbijenih Free poziva.
static void ReportFreeError(const char* reason, const void* address)
{
    InterlockedIncrement(&g_freeErrors);
    fprintf(stderr, "AHM Free: %s (adresa %p)\n", reason, address);
}

// Kopira zaglavlje bloka u *out. U Debug verziji čitanje je zaštićeno sa
// __try/__except, pa neispravan pokazivač ne obara program.
// Vraća 1 ako je zaglavlje pročitano, 0 ako čitanje nije uspelo.
static int ReadHeader(const BlockHeader* hdr, BlockHeader* out)
{
#ifdef _DEBUG
    __try {
        *out = *hdr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return 1;
#else
    *out = *hdr;
    return 1;
#endif
}

// Oslobađa heap-ove 0..count-1 (koristi se kada AHM_Init ne uspe na pola puta).
static void DestroyHeaps(int count)
{
    for (int i = 0; i < count; i++) {
        HeapDestroy(g_heaps[i].handle);
        DeleteCriticalSection(&g_heaps[i].cs);
        ZeroMemory(&g_heaps[i], sizeof(g_heaps[i]));
    }
}

int AHM_Init(int heapCount, AhmMode mode)
{
    if (g_initialized) {
        fprintf(stderr, "AHM_Init: AHM je vec inicijalizovan\n");
        return 0;
    }
    if (mode != AHM_RR && mode != AHM_RR_TRY) {
        fprintf(stderr, "AHM_Init: nepoznat rezim %d\n", (int)mode);
        return 0;
    }
    if (heapCount <= 0) {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        heapCount = (int)si.dwNumberOfProcessors;
        if (heapCount > AHM_MAX_HEAPS) {
            heapCount = AHM_MAX_HEAPS;
        }
    }
    if (heapCount > AHM_MAX_HEAPS) {
        fprintf(stderr, "AHM_Init: najvise %d heap-ova (trazeno %d)\n", AHM_MAX_HEAPS, heapCount);
        return 0;
    }

    for (int i = 0; i < heapCount; i++) {
        g_heaps[i].handle = HeapCreate(HEAP_NO_SERIALIZE, 0, 0);  // rastući heap
        if (g_heaps[i].handle == NULL) {
            fprintf(stderr, "AHM_Init: HeapCreate nije uspeo (greska %lu)\n", GetLastError());
            DestroyHeaps(i);
            return 0;
        }
        InitializeCriticalSectionAndSpinCount(&g_heaps[i].cs, AHM_SPIN_COUNT);
        ZeroMemory(&g_heaps[i].stats, sizeof(g_heaps[i].stats));
    }

    g_heapCount     = heapCount;
    g_mode          = mode;
    g_rr.rrCounter  = -1;  // prvi Malloc dobija heap 0
    g_freeErrors    = 0;
    InterlockedExchange(&g_initialized, 1);
    return 1;
}

void* Malloc(int size)
{
    if (size <= 0) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (!g_initialized) {
        return NULL;
    }

    // size je najviše INT_MAX, pa zbir u size_t ne može da prekorači.
    size_t total = (size_t)size + sizeof(BlockHeader);

    int idx = LockHeapForMalloc();
    AhmHeap* heap = &g_heaps[idx];

    void* raw = HeapAlloc(heap->handle, 0, total);
    if (raw == NULL) {
        heap->stats.failedAllocs++;
        LeaveCriticalSection(&heap->cs);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    heap->stats.bytesInUse += (uint64_t)size;
    if (heap->stats.bytesInUse > heap->stats.peakBytes) {
        heap->stats.peakBytes = heap->stats.bytesInUse;
    }
    heap->stats.allocCount++;
    LeaveCriticalSection(&heap->cs);

    // Blok pripada samo pozivaocu, pa se zaglavlje popunjava van lock-a.
    BlockHeader* hdr = (BlockHeader*)raw;
    hdr->magic     = AHM_MAGIC_USED;
    hdr->heapIndex = (uint32_t)idx;
    hdr->size      = (uint64_t)size;
    return hdr + 1;
}

void Free(void* address)
{
    // 1. NULL se ignoriše (kao free).
    if (address == NULL) {
        return;
    }
    if (!g_initialized) {
        return;
    }

    // 2. Adresa iz Malloc je uvek poravnata na 16 B.
    if (((uintptr_t)address & (AHM_ALIGNMENT - 1)) != 0) {
        ReportFreeError("pokazivac nije poravnat na 16 B", address);
        return;
    }

    BlockHeader* hdr = (BlockHeader*)address - 1;
    BlockHeader copy;
    if (!ReadHeader(hdr, &copy)) {
        ReportFreeError("zaglavlje bloka nije citljivo", address);
        return;
    }

    // 3. Dvostruko oslobađanje.
    if (copy.magic == AHM_MAGIC_FREED) {
        ReportFreeError("dvostruko oslobadjanje", address);
        return;
    }

    // 4. Pokazivač nije iz AHM-a. Ovde završava i dvostruko oslobađanje kada je
    //    heap posle HeapFree prepisao zaglavlje svojim podacima o slobodnom bloku.
    if (copy.magic != AHM_MAGIC_USED || copy.heapIndex >= (uint32_t)g_heapCount) {
        ReportFreeError("pokazivac nije iz AHM-a ili je blok vec oslobodjen", address);
        return;
    }

    // 5. Oslobađanje pod lock-om heap-a iz zaglavlja.
    AhmHeap* heap = &g_heaps[copy.heapIndex];
    EnterCriticalSection(&heap->cs);

    // Ponovna provera pod lock-om: dve niti mogu istovremeno da prođu proveru iznad
    // za isti blok; samo prva sme da ga oslobodi.
    if (hdr->magic != AHM_MAGIC_USED) {
        LeaveCriticalSection(&heap->cs);
        ReportFreeError("dvostruko oslobadjanje", address);
        return;
    }

#ifdef _DEBUG
    if (!HeapValidate(heap->handle, 0, hdr)) {
        LeaveCriticalSection(&heap->cs);
        ReportFreeError("HeapValidate: blok nije ispravan", address);
        return;
    }
#endif

    heap->stats.bytesInUse -= hdr->size;
    heap->stats.freeCount++;
    hdr->magic = AHM_MAGIC_FREED;
    BOOL ok = HeapFree(heap->handle, 0, hdr);
    LeaveCriticalSection(&heap->cs);

    if (!ok) {
        fprintf(stderr, "AHM Free: HeapFree nije uspeo (greska %lu, adresa %p)\n",
                GetLastError(), address);
    }
}

int AHM_GetHeapCount(void)
{
    return g_initialized ? g_heapCount : 0;
}

int AHM_GetStats(int heapIndex, AhmStats* out)
{
    if (!g_initialized || out == NULL || heapIndex < 0 || heapIndex >= g_heapCount) {
        return 0;
    }
    AhmHeap* heap = &g_heaps[heapIndex];
    EnterCriticalSection(&heap->cs);
    *out = heap->stats;
    LeaveCriticalSection(&heap->cs);
    return 1;
}

long AHM_GetFreeErrorCount(void)
{
    return g_freeErrors;
}

uint64_t AHM_Shutdown(void)
{
    if (InterlockedExchange(&g_initialized, 0) == 0) {
        return 0;
    }

    uint64_t leakedBytes = 0;
    printf("AHM_Shutdown: %d heap-ova, rezim %s\n",
           g_heapCount, g_mode == AHM_RR_TRY ? "RR_TRY" : "RR");

    for (int i = 0; i < g_heapCount; i++) {
        AhmStats s;
        EnterCriticalSection(&g_heaps[i].cs);
        s = g_heaps[i].stats;
        LeaveCriticalSection(&g_heaps[i].cs);

        printf("  heap %2d: alloc=%llu free=%llu u_upotrebi=%llu B peak=%llu B neuspelih=%llu\n",
               i,
               (unsigned long long)s.allocCount,
               (unsigned long long)s.freeCount,
               (unsigned long long)s.bytesInUse,
               (unsigned long long)s.peakBytes,
               (unsigned long long)s.failedAllocs);

        if (s.bytesInUse != 0 || s.allocCount != s.freeCount) {
            printf("  CURENJE u heap-u %d: %llu B, %llu blokova\n",
                   i,
                   (unsigned long long)s.bytesInUse,
                   (unsigned long long)(s.allocCount - s.freeCount));
            leakedBytes += s.bytesInUse;
        }
    }

    DestroyHeaps(g_heapCount);
    g_heapCount = 0;
    return leakedBytes;
}
