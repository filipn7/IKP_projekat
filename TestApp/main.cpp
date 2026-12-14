// TestApp: meri vreme alokacije i dealokacije 4 GiB iz 1, 2, 5, 10 i 50 niti,
// sa AHM-om ili sa CRT malloc/free, i rezultate upisuje u CSV.
//
// Upotreba:
//   TestApp.exe [-a ahm|crt|all] [-n N] [-m rr|try] [-p prolaza] [-t niti] [-o fajl.csv]
//
//   -a  alokator: ahm (podrazumevano), crt ili all (crt, ahm rr i try sa N = broj jezgara,
//       ahm rr sa N = 1)
//   -n  broj heap-ova za AHM; 0 = broj jezgara (podrazumevano)
//   -m  režim izbora heap-a: rr (podrazumevano) ili try (TryEnterCriticalSection)
//   -p  broj prolaza po kombinaciji (podrazumevano 5, najmanje 2; prvi se odbacuje)
//   -t  samo jedan broj niti umesto 1, 2, 5, 10, 50
//   -o  izlazni CSV fajl (podrazumevano testapp_rezultati.csv; dopisuje se)
//   -pauza  čeka Enter pre i posle testa (za UMDH snimke pre i posle)

#include "benchmark.h"
#include "csv_writer.h"
#include "median.h"
#include "ahm.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PASSES  20
#define MAX_CONFIGS 4

// Jedna konfiguracija alokatora koja se meri.
typedef struct BenchConfig {
    AllocatorKind kind;
    int           heapCount;  // za AHM: 0 = broj jezgara
    AhmMode       mode;
} BenchConfig;

static const int THREAD_COUNTS[] = { 1, 2, 5, 10, 50 };
static const int THREAD_COUNTS_LEN = (int)(sizeof(THREAD_COUNTS) / sizeof(THREAD_COUNTS[0]));

// Ispisuje uputstvo za upotrebu.
static void PrintUsage(void)
{
    printf("Upotreba: TestApp.exe [-a ahm|crt|all] [-n N] [-m rr|try] [-p prolaza] [-t niti] [-o fajl.csv]\n"
           "  -a  alokator (podrazumevano ahm)\n"
           "  -n  broj heap-ova; 0 = broj jezgara (podrazumevano 0)\n"
           "  -m  rezim: rr ili try (podrazumevano rr)\n"
           "  -p  broj prolaza, najmanje 2, prvi se odbacuje (podrazumevano 5)\n"
           "  -t  samo jedan broj niti (1..%d) umesto 1, 2, 5, 10, 50\n"
           "  -o  CSV fajl (podrazumevano testapp_rezultati.csv)\n"
           "  -pauza  ceka Enter pre i posle testa (za UMDH snimke)\n",
           BENCH_MAX_THREADS);
}

// Ispisuje poruku sa PID-om procesa i čeka da korisnik pritisne Enter.
//   message - šta korisnik treba da uradi pre nego što pritisne Enter
static void WaitForEnter(const char* message)
{
    printf("\n[PAUZA] PID %lu: %s, pa pritisni Enter...\n", GetCurrentProcessId(), message);
    fflush(stdout);
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {
    }
}

