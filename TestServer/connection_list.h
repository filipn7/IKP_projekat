#pragma once

// Lista aktivnih konekcija, zaštićena kritičnom sekcijom listCs.
// Worker dodaje svoj soket kada počne da ga opslužuje i skida ga kada završi.
// Pri gašenju glavna nit za svaki soket u listi poziva shutdown(SD_BOTH) i CancelIoEx;
// closesocket radi samo worker, pa nema dvostrukog zatvaranja.

#include "socket_utils.h"   // <winsock2.h> mora pre <windows.h>
#include "linked_list.h"

#include <windows.h>

typedef struct ConnectionList {
    LinkedList       list;
    CRITICAL_SECTION listCs;
    HANDLE           hShutdown;  // ne pripada listi, samo se proverava
} ConnectionList;

// Pravi praznu listu.
//   hShutdown - manual-reset event gašenja
void ConnectionList_Init(ConnectionList* cl, HANDLE hShutdown);

// Dodaje soket u listu.
// Vraća 1 ako je dodat, 0 ako je gašenje već počelo (soket nije dodat, worker ga
// zatvara i izlazi) ili alokacija čvora nije uspela.
int ConnectionList_Add(ConnectionList* cl, SOCKET s);

// Skida soket iz liste.
void ConnectionList_Remove(ConnectionList* cl, SOCKET s);

// Za svaki soket u listi poziva shutdown(s, SD_BOTH) i CancelIoEx, pa recv/send
// u workerima vraća 0 ili grešku i kada klijent ništa ne šalje. Ne zatvara sokete.
void ConnectionList_ShutdownAll(ConnectionList* cl);

// Vraća broj soketa u listi.
int ConnectionList_Count(ConnectionList* cl);

// Oslobađa čvorove i kritičnu sekciju.
void ConnectionList_Destroy(ConnectionList* cl);
