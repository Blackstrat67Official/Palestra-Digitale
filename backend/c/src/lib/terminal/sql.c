#include <stdio.h>
#include <stdlib.h>
#include "sql.h"

// Funzione di callback chiamata da sqlite3_exec per ogni riga restituita (utile per le SELECT)
static int sql_callback(void *NotUsed, int argc, char **argv, char **azColName) {
    (void)NotUsed;
    for (int i = 0; i < argc; i++) {
        // Stampa "NomeColonna = Valore"
        printf("    %s = %s\n", azColName[i], argv[i] ? argv[i] : "NULL");
    }
    printf("\n");
    return 0; // 0 significa "continua con la prossima riga"
}

void execute_sql_command(sqlite3 *db, const char *query) {
    char *err_msg = 0;
    
    printf("[SQL RUN] Esecuzione: %s\n", query);
    
    // Eseguiamo la query passando la nostra funzione di callback
    int rc = sqlite3_exec(db, query, sql_callback, 0, &err_msg);
    
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[SQL ERRORE] %s\n", err_msg);
        sqlite3_free(err_msg);
    } else {
        printf("[SQL OK] Comando eseguito con successo.\n");
    }
}