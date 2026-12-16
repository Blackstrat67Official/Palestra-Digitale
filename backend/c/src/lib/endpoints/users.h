#ifndef ENDPOINT_USERS_H
#define ENDPOINT_USERS_H

#include "../../sqlite3.h"

#ifdef _WIN32
    #include <winsock2.h>
#else
    #include <sys/socket.h>
    typedef int SOCKET;
#endif

// Endpoint per Autenticazione
void handle_login_endpoint(SOCKET client_socket, sqlite3 *db, const char *request_body);
void handle_register_endpoint(SOCKET client_socket, sqlite3 *db, const char *request_body);

#endif // ENDPOINT_USERS_H