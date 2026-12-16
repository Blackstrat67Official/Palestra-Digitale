#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sqlite3.h"
#include "lib/terminal/sql.h"

#include "lib/endpoints/ping.h"
#include "lib/endpoints/users.h"

// --- Gestione Cross-Platform per Socket e Thread ---
#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h> // Thread nativi di Windows
    typedef int socklen_t;
#else
    #include <sys/socket.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <pthread.h> // Thread nativi di Linux/Mac
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
    typedef int SOCKET;
#endif

#define PORT 8089
#define BUFFER_SIZE 4096

volatile int server_running = 1;
sqlite3 *db;

void get_current_time(char *buffer, int size) {
    time_t rawtime;
    struct tm *timeinfo;
    time(&rawtime);
    timeinfo = localtime(&rawtime);
    strftime(buffer, size, "%Y-%m-%d %H:%M:%S", timeinfo);
}

void init_db() {
    int rc = sqlite3_open("gym.db", &db);
    if (rc) {
        fprintf(stderr, "Errore nell'apertura del DB: %s\n", sqlite3_errmsg(db));
        exit(1);
    }
    printf("[SISTEMA] Database SQLite 'gym.db' aperto con successo.\n");
}

// --- Gestione Lettura e Scrittura Client (Routing) ---
void handle_client(SOCKET client_socket, const char *client_ip) {
    char buffer[BUFFER_SIZE];
    int bytes_read = recv(client_socket, buffer, BUFFER_SIZE - 1, 0);
    
    if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        
        char first_line[256] = "Sconosciuta";
        char *newline = strstr(buffer, "\r\n");
        if (newline) {
            int len = newline - buffer;
            if (len < sizeof(first_line)) {
                strncpy(first_line, buffer, len);
                first_line[len] = '\0';
            }
        }
        
        char time_str[64];
        get_current_time(time_str, sizeof(time_str));
        printf("\n[%s] LOG IP: %s | Richiesta: %s\n> ", time_str, client_ip, first_line);
        fflush(stdout);

        // FIX SCOPE: Dichiarato allo stesso livello degli if-else del routing
        char *body = strstr(buffer, "\r\n\r\n");
        if (body) {
            body += 4; // Salta i 4 caratteri \r\n\r\n
        } else {
            body = ""; // Se non c'è, stringa vuota
        }

        char method[16], path[256];
        if (sscanf(first_line, "%15s %255s", method, path) == 2) {
            
            // Gestione PREFLIGHT CORS
            if (strcmp(method, "OPTIONS") == 0) {
                const char *cors_response = 
                    "HTTP/1.1 204 No Content\r\n"
                    "Access-Control-Allow-Origin: *\r\n"
                    "Access-Control-Allow-Methods: POST, GET, OPTIONS\r\n"
                    "Access-Control-Allow-Headers: Content-Type\r\n"
                    "Connection: close\r\n\r\n";
                send(client_socket, cors_response, strlen(cors_response), 0);
            }
            // Endpoint PING
            else if (strcmp(path, "/ping") == 0) {
                handle_ping_endpoint(client_socket);
            } 
            // Endpoint LOGIN
            else if (strcmp(path, "/login") == 0 && strcmp(method, "POST") == 0) {
                handle_login_endpoint(client_socket, db, body); // body ora è visibile!
            }
            // Endpoint REGISTER
            else if (strcmp(path, "/register") == 0 && strcmp(method, "POST") == 0) {
                handle_register_endpoint(client_socket, db, body); // body ora è visibile!
            }
            // 404 Non Trovato
            else {
                const char *http_response = 
                    "HTTP/1.1 404 Not Found\r\n"
                    "Content-Type: application/json\r\n"
                    "Access-Control-Allow-Origin: *\r\n"
                    "Connection: close\r\n\r\n"
                    "{\"status\": \"error\", \"message\": \"Endpoint inesistente\"}";
                send(client_socket, http_response, strlen(http_response), 0);
            }
        }
    }
    closesocket(client_socket);
}

