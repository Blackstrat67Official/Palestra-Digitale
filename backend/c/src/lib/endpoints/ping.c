#include <stdio.h>
#include "ping.h"
#include "../../cJSON.h"     // Includiamo cJSON
#include "../utils/json.h"   // Includiamo la nostra nuova utility

void handle_ping_endpoint(SOCKET client_socket) {
    // 1. Creiamo l'oggetto JSON: {"status": "success", "message": "pong"}
    cJSON *response = cJSON_CreateObject();
    cJSON_AddStringToObject(response, "status", "success");
    cJSON_AddStringToObject(response, "message", "pong");

    // 2. Passiamo il socket, il codice HTTP (200 = OK) e il nostro JSON alla utility
    send_json_response(client_socket, 200, response);
}