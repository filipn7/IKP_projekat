#include "linked_list.h"

#include <stdlib.h>

void LinkedList_Init(LinkedList* list)
{
    list->head = NULL;
    list->tail = NULL;
    list->count = 0;
}

int LinkedList_PushBack(LinkedList* list, uintptr_t value)
{
    ListNode* node = (ListNode*)malloc(sizeof(ListNode));
    if (node == NULL) {
        return 0;
    }
    node->value = value;
    node->next = NULL;
    node->prev = list->tail;

    if (list->tail != NULL) {
        list->tail->next = node;
    } else {
        list->head = node;
    }
    list->tail = node;
    list->count++;
    return 1;
}

int LinkedList_Remove(LinkedList* list, uintptr_t value)
{
    for (ListNode* node = list->head; node != NULL; node = node->next) {
        if (node->value != value) {
            continue;
        }

        if (node->prev != NULL) {
            node->prev->next = node->next;
        } else {
            list->head = node->next;
        }
        if (node->next != NULL) {
            node->next->prev = node->prev;
        } else {
            list->tail = node->prev;
        }

        free(node);
        list->count--;
        return 1;
    }
    return 0;
}

int LinkedList_Contains(const LinkedList* list, uintptr_t value)
{
    for (const ListNode* node = list->head; node != NULL; node = node->next) {
        if (node->value == value) {
            return 1;
        }
    }
    return 0;
}

int LinkedList_Count(const LinkedList* list)
{
    return list->count;
}

void LinkedList_ForEach(const LinkedList* list, LinkedListVisitFn fn, void* ctx)
{
    for (const ListNode* node = list->head; node != NULL; node = node->next) {
        fn(node->value, ctx);
    }
}

void LinkedList_Clear(LinkedList* list)
{
    ListNode* node = list->head;
    while (node != NULL) {
        ListNode* next = node->next;
        free(node);
        node = next;
    }
    LinkedList_Init(list);
}
