#include "latency_stats.h"

#include <stdlib.h>

// Poređenje dva double-a za qsort (rastući redosled).
static int CompareDouble(const void* a, const void* b)
{
    double x = *(const double*)a;
    double y = *(const double*)b;
    if (x < y) return -1;
    if (x > y) return 1;
    return 0;
}

void LatencyStats_Compute(double* valuesMs, int count, LatencyStats* out)
{
    out->count = 0;
    out->avgMs = 0.0;
    out->minMs = 0.0;
    out->maxMs = 0.0;
    out->p95Ms = 0.0;
    if (count <= 0) {
        return;
    }

    qsort(valuesMs, (size_t)count, sizeof(double), CompareDouble);

    double sum = 0.0;
    for (int i = 0; i < count; i++) {
        sum += valuesMs[i];
    }

    // p95: najmanja vrednost od koje je najmanje 95% merenja manje ili jednako
    // (indeks ceil(0.95 * n) - 1, metoda najbližeg ranga).
    int rank = (95 * count + 99) / 100;
    if (rank < 1) rank = 1;

    out->count = count;
    out->avgMs = sum / count;
    out->minMs = valuesMs[0];
    out->maxMs = valuesMs[count - 1];
    out->p95Ms = valuesMs[rank - 1];
}
