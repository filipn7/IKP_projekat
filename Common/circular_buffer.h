#pragma once

// Kružni bafer (FIFO red fiksnog kapaciteta).
// Element je uintptr_t, pa može da čuva SOCKET ili pokazivač.
// Struktura NIJE thread-safe: pozivalac je štiti svojim lock-om
// (u TestServer-u to radi red konekcija sa queueCs i semaforima).

#include <stdint.h>

typedef struct CircularBuffer {
    uintptr_t* items;     // niz od capacity elemenata
    int        capacity;  // najveći broj elemenata
    int        head;      // indeks prvog elementa (za Pop)
    int        tail;      // indeks prvog slobodnog mesta (za Push)
    int        count;     // trenutni broj elemenata
} CircularBuffer;

// Alocira niz i postavlja prazan bafer.
//   cb       - bafer
//   capacity - kapacitet (> 0)
// Vraća 1 ako je uspelo, 0 ako je capacity <= 0 ili alokacija nije uspela.
int CircularBuffer_Init(CircularBuffer* cb, int capacity);

// Oslobađa niz. Elementi koji su ostali u baferu se ne diraju
// (pozivalac ih prvo izvadi ako treba nešto da uradi sa njima).
void CircularBuffer_Destroy(CircularBuffer* cb);

// Dodaje element na kraj.
// Vraća 1 ako je dodat, 0 ako je bafer pun.
int CircularBuffer_Push(CircularBuffer* cb, uintptr_t item);

// Skida element sa početka i upisuje ga u *out.
// Vraća 1 ako je element skinut, 0 ako je bafer prazan.
int CircularBuffer_Pop(CircularBuffer* cb, uintptr_t* out);

// Vraća broj elemenata u baferu.
int CircularBuffer_Count(const CircularBuffer* cb);

// Vraća 1 ako je bafer prazan, inače 0.
int CircularBuffer_IsEmpty(const CircularBuffer* cb);

// Vraća 1 ako je bafer pun, inače 0.
int CircularBuffer_IsFull(const CircularBuffer* cb);
