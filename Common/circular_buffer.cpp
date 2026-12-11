#include "circular_buffer.h"

#include <stdlib.h>

int CircularBuffer_Init(CircularBuffer* cb, int capacity)
{
    cb->items = NULL;
    cb->capacity = 0;
    cb->head = 0;
    cb->tail = 0;
    cb->count = 0;

    if (capacity <= 0) {
        return 0;
    }
    cb->items = (uintptr_t*)malloc((size_t)capacity * sizeof(uintptr_t));
    if (cb->items == NULL) {
        return 0;
    }
    cb->capacity = capacity;
    return 1;
}

void CircularBuffer_Destroy(CircularBuffer* cb)
{
    free(cb->items);
    cb->items = NULL;
    cb->capacity = 0;
    cb->head = 0;
    cb->tail = 0;
    cb->count = 0;
}

int CircularBuffer_Push(CircularBuffer* cb, uintptr_t item)
{
    if (cb->count == cb->capacity) {
        return 0;
    }
    cb->items[cb->tail] = item;
    cb->tail = (cb->tail + 1) % cb->capacity;
    cb->count++;
    return 1;
}

int CircularBuffer_Pop(CircularBuffer* cb, uintptr_t* out)
{
    if (cb->count == 0) {
        return 0;
    }
    *out = cb->items[cb->head];
    cb->head = (cb->head + 1) % cb->capacity;
    cb->count--;
    return 1;
}

int CircularBuffer_Count(const CircularBuffer* cb)
{
    return cb->count;
}

int CircularBuffer_IsEmpty(const CircularBuffer* cb)
{
    return cb->count == 0;
}

int CircularBuffer_IsFull(const CircularBuffer* cb)
{
    return cb->capacity > 0 && cb->count == cb->capacity;
}
