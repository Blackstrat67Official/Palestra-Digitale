#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "json.h"

void send_json_response(SOCKET client_socket, int status_code, cJSON *json_body) {
    if (!json_body) return;

    // Trasforma l'oggetto JSON in una stringa di testo non formattata (più leggera da inviare)
    char *json_string = cJSON_PrintUnformatted(json_body);
    
    // Determiniamo il messaggio di stato in base al codice
    const char *status_text = (status_code == 200) ? "OK" :
                              (status_code == 400) ? "Bad Request" :
                              (status_code == 404) ? "Not Found" :
                              (status_code == 500) ? "Internal Server Error" : "Unknown";

    // Costruiamo gli header HTTP dinamici calcolando la Content-Length
    char header[512];
    snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: application/json\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Connection: close\r\n"
        "Content-Length: %zu\r\n"
        "\r\n", 
        status_code, status_text, strlen(json_string));

    // Inviamo prima l'header e poi il corpo JSON
    send(client_socket, header, strlen(header), 0);
    send(client_socket, json_string, strlen(json_string), 0);

    // Pulizia automatica della memoria (fondamentale per evitare memory leak nel server)
    free(json_string);
    cJSON_Delete(json_body);
}