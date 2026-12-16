#ifndef TERMINAL_SQL_H
#define TERMINAL_SQL_H

#include "sqlite3.h"

// Esegue una query SQL e stampa i risultati a schermo
void execute_sql_command(sqlite3 *db, const char *query);

#endif // TERMINAL_SQL_H