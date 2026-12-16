#ifndef ENDPOINT_PING_H
#define ENDPOINT_PING_H

#ifdef _WIN32
    #include <winsock2.h>
#else
    #include <sys/socket.h>
    typedef int SOCKET;
#endif

// Gestisce la richiesta HTTP /ping
void handle_ping_endpoint(SOCKET client_socket);

#endif // ENDPOINT_PING_H