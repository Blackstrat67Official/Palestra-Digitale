#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "db.h"

/*
 * Schema completo del database.
 * Viene eseguito ad ogni avvio: "IF NOT EXISTS" lo rende innocuo se le tabelle esistono gia'.
 * Per azzerare il database basta cancellare gym.db e riavviare il server.
 */
static const char *SCHEMA_SQL =
    "PRAGMA foreign_keys = ON;"

    /* Utenti: clienti, trainer, nutrizionisti, amministratori */
    "CREATE TABLE IF NOT EXISTS users ("
    "  id TEXT PRIMARY KEY,"
    "  username TEXT NOT NULL UNIQUE COLLATE NOCASE,"
    "  first_name TEXT NOT NULL DEFAULT '',"
    "  last_name TEXT NOT NULL DEFAULT '',"
    "  email TEXT NOT NULL UNIQUE COLLATE NOCASE,"
    "  password_hash TEXT NOT NULL,"
    "  role TEXT NOT NULL DEFAULT 'client' CHECK (role IN ('client','trainer','nutritionist','admin')),"
    "  approved INTEGER NOT NULL DEFAULT 1,"          /* i professionisti partono a 0 */
    "  gender TEXT NOT NULL DEFAULT 'ND',"
    "  bio TEXT NOT NULL DEFAULT '',"
    "  specialty TEXT NOT NULL DEFAULT '',"
    "  registration_date DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP"
    ");"

    /* Sessioni di login (token Bearer) */
    "CREATE TABLE IF NOT EXISTS sessions ("
    "  token TEXT PRIMARY KEY,"
    "  user_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
    "  expires_at DATETIME NOT NULL"
    ");"

    /* Programmi di allenamento creati dai trainer */
    "CREATE TABLE IF NOT EXISTS programs ("
    "  id TEXT PRIMARY KEY,"
    "  trainer_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  title TEXT NOT NULL,"
    "  description TEXT NOT NULL DEFAULT '',"
    "  goal TEXT NOT NULL,"                 /* dimagrimento, massa, tonificazione, resistenza, mobilita */
    "  level TEXT NOT NULL,"                /* principiante, intermedio, avanzato */
    "  duration_weeks INTEGER NOT NULL,"
    "  sessions_per_week INTEGER NOT NULL DEFAULT 3,"
    "  price_cents INTEGER NOT NULL DEFAULT 0,"
    "  published INTEGER NOT NULL DEFAULT 1,"
    "  archived INTEGER NOT NULL DEFAULT 0,"
    "  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
    "  updated_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP"
    ");"

    "CREATE TABLE IF NOT EXISTS program_days ("
    "  id TEXT PRIMARY KEY,"
    "  program_id TEXT NOT NULL REFERENCES programs(id) ON DELETE CASCADE,"
    "  position INTEGER NOT NULL,"
    "  title TEXT NOT NULL,"
    "  est_minutes INTEGER NOT NULL DEFAULT 45"
    ");"

    "CREATE TABLE IF NOT EXISTS program_exercises ("
    "  id TEXT PRIMARY KEY,"
    "  day_id TEXT NOT NULL REFERENCES program_days(id) ON DELETE CASCADE,"
    "  position INTEGER NOT NULL,"
    "  name TEXT NOT NULL,"
    "  sets INTEGER NOT NULL DEFAULT 3,"
    "  reps TEXT NOT NULL DEFAULT '10',"
    "  rest_seconds INTEGER NOT NULL DEFAULT 60,"
    "  notes TEXT NOT NULL DEFAULT ''"
    ");"

    /* Acquisti / iscrizioni ai programmi (pagamento simulato) */
    "CREATE TABLE IF NOT EXISTS enrollments ("
    "  id TEXT PRIMARY KEY,"
    "  user_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  program_id TEXT NOT NULL REFERENCES programs(id) ON DELETE CASCADE,"
    "  price_paid_cents INTEGER NOT NULL DEFAULT 0,"
    "  status TEXT NOT NULL DEFAULT 'active' CHECK (status IN ('active','completed')),"
    "  enrolled_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
    "  UNIQUE (user_id, program_id)"
    ");"

    /* Sessioni di allenamento svolte (lo storico) */
    "CREATE TABLE IF NOT EXISTS workout_logs ("
    "  id TEXT PRIMARY KEY,"
    "  user_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  program_id TEXT,"
    "  day_id TEXT,"
    "  title TEXT NOT NULL,"
    "  duration_minutes INTEGER NOT NULL,"
    "  effort INTEGER,"                     /* fatica percepita 1-10 */
    "  notes TEXT NOT NULL DEFAULT '',"
    "  completed_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP"
    ");"

    /* Collegamento cliente <-> professionista (trainer o nutrizionista) */
    "CREATE TABLE IF NOT EXISTS coaching ("
    "  id TEXT PRIMARY KEY,"
    "  client_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  professional_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  status TEXT NOT NULL DEFAULT 'pending' CHECK (status IN ('pending','active','ended')),"
    "  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
    "  UNIQUE (client_id, professional_id)"
    ");"

    /* Piani nutrizionali */
    "CREATE TABLE IF NOT EXISTS nutrition_plans ("
    "  id TEXT PRIMARY KEY,"
    "  nutritionist_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  client_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  title TEXT NOT NULL,"
    "  description TEXT NOT NULL DEFAULT '',"
    "  daily_kcal INTEGER,"
    "  active INTEGER NOT NULL DEFAULT 1,"
    "  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
    "  updated_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP"
    ");"

    "CREATE TABLE IF NOT EXISTS nutrition_meals ("
    "  id TEXT PRIMARY KEY,"
    "  plan_id TEXT NOT NULL REFERENCES nutrition_plans(id) ON DELETE CASCADE,"
    "  position INTEGER NOT NULL,"
    "  name TEXT NOT NULL,"
    "  description TEXT NOT NULL DEFAULT '',"
    "  kcal INTEGER"
    ");"

    /* Consigli giornalieri */
    "CREATE TABLE IF NOT EXISTS nutrition_tips ("
    "  id TEXT PRIMARY KEY,"
    "  nutritionist_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  client_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  tip_date DATE NOT NULL DEFAULT (date('now')),"
    "  text TEXT NOT NULL,"
    "  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP"
    ");"

    /* Aderenza giornaliera al piano (0-100%) */
    "CREATE TABLE IF NOT EXISTS nutrition_adherence ("
    "  id TEXT PRIMARY KEY,"
    "  user_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  plan_id TEXT NOT NULL REFERENCES nutrition_plans(id) ON DELETE CASCADE,"
    "  day DATE NOT NULL,"
    "  score INTEGER NOT NULL CHECK (score BETWEEN 0 AND 100),"
    "  note TEXT NOT NULL DEFAULT '',"
    "  UNIQUE (user_id, plan_id, day)"
    ");"

    /* Feedback su programmi e piani */
    "CREATE TABLE IF NOT EXISTS feedback ("
    "  id TEXT PRIMARY KEY,"
    "  user_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  target_type TEXT NOT NULL CHECK (target_type IN ('program','nutrition')),"
    "  target_id TEXT NOT NULL,"
    "  rating INTEGER NOT NULL CHECK (rating BETWEEN 1 AND 5),"
    "  comment TEXT NOT NULL DEFAULT '',"
    "  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
    "  UNIQUE (user_id, target_type, target_id)"
    ");"

    /* Chat */
    "CREATE TABLE IF NOT EXISTS messages ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  sender_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  receiver_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
    "  body TEXT NOT NULL,"
    "  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
    "  read_at DATETIME"
    ");"

    "CREATE INDEX IF NOT EXISTS idx_sessions_user   ON sessions(user_id);"
    "CREATE INDEX IF NOT EXISTS idx_programs_trainer ON programs(trainer_id);"
    "CREATE INDEX IF NOT EXISTS idx_days_program    ON program_days(program_id);"
    "CREATE INDEX IF NOT EXISTS idx_ex_day          ON program_exercises(day_id);"
    "CREATE INDEX IF NOT EXISTS idx_logs_user       ON workout_logs(user_id, completed_at);"
    "CREATE INDEX IF NOT EXISTS idx_coaching_pro    ON coaching(professional_id);"
    "CREATE INDEX IF NOT EXISTS idx_plans_client    ON nutrition_plans(client_id);"
    "CREATE INDEX IF NOT EXISTS idx_feedback_target ON feedback(target_type, target_id);"
    "CREATE INDEX IF NOT EXISTS idx_msg_pair        ON messages(sender_id, receiver_id, id);"
    "CREATE INDEX IF NOT EXISTS idx_msg_receiver    ON messages(receiver_id, read_at);";

