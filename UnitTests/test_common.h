#pragma once

// Testovi struktura iz biblioteke Common i delova TestServer-a i TestClient-a.

#include "socket_utils.h"   // <winsock2.h> (SOCKET) mora pre <windows.h>

// Pokreće testove kružnog bafera.
void RunCircularBufferTests(void);

// Pokreće testove povezane liste.
void RunLinkedListTests(void);

// Pokreće testove recvAll / sendAll i protokola poruka (preko loopback konekcije).
void RunSocketUtilsTests(void);

// Pokreće testove reda konekcija (CRITICAL_SECTION + semFree / semItems).
void RunConnectionQueueTests(void);

// Pokreće testove liste konekcija (listCs, provera gašenja, shutdown svih soketa).
void RunConnectionListTests(void);

// Pokreće testove statistike vremena odgovora (avg, min, max, p95).
void RunLatencyStatsTests(void);

// Pravi par povezanih TCP soketa preko 127.0.0.1. WSAStartup mora biti pozvan.
//   a - klijentska strana
//   b - serverska strana (dobijena sa accept)
// Vraća 1 ako je uspelo, 0 ako nije (tada su oba INVALID_SOCKET).
int MakeSocketPair(SOCKET* a, SOCKET* b);
