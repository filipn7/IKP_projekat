#pragma once

// Dvostruko povezana lista.
// Element je uintptr_t, pa može da čuva SOCKET ili pokazivač.
// Struktura NIJE thread-safe: pozivalac je štiti svojim lock-om
// (u TestServer-u to radi lista konekcija sa listCs).

#include <stdint.h>

typedef struct ListNode {
    uintptr_t        value;
    struct ListNode* prev;
    struct ListNode* next;
} ListNode;

typedef struct LinkedList {
    ListNode* head;
    ListNode* tail;
    int       count;
} LinkedList;

// Funkcija koja se poziva za svaki element u LinkedList_ForEach.
//   value - vrednost elementa
//   ctx   - korisnički podatak prosleđen u ForEach
typedef void (*LinkedListVisitFn)(uintptr_t value, void* ctx);

// Postavlja praznu listu.
void LinkedList_Init(LinkedList* list);

// Dodaje element na kraj liste.
// Vraća 1 ako je dodat, 0 ako alokacija čvora nije uspela.
int LinkedList_PushBack(LinkedList* list, uintptr_t value);

// Uklanja prvi element sa zadatom vrednošću.
// Vraća 1 ako je element nađen i uklonjen, 0 ako ga nema.
int LinkedList_Remove(LinkedList* list, uintptr_t value);

// Vraća 1 ako lista sadrži zadatu vrednost, inače 0.
int LinkedList_Contains(const LinkedList* list, uintptr_t value);

// Vraća broj elemenata u listi.
int LinkedList_Count(const LinkedList* list);

// Poziva fn za svaki element, od početka ka kraju.
// fn ne sme da menja listu (dodaje ili uklanja elemente).
void LinkedList_ForEach(const LinkedList* list, LinkedListVisitFn fn, void* ctx);

// Uklanja sve elemente i oslobađa čvorove.
void LinkedList_Clear(LinkedList* list);
