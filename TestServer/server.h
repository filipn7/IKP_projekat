#pragma once

// TestServer: listener nit, red konekcija, pool worker niti i lista konekcija.
// Worker opslužuje jednu konekciju ceo njen život: prima zahtev u bafer iz Malloc,
// pravi odgovor nasumične veličine 16 B - 64 KB u drugom baferu iz Malloc,
// šalje ga sa sendAll i oslobađa oba bafera.

#include "socket_utils.h"   // <winsock2.h> mora pre <windows.h>
#include "connection_queue.h"
#include "connection_list.h"

#include <windows.h>

#define SERVER_QUEUE_CAPACITY 64
#define SERVER_MAX_WORKERS    63   // listener + workeri <= 64 (WaitForMultipleObjects)
#define SERVER_MIN_RESPONSE   16
#define SERVER_MAX_RESPONSE   (64 * 1024)

typedef struct Server Server;

// Argument jedne worker niti.
typedef struct WorkerArg {
    Server* server;
    int     index;  // indeks workera, ujedno seed generatora
} WorkerArg;

struct Server {
    SOCKET          listenSocket;
    HANDLE          hShutdown;     // manual-reset event gašenja
    ConnectionQueue queue;
    ConnectionList  connections;
    int             useAhm;        // 1 = AHM Malloc/Free, 0 = CRT malloc/free

    HANDLE          listenerThread;
    HANDLE          workerThreads[SERVER_MAX_WORKERS];
    WorkerArg       workerArgs[SERVER_MAX_WORKERS];
    int             workerCount;

    // Brojači za izveštaj pri gašenju.
    volatile LONG   connectionsServed;
    volatile LONG   requestsServed;
    volatile LONG   badRequests;
};

// Pravi listen soket, red, listu, event gašenja, listener nit i W worker niti.
// WSAStartup (i AHM_Init ako se koristi AHM) mora biti pozvan pre ovoga.
//   srv       - server
//   port      - TCP port
//   workers   - broj worker niti W (1..SERVER_MAX_WORKERS)
//   useAhm    - 1 za AHM, 0 za CRT malloc/free
// Vraća 1 ako je server pokrenut, 0 ako nije (sve napravljeno se oslobađa).
int Server_Start(Server* srv, unsigned short port, int workers, int useAhm);

// Uredno gasi server, redom:
//   1. SetEvent(hShutdown)
//   2. closesocket(listenSocket)
//   3. shutdown(SD_BOTH) i CancelIoEx za svaki soket u listi konekcija
//   4. čeka listener i sve workere, CloseHandle za svaku nit
//   5. zatvara sokete koji su ostali u redu
//   6. oslobađa red i listu, zatvara hShutdown
// WSACleanup i AHM_Shutdown radi pozivalac posle ovoga.
void Server_Stop(Server* srv);
