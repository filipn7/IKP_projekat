#include "socket_utils.h"

#include <string.h>

int recvAll(SOCKET s, char* buf, int len)
{
    int got = 0;
    while (got < len) {
        int r = recv(s, buf + got, len - got, 0);
        if (r == 0) {
            return 0;
        }
        if (r == SOCKET_ERROR) {
            return -1;
        }
        got += r;
    }
    return 1;
}

int sendAll(SOCKET s, const char* buf, int len)
{
    int sent = 0;
    while (sent < len) {
        int r = send(s, buf + sent, len - sent, 0);
        if (r == SOCKET_ERROR) {
            return -1;
        }
        sent += r;
    }
    return 1;
}

int recvMessageLength(SOCKET s, uint32_t* outLen)
{
    char header[MSG_HEADER_SIZE];
    int r = recvAll(s, header, MSG_HEADER_SIZE);
    if (r != 1) {
        return r;
    }

    uint32_t netLen;
    memcpy(&netLen, header, sizeof(netLen));
    uint32_t len = ntohl(netLen);
    if (len < MSG_MIN_LEN || len > MSG_MAX_LEN) {
        return -1;
    }
    *outLen = len;
    return 1;
}

void writeMessageHeader(char* buf, uint32_t len)
{
    uint32_t netLen = htonl(len);
    memcpy(buf, &netLen, sizeof(netLen));
}
