#include "client.h"
#include "random.h"
#include "timer.h"

#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Stanje jedne klijentske niti.
typedef struct ClientCtx {
    int         index;       // indeks niti, ujedno seed generatora
    sockaddr_in server;
    int         messages;    // K
    HANDLE      hStart;      // manual-reset event: sve niti kreću zajedno
    HANDLE      hReady;      // semafor: nit je povezana i spremna
    double*     latenciesMs; // niz od K mesta (deo zajedničkog niza)
    int         completed;   // broj uspešnih zahteva
    int         failed;      // 1 ako nit nije završila svih K zahteva
} ClientCtx;

// Klijentska nit: jedna konekcija, K zahteva, meri vreme svakog odgovora.
//   param - pokazivač na ClientCtx
static DWORD WINAPI ClientThread(LPVOID param)
{
    ClientCtx* c = (ClientCtx*)param;

    char* request = (char*)malloc(MSG_HEADER_SIZE + CLIENT_MAX_REQUEST);
    char* response = (char*)malloc(MSG_MAX_LEN);
    SOCKET s = INVALID_SOCKET;

    if (request != NULL && response != NULL) {
        s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s == INVALID_SOCKET) {
            fprintf(stderr, "Klijent %d: socket nije uspeo (%d)\n", c->index, WSAGetLastError());
        } else if (connect(s, (const sockaddr*)&c->server, sizeof(c->server)) == SOCKET_ERROR) {
            fprintf(stderr, "Klijent %d: connect nije uspeo (%d)\n", c->index, WSAGetLastError());
            closesocket(s);
            s = INVALID_SOCKET;
        }
    } else {
        fprintf(stderr, "Klijent %d: alokacija bafera nije uspela\n", c->index);
    }

    // Javlja da je spreman (i kad nije uspeo, da glavna nit ne čeka zauvek).
    ReleaseSemaphore(c->hReady, 1, NULL);
    WaitForSingleObject(c->hStart, INFINITE);

    if (s != INVALID_SOCKET) {
        Random rng;
        Random_Init(&rng, (uint32_t)(1000 + c->index));
        memset(request + MSG_HEADER_SIZE, 'A' + (c->index % 26), CLIENT_MAX_REQUEST);

        for (int i = 0; i < c->messages; i++) {
            int size = (int)Random_Range(&rng, CLIENT_MIN_REQUEST, CLIENT_MAX_REQUEST);
            writeMessageHeader(request, (uint32_t)size);

            int64_t t0 = Timer_Now();
            if (sendAll(s, request, MSG_HEADER_SIZE + size) != 1) {
                fprintf(stderr, "Klijent %d: slanje nije uspelo (%d)\n", c->index, WSAGetLastError());
                break;
            }
            uint32_t respLen = 0;
            if (recvMessageLength(s, &respLen) != 1 ||
                recvAll(s, response, (int)respLen) != 1) {
                fprintf(stderr, "Klijent %d: prijem odgovora nije uspeo\n", c->index);
                break;
            }
            int64_t t1 = Timer_Now();

            c->latenciesMs[c->completed++] = Timer_TicksToMs(t1 - t0);
        }
        closesocket(s);
    }

    c->failed = (c->completed != c->messages);
    free(request);
    free(response);
    return 0;
}

// Pretvara ime ili IPv4 adresu servera u sockaddr_in.
// Vraća 1 ako je uspelo, 0 ako nije.
static int ResolveServer(const char* host, unsigned short port, sockaddr_in* out)
{
    addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    addrinfo* result = NULL;
    if (getaddrinfo(host, NULL, &hints, &result) != 0 || result == NULL) {
        return 0;
    }
    memcpy(out, result->ai_addr, sizeof(*out));
    out->sin_port = htons(port);
    freeaddrinfo(result);
    return 1;
}

int Client_Run(const char* host, unsigned short port, int threads, int messages,
               ClientRunResult* out)
{
    memset(out, 0, sizeof(*out));
    if (threads < 1 || threads > CLIENT_MAX_THREADS || messages < 1) {
        fprintf(stderr, "Client_Run: neispravan broj niti ili poruka\n");
        return 0;
    }

    sockaddr_in server;
    if (!ResolveServer(host, port, &server)) {
        fprintf(stderr, "Client_Run: ne mogu da nadjem adresu %s\n", host);
        return 0;
    }

    double* all = (double*)malloc((size_t)threads * (size_t)messages * sizeof(double));
    ClientCtx* ctx = (ClientCtx*)malloc((size_t)threads * sizeof(ClientCtx));
    HANDLE hStart = CreateEventA(NULL, TRUE, FALSE, NULL);
    HANDLE hReady = CreateSemaphoreA(NULL, 0, threads, NULL);
    if (all == NULL || ctx == NULL || hStart == NULL || hReady == NULL) {
        fprintf(stderr, "Client_Run: priprema nije uspela\n");
        free(all);
        free(ctx);
        if (hStart) CloseHandle(hStart);
        if (hReady) CloseHandle(hReady);
        return 0;
    }

    HANDLE handles[CLIENT_MAX_THREADS];
    int created = 0;
    for (int i = 0; i < threads; i++) {
        memset(&ctx[i], 0, sizeof(ctx[i]));
        ctx[i].index = i;
        ctx[i].server = server;
        ctx[i].messages = messages;
        ctx[i].hStart = hStart;
        ctx[i].hReady = hReady;
        ctx[i].latenciesMs = all + (size_t)i * (size_t)messages;

        handles[i] = CreateThread(NULL, 0, ClientThread, &ctx[i], 0, NULL);
        if (handles[i] == NULL) {
            fprintf(stderr, "Client_Run: CreateThread nije uspeo (%lu)\n", GetLastError());
            break;
        }
        created++;
    }

    // Čeka da se sve niti povežu, pa ih pušta istovremeno.
    for (int i = 0; i < created; i++) {
        WaitForSingleObject(hReady, INFINITE);
    }
    int64_t t0 = Timer_Now();
    SetEvent(hStart);
    if (created > 0) {
        WaitForMultipleObjects((DWORD)created, handles, TRUE, INFINITE);
    }
    int64_t t1 = Timer_Now();

    for (int i = 0; i < created; i++) {
        CloseHandle(handles[i]);
    }
    CloseHandle(hStart);
    CloseHandle(hReady);

    // Sabija uspešna merenja svih niti na početak niza.
    int total = 0;
    for (int i = 0; i < created; i++) {
        memmove(all + total, ctx[i].latenciesMs, (size_t)ctx[i].completed * sizeof(double));
        total += ctx[i].completed;
        if (ctx[i].failed) {
            out->failedThreads++;
        }
    }
    out->failedThreads += threads - created;
    free(ctx);

    out->latenciesMs = all;
    out->latencyCount = total;
    out->totalMs = Timer_TicksToMs(t1 - t0);
    return created == threads;
}

void Client_FreeResult(ClientRunResult* r)
{
    free(r->latenciesMs);
    r->latenciesMs = NULL;
    r->latencyCount = 0;
}