/* Controlla se gym.db arriva dalla prima versione (password in chiaro, senza colonna role) */
static int is_legacy_schema(sqlite3 *db) {
    int has_users = (int)db_int(db, "SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name='users'", "");
    if (!has_users) return 0;
    int has_role = (int)db_int(db, "SELECT COUNT(*) FROM pragma_table_info('users') WHERE name='role'", "");
    return !has_role;
}

int db_open(const char *path, sqlite3 **out) {
    if (sqlite3_open(path, out) != SQLITE_OK) {
        fprintf(stderr, "[DB] Errore apertura '%s': %s\n", path, sqlite3_errmsg(*out));
        return 0;
    }
    sqlite3_busy_timeout(*out, 3000);

    if (is_legacy_schema(*out)) {
        fprintf(stderr,
            "[DB] '%s' e' della versione precedente (password in chiaro, nessun ruolo).\n"
            "     Elimina il file e riavvia il server: verra' ricreato vuoto con il nuovo schema.\n", path);
        sqlite3_close(*out);
        return 0;
    }

    char *err = NULL;
    if (sqlite3_exec(*out, SCHEMA_SQL, NULL, NULL, &err) != SQLITE_OK) {
        fprintf(stderr, "[DB] Errore creazione schema: %s\n", err);
        sqlite3_free(err);
        return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ */

static sqlite3_stmt *prepare_va(sqlite3 *db, const char *sql, const char *fmt, va_list ap) {
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        fprintf(stderr, "[DB] Errore SQL: %s\n      Query: %s\n", sqlite3_errmsg(db), sql);
        return NULL;
    }
    for (int i = 0; fmt && fmt[i]; i++) {
        int idx = i + 1;
        switch (fmt[i]) {
            case 's': {
                const char *v = va_arg(ap, const char *);
                if (v) sqlite3_bind_text(stmt, idx, v, -1, SQLITE_TRANSIENT);
                else   sqlite3_bind_null(stmt, idx);
                break;
            }
            case 'i': sqlite3_bind_int(stmt, idx, va_arg(ap, int)); break;
            case 'd': sqlite3_bind_double(stmt, idx, va_arg(ap, double)); break;
            default:
                fprintf(stderr, "[DB] Formato parametro sconosciuto '%c'\n", fmt[i]);
                sqlite3_finalize(stmt);
                return NULL;
        }
    }
    return stmt;
}

static cJSON *row_to_json(sqlite3_stmt *stmt) {
    cJSON *obj = cJSON_CreateObject();
    int cols = sqlite3_column_count(stmt);
    for (int c = 0; c < cols; c++) {
        const char *name = sqlite3_column_name(stmt, c);
        switch (sqlite3_column_type(stmt, c)) {
            case SQLITE_INTEGER: cJSON_AddNumberToObject(obj, name, (double)sqlite3_column_int64(stmt, c)); break;
            case SQLITE_FLOAT:   cJSON_AddNumberToObject(obj, name, sqlite3_column_double(stmt, c)); break;
            case SQLITE_NULL:    cJSON_AddNullToObject(obj, name); break;
            default:             cJSON_AddStringToObject(obj, name, (const char *)sqlite3_column_text(stmt, c)); break;
        }
    }
    return obj;
}

cJSON *db_rows(sqlite3 *db, const char *sql, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    sqlite3_stmt *stmt = prepare_va(db, sql, fmt, ap);
    va_end(ap);
    if (!stmt) return NULL;

    cJSON *arr = cJSON_CreateArray();
    int rc;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) cJSON_AddItemToArray(arr, row_to_json(stmt));
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "[DB] Errore lettura: %s\n", sqlite3_errmsg(db));
        cJSON_Delete(arr);
        arr = NULL;
    }
    sqlite3_finalize(stmt);
    return arr;
}

