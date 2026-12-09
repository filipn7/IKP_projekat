#pragma once

// Advanced Heap Manager (AHM): više Windows heap-ova, izbor heap-a round-robin.
//
// Malloc i Free se izvršavaju u niti koja ih poziva (AHM ne pravi svoje niti).
// Svaki heap je napravljen sa HEAP_NO_SERIALIZE i zaštićen svojom kritičnom sekcijom.
// AHM_Init i AHM_Shutdown se ne smeju pozivati istovremeno sa Malloc/Free.
//
// Ovaj header namerno ne uključuje <windows.h>, da bi mogao da se uključi i pre
// <winsock2.h> (TestServer).

#include <stdint.h>

// Najveći broj heap-ova (GetSystemInfo vraća najviše 64 jezgra u jednoj grupi).
#define AHM_MAX_HEAPS 64

// Poravnanje adrese koju vraća Malloc (MEMORY_ALLOCATION_ALIGNMENT na x64).
#define AHM_ALIGNMENT 16

// Vrednosti polja magic u zaglavlju bloka.
#define AHM_MAGIC_USED  0xA11C0C8Du
#define AHM_MAGIC_FREED 0xDEADF4EEu

// Način izbora heap-a u Malloc.
typedef enum AhmMode {
    AHM_RR     = 0,  // round-robin: čeka na lock heap-a koji je brojač izabrao
    AHM_RR_TRY = 1   // round-robin + TryEnterCriticalSection: prvi slobodan heap od izabranog
} AhmMode;

// Statistika jednog heap-a. Ažurira se pod lock-om tog heap-a.
typedef struct AhmStats {
    uint64_t bytesInUse;    // zbir traženih veličina blokova koji nisu oslobođeni
    uint64_t peakBytes;     // najveća vrednost bytesInUse
    uint64_t allocCount;    // broj uspešnih Malloc poziva
    uint64_t freeCount;     // broj uspešnih Free poziva
    uint64_t failedAllocs;  // broj puta kada je HeapAlloc vratio NULL
} AhmStats;

// Zaglavlje koje stoji ispred svakog bloka. Malloc vraća adresu odmah iza zaglavlja.
// Izloženo je u header-u da bi testovi mogli da provere heapIndex.
typedef struct BlockHeader {
    uint32_t magic;      // AHM_MAGIC_USED ili AHM_MAGIC_FREED
    uint32_t heapIndex;  // iz kog heap-a je blok uzet
    uint64_t size;       // tražena veličina (za statistiku)
} BlockHeader;

static_assert(sizeof(BlockHeader) == 16, "header mora biti 16 B");

// Pravi heap-ove i kritične sekcije.
//   heapCount - broj heap-ova; <= 0 znači broj jezgara (GetSystemInfo)
//   mode      - AHM_RR ili AHM_RR_TRY
// Vraća 1 ako je uspelo, 0 ako je AHM već inicijalizovan, parametar neispravan
// (heapCount > AHM_MAX_HEAPS, nepoznat režim) ili HeapCreate nije uspeo.
int AHM_Init(int heapCount, AhmMode mode);

// Alocira blok od size bajtova iz sledećeg heap-a po round-robin redosledu.
//   size - tražena veličina u bajtovima
// Vraća adresu poravnatu na 16 B, ili NULL ako je size <= 0
// (tada SetLastError(ERROR_INVALID_PARAMETER)), ako AHM nije inicijalizovan
// ili ako HeapAlloc nije uspeo (tada se povećava failedAllocs).
void* Malloc(int size);

// Vraća blok u heap iz kog je alociran.
//   address - adresa koju je vratio Malloc; NULL se ignoriše
// Neispravan pokazivač (neporavnat, nije iz AHM-a, već oslobođen) se ne oslobađa:
// ispisuje se greška i povećava brojač grešaka (AHM_GetFreeErrorCount).
// Pre AHM_Init i posle AHM_Shutdown ne radi ništa.
void Free(void* address);

// Vraća broj heap-ova, ili 0 ako AHM nije inicijalizovan.
int AHM_GetHeapCount(void);

// Kopira statistiku heap-a heapIndex u *out (kratko ulazi u lock tog heap-a).
// Vraća 1 ako je uspelo, 0 ako AHM nije inicijalizovan, indeks je van opsega ili je out NULL.
int AHM_GetStats(int heapIndex, AhmStats* out);

// Vraća broj odbijenih Free poziva (neispravan pokazivač, dvostruko oslobađanje)
// od poslednjeg AHM_Init.
long AHM_GetFreeErrorCount(void);

// Ispisuje statistiku i curenje po heap-u, pa uništava heap-ove (HeapDestroy)
// i kritične sekcije. Posle ovoga Malloc vraća NULL, a Free ne radi ništa.
// Vraća ukupan broj bajtova koji nisu oslobođeni (0 znači da nema curenja).
uint64_t AHM_Shutdown(void);
