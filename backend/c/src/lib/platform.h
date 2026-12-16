#ifndef PLATFORM_H
#define PLATFORM_H

/*
 * Gestione cross-platform di socket e thread.
 * Tutti i file che usano i socket includono questo header,
 * cosi' le definizioni stanno in un solo posto.
 */

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>
    typedef int socklen_t;
#else
    #include <sys/socket.h>
    #include <sys/time.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <pthread.h>
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR   -1
    #define closesocket    close
    typedef int SOCKET;
#endif

#endif /* PLATFORM_H */
