#ifndef TERMINAL_CONSOLE_H
#define TERMINAL_CONSOLE_H

#include "sqlite3.h"

extern volatile int server_running;

/* Esegue un comando digitato nella console del server */
void console_execute(sqlite3 *db, const char *command, int port);

/* Popola il database con utenti e dati dimostrativi (demo.c) */
void demo_seed(sqlite3 *db);

#endif /* TERMINAL_CONSOLE_H */
