#include "test_framework.h"

int g_checkCount = 0;
int g_failureCount = 0;

static int g_testCount = 0;
static int g_failedTests = 0;

void Test_Run(const char* name, void (*fn)(void))
{
    int failuresBefore = g_failureCount;
    printf("[ TEST ] %s\n", name);
    fflush(stdout);

    fn();

    g_testCount++;
    if (g_failureCount == failuresBefore) {
        printf("[  OK  ] %s\n", name);
    } else {
        g_failedTests++;
        printf("[NEUSPEH] %s (%d provera palo)\n", name, g_failureCount - failuresBefore);
    }
    fflush(stdout);
}

int Test_Summary(void)
{
    printf("\n==== %d testova, %d provera; palo testova: %d, provera: %d ====\n",
           g_testCount, g_checkCount, g_failedTests, g_failureCount);
    return g_failureCount == 0 ? 0 : 1;
}