// --- Thread in Background: Ascolto di Rete ---
// Firma diversa in base al sistema operativo
#ifdef _WIN32
DWORD WINAPI server_loop(LPVOID arg) {
#else
void *server_loop(void *arg) {
#endif

    SOCKET server_socket, client_socket;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_addr_len = sizeof(client_addr);

#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        printf("Errore WSAStartup.\n");
        return 0; // Windows si aspetta un intero come ritorno del thread
    }
#endif

    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket == INVALID_SOCKET) {
        perror("Errore creazione socket");
        #ifdef _WIN32
        return 0;
        #else
        return NULL;
        #endif
    }

#ifndef _WIN32
    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY; 
    server_addr.sin_port = htons(PORT);

    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        perror("Errore bind");
        closesocket(server_socket);
        #ifdef _WIN32
        return 0;
        #else
        return NULL;
        #endif
    }

    if (listen(server_socket, 10) == SOCKET_ERROR) {
        perror("Errore listen");
        closesocket(server_socket);
        #ifdef _WIN32
        return 0;
        #else
        return NULL;
        #endif
    }

    printf("[SISTEMA] Server in ascolto sulla porta %d...\n", PORT);

    while (server_running) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(server_socket, &readfds);

        struct timeval timeout;
        timeout.tv_sec = 1; 
        timeout.tv_usec = 0;

        int activity = select(server_socket + 1, &readfds, NULL, NULL, &timeout);

        if (activity > 0 && FD_ISSET(server_socket, &readfds)) {
            client_socket = accept(server_socket, (struct sockaddr *)&client_addr, &client_addr_len);
            if (client_socket != INVALID_SOCKET) {
                char client_ip[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
                handle_client(client_socket, client_ip);
            }
        }
    }

    closesocket(server_socket);
#ifdef _WIN32
    WSACleanup();
    return 0;
#else
    return NULL;
#endif
}

// --- Thread Principale: Console Comandi ---
int main() {
    printf("==================================================\n");
    printf("   GYM BACKEND SERVER - Console Amministrazione\n");
    printf("==================================================\n");
    
    init_db();

    // Avvio del thread cross-platform
#ifdef _WIN32
    HANDLE server_thread = CreateThread(NULL, 0, server_loop, NULL, 0, NULL);
    if (server_thread == NULL) {
        printf("Errore avvio thread server su Windows\n");
        return 1;
    }
#else
    pthread_t server_thread;
    if (pthread_create(&server_thread, NULL, server_loop, NULL) != 0) {
        perror("Errore avvio thread server su Linux/Mac");
        return 1;
    }
#endif

    printf("Digita 'help' per i comandi.\n");

    char command[512];
    while (server_running) {
        printf("\n> ");
        if (fgets(command, sizeof(command), stdin) != NULL) {
            command[strcspn(command, "\r\n")] = 0; 
            
            if (strlen(command) == 0) continue;

            if (strcmp(command, "quit") == 0 || strcmp(command, "exit") == 0) {
                printf("[CONSOLE] Chiusura del server in corso...\n");
                server_running = 0; 
            } else if (strcmp(command, "status") == 0) {
                printf("[CONSOLE] Sistema ONLINE. In ascolto sulla porta %d.\n", PORT);
            } else if (strncmp(command, "sql ", 4) == 0) {
                const char *query = command + 4;
                execute_sql_command(db, query);
            } else if (strcmp(command, "sql") == 0) {
                printf("[CONSOLE] Errore di sintassi. Usa: sql <la_tua_query>\n");
            } else if (strcmp(command, "help") == 0) {
                printf("[CONSOLE] Comandi disponibili:\n");
                printf("          status - Mostra lo stato del server\n");
                printf("          sql    - Esegue una query. Es: sql CREATE TABLE test(id INT);\n");
                printf("          quit   - Spegne il server in modo sicuro\n");
            } else {
                printf("[CONSOLE] Comando non riconosciuto: '%s'. Digita 'help'.\n", command);
            }
        }
    }

    // Chiusura sicura del thread cross-platform
#ifdef _WIN32
    WaitForSingleObject(server_thread, INFINITE);
    CloseHandle(server_thread);
#else
    pthread_join(server_thread, NULL);
#endif

    sqlite3_close(db);
    printf("[SISTEMA] Arresto completato.\n");

    return 0;
}