cJSON *db_row(sqlite3 *db, const char *sql, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    sqlite3_stmt *stmt = prepare_va(db, sql, fmt, ap);
    va_end(ap);
    if (!stmt) return NULL;

    cJSON *obj = NULL;
    if (sqlite3_step(stmt) == SQLITE_ROW) obj = row_to_json(stmt);
    sqlite3_finalize(stmt);
    return obj;
}

int db_exec(sqlite3 *db, const char *sql, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    sqlite3_stmt *stmt = prepare_va(db, sql, fmt, ap);
    va_end(ap);
    if (!stmt) return SQLITE_ERROR;

    int rc = sqlite3_step(stmt);
    if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
        /* i vincoli violati (UNIQUE, CHECK) non sono errori del server: li gestisce chi chiama */
        if ((rc & 0xff) != SQLITE_CONSTRAINT)
            fprintf(stderr, "[DB] Errore esecuzione: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
    return (rc == SQLITE_DONE || rc == SQLITE_ROW) ? SQLITE_OK : rc;
}

long long db_int(sqlite3 *db, const char *sql, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    sqlite3_stmt *stmt = prepare_va(db, sql, fmt, ap);
    va_end(ap);
    if (!stmt) return 0;

    long long v = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) v = sqlite3_column_int64(stmt, 0);
    sqlite3_finalize(stmt);
    return v;
}

double db_double(sqlite3 *db, const char *sql, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    sqlite3_stmt *stmt = prepare_va(db, sql, fmt, ap);
    va_end(ap);
    if (!stmt) return 0;

    double v = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) v = sqlite3_column_double(stmt, 0);
    sqlite3_finalize(stmt);
    return v;
}

void db_begin(sqlite3 *db)    { sqlite3_exec(db, "BEGIN", NULL, NULL, NULL); }
void db_commit(sqlite3 *db)   { sqlite3_exec(db, "COMMIT", NULL, NULL, NULL); }
void db_rollback(sqlite3 *db) { sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL); }

void db_new_id(char out[37]) {
    unsigned char b[16];
    sqlite3_randomness(sizeof(b), b);
    b[6] = (unsigned char)((b[6] & 0x0F) | 0x40); /* versione 4 */
    b[8] = (unsigned char)((b[8] & 0x3F) | 0x80); /* variante RFC 4122 */
    snprintf(out, 37,
        "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
        b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7],
        b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
}
