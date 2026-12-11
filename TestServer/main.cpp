// TestServer: prima poruke nasumične veličine od više klijenata i vraća odgovore
// nasumične veličine, koristeći AHM ili CRT malloc/free.
//
// Upotreba:
//   TestServer.exe [-a ahm|crt] [-n N] [-m rr|try] [-w W] [-p port]
//
//   -a  alokator: ahm (podrazumevano) ili crt
//   -n  broj heap-ova za AHM; 0 = broj jezgara (podrazumevano)
//   -m  režim izbora heap-a: rr (podrazumevano) ili try
//   -w  broj worker niti W (podrazumevano 16, mora biti W >= broj klijenata M)
//   -p  TCP port (podrazumevano 5033)
//
// Gašenje: taster q u konzoli ili Ctrl+C.

#include "server.h"   // uključuje <winsock2.h> pre <windows.h>
#include "ahm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_PORT    5033
#define DEFAULT_WORKERS 16

// Server je statički (sadrži nizove handle-ova), a Ctrl+C handler mu pristupa.
static Server g_server;

// Ctrl+C / Ctrl+Break / zatvaranje prozora: samo signalizira gašenje.
// Sve ostalo radi glavna nit.
//   ctrlType - vrsta događaja
// Vraća TRUE (događaj je obrađen).
static BOOL WINAPI ConsoleCtrlHandler(DWORD ctrlType)
{
    switch (ctrlType) {
    case CTRL_C_EVENT:
    case CTRL_BREAK_EVENT:
        SetEvent(g_server.hShutdown);
        return TRUE;
    case CTRL_CLOSE_EVENT:
        // Posle povratka iz handler-a sistem gasi proces, pa se čeka da glavna nit
        // završi uredno gašenje (sistem dozvoljava nekoliko sekundi).
        SetEvent(g_server.hShutdown);
        Sleep(INFINITE);
        return TRUE;
    default:
        return FALSE;
    }
}

// Čeka komandu za gašenje: taster q u konzoli ili signaliziran hShutdown (Ctrl+C).
static void WaitForShutdownCommand(HANDLE hShutdown)
{
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    DWORD consoleMode;
    int isConsole = (hIn != NULL && hIn != INVALID_HANDLE_VALUE && GetConsoleMode(hIn, &consoleMode));

    for (;;) {
        HANDLE waits[2] = { hShutdown, hIn };
        DWORD r = WaitForMultipleObjects(isConsole ? 2 : 1, waits, FALSE, INFINITE);
        if (r != WAIT_OBJECT_0 + 1) {
            return;  // hShutdown (Ctrl+C) ili greška
        }

        // Ulaz konzole je spreman: čitaju se događaji i traži se taster q.
        INPUT_RECORD records[16];
        DWORD read = 0;
        if (!ReadConsoleInputA(hIn, records, 16, &read)) {
            return;
        }
        for (DWORD i = 0; i < read; i++) {
            if (records[i].EventType == KEY_EVENT && records[i].Event.KeyEvent.bKeyDown) {
                char c = records[i].Event.KeyEvent.uChar.AsciiChar;
                if (c == 'q' || c == 'Q') {
                    return;
                }
            }
        }
    }
}

// Ispisuje uputstvo za upotrebu.
static void PrintUsage(void)
{
    printf("Upotreba: TestServer.exe [-a ahm|crt] [-n N] [-m rr|try] [-w W] [-p port]\n"
           "  -a  alokator (podrazumevano ahm)\n"
           "  -n  broj heap-ova; 0 = broj jezgara (podrazumevano 0)\n"
           "  -m  rezim: rr ili try (podrazumevano rr)\n"
           "  -w  broj worker niti, 1..%d (podrazumevano %d)\n"
           "  -p  TCP port (podrazumevano %d)\n",
           SERVER_MAX_WORKERS, DEFAULT_WORKERS, DEFAULT_PORT);
}

