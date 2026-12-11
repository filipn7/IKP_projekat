#pragma once

// Red konekcija: kružni bafer SOCKET-a zaštićen kritičnom sekcijom (queueCs)
// i sa dva semafora (producer / consumer).
//   semFree  - broj slobodnih mesta (početno = kapacitet); na njemu čeka listener
//   semItems - broj soketa u redu (početno = 0); na njemu čeka worker
// Obe strane čekaju i na hShutdown; kada je on signaliziran, nit izlazi i ne dira red.

#include "socket_utils.h"   // <winsock2.h> mora pre <windows.h>
#include "circular_buffer.h"

#include <windows.h>

typedef struct ConnectionQueue {
    CircularBuffer   buffer;
    CRITICAL_SECTION queueCs;
    HANDLE           semFree;
    HANDLE           semItems;
    HANDLE           hShutdown;  // ne pripada redu, samo se čeka na njemu
} ConnectionQueue;

// Pravi red zadatog kapaciteta.
//   q         - red
//   capacity  - kapacitet (u serveru 64)
//   hShutdown - manual-reset event gašenja
// Vraća 1 ako je uspelo, 0 ako nije (sve što je napravljeno se oslobađa).
int ConnectionQueue_Init(ConnectionQueue* q, int capacity, HANDLE hShutdown);

// Proizvođač: čeka slobodno mesto ili gašenje, pa stavlja soket u red.
//   s - soket
// Vraća 1 ako je soket u redu, 0 ako je signalizirano gašenje (soket nije u redu,
// pozivalac ga sam zatvara).
int ConnectionQueue_Push(ConnectionQueue* q, SOCKET s);

// Potrošač: čeka soket u redu ili gašenje, pa uzima soket.
//   out - uzeti soket
// Vraća 1 ako je soket uzet, 0 ako je signalizirano gašenje.
int ConnectionQueue_Pop(ConnectionQueue* q, SOCKET* out);

// Uzima soket bez čekanja i bez semafora. Koristi se samo pri gašenju, kada su sve
// niti završene, da se zatvore soketi koje nijedan worker nije uzeo.
//   out - uzeti soket
// Vraća 1 ako je soket uzet, 0 ako je red prazan.
int ConnectionQueue_TryPop(ConnectionQueue* q, SOCKET* out);

// Oslobađa bafer, kritičnu sekciju i semafore (ne zatvara hShutdown).
void ConnectionQueue_Destroy(ConnectionQueue* q);
