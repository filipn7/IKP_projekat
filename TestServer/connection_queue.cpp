#include "connection_queue.h"

int ConnectionQueue_Init(ConnectionQueue* q, int capacity, HANDLE hShutdown)
{
    q->semFree = NULL;
    q->semItems = NULL;
    q->hShutdown = hShutdown;

    if (!CircularBuffer_Init(&q->buffer, capacity)) {
        return 0;
    }
    q->semFree = CreateSemaphoreA(NULL, capacity, capacity, NULL);
    q->semItems = CreateSemaphoreA(NULL, 0, capacity, NULL);
    if (q->semFree == NULL || q->semItems == NULL) {
        if (q->semFree) CloseHandle(q->semFree);
        if (q->semItems) CloseHandle(q->semItems);
        CircularBuffer_Destroy(&q->buffer);
        return 0;
    }
    InitializeCriticalSection(&q->queueCs);
    return 1;
}

int ConnectionQueue_Push(ConnectionQueue* q, SOCKET s)
{
    // hShutdown je prvi u nizu: ako su oba signalizirana, prednost ima gašenje.
    HANDLE waits[2] = { q->hShutdown, q->semFree };
    DWORD r = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
    if (r != WAIT_OBJECT_0 + 1) {
        return 0;
    }

    EnterCriticalSection(&q->queueCs);
    CircularBuffer_Push(&q->buffer, (uintptr_t)s);  // semFree garantuje mesto
    LeaveCriticalSection(&q->queueCs);

    ReleaseSemaphore(q->semItems, 1, NULL);
    return 1;
}

int ConnectionQueue_Pop(ConnectionQueue* q, SOCKET* out)
{
    HANDLE waits[2] = { q->hShutdown, q->semItems };
    DWORD r = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
    if (r != WAIT_OBJECT_0 + 1) {
        return 0;
    }

    uintptr_t v = 0;
    EnterCriticalSection(&q->queueCs);
    CircularBuffer_Pop(&q->buffer, &v);  // semItems garantuje element
    LeaveCriticalSection(&q->queueCs);

    ReleaseSemaphore(q->semFree, 1, NULL);
    *out = (SOCKET)v;
    return 1;
}

int ConnectionQueue_TryPop(ConnectionQueue* q, SOCKET* out)
{
    uintptr_t v = 0;
    EnterCriticalSection(&q->queueCs);
    int ok = CircularBuffer_Pop(&q->buffer, &v);
    LeaveCriticalSection(&q->queueCs);
    if (ok) {
        *out = (SOCKET)v;
    }
    return ok;
}

void ConnectionQueue_Destroy(ConnectionQueue* q)
{
    DeleteCriticalSection(&q->queueCs);
    CloseHandle(q->semFree);
    CloseHandle(q->semItems);
    q->semFree = NULL;
    q->semItems = NULL;
    CircularBuffer_Destroy(&q->buffer);
}
