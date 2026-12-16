#ifndef DB_H
#define DB_H

#include "../../sqlite3.h"
#include "../../cJSON.h"

/*
 * Helper per usare SQLite in modo compatto e sicuro (sempre con parametri '?').
 *
 * La stringa fmt descrive i parametri passati dopo, uno per carattere:
 *   's'  stringa  (const char*, NULL diventa NULL in SQL)
 *   'i'  intero   (int)
 *   'd'  decimale (double)
 *
 * Esempio:
 *   cJSON *rows = db_rows(db, "SELECT id, title FROM programs WHERE level = ?", "s", "principiante");
 *
 * Le colonne diventano chiavi JSON con il loro nome (usate "AS nome" per rinominarle).
 */

int    db_open(const char *path, sqlite3 **out);

cJSON *db_rows(sqlite3 *db, const char *sql, const char *fmt, ...); /* array JSON, NULL se errore     */
cJSON *db_row (sqlite3 *db, const char *sql, const char *fmt, ...); /* oggetto JSON, NULL se nessuna riga */
int    db_exec(sqlite3 *db, const char *sql, const char *fmt, ...); /* SQLITE_OK se ok                  */
long long db_int(sqlite3 *db, const char *sql, const char *fmt, ...); /* prima colonna della prima riga, 0 se nulla */
double db_double(sqlite3 *db, const char *sql, const char *fmt, ...);

/* Transazioni */
void db_begin(sqlite3 *db);
void db_commit(sqlite3 *db);
void db_rollback(sqlite3 *db);

/* Genera un identificativo UUID v4 (36 caratteri + '\0') con il generatore casuale di SQLite */
void db_new_id(char out[37]);

#endif /* DB_H */
