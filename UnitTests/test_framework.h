#pragma once

// Minimalni okvir za testove: CHECK makro i pokretanje jednog testa.

#include <stdio.h>

extern int g_checkCount;    // ukupan broj provera
extern int g_failureCount;  // broj neuspelih provera

// Proverava uslov; ako nije ispunjen, ispisuje izraz, fajl i liniju.
#define CHECK(cond)                                                              \
    do {                                                                         \
        g_checkCount++;                                                          \
        if (!(cond)) {                                                           \
            g_failureCount++;                                                    \
            printf("    NEUSPEH: %s  (%s:%d)\n", #cond, __FILE__, __LINE__);     \
        }                                                                        \
    } while (0)

// Pokreće jedan test i ispisuje OK ili NEUSPEH.
//   name - naziv testa
//   fn   - funkcija testa
void Test_Run(const char* name, void (*fn)(void));

// Ispisuje ukupan rezultat. Vraća 0 ako su sve provere prošle, inače 1.
int Test_Summary(void);
