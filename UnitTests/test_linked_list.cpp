#include "test_common.h"
#include "test_framework.h"
#include "linked_list.h"

// Sabira vrednosti i pamti redosled (za proveru ForEach).
typedef struct VisitCtx {
    uintptr_t sum;
    uintptr_t order[16];
    int       n;
} VisitCtx;

static void Visit(uintptr_t value, void* ctx)
{
    VisitCtx* c = (VisitCtx*)ctx;
    c->sum += value;
    if (c->n < 16) c->order[c->n] = value;
    c->n++;
}

// Proverava da su veze prev/next dosledne i da broj čvorova odgovara count-u.
static int ListIsConsistent(const LinkedList* list)
{
    int n = 0;
    const ListNode* prev = NULL;
    for (const ListNode* node = list->head; node != NULL; node = node->next) {
        if (node->prev != prev) return 0;
        prev = node;
        n++;
    }
    return prev == list->tail && n == list->count;
}

// Prazna lista.
static void Test_ListEmpty(void)
{
    LinkedList list;
    LinkedList_Init(&list);
    CHECK(LinkedList_Count(&list) == 0);
    CHECK(list.head == NULL && list.tail == NULL);
    CHECK(LinkedList_Remove(&list, 5) == 0);
    CHECK(LinkedList_Contains(&list, 5) == 0);

    VisitCtx ctx = { 0 };
    LinkedList_ForEach(&list, Visit, &ctx);
    CHECK(ctx.n == 0);
    LinkedList_Clear(&list);
}

// Dodavanje na kraj i redosled obilaska.
static void Test_ListPushAndForEach(void)
{
    LinkedList list;
    LinkedList_Init(&list);
    for (uintptr_t v = 1; v <= 5; v++) {
        CHECK(LinkedList_PushBack(&list, v) == 1);
    }
    CHECK(LinkedList_Count(&list) == 5);
    CHECK(ListIsConsistent(&list));

    VisitCtx ctx = { 0 };
    LinkedList_ForEach(&list, Visit, &ctx);
    CHECK(ctx.n == 5);
    CHECK(ctx.sum == 15);
    CHECK(ctx.order[0] == 1 && ctx.order[4] == 5);
    LinkedList_Clear(&list);
    CHECK(LinkedList_Count(&list) == 0);
}

// Uklanjanje sa početka, sredine i kraja; nepostojeća vrednost.
static void Test_ListRemove(void)
{
    LinkedList list;
    LinkedList_Init(&list);
    for (uintptr_t v = 1; v <= 5; v++) LinkedList_PushBack(&list, v);

    CHECK(LinkedList_Remove(&list, 3) == 1);   // sredina
    CHECK(ListIsConsistent(&list));
    CHECK(LinkedList_Remove(&list, 1) == 1);   // početak
    CHECK(ListIsConsistent(&list));
    CHECK(LinkedList_Remove(&list, 5) == 1);   // kraj
    CHECK(ListIsConsistent(&list));
    CHECK(LinkedList_Remove(&list, 99) == 0);  // nema je
    CHECK(LinkedList_Count(&list) == 2);
    CHECK(LinkedList_Contains(&list, 2) == 1);
    CHECK(LinkedList_Contains(&list, 4) == 1);
    CHECK(LinkedList_Contains(&list, 3) == 0);

    CHECK(LinkedList_Remove(&list, 2) == 1);
    CHECK(LinkedList_Remove(&list, 4) == 1);
    CHECK(LinkedList_Count(&list) == 0);
    CHECK(list.head == NULL && list.tail == NULL);
    LinkedList_Clear(&list);
}

// Duplikati: Remove skida samo prvi.
static void Test_ListDuplicates(void)
{
    LinkedList list;
    LinkedList_Init(&list);
    LinkedList_PushBack(&list, 7);
    LinkedList_PushBack(&list, 8);
    LinkedList_PushBack(&list, 7);

    CHECK(LinkedList_Remove(&list, 7) == 1);
    CHECK(LinkedList_Count(&list) == 2);
    CHECK(list.head->value == 8);
    CHECK(list.tail->value == 7);
    CHECK(ListIsConsistent(&list));
    LinkedList_Clear(&list);
}

// Mnogo dodavanja i uklanjanja (kao konekcije u serveru).
static void Test_ListMany(void)
{
    LinkedList list;
    LinkedList_Init(&list);
    for (uintptr_t v = 0; v < 1000; v++) LinkedList_PushBack(&list, v);
    for (uintptr_t v = 0; v < 1000; v += 2) LinkedList_Remove(&list, v);
    CHECK(LinkedList_Count(&list) == 500);
    CHECK(ListIsConsistent(&list));
    CHECK(LinkedList_Contains(&list, 999) == 1);
    CHECK(LinkedList_Contains(&list, 998) == 0);
    LinkedList_Clear(&list);
    CHECK(LinkedList_Count(&list) == 0);
}

void RunLinkedListTests(void)
{
    printf("\n--- LinkedList ---\n");
    Test_Run("LinkedList: prazna lista", Test_ListEmpty);
    Test_Run("LinkedList: PushBack i ForEach", Test_ListPushAndForEach);
    Test_Run("LinkedList: Remove (pocetak, sredina, kraj)", Test_ListRemove);
    Test_Run("LinkedList: duplikati", Test_ListDuplicates);
    Test_Run("LinkedList: 1000 elemenata", Test_ListMany);
}