// Pokreće sve prolaze za jednu konfiguraciju i upisuje ih u CSV.
//   cfg          - konfiguracija alokatora
//   passes       - broj prolaza po broju niti
//   onlyThreads  - 0 za sve brojeve niti, inače samo taj
//   csv          - otvoren CSV writer
// Vraća 1 ako su svi prolazi uspeli i nema curenja, inače 0.
static int RunConfig(const BenchConfig* cfg, int passes, int onlyThreads, CsvWriter* csv)
{
    int ok = 1;
    int heapCount = 0;
    const char* allocName = (cfg->kind == ALLOCATOR_AHM) ? "ahm" : "crt";
    const char* modeName = "-";

    if (cfg->kind == ALLOCATOR_AHM) {
        if (!AHM_Init(cfg->heapCount, cfg->mode)) {
            fprintf(stderr, "AHM_Init nije uspeo\n");
            return 0;
        }
        heapCount = AHM_GetHeapCount();
        modeName = (cfg->mode == AHM_RR_TRY) ? "try" : "rr";
        printf("\n=== AHM, N = %d heap-ova, rezim %s ===\n", heapCount, modeName);
    } else {
        printf("\n=== CRT malloc/free ===\n");
    }

    for (int ti = 0; ti < THREAD_COUNTS_LEN; ti++) {
        int threads = THREAD_COUNTS[ti];
        if (onlyThreads != 0) {
            if (ti > 0) break;
            threads = onlyThreads;
        }

        double totalMs[MAX_PASSES];
        double mallocMs[MAX_PASSES];
        double freeMs[MAX_PASSES];
        uint64_t allocCount = 0;

        for (int p = 0; p < passes; p++) {
            PassResult r;
            if (!Bench_RunPass(cfg->kind, threads, &r)) {
                ok = 0;
            }
            totalMs[p] = r.totalMs;
            mallocMs[p] = r.mallocMs;
            freeMs[p] = r.freeMs;
            allocCount = r.allocCount;

            char passLabel[16];
            sprintf_s(passLabel, sizeof(passLabel), "%d", p + 1);
            Csv_WriteRow(csv, allocName, heapCount, modeName, threads, passLabel,
                         r.totalMs, r.mallocMs, r.freeMs, r.allocCount);
            printf("  T=%2d prolaz %d%s: ukupno %9.1f ms, malloc %9.1f ms, free %9.1f ms, alokacija %llu\n",
                   threads, p + 1, p == 0 ? " (zagrevanje)" : "             ",
                   r.totalMs, r.mallocMs, r.freeMs, (unsigned long long)r.allocCount);
        }

        // Posle svakog broja niti AHM mora biti prazan.
        if (cfg->kind == ALLOCATOR_AHM) {
            uint64_t inUse = 0;
            for (int h = 0; h < heapCount; h++) {
                AhmStats s;
                if (AHM_GetStats(h, &s)) {
                    inUse += s.bytesInUse;
                }
            }
            if (inUse != 0) {
                fprintf(stderr, "  GRESKA: posle T=%d u AHM-u je ostalo %llu B\n",
                        threads, (unsigned long long)inUse);
                ok = 0;
            }
        }

        // Prvi prolaz (zagrevanje) se odbacuje, prijavljuje se medijana ostalih.
        double medTotal = Median(totalMs + 1, passes - 1);
        double medMalloc = Median(mallocMs + 1, passes - 1);
        double medFree = Median(freeMs + 1, passes - 1);
        Csv_WriteRow(csv, allocName, heapCount, modeName, threads, "medijana",
                     medTotal, medMalloc, medFree, allocCount);
        printf("  T=%2d MEDIJANA              : ukupno %9.1f ms, malloc %9.1f ms, free %9.1f ms\n",
               threads, medTotal, medMalloc, medFree);
    }

    if (cfg->kind == ALLOCATOR_AHM) {
        uint64_t leaked = AHM_Shutdown();
        if (leaked != 0) {
            fprintf(stderr, "GRESKA: AHM curenje %llu B\n", (unsigned long long)leaked);
            ok = 0;
        }
    }
    return ok;
}