int main(int argc, char** argv)
{
    // Bez baferovanja izlaza: poruke se odmah vide i kada je izlaz preusmeren u fajl
    // (skripte, log), a ne tek na kraju rada servera.
    setvbuf(stdout, NULL, _IONBF, 0);

    int useAhm = 1;
    int heapCount = 0;
    AhmMode mode = AHM_RR;
    int workers = DEFAULT_WORKERS;
    int port = DEFAULT_PORT;

    for (int i = 1; i < argc; i++) {
        const char* a = argv[i];
        const char* v = (i + 1 < argc) ? argv[i + 1] : NULL;

        if (_stricmp(a, "-h") == 0 || _stricmp(a, "--help") == 0 || _stricmp(a, "/?") == 0) {
            PrintUsage();
            return 0;
        }
        if (v == NULL) {
            fprintf(stderr, "Nedostaje vrednost za %s\n", a);
            PrintUsage();
            return 1;
        }

        if (_stricmp(a, "-a") == 0) {
            if (_stricmp(v, "ahm") == 0) {
                useAhm = 1;
            } else if (_stricmp(v, "crt") == 0) {
                useAhm = 0;
            } else {
                fprintf(stderr, "Nepoznat alokator: %s\n", v);
                return 1;
            }
        } else if (_stricmp(a, "-n") == 0) {
            heapCount = atoi(v);
        } else if (_stricmp(a, "-m") == 0) {
            if (_stricmp(v, "rr") == 0) {
                mode = AHM_RR;
            } else if (_stricmp(v, "try") == 0) {
                mode = AHM_RR_TRY;
            } else {
                fprintf(stderr, "Nepoznat rezim: %s\n", v);
                return 1;
            }
        } else if (_stricmp(a, "-w") == 0) {
            workers = atoi(v);
        } else if (_stricmp(a, "-p") == 0) {
            port = atoi(v);
        } else {
            fprintf(stderr, "Nepoznata opcija: %s\n", a);
            PrintUsage();
            return 1;
        }
        i++;  // preskače vrednost opcije
    }

    if (workers < 1 || workers > SERVER_MAX_WORKERS) {
        fprintf(stderr, "Broj workera mora biti 1..%d\n", SERVER_MAX_WORKERS);
        return 1;
    }
    if (port < 1 || port > 65535) {
        fprintf(stderr, "Port mora biti 1..65535\n");
        return 1;
    }
    if (heapCount < 0 || heapCount > AHM_MAX_HEAPS) {
        fprintf(stderr, "Broj heap-ova mora biti 0..%d\n", AHM_MAX_HEAPS);
        return 1;
    }

    if (useAhm && !AHM_Init(heapCount, mode)) {
        fprintf(stderr, "AHM_Init nije uspeo\n");
        return 1;
    }

    WSADATA wsa;
    int wsaErr = WSAStartup(MAKEWORD(2, 2), &wsa);
    if (wsaErr != 0) {
        fprintf(stderr, "WSAStartup nije uspeo (%d)\n", wsaErr);
        if (useAhm) AHM_Shutdown();
        return 1;
    }

    if (!Server_Start(&g_server, (unsigned short)port, workers, useAhm)) {
        WSACleanup();
        if (useAhm) AHM_Shutdown();
        return 1;
    }
    SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE);

    if (useAhm) {
        printf("TestServer (PID %lu): port %d, %d workera, alokator AHM (N = %d, rezim %s)\n",
               GetCurrentProcessId(), port, workers, AHM_GetHeapCount(),
               mode == AHM_RR_TRY ? "try" : "rr");
    } else {
        printf("TestServer (PID %lu): port %d, %d workera, alokator CRT malloc/free\n",
               GetCurrentProcessId(), port, workers);
    }
    printf("Pritisni q ili Ctrl+C za gasenje.\n");

    WaitForShutdownCommand(g_server.hShutdown);
    printf("Gasenje...\n");

    // Handler se uklanja pre gašenja, da ne bi koristio hShutdown posle CloseHandle.
    SetConsoleCtrlHandler(ConsoleCtrlHandler, FALSE);

    // Koraci 1-6 (event, listen soket, shutdown konekcija, čekanje niti, red, handle-ovi).
    Server_Stop(&g_server);
    WSACleanup();

    // Korak 7: statistika i curenje po heap-u, HeapDestroy.
    int ok = 1;
    if (useAhm && AHM_Shutdown() != 0) {
        ok = 0;
    }
    printf("Server ugasen.\n");
    return ok ? 0 : 1;
}
