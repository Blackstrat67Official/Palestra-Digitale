#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h> // Serve per la generazione UUID
#include "users.h"
#include "../../cJSON.h"
#include "../utils/json.h"
#include "../utils/general.h"

void handle_register_endpoint(SOCKET client_socket, sqlite3 *db, const char *request_body) {
    cJSON *response = cJSON_CreateObject();
    cJSON *json = cJSON_Parse(request_body);
    
    if (!json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "message", "JSON non valido");
        send_json_response(client_socket, 400, response);
        return;
    }

    // Estraiamo tutti i nuovi campi della tabella
    cJSON *username = cJSON_GetObjectItemCaseSensitive(json, "username");
    cJSON *first_name = cJSON_GetObjectItemCaseSensitive(json, "first_name");
    cJSON *last_name = cJSON_GetObjectItemCaseSensitive(json, "last_name");
    cJSON *email = cJSON_GetObjectItemCaseSensitive(json, "email");
    cJSON *password = cJSON_GetObjectItemCaseSensitive(json, "password"); // Hash in futuro
    cJSON *isProfessional = cJSON_GetObjectItemCaseSensitive(json, "isProfessional");
    cJSON *gender = cJSON_GetObjectItemCaseSensitive(json, "gender");

    // Controllo campi minimi obbligatori
    if (!cJSON_IsString(username) || !cJSON_IsString(password) || !cJSON_IsString(email)) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "message", "Campi obbligatori mancanti (username, email, password)");
        send_json_response(client_socket, 400, response);
        cJSON_Delete(json);
        return;
    }

    // Valori di default se il frontend non li invia
    const char *f_name_str = cJSON_IsString(first_name) ? first_name->valuestring : "";
    const char *l_name_str = cJSON_IsString(last_name) ? last_name->valuestring : "";
    const char *gender_str = cJSON_IsString(gender) ? gender->valuestring : "ND";
    
    // Converte isProfessional in 1 o 0 (vero o falso)
    int is_prof_val = (cJSON_IsTrue(isProfessional) || (cJSON_IsNumber(isProfessional) && isProfessional->valueint == 1)) ? 1 : 0;

    // Generiamo la Chiave Primaria UUID
    char user_uuid[37];
    generate_uuid(user_uuid);

    // Inseriamo nel Database usando i parametri (?)
    const char *query = "INSERT INTO users (id, username, first_name, last_name, email, password_hash, isProfessional, isAdmin, gender) VALUES (?, ?, ?, ?, ?, ?, ?, 0, ?);";
    sqlite3_stmt *stmt;
    
    if (sqlite3_prepare_v2(db, query, -1, &stmt, 0) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, user_uuid, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 2, username->valuestring, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 3, f_name_str, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 4, l_name_str, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 5, email->valuestring, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 6, password->valuestring, -1, SQLITE_STATIC); // per ora salviamo in chiaro
        sqlite3_bind_int(stmt, 7, is_prof_val);
        sqlite3_bind_text(stmt, 8, gender_str, -1, SQLITE_STATIC);
        
        if (sqlite3_step(stmt) == SQLITE_DONE) {
            cJSON_AddStringToObject(response, "status", "success");
            cJSON_AddStringToObject(response, "message", "Registrazione completata!");
            send_json_response(client_socket, 200, response);
        } else {
            cJSON_AddStringToObject(response, "status", "error");
            cJSON_AddStringToObject(response, "message", "Username o Email gia' registrati");
            send_json_response(client_socket, 409, response);
        }
        sqlite3_finalize(stmt);
    }
    
    cJSON_Delete(json);
}

void handle_login_endpoint(SOCKET client_socket, sqlite3 *db, const char *request_body) {
    cJSON *response = cJSON_CreateObject();
    cJSON *json = cJSON_Parse(request_body);
    
    if (!json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "message", "JSON non valido");
        send_json_response(client_socket, 400, response);
        return;
    }

    cJSON *username_item = cJSON_GetObjectItemCaseSensitive(json, "username");
    cJSON *password_item = cJSON_GetObjectItemCaseSensitive(json, "password");

    if (!cJSON_IsString(username_item) || !cJSON_IsString(password_item)) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "message", "Username e Password richiesti");
        send_json_response(client_socket, 400, response);
        cJSON_Delete(json);
        return;
    }

    // Estraiamo i dati aggiornati per la sessione frontend
    const char *query = "SELECT id, first_name, last_name, isProfessional, isAdmin, gender FROM users WHERE username = ? AND password_hash = ?;";
    sqlite3_stmt *stmt;
    
    if (sqlite3_prepare_v2(db, query, -1, &stmt, 0) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, username_item->valuestring, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 2, password_item->valuestring, -1, SQLITE_STATIC);
        
        if (sqlite3_step(stmt) == SQLITE_ROW) { 
            cJSON_AddStringToObject(response, "status", "success");
            cJSON_AddStringToObject(response, "message", "Login effettuato!");
            
            cJSON *user_data = cJSON_CreateObject();
            cJSON_AddStringToObject(user_data, "id", (const char *)sqlite3_column_text(stmt, 0));
            cJSON_AddStringToObject(user_data, "first_name", (const char *)sqlite3_column_text(stmt, 1));
            cJSON_AddStringToObject(user_data, "last_name", (const char *)sqlite3_column_text(stmt, 2));
            cJSON_AddNumberToObject(user_data, "isProfessional", sqlite3_column_int(stmt, 3));
            cJSON_AddNumberToObject(user_data, "isAdmin", sqlite3_column_int(stmt, 4));
            cJSON_AddStringToObject(user_data, "gender", (const char *)sqlite3_column_text(stmt, 5));
            
            cJSON_AddItemToObject(response, "user", user_data);
            send_json_response(client_socket, 200, response);
        } else {
            cJSON_AddStringToObject(response, "status", "error");
            cJSON_AddStringToObject(response, "message", "Credenziali errate");
            send_json_response(client_socket, 401, response);
        }
        sqlite3_finalize(stmt);
    }
    
    cJSON_Delete(json);
}