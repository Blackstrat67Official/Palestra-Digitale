#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <signal.h>

#include "sqlite3.h"
#include "lib/platform.h"
#include "lib/http/http.h"
#include "lib/db/db.h"
#include "lib/endpoints/api.h"
#include "lib/terminal/sql.h"
#include "lib/terminal/console.h"

#define PORT    8089
#define DB_PATH "gym.db"

volatile int server_running = 1;
sqlite3 *db;

/* ------------------------------------------------------------------ */
/*  Mutex: la console e il server usano lo stesso database.           */
/*  Il lock evita che un comando "sql" si mescoli a una richiesta.     */
/* ------------------------------------------------------------------ */
#ifdef _WIN32
static CRITICAL_SECTION db_lock;
static void lock_init(void) { InitializeCriticalSection(&db_lock); }
void db_lock_acquire(void)  { EnterCriticalSection(&db_lock); }
void db_lock_release(void)  { LeaveCriticalSection(&db_lock); }
#else
static pthread_mutex_t db_lock = PTHREAD_MUTEX_INITIALIZER;
static void lock_init(void) { }
void db_lock_acquire(void)  { pthread_mutex_lock(&db_lock); }
void db_lock_release(void)  { pthread_mutex_unlock(&db_lock); }
#endif

static void get_current_time(char *buffer, int size) {
    time_t rawtime;
    time(&rawtime);
    strftime(buffer, size, "%Y-%m-%d %H:%M:%S", localtime(&rawtime));
}

/* ------------------------------------------------------------------ */
/*  Gestione di un client                                              */
/* ------------------------------------------------------------------ */
static void handle_client(SOCKET client_socket, const char *client_ip) {
    HttpRequest req;
    int rc = http_read_request(client_socket, &req);

    if (rc == 0) {
        char time_str[32];
        get_current_time(time_str, sizeof(time_str));
        printf("\n[%s] %s  %s %s%s%s\n> ", time_str, client_ip, req.method, req.path,
               req.query[0] ? "?" : "", req.query);
        fflush(stdout);

        db_lock_acquire();
        api_dispatch(client_socket, db, &req);
        db_lock_release();
        http_free_request(&req);
    } else if (rc > 0) {
        http_send_error(client_socket, rc, rc == 413 ? "Richiesta troppo grande" : "Richiesta HTTP non valida");
    }
    closesocket(client_socket);
}

/* ------------------------------------------------------------------ */
/*  Thread in background: ascolto di rete                              */
/* ------------------------------------------------------------------ */
#ifdef _WIN32
DWORD WINAPI server_loop(LPVOID arg) {
#else
void *server_loop(void *arg) {
#endif
    (void)arg;
    SOCKET server_socket, client_socket;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_addr_len;

#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        printf("Errore WSAStartup.\n");
        return 0;
    }
#endif

    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket == INVALID_SOCKET) {
        perror("Errore creazione socket");
        server_running = 0;
        goto end;
    }

    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        perror("Errore bind (la porta e' gia' occupata?)");
        closesocket(server_socket);
        server_running = 0;
        goto end;
    }
    if (listen(server_socket, 32) == SOCKET_ERROR) {
        perror("Errore listen");
        closesocket(server_socket);
        server_running = 0;
        goto end;
    }

    printf("[SISTEMA] Server in ascolto su http://localhost:%d\n> ", PORT);
    fflush(stdout);

    while (server_running) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(server_socket, &readfds);
        struct timeval timeout = { 1, 0 };

        int activity = select((int)server_socket + 1, &readfds, NULL, NULL, &timeout);
        if (activity > 0 && FD_ISSET(server_socket, &readfds)) {
            client_addr_len = sizeof(client_addr);
            client_socket = accept(server_socket, (struct sockaddr *)&client_addr, &client_addr_len);
            if (client_socket != INVALID_SOCKET) {
                char client_ip[INET_ADDRSTRLEN] = "?";
                inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
                handle_client(client_socket, client_ip);
            }
        }
    }
    closesocket(server_socket);

end:
#ifdef _WIN32
    WSACleanup();
    return 0;
#else
    return NULL;
#endif
}

/* ------------------------------------------------------------------ */
/*  Thread principale: console comandi                                 */
/* ------------------------------------------------------------------ */
int main(void) {
    printf("==================================================\n");
    printf("   PALESTRA DIGITALE - Server API\n");
    printf("==================================================\n");

#ifndef _WIN32
    /* se un browser chiude la connessione mentre rispondiamo il processo non deve morire */
    signal(SIGPIPE, SIG_IGN);
#endif

    if (!db_open(DB_PATH, &db)) return 1;
    printf("[SISTEMA] Database '%s' pronto.\n", DB_PATH);
    lock_init();

    if (db_int(db, "SELECT COUNT(*) FROM users WHERE role = 'admin'", "") == 0) {
        printf("[SISTEMA] Nessun amministratore. Registrati dal sito e poi usa: promote <username>\n");
    }

#ifdef _WIN32
    HANDLE server_thread = CreateThread(NULL, 0, server_loop, NULL, 0, NULL);
    if (server_thread == NULL) {
        printf("Errore avvio thread server su Windows\n");
        return 1;
    }
#else
    pthread_t server_thread;
    if (pthread_create(&server_thread, NULL, server_loop, NULL) != 0) {
        perror("Errore avvio thread server");
        return 1;
    }
#endif

    printf("Digita 'help' per i comandi.\n");

    char command[1024];
    while (server_running) {
        if (fgets(command, sizeof(command), stdin) == NULL) {
            /* stdin chiuso (es. server avviato in background): restiamo in ascolto */
#ifdef _WIN32
            Sleep(1000);
#else
            sleep(1);
#endif
            continue;
        }
        command[strcspn(command, "\r\n")] = 0;
        if (strlen(command) > 0) {
            db_lock_acquire();
            console_execute(db, command, PORT);
            db_lock_release();
        }
        if (server_running) { printf("> "); fflush(stdout); }
    }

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
