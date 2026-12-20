#include "socket_utils.h"   // <winsock2.h> mora pre <windows.h>
#include "test_common.h"
#include "test_framework.h"

#include <windows.h>
#include <stdlib.h>
#include <string.h>

// Pravi par povezanih TCP soketa preko 127.0.0.1 (listen na slobodnom portu).
// Koriste je i testovi liste konekcija.
// Vraća 1 ako je uspelo.
int MakeSocketPair(SOCKET* a, SOCKET* b)
{
    *a = INVALID_SOCKET;
    *b = INVALID_SOCKET;

    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) return 0;

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;  // sistem bira port
    int addrLen = sizeof(addr);

    if (bind(listener, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR ||
        listen(listener, 1) == SOCKET_ERROR ||
        getsockname(listener, (sockaddr*)&addr, &addrLen) == SOCKET_ERROR) {
        closesocket(listener);
        return 0;
    }

    SOCKET client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (client == INVALID_SOCKET ||
        connect(client, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        if (client != INVALID_SOCKET) closesocket(client);
        closesocket(listener);
        return 0;
    }
    SOCKET server = accept(listener, NULL, NULL);
    closesocket(listener);
    if (server == INVALID_SOCKET) {
        closesocket(client);
        return 0;
    }
    *a = client;
    *b = server;
    return 1;
}

// Argument niti koja šalje veliki bafer.
typedef struct SendArg {
    SOCKET      s;
    const char* buf;
    int         len;
    int         result;
} SendArg;

static DWORD WINAPI SendThread(LPVOID param)
{
    SendArg* a = (SendArg*)param;
    a->result = sendAll(a->s, a->buf, a->len);
    return 0;
}

// Mala poruka: sendAll pa recvAll vraćaju iste bajtove.
static void Test_SendRecvSmall(void)
{
    SOCKET a, b;
    CHECK(MakeSocketPair(&a, &b));
    if (a == INVALID_SOCKET) return;

    const char msg[] = "IKP projekat 33";
    char got[sizeof(msg)] = { 0 };
    CHECK(sendAll(a, msg, (int)sizeof(msg)) == 1);
    CHECK(recvAll(b, got, (int)sizeof(msg)) == 1);
    CHECK(memcmp(msg, got, sizeof(msg)) == 0);

    CHECK(recvAll(b, got, 0) == 1);  // nula bajtova odmah uspeva
    closesocket(a);
    closesocket(b);
}

// 1 MB: recv vraća deo po deo, recvAll mora da sastavi sve.
static void Test_SendRecvLarge(void)
{
    SOCKET a, b;
    CHECK(MakeSocketPair(&a, &b));
    if (a == INVALID_SOCKET) return;

    const int len = MSG_MAX_LEN;
    char* out = (char*)malloc(len);
    char* in = (char*)malloc(len);
    CHECK(out != NULL && in != NULL);
    if (out == NULL || in == NULL) {
        free(out);
        free(in);
        closesocket(a);
        closesocket(b);
        return;
    }
    for (int i = 0; i < len; i++) out[i] = (char)(i * 7);

    // Slanje u posebnoj niti: 1 MB ne staje u bafere soketa, pa send čeka prijem.
    SendArg arg = { a, out, len, 0 };
    HANDLE h = CreateThread(NULL, 0, SendThread, &arg, 0, NULL);
    CHECK(h != NULL);

    CHECK(recvAll(b, in, len) == 1);
    if (h != NULL) {
        WaitForSingleObject(h, INFINITE);
        CloseHandle(h);
    }
    CHECK(arg.result == 1);
    CHECK(memcmp(out, in, len) == 0);

    free(out);
    free(in);
    closesocket(a);
    closesocket(b);
}

// Druga strana zatvori konekciju: recvAll vraća 0.
static void Test_RecvClosed(void)
{
    SOCKET a, b;
    CHECK(MakeSocketPair(&a, &b));
    if (a == INVALID_SOCKET) return;

    CHECK(sendAll(a, "ab", 2) == 1);
    closesocket(a);

    char buf[8];
    CHECK(recvAll(b, buf, 4) == 0);  // stigla su 2 od 4 bajta, pa zatvaranje
    closesocket(b);
}

// Zaglavlje poruke: ispravna dužina, 0 i > 1 MB se odbijaju.
static void Test_MessageLength(void)
{
    SOCKET a, b;
    CHECK(MakeSocketPair(&a, &b));
    if (a == INVALID_SOCKET) return;

    char header[MSG_HEADER_SIZE];
    uint32_t len = 0;

    writeMessageHeader(header, 1234);
    CHECK((unsigned char)header[0] == 0x00 && (unsigned char)header[2] == 0x04 &&
          (unsigned char)header[3] == 0xD2);  // 1234 = 0x000004D2, big endian
    CHECK(sendAll(a, header, MSG_HEADER_SIZE) == 1);
    CHECK(recvMessageLength(b, &len) == 1);
    CHECK(len == 1234);

    writeMessageHeader(header, MSG_MIN_LEN);
    sendAll(a, header, MSG_HEADER_SIZE);
    CHECK(recvMessageLength(b, &len) == 1 && len == MSG_MIN_LEN);

    writeMessageHeader(header, MSG_MAX_LEN);
    sendAll(a, header, MSG_HEADER_SIZE);
    CHECK(recvMessageLength(b, &len) == 1 && len == MSG_MAX_LEN);

    writeMessageHeader(header, 0);
    sendAll(a, header, MSG_HEADER_SIZE);
    CHECK(recvMessageLength(b, &len) == -1);

    writeMessageHeader(header, MSG_MAX_LEN + 1);
    sendAll(a, header, MSG_HEADER_SIZE);
    CHECK(recvMessageLength(b, &len) == -1);

    closesocket(a);
    CHECK(recvMessageLength(b, &len) == 0);  // zatvoreno
    closesocket(b);
}

// Slanje na zatvoren soket vraća grešku.
static void Test_SendError(void)
{
    SOCKET a, b;
    CHECK(MakeSocketPair(&a, &b));
    if (a == INVALID_SOCKET) return;
    shutdown(a, SD_SEND);
    CHECK(sendAll(a, "x", 1) == -1);
    closesocket(a);
    closesocket(b);
}

void RunSocketUtilsTests(void)
{
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("WSAStartup nije uspeo, testovi soketa se preskacu\n");
        CHECK(0);
        return;
    }

    printf("\n--- SocketUtils ---\n");
    Test_Run("SocketUtils: mala poruka", Test_SendRecvSmall);
    Test_Run("SocketUtils: 1 MB u delovima", Test_SendRecvLarge);
    Test_Run("SocketUtils: zatvorena konekcija", Test_RecvClosed);
    Test_Run("SocketUtils: zaglavlje i opseg duzine", Test_MessageLength);
    Test_Run("SocketUtils: greska pri slanju", Test_SendError);

    WSACleanup();
}
