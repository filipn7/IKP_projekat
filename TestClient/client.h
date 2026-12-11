#pragma once

// TestClient: M klijentskih niti, svaka otvara jednu konekciju i šalje K zahteva
// nasumične veličine 16 B - 64 KB. Vreme odgovora se meri QPC-om od početka
// sendAll zahteva do kraja recvAll odgovora.

#include "socket_utils.h"   // <winsock2.h> mora pre <windows.h>

#include <windows.h>
#include <stdint.h>

#define CLIENT_MAX_THREADS  64   // granica WaitForMultipleObjects
#define CLIENT_MIN_REQUEST  16
#define CLIENT_MAX_REQUEST  (64 * 1024)

// Rezultat celog testa.
typedef struct ClientRunResult {
    double* latenciesMs;   // vremena odgovora svih uspešnih zahteva (alocira Client_Run)
    int     latencyCount;  // broj uspešnih zahteva
    int     failedThreads; // broj niti koje nisu završile svih K zahteva
    double  totalMs;       // od starta svih niti do završetka poslednje
} ClientRunResult;

// Pokreće M klijentskih niti i čeka da sve završe.
// WSAStartup mora biti pozvan pre ovoga.
//   host     - IPv4 adresa servera (npr. "127.0.0.1")
//   port     - TCP port servera
//   threads  - broj klijentskih niti M (1..CLIENT_MAX_THREADS)
//   messages - broj poruka K po niti (> 0)
//   out      - rezultat; out->latenciesMs oslobađa pozivalac sa Client_FreeResult
// Vraća 1 ako je test izvršen (i ako su neke niti imale grešku), 0 ako test nije
// mogao da počne (neispravni parametri, alokacija, pravljenje niti).
int Client_Run(const char* host, unsigned short port, int threads, int messages,
               ClientRunResult* out);

// Oslobađa memoriju rezultata.
void Client_FreeResult(ClientRunResult* r);
