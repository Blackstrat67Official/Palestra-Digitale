#ifndef UTILS_JSON_H
#define UTILS_JSON_H

#include "../../cJSON.h" // Torna indietro di due livelli (utils -> lib -> src)

#ifdef _WIN32
    #include <winsock2.h>
#else
    #include <sys/socket.h>
    typedef int SOCKET;
#endif

// Costruisce la risposta HTTP, la invia e libera automaticamente la memoria del cJSON
void send_json_response(SOCKET client_socket, int status_code, cJSON *json_body);

#endif // UTILS_JSON_H