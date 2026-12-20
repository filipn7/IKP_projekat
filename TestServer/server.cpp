#include "server.h"
#include "ahm.h"
#include "random.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Alocira bafer izabranim alokatorom (AHM ili CRT).
static char* ServerAlloc(const Server* srv, int size)
{
    if (srv->useAhm) {
        return (char*)Malloc(size);
    }
    return (char*)malloc((size_t)size);
}

// Oslobađa bafer izabranim alokatorom.
static void ServerFree(const Server* srv, void* p)
{
    if (srv->useAhm) {
        Free(p);
    } else {
        free(p);
    }
}

// Opslužuje jednu konekciju dok je klijent ne zatvori ili dok ne dođe do greške.
//   srv - server
//   s   - soket konekcije
//   rng - generator za veličinu odgovora
static void ServeConnection(Server* srv, SOCKET s, Random* rng)
{
    for (;;) {
        // 1. Prijem zahteva u bafer iz Malloc.
        uint32_t len = 0;
        int r = recvMessageLength(s, &len);
        if (r != 1) {
            if (r == -1 && WaitForSingleObject(srv->hShutdown, 0) != WAIT_OBJECT_0) {
                InterlockedIncrement(&srv->badRequests);  // greška ili dužina van opsega
            }
            return;
        }

        char* request = ServerAlloc(srv, (int)len);
        if (request == NULL) {
            fprintf(stderr, "Worker: alokacija zahteva od %u B nije uspela\n", len);
            return;
        }
        if (recvAll(s, request, (int)len) != 1) {
            ServerFree(srv, request);
            return;
        }

        // 2. Odgovor nasumične veličine u drugom baferu iz Malloc (zaglavlje + sadržaj).
        int respLen = (int)Random_Range(rng, SERVER_MIN_RESPONSE, SERVER_MAX_RESPONSE);
        char* response = ServerAlloc(srv, MSG_HEADER_SIZE + respLen);
        if (response == NULL) {
            fprintf(stderr, "Worker: alokacija odgovora od %d B nije uspela\n", respLen);
            ServerFree(srv, request);
            return;
        }
        writeMessageHeader(response, (uint32_t)respLen);
        memset(response + MSG_HEADER_SIZE, (unsigned char)request[0], (size_t)respLen);

        // 3. Slanje odgovora.
        int sent = sendAll(s, response, MSG_HEADER_SIZE + respLen);

        // 4. Oslobađanje oba bafera.
        ServerFree(srv, request);
        ServerFree(srv, response);

        if (sent != 1) {
            return;
        }
        InterlockedIncrement(&srv->requestsServed);
    }
}

// Listener nit: accept, pa stavlja soket u red konekcija.
// Izlazi kada se listen soket zatvori (gašenje).
//   param - pokazivač na Server
static DWORD WINAPI ListenerThread(LPVOID param)
{
    Server* srv = (Server*)param;

    for (;;) {
        SOCKET s = accept(srv->listenSocket, NULL, NULL);
        if (s == INVALID_SOCKET) {
            if (WaitForSingleObject(srv->hShutdown, 0) == WAIT_OBJECT_0) {
                break;  // listen soket je zatvoren pri gašenju
            }
            int err = WSAGetLastError();
            if (err == WSAENOTSOCK || err == WSAEINVAL) {
                fprintf(stderr, "Listener: listen soket nije ispravan (%d)\n", err);
                break;
            }
            // Prolazna greška (npr. klijent je prekinuo pre accept, ili trenutno nema
            // slobodnih soketa): kratka pauza da se nit ne vrti u praznoj petlji.
            Sleep(10);
            continue;
        }

        if (!ConnectionQueue_Push(&srv->queue, s)) {
            // Gašenje: soket koji je prihvaćen, a nije stavljen u red, zatvara listener.
            closesocket(s);
            break;
        }
    }
    return 0;
}

// Worker nit: uzima konekciju iz reda i opslužuje je do zatvaranja.
// Izlazi kada se signalizira hShutdown.
//   param - pokazivač na WorkerArg
static DWORD WINAPI WorkerThread(LPVOID param)
{
    WorkerArg* arg = (WorkerArg*)param;
    Server* srv = arg->server;

    Random rng;
    Random_Init(&rng, (uint32_t)arg->index);

    SOCKET s;
    while (ConnectionQueue_Pop(&srv->queue, &s)) {
        if (ConnectionList_Add(&srv->connections, s)) {
            ServeConnection(srv, s, &rng);
            ConnectionList_Remove(&srv->connections, s);
            InterlockedIncrement(&srv->connectionsServed);
        }
        closesocket(s);  // samo worker zatvara svoj soket
    }
    return 0;
}

