#include "connection_queue.h"   // <winsock2.h> mora pre <windows.h>
#include "test_common.h"
#include "test_framework.h"

// FIFO redosled i TryPop.
static void Test_QueueFifo(void)
{
    HANDLE hShutdown = CreateEventA(NULL, TRUE, FALSE, NULL);
    ConnectionQueue q;
    CHECK(ConnectionQueue_Init(&q, 4, hShutdown) == 1);

    for (SOCKET s = 100; s < 104; s++) {
        CHECK(ConnectionQueue_Push(&q, s) == 1);
    }
    SOCKET s = 0;
    CHECK(ConnectionQueue_Pop(&q, &s) == 1 && s == 100);
    CHECK(ConnectionQueue_Pop(&q, &s) == 1 && s == 101);
    CHECK(ConnectionQueue_TryPop(&q, &s) == 1 && s == 102);
    CHECK(ConnectionQueue_TryPop(&q, &s) == 1 && s == 103);
    CHECK(ConnectionQueue_TryPop(&q, &s) == 0);

    ConnectionQueue_Destroy(&q);
    CloseHandle(hShutdown);
}

// Pun red + gašenje: Push se ne blokira, vraća 0. Gašenje: Pop vraća 0 i ne dira red.
static void Test_QueueShutdown(void)
{
    HANDLE hShutdown = CreateEventA(NULL, TRUE, FALSE, NULL);
    ConnectionQueue q;
    CHECK(ConnectionQueue_Init(&q, 2, hShutdown) == 1);

    CHECK(ConnectionQueue_Push(&q, 1) == 1);
    CHECK(ConnectionQueue_Push(&q, 2) == 1);

    SetEvent(hShutdown);
    CHECK(ConnectionQueue_Push(&q, 3) == 0);  // pun i gašenje: ne čeka

    SOCKET s = 0;
    CHECK(ConnectionQueue_Pop(&q, &s) == 0);  // gašenje ima prednost
    CHECK(s == 0);

    // Soketi koji su ostali u redu se vade sa TryPop (pri gašenju servera).
    int left = 0;
    while (ConnectionQueue_TryPop(&q, &s)) left++;
    CHECK(left == 2);

    ConnectionQueue_Destroy(&q);
    CloseHandle(hShutdown);
}

// ---------------------------------------------------------------------------
// Više proizvođača i potrošača kroz mali red.

#define PC_PRODUCERS   3
#define PC_CONSUMERS   3
#define PC_PER_PRODUCER 5000

typedef struct PcShared {
    ConnectionQueue* q;
    volatile LONG    consumed;
    volatile LONG64  sum;
} PcShared;

typedef struct ProducerArg {
    PcShared* shared;
    int       index;
} ProducerArg;

// Proizvođač: stavlja PC_PER_PRODUCER različitih vrednosti.
static DWORD WINAPI ProducerThread(LPVOID param)
{
    ProducerArg* a = (ProducerArg*)param;
    for (int i = 1; i <= PC_PER_PRODUCER; i++) {
        SOCKET v = (SOCKET)(a->index * PC_PER_PRODUCER + i);
        if (!ConnectionQueue_Push(a->shared->q, v)) break;
    }
    return 0;
}

// Potrošač: uzima dok se ne signalizira gašenje.
static DWORD WINAPI ConsumerThread(LPVOID param)
{
    PcShared* sh = (PcShared*)param;
    SOCKET v;
    while (ConnectionQueue_Pop(sh->q, &v)) {
        InterlockedAdd64(&sh->sum, (LONG64)v);
        InterlockedIncrement(&sh->consumed);
    }
    return 0;
}

static void Test_QueueProducerConsumer(void)
{
    HANDLE hShutdown = CreateEventA(NULL, TRUE, FALSE, NULL);
    ConnectionQueue q;
    CHECK(ConnectionQueue_Init(&q, 4, hShutdown) == 1);

    PcShared shared;
    shared.q = &q;
    shared.consumed = 0;
    shared.sum = 0;

    HANDLE producers[PC_PRODUCERS];
    HANDLE consumers[PC_CONSUMERS];
    ProducerArg args[PC_PRODUCERS];

    for (int i = 0; i < PC_CONSUMERS; i++) {
        consumers[i] = CreateThread(NULL, 0, ConsumerThread, &shared, 0, NULL);
        CHECK(consumers[i] != NULL);
    }
    for (int i = 0; i < PC_PRODUCERS; i++) {
        args[i].shared = &shared;
        args[i].index = i;
        producers[i] = CreateThread(NULL, 0, ProducerThread, &args[i], 0, NULL);
        CHECK(producers[i] != NULL);
    }

    WaitForMultipleObjects(PC_PRODUCERS, producers, TRUE, INFINITE);

    // Čeka da potrošači pokupe sve, pa signalizira gašenje.
    const LONG total = PC_PRODUCERS * PC_PER_PRODUCER;
    for (int i = 0; i < 1000 && shared.consumed < total; i++) {
        Sleep(10);
    }
    SetEvent(hShutdown);
    CHECK(WaitForMultipleObjects(PC_CONSUMERS, consumers, TRUE, 5000) == WAIT_OBJECT_0);

    for (int i = 0; i < PC_PRODUCERS; i++) CloseHandle(producers[i]);
    for (int i = 0; i < PC_CONSUMERS; i++) CloseHandle(consumers[i]);

    // Svaka vrednost 1..total tačno jednom: zbir je total * (total + 1) / 2.
    CHECK(shared.consumed == total);
    CHECK(shared.sum == (LONG64)total * (total + 1) / 2);

    SOCKET s;
    CHECK(ConnectionQueue_TryPop(&q, &s) == 0);  // red je prazan
    ConnectionQueue_Destroy(&q);
    CloseHandle(hShutdown);
}

void RunConnectionQueueTests(void)
{
    printf("\n--- ConnectionQueue (TestServer) ---\n");
    Test_Run("ConnectionQueue: FIFO i TryPop", Test_QueueFifo);
    Test_Run("ConnectionQueue: gasenje ne blokira", Test_QueueShutdown);
    Test_Run("ConnectionQueue: 3 proizvodjaca, 3 potrosaca", Test_QueueProducerConsumer);
}
