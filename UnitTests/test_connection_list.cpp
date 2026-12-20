#include "connection_list.h"   // <winsock2.h> mora pre <windows.h>
#include "test_common.h"
#include "test_framework.h"

// Dodavanje, uklanjanje i brojanje soketa (vrednosti nisu pravi soketi,
// ShutdownAll se ovde ne poziva).
static void Test_ConnListAddRemove(void)
{
    HANDLE hShutdown = CreateEventA(NULL, TRUE, FALSE, NULL);
    ConnectionList cl;
    ConnectionList_Init(&cl, hShutdown);
    CHECK(ConnectionList_Count(&cl) == 0);

    CHECK(ConnectionList_Add(&cl, (SOCKET)10) == 1);
    CHECK(ConnectionList_Add(&cl, (SOCKET)20) == 1);
    CHECK(ConnectionList_Add(&cl, (SOCKET)30) == 1);
    CHECK(ConnectionList_Count(&cl) == 3);

    ConnectionList_Remove(&cl, (SOCKET)20);
    CHECK(ConnectionList_Count(&cl) == 2);
    CHECK(!LinkedList_Contains(&cl.list, 20));
    CHECK(LinkedList_Contains(&cl.list, 10) && LinkedList_Contains(&cl.list, 30));

    ConnectionList_Remove(&cl, (SOCKET)99);  // nepostojeći: ništa se ne menja
    CHECK(ConnectionList_Count(&cl) == 2);

    ConnectionList_Remove(&cl, (SOCKET)10);
    ConnectionList_Remove(&cl, (SOCKET)30);
    CHECK(ConnectionList_Count(&cl) == 0);

    // Destroy oslobađa i čvorove koji su ostali u listi.
    CHECK(ConnectionList_Add(&cl, (SOCKET)40) == 1);
    ConnectionList_Destroy(&cl);
    CloseHandle(hShutdown);
}

// Posle signala gašenja Add odbija soket (worker ga tada sam zatvara),
// pa nijedan soket ne može da uđe u listu posle ShutdownAll.
static void Test_ConnListAddAfterShutdown(void)
{
    HANDLE hShutdown = CreateEventA(NULL, TRUE, FALSE, NULL);
    ConnectionList cl;
    ConnectionList_Init(&cl, hShutdown);

    CHECK(ConnectionList_Add(&cl, (SOCKET)1) == 1);
    SetEvent(hShutdown);
    CHECK(ConnectionList_Add(&cl, (SOCKET)2) == 0);
    CHECK(ConnectionList_Count(&cl) == 1);
    CHECK(!LinkedList_Contains(&cl.list, 2));

    ConnectionList_Remove(&cl, (SOCKET)1);  // skidanje radi i posle gašenja
    CHECK(ConnectionList_Count(&cl) == 0);

    ConnectionList_Destroy(&cl);
    CloseHandle(hShutdown);
}

// ---------------------------------------------------------------------------
// ShutdownAll budi niti blokirane u recv (kao workere pri gašenju servera).

#define SA_CONNECTIONS 3

typedef struct BlockedRecvArg {
    SOCKET s;
    int    result;  // rezultat recvAll: 0 ili -1 posle shutdown-a
} BlockedRecvArg;

// Nit čeka podatke koji nikad ne stižu; izlazi tek kada se soket ugasi.
static DWORD WINAPI BlockedRecvThread(LPVOID param)
{
    BlockedRecvArg* a = (BlockedRecvArg*)param;
    char buf[16];
    a->result = recvAll(a->s, buf, sizeof(buf));
    return 0;
}

