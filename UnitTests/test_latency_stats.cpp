#include "test_common.h"
#include "test_framework.h"
#include "latency_stats.h"

#include <math.h>

static int Near(double a, double b)
{
    return fabs(a - b) < 1e-9;
}

// Prazan niz daje nule.
static void Test_LatencyEmpty(void)
{
    LatencyStats st;
    LatencyStats_Compute(NULL, 0, &st);
    CHECK(st.count == 0);
    CHECK(st.avgMs == 0.0 && st.minMs == 0.0 && st.maxMs == 0.0 && st.p95Ms == 0.0);
}

// 1..100 u obrnutom redosledu: avg 50.5, min 1, max 100, p95 = 95.
static void Test_Latency100(void)
{
    double v[100];
    for (int i = 0; i < 100; i++) v[i] = (double)(100 - i);

    LatencyStats st;
    LatencyStats_Compute(v, 100, &st);
    CHECK(st.count == 100);
    CHECK(Near(st.avgMs, 50.5));
    CHECK(Near(st.minMs, 1.0));
    CHECK(Near(st.maxMs, 100.0));
    CHECK(Near(st.p95Ms, 95.0));
    CHECK(v[0] == 1.0 && v[99] == 100.0);  // sortirano
}

// Mali nizovi: p95 jednog elementa je taj element; od 10 elemenata je najveći.
static void Test_LatencySmall(void)
{
    double one[] = { 3.5 };
    LatencyStats st;
    LatencyStats_Compute(one, 1, &st);
    CHECK(Near(st.p95Ms, 3.5) && Near(st.avgMs, 3.5));

    double ten[] = { 5, 1, 9, 3, 7, 2, 8, 4, 6, 10 };
    LatencyStats_Compute(ten, 10, &st);
    CHECK(Near(st.p95Ms, 10.0));  // ceil(9.5) = 10. element
    CHECK(Near(st.avgMs, 5.5));
}

void RunLatencyStatsTests(void)
{
    printf("\n--- LatencyStats (TestClient) ---\n");
    Test_Run("LatencyStats: prazan niz", Test_LatencyEmpty);
    Test_Run("LatencyStats: 1..100", Test_Latency100);
    Test_Run("LatencyStats: mali nizovi", Test_LatencySmall);
}
