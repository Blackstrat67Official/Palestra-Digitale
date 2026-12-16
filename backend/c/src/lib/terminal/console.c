#include <stdio.h>
#include <string.h>
#include "console.h"
#include "sql.h"
#include "../db/db.h"

static void print_help(void) {
    printf("[CONSOLE] Comandi disponibili:\n");
    printf("          status              Stato del server\n");
    printf("          users               Elenco utenti con ruolo e stato\n");
    printf("          promote <username>  Rende l'utente amministratore\n");
    printf("          approve <username>  Approva un trainer o nutrizionista\n");
    printf("          demo                Crea utenti e dati di esempio (password: demo1234)\n");
    printf("          sql <query>         Esegue una query. Es: sql SELECT username, role FROM users;\n");
    printf("          quit                Spegne il server in modo sicuro\n");
}

static void print_users(sqlite3 *db) {
    cJSON *rows = db_rows(db,
        "SELECT username, role, approved, first_name || ' ' || last_name AS name FROM users ORDER BY role, username", "");
    if (!rows || cJSON_GetArraySize(rows) == 0) {
        printf("[CONSOLE] Nessun utente registrato.\n");
        cJSON_Delete(rows);
        return;
    }
    printf("[CONSOLE] %-24s %-13s %-10s %s\n", "USERNAME", "RUOLO", "STATO", "NOME");
    cJSON *r;
    cJSON_ArrayForEach(r, rows) {
        printf("          %-24s %-13s %-10s %s\n",
            cJSON_GetObjectItem(r, "username")->valuestring,
            cJSON_GetObjectItem(r, "role")->valuestring,
            cJSON_GetObjectItem(r, "approved")->valueint ? "attivo" : "in attesa",
            cJSON_GetObjectItem(r, "name")->valuestring);
    }
    cJSON_Delete(rows);
}

static void set_user(sqlite3 *db, const char *username, const char *sql, const char *ok_msg) {
    if (!*username) { printf("[CONSOLE] Specifica uno username.\n"); return; }
    if (db_int(db, "SELECT COUNT(*) FROM users WHERE username = ?", "s", username) == 0) {
        printf("[CONSOLE] Utente '%s' non trovato.\n", username);
        return;
    }
    db_exec(db, sql, "s", username);
    printf("[CONSOLE] %s: %s\n", ok_msg, username);
}

void console_execute(sqlite3 *db, const char *command, int port) {
    if (strcmp(command, "quit") == 0 || strcmp(command, "exit") == 0) {
        printf("[CONSOLE] Chiusura del server in corso...\n");
        server_running = 0;
    } else if (strcmp(command, "status") == 0) {
        printf("[CONSOLE] Sistema ONLINE su http://localhost:%d  |  utenti: %lld  |  programmi: %lld\n", port,
               db_int(db, "SELECT COUNT(*) FROM users", ""),
               db_int(db, "SELECT COUNT(*) FROM programs WHERE archived = 0", ""));
    } else if (strcmp(command, "users") == 0) {
        print_users(db);
    } else if (strncmp(command, "promote ", 8) == 0) {
        set_user(db, command + 8, "UPDATE users SET role = 'admin', approved = 1 WHERE username = ?",
                 "Ora e' amministratore");
    } else if (strncmp(command, "approve ", 8) == 0) {
        set_user(db, command + 8, "UPDATE users SET approved = 1 WHERE username = ?", "Utente approvato");
    } else if (strcmp(command, "demo") == 0) {
        demo_seed(db);
    } else if (strncmp(command, "sql ", 4) == 0) {
        execute_sql_command(db, command + 4);
    } else if (strcmp(command, "help") == 0) {
        print_help();
    } else {
        printf("[CONSOLE] Comando non riconosciuto: '%s'. Digita 'help'.\n", command);
    }
}
