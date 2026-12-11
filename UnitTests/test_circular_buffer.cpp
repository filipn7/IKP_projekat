#include "test_common.h"
#include "test_framework.h"
#include "circular_buffer.h"

// Prazan bafer posle Init; neispravan kapacitet.
static void Test_CbInit(void)
{
    CircularBuffer cb;
    CHECK(CircularBuffer_Init(&cb, 0) == 0);
    CHECK(CircularBuffer_Init(&cb, -5) == 0);

    CHECK(CircularBuffer_Init(&cb, 4) == 1);
    CHECK(CircularBuffer_Count(&cb) == 0);
    CHECK(CircularBuffer_IsEmpty(&cb) == 1);
    CHECK(CircularBuffer_IsFull(&cb) == 0);

    uintptr_t v = 123;
    CHECK(CircularBuffer_Pop(&cb, &v) == 0);  // prazan
    CHECK(v == 123);                           // izlaz se ne dira
    CircularBuffer_Destroy(&cb);
}

// FIFO redosled, pun bafer odbija Push.
static void Test_CbFifoAndFull(void)
{
    CircularBuffer cb;
    CHECK(CircularBuffer_Init(&cb, 3) == 1);

    CHECK(CircularBuffer_Push(&cb, 10) == 1);
    CHECK(CircularBuffer_Push(&cb, 20) == 1);
    CHECK(CircularBuffer_Push(&cb, 30) == 1);
    CHECK(CircularBuffer_IsFull(&cb) == 1);
    CHECK(CircularBuffer_Push(&cb, 40) == 0);  // pun
    CHECK(CircularBuffer_Count(&cb) == 3);

    uintptr_t v = 0;
    CHECK(CircularBuffer_Pop(&cb, &v) == 1 && v == 10);
    CHECK(CircularBuffer_Pop(&cb, &v) == 1 && v == 20);
    CHECK(CircularBuffer_Pop(&cb, &v) == 1 && v == 30);
    CHECK(CircularBuffer_IsEmpty(&cb) == 1);
    CircularBuffer_Destroy(&cb);
}

// Indeksi prelaze preko kraja niza (wrap-around) i redosled ostaje FIFO.
static void Test_CbWrapAround(void)
{
    CircularBuffer cb;
    CHECK(CircularBuffer_Init(&cb, 4) == 1);

    uintptr_t next = 1;      // sledeća vrednost za Push
    uintptr_t expected = 1;  // sledeća očekivana vrednost za Pop
    int ok = 1;

    for (int round = 0; round < 1000; round++) {
        int pushes = 1 + round % 4;
        for (int i = 0; i < pushes; i++) {
            if (!CircularBuffer_IsFull(&cb)) {
                CircularBuffer_Push(&cb, next++);
            }
        }
        int pops = 1 + (round * 7) % 4;
        for (int i = 0; i < pops; i++) {
            uintptr_t v;
            if (CircularBuffer_Pop(&cb, &v)) {
                if (v != expected) ok = 0;
                expected++;
            }
        }
        if (CircularBuffer_Count(&cb) != (int)(next - expected)) ok = 0;
    }
    CHECK(ok);
    CircularBuffer_Destroy(&cb);
}

// Može da čuva najveću vrednost uintptr_t (npr. INVALID_SOCKET).
static void Test_CbLargeValues(void)
{
    CircularBuffer cb;
    CHECK(CircularBuffer_Init(&cb, 2) == 1);
    uintptr_t big = ~(uintptr_t)0;
    CHECK(CircularBuffer_Push(&cb, big) == 1);
    uintptr_t v = 0;
    CHECK(CircularBuffer_Pop(&cb, &v) == 1 && v == big);
    CircularBuffer_Destroy(&cb);
    CHECK(cb.items == NULL);
}

void RunCircularBufferTests(void)
{
    printf("\n--- CircularBuffer ---\n");
    Test_Run("CircularBuffer: init i prazan bafer", Test_CbInit);
    Test_Run("CircularBuffer: FIFO i pun bafer", Test_CbFifoAndFull);
    Test_Run("CircularBuffer: wrap-around", Test_CbWrapAround);
    Test_Run("CircularBuffer: velike vrednosti", Test_CbLargeValues);
}