// Pravi listen soket na zadatom portu (sve adrese).
// Vraća soket ili INVALID_SOCKET.
static SOCKET CreateListenSocket(unsigned short port)
{
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        fprintf(stderr, "socket nije uspeo (%d)\n", WSAGetLastError());
        return INVALID_SOCKET;
    }

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(s, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        fprintf(stderr, "bind na port %u nije uspeo (%d)\n", port, WSAGetLastError());
        closesocket(s);
        return INVALID_SOCKET;
    }
    if (listen(s, SOMAXCONN) == SOCKET_ERROR) {
        fprintf(stderr, "listen nije uspeo (%d)\n", WSAGetLastError());
        closesocket(s);
        return INVALID_SOCKET;
    }
    return s;
}

int Server_Start(Server* srv, unsigned short port, int workers, int useAhm)
{
    memset(srv, 0, sizeof(*srv));
    srv->listenSocket = INVALID_SOCKET;
    srv->useAhm = useAhm;

    if (workers < 1 || workers > SERVER_MAX_WORKERS) {
        fprintf(stderr, "Broj workera mora biti 1..%d\n", SERVER_MAX_WORKERS);
        return 0;
    }

    srv->hShutdown = CreateEventA(NULL, TRUE, FALSE, NULL);  // manual-reset
    if (srv->hShutdown == NULL) {
        fprintf(stderr, "CreateEvent nije uspeo (%lu)\n", GetLastError());
        return 0;
    }
    if (!ConnectionQueue_Init(&srv->queue, SERVER_QUEUE_CAPACITY, srv->hShutdown)) {
        fprintf(stderr, "Pravljenje reda konekcija nije uspelo\n");
        CloseHandle(srv->hShutdown);
        return 0;
    }
    ConnectionList_Init(&srv->connections, srv->hShutdown);

    srv->listenSocket = CreateListenSocket(port);
    if (srv->listenSocket == INVALID_SOCKET) {
        ConnectionList_Destroy(&srv->connections);
        ConnectionQueue_Destroy(&srv->queue);
        CloseHandle(srv->hShutdown);
        return 0;
    }

    srv->listenerThread = CreateThread(NULL, 0, ListenerThread, srv, 0, NULL);
    if (srv->listenerThread == NULL) {
        fprintf(stderr, "CreateThread (listener) nije uspeo (%lu)\n", GetLastError());
        Server_Stop(srv);
        return 0;
    }

    for (int i = 0; i < workers; i++) {
        srv->workerArgs[i].server = srv;
        srv->workerArgs[i].index = i;
        srv->workerThreads[i] = CreateThread(NULL, 0, WorkerThread, &srv->workerArgs[i], 0, NULL);
        if (srv->workerThreads[i] == NULL) {
            fprintf(stderr, "CreateThread (worker %d) nije uspeo (%lu)\n", i, GetLastError());
            Server_Stop(srv);
            return 0;
        }
        srv->workerCount++;
    }
    return 1;
}

void Server_Stop(Server* srv)
{
    // 1. Signal gašenja: niti koje čekaju na semaforu se bude i izlaze.
    SetEvent(srv->hShutdown);

    // 2. Zatvaranje listen soketa: blokiran accept vraća grešku, listener izlazi.
    if (srv->listenSocket != INVALID_SOCKET) {
        closesocket(srv->listenSocket);
        srv->listenSocket = INVALID_SOCKET;
    }

    // 3. shutdown(SD_BOTH) i CancelIoEx za aktivne konekcije: recv u workerima vraća 0
    //    ili grešku, i kada klijent drži konekciju a ništa ne šalje.
    ConnectionList_ShutdownAll(&srv->connections);

    // 4. Čekanje svih niti i zatvaranje njihovih handle-ova.
    HANDLE all[SERVER_MAX_WORKERS + 1];
    int count = 0;
    if (srv->listenerThread != NULL) {
        all[count++] = srv->listenerThread;
    }
    for (int i = 0; i < srv->workerCount; i++) {
        all[count++] = srv->workerThreads[i];
    }
    if (count > 0) {
        WaitForMultipleObjects((DWORD)count, all, TRUE, INFINITE);
    }
    for (int i = 0; i < count; i++) {
        CloseHandle(all[i]);
    }
    srv->listenerThread = NULL;
    srv->workerCount = 0;

    // 5. Soketi koji su ostali u redu, a nijedan worker ih nije uzeo.
    SOCKET s;
    int leftInQueue = 0;
    while (ConnectionQueue_TryPop(&srv->queue, &s)) {
        closesocket(s);
        leftInQueue++;
    }

    printf("Server: opsluzeno konekcija %ld, zahteva %ld, neispravnih zahteva %ld, "
           "zatvoreno iz reda %d\n",
           srv->connectionsServed, srv->requestsServed, srv->badRequests, leftInQueue);

    // 6. Kritične sekcije, semafori i event gašenja.
    ConnectionList_Destroy(&srv->connections);
    ConnectionQueue_Destroy(&srv->queue);
    CloseHandle(srv->hShutdown);
    srv->hShutdown = NULL;
}
