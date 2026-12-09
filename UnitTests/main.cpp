// UnitTests: testovi struktura podataka i AHM-a.
// Testove struktura iz biblioteke Common dodaje drugi član tima (svoj test_*.cpp
// i poziv u main ispod).

#include "test_framework.h"
#include "test_ahm.h"
#include "test_testapp_util.h"

int main()
{
    RunAhmTests();
    RunTestAppUtilTests();
    return Test_Summary();
}
