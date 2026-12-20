// UnitTests: testovi struktura podataka (Common, red konekcija), AHM-a
// i pomoćnih delova TestApp-a i TestClient-a.

#include "test_framework.h"
#include "test_ahm.h"
#include "test_testapp_util.h"
#include "test_common.h"

int main()
{
    RunCircularBufferTests();
    RunLinkedListTests();
    RunSocketUtilsTests();
    RunConnectionQueueTests();
    RunConnectionListTests();
    RunLatencyStatsTests();
    RunAhmTests();
    RunTestAppUtilTests();
    return Test_Summary();
}
