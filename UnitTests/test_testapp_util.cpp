#include "test_testapp_util.h"
#include "test_framework.h"
#include "random.h"
#include "timer.h"
#include "median.h"

#include <windows.h>

// Isti seed daje isti niz (potrebno da AHM i CRT dobiju iste zahteve).
static void Test_RandomSameSeed(void)
{
    Random a, b;
    Random_Init(&a, 7);
    Random_Init(&b, 7);
    int same = 1;
    for (int i = 0; i < 10000; i++) {
        if (Random_Next(&a) != Random_Next(&b)) {
            same = 0;
            break;
        }
    }
    CHECK(same);
}

// Različiti seed-ovi (indeksi niti) daju različite nizove; seed 0 radi.
static void Test_RandomDifferentSeeds(void)
{
    Random a, b, z;
    Random_Init(&a, 0);
    Random_Init(&b, 1);
    Random_Init(&z, 0xFFFFFFFFu);
    CHECK(a.state != 0);
    CHECK(b.state != 0);
    CHECK(z.state != 0);

    int differ = 0;
    for (int i = 0; i < 100; i++) {
        if (Random_Next(&a) != Random_Next(&b)) differ++;
    }
    CHECK(differ > 90);

    // xorshift nikad ne vraća 0 (stanje ne upada u nulu).
    int zero = 0;
    for (int i = 0; i < 100000; i++) {
        if (Random_Next(&z) == 0) zero = 1;
    }
    CHECK(!zero);
}

// Random_Range ostaje u granicama i pogađa obe granice.
static void Test_RandomRange(void)
{
    Random r;
    Random_Init(&r, 3);

    int inRange = 1, sawLo = 0, sawHi = 0;
    for (int i = 0; i < 200000; i++) {
        uint32_t v = Random_Range(&r, 16, 8192);
        if (v < 16 || v > 8192) inRange = 0;
        if (v == 16) sawLo = 1;
        if (v == 8192) sawHi = 1;
    }
    CHECK(inRange);
    CHECK(sawLo);
    CHECK(sawHi);

    // Prosek uniformne raspodele 16..8192 je ~4104.
    uint64_t sum = 0;
    for (int i = 0; i < 100000; i++) sum += Random_Range(&r, 16, 8192);
    double avg = (double)sum / 100000.0;
    CHECK(avg > 4000.0 && avg < 4200.0);

    // Opseg od jednog broja.
    CHECK(Random_Range(&r, 5, 5) == 5);
    // Ceo 32-bitni opseg ne deli sa nulom.
    Random_Range(&r, 0, 0xFFFFFFFFu);
}

// Timer meri vreme u očekivanim granicama.
static void Test_Timer(void)
{
    CHECK(Timer_Frequency() > 0);

    int64_t t0 = Timer_Now();
    Sleep(50);
    int64_t t1 = Timer_Now();
    double ms = Timer_TicksToMs(t1 - t0);
    CHECK(t1 > t0);
    CHECK(ms >= 40.0 && ms < 1000.0);

    CHECK(Timer_TicksToMs(0) == 0.0);
    CHECK(Timer_TicksToMs(Timer_Frequency()) == 1000.0);
}

// Medijana za neparan i paran broj elemenata.
static void Test_Median(void)
{
    double odd[] = { 5.0, 1.0, 3.0 };
    CHECK(Median(odd, 3) == 3.0);
    CHECK(odd[0] == 1.0 && odd[1] == 3.0 && odd[2] == 5.0);  // sortirano

    double even[] = { 40.0, 10.0, 30.0, 20.0 };
    CHECK(Median(even, 4) == 25.0);

    double one[] = { 7.5 };
    CHECK(Median(one, 1) == 7.5);

    double same[] = { 2.0, 2.0, 2.0, 2.0 };
    CHECK(Median(same, 4) == 2.0);

    CHECK(Median(NULL, 0) == 0.0);
}

void RunTestAppUtilTests(void)
{
    printf("\n--- Random, Timer (Common) i Median (TestApp) ---\n");
    Test_Run("Random: isti seed daje isti niz", Test_RandomSameSeed);
    Test_Run("Random: razliciti seed-ovi, seed 0", Test_RandomDifferentSeeds);
    Test_Run("Random: opseg 16 B - 8 KB", Test_RandomRange);
    Test_Run("Timer: QPC merenje", Test_Timer);
    Test_Run("Median: neparan i paran broj elemenata", Test_Median);
}
