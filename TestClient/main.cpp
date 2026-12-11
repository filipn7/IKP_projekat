// TestClient: M klijentskih niti šalje po K zahteva serveru i meri vreme odgovora.
// Ispisuje prosek, min, max i p95 i dopisuje rezultat u CSV.
//
// Upotreba:
//   TestClient.exe [-t mali|veliki] [-c M] [-k K] [-s server] [-p port] [-l oznaka] [-o fajl.csv]
//
//   -t  gotov test: mali (M = 2, K = 50, podrazumevano) ili veliki (M = 10, K = 1000)
//   -c  broj klijentskih niti M (menja vrednost iz -t; M <= W servera)
//   -k  broj poruka K po niti (menja vrednost iz -t)
//   -s  adresa servera (podrazumevano 127.0.0.1)
//   -p  port servera (podrazumevano 5033)
//   -l  oznaka u CSV-u, npr. ahm ili crt (podrazumevano "-")
//   -o  CSV fajl (podrazumevano testclient_rezultati.csv; dopisuje se)

#include "client.h"   // uključuje <winsock2.h> pre <windows.h>
#include "latency_stats.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_PORT      5033
#define RECOMMENDED_MAX_M 16   // W servera je podrazumevano 16

// Ispisuje uputstvo za upotrebu.
static void PrintUsage(void)
{
    printf("Upotreba: TestClient.exe [-t mali|veliki] [-c M] [-k K] [-s server] [-p port] [-l oznaka] [-o fajl.csv]\n"
           "  -t  mali (M=2, K=50, podrazumevano) ili veliki (M=10, K=1000)\n"
           "  -c  broj klijentskih niti M, 1..%d\n"
           "  -k  broj poruka po niti K\n"
           "  -s  adresa servera (podrazumevano 127.0.0.1)\n"
           "  -p  port servera (podrazumevano %d)\n"
           "  -l  oznaka u CSV-u, npr. ahm ili crt\n"
           "  -o  CSV fajl (podrazumevano testclient_rezultati.csv)\n",
           CLIENT_MAX_THREADS, DEFAULT_PORT);
}

// Dopisuje jedan red rezultata u CSV (sa zaglavljem ako je fajl nov).
// Vraća 1 ako je upisano, 0 ako fajl ne može da se otvori.
static int AppendCsv(const char* path, const char* label, int threads, int messages,
                     const ClientRunResult* r, const LatencyStats* st)
{
    FILE* f = NULL;
    if (fopen_s(&f, path, "a") != 0 || f == NULL) {
        fprintf(stderr, "Ne mogu da otvorim %s\n", path);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    if (ftell(f) == 0) {
        fprintf(f, "oznaka,klijenata,poruka_po_klijentu,uspesnih_zahteva,neuspelih_niti,"
                   "ukupno_ms,avg_ms,min_ms,max_ms,p95_ms\n");
    }
    fprintf(f, "%s,%d,%d,%d,%d,%.3f,%.4f,%.4f,%.4f,%.4f\n",
            label, threads, messages, r->latencyCount, r->failedThreads,
            r->totalMs, st->avgMs, st->minMs, st->maxMs, st->p95Ms);
    fclose(f);
    return 1;
}

int main(int argc, char** argv)
{
    const char* host = "127.0.0.1";
    const char* label = "-";
    const char* csvPath = "testclient_rezultati.csv";
    int port = DEFAULT_PORT;
    int threads = 2;
    int messages = 50;

    for (int i = 1; i < argc; i++) {
        const char* a = argv[i];
        const char* v = (i + 1 < argc) ? argv[i + 1] : NULL;

        if (_stricmp(a, "-h") == 0 || _stricmp(a, "--help") == 0 || _stricmp(a, "/?") == 0) {
            PrintUsage();
            return 0;
        }
        if (v == NULL) {
            fprintf(stderr, "Nedostaje vrednost za %s\n", a);
            PrintUsage();
            return 1;
        }

        if (_stricmp(a, "-t") == 0) {
            if (_stricmp(v, "mali") == 0) {
                threads = 2;
                messages = 50;
            } else if (_stricmp(v, "veliki") == 0) {
                threads = 10;
                messages = 1000;
            } else {
                fprintf(stderr, "Nepoznat test: %s\n", v);
                return 1;
            }
        } else if (_stricmp(a, "-c") == 0) {
            threads = atoi(v);
        } else if (_stricmp(a, "-k") == 0) {
            messages = atoi(v);
        } else if (_stricmp(a, "-s") == 0) {
            host = v;
        } else if (_stricmp(a, "-p") == 0) {
            port = atoi(v);
        } else if (_stricmp(a, "-l") == 0) {
            label = v;
        } else if (_stricmp(a, "-o") == 0) {
            csvPath = v;
        } else {
            fprintf(stderr, "Nepoznata opcija: %s\n", a);
            PrintUsage();
            return 1;
        }
        i++;  // preskače vrednost opcije
    }

    if (threads < 1 || threads > CLIENT_MAX_THREADS || messages < 1 || port < 1 || port > 65535) {
        fprintf(stderr, "Neispravni parametri\n");
        PrintUsage();
        return 1;
    }
    if (threads > RECOMMENDED_MAX_M) {
        printf("UPOZORENJE: M = %d > %d. Server mora imati W >= M workera, inace\n"
               "visak konekcija ceka u redu dok se neka ne zatvori.\n",
               threads, RECOMMENDED_MAX_M);
    }

    WSADATA wsa;
    int wsaErr = WSAStartup(MAKEWORD(2, 2), &wsa);
    if (wsaErr != 0) {
        fprintf(stderr, "WSAStartup nije uspeo (%d)\n", wsaErr);
        return 1;
    }

    printf("TestClient: server %s:%d, M = %d klijenata, K = %d poruka, ukupno %d zahteva\n",
           host, port, threads, messages, threads * messages);

    ClientRunResult result;
    int started = Client_Run(host, (unsigned short)port, threads, messages, &result);

    LatencyStats st;
    LatencyStats_Compute(result.latenciesMs, result.latencyCount, &st);

    printf("Uspesnih zahteva: %d od %d, niti sa greskom: %d\n",
           result.latencyCount, threads * messages, result.failedThreads);
    printf("Ukupno vreme: %.1f ms\n", result.totalMs);
    printf("Vreme odgovora: avg %.3f ms, min %.3f ms, max %.3f ms, p95 %.3f ms\n",
           st.avgMs, st.minMs, st.maxMs, st.p95Ms);

    if (result.latencyCount > 0) {
        AppendCsv(csvPath, label, threads, messages, &result, &st);
        printf("Rezultat dopisan u %s\n", csvPath);
    }

    int ok = started && result.failedThreads == 0;
    Client_FreeResult(&result);
    WSACleanup();
    return ok ? 0 : 1;
}
