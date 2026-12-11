#pragma once

// Testovi struktura iz biblioteke Common i delova TestServer-a i TestClient-a.

// Pokreće testove kružnog bafera.
void RunCircularBufferTests(void);

// Pokreće testove povezane liste.
void RunLinkedListTests(void);

// Pokreće testove recvAll / sendAll i protokola poruka (preko loopback konekcije).
void RunSocketUtilsTests(void);

// Pokreće testove reda konekcija (CRITICAL_SECTION + semFree / semItems).
void RunConnectionQueueTests(void);

// Pokreće testove statistike vremena odgovora (avg, min, max, p95).
void RunLatencyStatsTests(void);
