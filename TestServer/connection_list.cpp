#include "connection_list.h"

void ConnectionList_Init(ConnectionList* cl, HANDLE hShutdown)
{
    LinkedList_Init(&cl->list);
    InitializeCriticalSection(&cl->listCs);
    cl->hShutdown = hShutdown;
}

int ConnectionList_Add(ConnectionList* cl, SOCKET s)
{
    EnterCriticalSection(&cl->listCs);

    // Provera pod istim lock-om pod kojim glavna nit radi ShutdownAll: soket je ili
    // dodat pre gašenja (pa ga ShutdownAll vidi), ili se ne dodaje uopšte.
    // Bez ovoga worker bi mogao da doda soket posle ShutdownAll i ostane blokiran u recv.
    if (WaitForSingleObject(cl->hShutdown, 0) == WAIT_OBJECT_0) {
        LeaveCriticalSection(&cl->listCs);
        return 0;
    }
    int ok = LinkedList_PushBack(&cl->list, (uintptr_t)s);

    LeaveCriticalSection(&cl->listCs);
    return ok;
}

void ConnectionList_Remove(ConnectionList* cl, SOCKET s)
{
    EnterCriticalSection(&cl->listCs);
    LinkedList_Remove(&cl->list, (uintptr_t)s);
    LeaveCriticalSection(&cl->listCs);
}

// Gasi jedan soket (koristi se u LinkedList_ForEach).
// shutdown(SD_BOTH) šalje FIN klijentu, ali na Windows-u NE budi nit koja je već
// blokirana u recv: ako klijent drži konekciju i ništa ne šalje, worker bi čekao
// zauvek. Zato se posle shutdown-a zove i CancelIoEx, koji prekida blokirani
// recv/send na soketu (vraća grešku). Soket ostaje otvoren: zatvara ga worker.
static void ShutdownSocket(uintptr_t value, void* ctx)
{
    (void)ctx;
    SOCKET s = (SOCKET)value;
    shutdown(s, SD_BOTH);
    CancelIoEx((HANDLE)s, NULL);
}

void ConnectionList_ShutdownAll(ConnectionList* cl)
{
    EnterCriticalSection(&cl->listCs);
    LinkedList_ForEach(&cl->list, ShutdownSocket, NULL);
    LeaveCriticalSection(&cl->listCs);
}

int ConnectionList_Count(ConnectionList* cl)
{
    EnterCriticalSection(&cl->listCs);
    int n = LinkedList_Count(&cl->list);
    LeaveCriticalSection(&cl->listCs);
    return n;
}

void ConnectionList_Destroy(ConnectionList* cl)
{
    LinkedList_Clear(&cl->list);
    DeleteCriticalSection(&cl->listCs);
}