int main(int argc, char** argv)
{
    const char* allocArg = "ahm";
    const char* csvPath = "testapp_rezultati.csv";
    int heapCount = 0;
    AhmMode mode = AHM_RR;
    int passes = 5;
    int onlyThreads = 0;
    int pause = 0;

    for (int i = 1; i < argc; i++) {
        const char* a = argv[i];
        const char* v = (i + 1 < argc) ? argv[i + 1] : NULL;

        if (_stricmp(a, "-h") == 0 || _stricmp(a, "--help") == 0 || _stricmp(a, "/?") == 0) {
            PrintUsage();
            return 0;
        }
        if (_stricmp(a, "-pauza") == 0) {  // opcija bez vrednosti
            pause = 1;
            continue;
        }
        if (v == NULL) {
            fprintf(stderr, "Nedostaje vrednost za %s\n", a);
            PrintUsage();
            return 1;
        }

        if (_stricmp(a, "-a") == 0) {
            allocArg = v;
        } else if (_stricmp(a, "-n") == 0) {
            heapCount = atoi(v);
        } else if (_stricmp(a, "-m") == 0) {
            if (_stricmp(v, "rr") == 0) {
                mode = AHM_RR;
            } else if (_stricmp(v, "try") == 0) {
                mode = AHM_RR_TRY;
            } else {
                fprintf(stderr, "Nepoznat rezim: %s\n", v);
                return 1;
            }
        } else if (_stricmp(a, "-p") == 0) {
            passes = atoi(v);
        } else if (_stricmp(a, "-t") == 0) {
            onlyThreads = atoi(v);
        } else if (_stricmp(a, "-o") == 0) {
            csvPath = v;
        } else {
            fprintf(stderr, "Nepoznata opcija: %s\n", a);
            PrintUsage();
            return 1;
        }
        i++;  // preskače vrednost opcije
    }

    if (passes < 2 || passes > MAX_PASSES) {
        fprintf(stderr, "Broj prolaza mora biti 2..%d\n", MAX_PASSES);
        return 1;
    }
    if (onlyThreads < 0 || onlyThreads > BENCH_MAX_THREADS) {
        fprintf(stderr, "Broj niti mora biti 1..%d\n", BENCH_MAX_THREADS);
        return 1;
    }
    if (heapCount < 0 || heapCount > AHM_MAX_HEAPS) {
        fprintf(stderr, "Broj heap-ova mora biti 0..%d\n", AHM_MAX_HEAPS);
        return 1;
    }

    BenchConfig configs[MAX_CONFIGS];
    int configCount = 0;

    if (_stricmp(allocArg, "ahm") == 0) {
        configs[configCount++] = { ALLOCATOR_AHM, heapCount, mode };
    } else if (_stricmp(allocArg, "crt") == 0) {
        configs[configCount++] = { ALLOCATOR_CRT, 0, AHM_RR };
    } else if (_stricmp(allocArg, "all") == 0) {
        configs[configCount++] = { ALLOCATOR_CRT, 0, AHM_RR };
        configs[configCount++] = { ALLOCATOR_AHM, 0, AHM_RR };
        configs[configCount++] = { ALLOCATOR_AHM, 0, AHM_RR_TRY };
        configs[configCount++] = { ALLOCATOR_AHM, 1, AHM_RR };
    } else {
        fprintf(stderr, "Nepoznat alokator: %s\n", allocArg);
        PrintUsage();
        return 1;
    }

#ifdef _DEBUG
    printf("UPOZORENJE: Debug verzija. CRT koristi debug heap, a AHM zove HeapValidate,\n"
           "pa vremena nisu uporediva. Za merenje koristiti Release.\n");
#endif

    if (pause) {
        WaitForEnter("napravi UMDH snimak PRE testa (scripts\\umdh_snimak.bat TestApp.exe pre)");
    }

    CsvWriter csv;
    if (!Csv_Open(&csv, csvPath)) {
        return 1;
    }

    printf("Test: ukupno 4 GiB, blokovi %d B - %d B, prozor %d slotova, %d prolaza (prvi se odbacuje)\n",
           BENCH_MIN_BLOCK, BENCH_MAX_BLOCK, BENCH_WINDOW_SLOTS, passes);

    int ok = 1;
    for (int c = 0; c < configCount; c++) {
        if (!RunConfig(&configs[c], passes, onlyThreads, &csv)) {
            ok = 0;
        }
    }

    Csv_Close(&csv);
    printf("\nRezultati upisani u %s\n", csvPath);
    printf(ok ? "Svi prolazi uspesni.\n" : "Bilo je gresaka (vidi iznad).\n");

    if (pause) {
        WaitForEnter("napravi UMDH snimak POSLE testa (scripts\\umdh_snimak.bat TestApp.exe posle)");
    }
    return ok ? 0 : 1;
}
