#pragma once

// Pomoćne funkcije za rad sa soketima i protokol poruka.
//
// Protokol: svaka poruka (zahtev i odgovor) ima zaglavlje od 4 B sa dužinom
// sadržaja (uint32, network byte order), pa onda sadržaj. Dužina mora biti 1 B - 1 MB.
//
// Ovaj header uključuje <winsock2.h>, pa mora biti uključen PRE <windows.h>.
// Program koji ga koristi linkuje Ws2_32.lib.

#include <winsock2.h>
#include <stdint.h>

#define MSG_HEADER_SIZE 4
#define MSG_MIN_LEN     1
#define MSG_MAX_LEN     (1024 * 1024)

// Prima tačno len bajtova u buf (ponavlja recv dok ne primi sve).
//   s   - soket
//   buf - bafer od najmanje len bajtova
//   len - broj bajtova
// Vraća 1 ako je primljeno tačno len bajtova, 0 ako je druga strana zatvorila
// konekciju, -1 za grešku.
int recvAll(SOCKET s, char* buf, int len);

// Šalje tačno len bajtova iz buf (ponavlja send dok ne pošalje sve).
//   s   - soket
//   buf - podaci
//   len - broj bajtova
// Vraća 1 ako je poslato svih len bajtova, -1 za grešku.
int sendAll(SOCKET s, const char* buf, int len);

// Prima zaglavlje poruke (4 B) i proverava dužinu.
//   s      - soket
//   outLen - dužina sadržaja poruke
// Vraća 1 ako je dužina primljena i u opsegu 1 B - 1 MB, 0 ako je druga strana
// zatvorila konekciju, -1 za grešku ili dužinu van opsega.
int recvMessageLength(SOCKET s, uint32_t* outLen);

// Upisuje zaglavlje poruke (dužina u network byte order) u prva 4 B bafera.
//   buf - bafer od najmanje 4 B
//   len - dužina sadržaja
void writeMessageHeader(char* buf, uint32_t len);