static void Test_ConnListShutdownAll(void)
{
    HANDLE hShutdown = CreateEventA(NULL, TRUE, FALSE, NULL);
    ConnectionList cl;
    ConnectionList_Init(&cl, hShutdown);

    SOCKET clientSide[SA_CONNECTIONS];
    BlockedRecvArg args[SA_CONNECTIONS];
    HANDLE threads[SA_CONNECTIONS];
    int made = 0;

    for (int i = 0; i < SA_CONNECTIONS; i++) {
        SOCKET serverSide;
        if (!MakeSocketPair(&clientSide[i], &serverSide)) {
            CHECK(0);
            break;
        }
        CHECK(ConnectionList_Add(&cl, serverSide) == 1);
        args[i].s = serverSide;
        args[i].result = 1;
        threads[i] = CreateThread(NULL, 0, BlockedRecvThread, &args[i], 0, NULL);
        CHECK(threads[i] != NULL);
        made++;
    }
    CHECK(ConnectionList_Count(&cl) == made);

    // Niti su blokirane u recv dok se ne pozove ShutdownAll.
    Sleep(100);
    if (made > 0) {
        CHECK(WaitForMultipleObjects((DWORD)made, threads, TRUE, 0) == WAIT_TIMEOUT);
    }

    SetEvent(hShutdown);
    ConnectionList_ShutdownAll(&cl);

    if (made > 0) {
        CHECK(WaitForMultipleObjects((DWORD)made, threads, TRUE, 5000) == WAIT_OBJECT_0);
    }

    for (int i = 0; i < made; i++) {
        CHECK(args[i].result == 0 || args[i].result == -1);

        // Druga strana vidi da je konekcija zatvorena.
        char c;
        CHECK(recv(clientSide[i], &c, 1, 0) <= 0);

        // ShutdownAll ne zatvara i ne skida sokete: to radi worker.
        CHECK(LinkedList_Contains(&cl.list, (uintptr_t)args[i].s));
        ConnectionList_Remove(&cl, args[i].s);
        closesocket(args[i].s);
        closesocket(clientSide[i]);
        CloseHandle(threads[i]);
    }
    CHECK(ConnectionList_Count(&cl) == 0);

    ConnectionList_Destroy(&cl);
    CloseHandle(hShutdown);
}

// ---------------------------------------------------------------------------
// Više niti istovremeno dodaje i skida svoje sokete (kao workeri).

#define CC_THREADS    8
#define CC_ITERATIONS 20000

typedef struct ConcurrentArg {
    ConnectionList* cl;
    int             index;
    int             failedAdds;
} ConcurrentArg;

static DWORD WINAPI AddRemoveThread(LPVOID param)
{
    ConcurrentArg* a = (ConcurrentArg*)param;
    for (int i = 0; i < CC_ITERATIONS; i++) {
        SOCKET s = (SOCKET)(1000 + a->index * CC_ITERATIONS + i);
        if (!ConnectionList_Add(a->cl, s)) {
            a->failedAdds++;
            continue;
        }
        ConnectionList_Remove(a->cl, s);
    }
    return 0;
}

static void Test_ConnListConcurrent(void)
{
    HANDLE hShutdown = CreateEventA(NULL, TRUE, FALSE, NULL);
    ConnectionList cl;
    ConnectionList_Init(&cl, hShutdown);

    ConcurrentArg args[CC_THREADS];
    HANDLE threads[CC_THREADS];
    for (int i = 0; i < CC_THREADS; i++) {
        args[i].cl = &cl;
        args[i].index = i;
        args[i].failedAdds = 0;
        threads[i] = CreateThread(NULL, 0, AddRemoveThread, &args[i], 0, NULL);
        CHECK(threads[i] != NULL);
    }
    CHECK(WaitForMultipleObjects(CC_THREADS, threads, TRUE, INFINITE) == WAIT_OBJECT_0);

    for (int i = 0; i < CC_THREADS; i++) {
        CHECK(args[i].failedAdds == 0);
        CloseHandle(threads[i]);
    }
    CHECK(ConnectionList_Count(&cl) == 0);

    ConnectionList_Destroy(&cl);
    CloseHandle(hShutdown);
}

void RunConnectionListTests(void)
{
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("WSAStartup nije uspeo, testovi liste konekcija se preskacu\n");
        CHECK(0);
        return;
    }

    printf("\n--- Lista konekcija ---\n");
    Test_Run("ConnectionList: dodavanje i uklanjanje", Test_ConnListAddRemove);
    Test_Run("ConnectionList: Add posle gasenja se odbija", Test_ConnListAddAfterShutdown);
    Test_Run("ConnectionList: ShutdownAll budi niti u recv", Test_ConnListShutdownAll);
    Test_Run("ConnectionList: vise niti istovremeno", Test_ConnListConcurrent);

    WSACleanup();
}
