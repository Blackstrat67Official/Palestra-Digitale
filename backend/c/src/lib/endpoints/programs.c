#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "api.h"

#define GOALS  "dimagrimento,massa,tonificazione,resistenza,mobilita,forza"
#define LEVELS "principiante,intermedio,avanzato"

/* Colonne comuni per le liste di programmi (?1 = id dell'utente loggato) */
#define PROGRAM_SUMMARY_COLUMNS \
    "p.id, p.title, p.description, p.goal, p.level, p.duration_weeks, p.sessions_per_week, " \
    "p.price_cents, p.published, p.created_at, p.updated_at, " \
    "u.id AS trainer_id, u.first_name || ' ' || u.last_name AS trainer_name, " \
    "(SELECT ROUND(AVG(rating), 1) FROM feedback f WHERE f.target_type = 'program' AND f.target_id = p.id) AS rating, " \
    "(SELECT COUNT(*) FROM feedback f WHERE f.target_type = 'program' AND f.target_id = p.id) AS rating_count, " \
    "(SELECT COUNT(*) FROM enrollments e WHERE e.program_id = p.id) AS enrolled_count, " \
    "(SELECT COUNT(*) FROM program_days d WHERE d.program_id = p.id) AS days_count, " \
    "EXISTS (SELECT 1 FROM enrollments e WHERE e.program_id = p.id AND e.user_id = ?1) AS enrolled "

/* GET /programs?goal=&level=&max_weeks=&q=&trainer_id= */
void h_programs_list(Ctx *ctx) {
    char goal[32], level[32], max_weeks[8], q[100], trainer[64];
    http_query_param(ctx->req, "goal", goal, sizeof(goal));
    http_query_param(ctx->req, "level", level, sizeof(level));
    http_query_param(ctx->req, "max_weeks", max_weeks, sizeof(max_weeks));
    http_query_param(ctx->req, "q", q, sizeof(q));
    http_query_param(ctx->req, "trainer_id", trainer, sizeof(trainer));

    cJSON *rows = db_rows(ctx->db,
        "SELECT " PROGRAM_SUMMARY_COLUMNS
        "FROM programs p JOIN users u ON u.id = p.trainer_id "
        "WHERE p.published = 1 AND p.archived = 0 "
        "  AND (?2 = '' OR p.goal = ?2) "
        "  AND (?3 = '' OR p.level = ?3) "
        "  AND (?4 = 0 OR p.duration_weeks <= ?4) "
        "  AND (?5 = '' OR p.title LIKE '%' || ?5 || '%' OR p.description LIKE '%' || ?5 || '%') "
        "  AND (?6 = '' OR p.trainer_id = ?6) "
        "ORDER BY p.created_at DESC",
        "sssiss", ctx->user.id, goal, level, atoi(max_weeks), q, trainer);

    if (!rows) { send_server_error(ctx); return; }
    http_send_data(ctx->sock, 200, rows);
}

/* Aggiunge al programma l'elenco dei giorni (e degli esercizi se full = 1) */
static void attach_days(Ctx *ctx, cJSON *program, const char *program_id, int full) {
    cJSON *days = db_rows(ctx->db,
        "SELECT id, position, title, est_minutes, "
        "(SELECT COUNT(*) FROM program_exercises x WHERE x.day_id = d.id) AS exercises_count "
        "FROM program_days d WHERE program_id = ? ORDER BY position", "s", program_id);
    if (!days) days = cJSON_CreateArray();

    if (full) {
        cJSON *day;
        cJSON_ArrayForEach(day, days) {
            const char *day_id = cJSON_GetObjectItem(day, "id")->valuestring;
            cJSON *ex = db_rows(ctx->db,
                "SELECT id, position, name, sets, reps, rest_seconds, notes "
                "FROM program_exercises WHERE day_id = ? ORDER BY position", "s", day_id);
            cJSON_AddItemToObject(day, "exercises", ex ? ex : cJSON_CreateArray());
        }
    }
    cJSON_AddItemToObject(program, "days", days);
}

/* GET /programs/:id */
void h_program_get(Ctx *ctx) {
    const char *id = ctx->params[0];
    cJSON *p = db_row(ctx->db,
        "SELECT " PROGRAM_SUMMARY_COLUMNS ", p.archived "
        "FROM programs p JOIN users u ON u.id = p.trainer_id WHERE p.id = ?2",
        "ss", ctx->user.id, id);
    if (!p) { send_not_found(ctx, "Programma"); return; }

    int is_author   = strcmp(cJSON_GetObjectItem(p, "trainer_id")->valuestring, ctx->user.id) == 0;
    int is_enrolled = cJSON_GetObjectItem(p, "enrolled")->valueint;
    int is_admin    = is_role(ctx, "admin");
    int visible     = cJSON_GetObjectItem(p, "published")->valueint && !cJSON_GetObjectItem(p, "archived")->valueint;

    if (!visible && !is_author && !is_enrolled && !is_admin) {
        cJSON_Delete(p);
        send_not_found(ctx, "Programma");
        return;
    }

    /* Gli esercizi completi si vedono solo dopo l'acquisto (o se sei l'autore) */
    int full = is_author || is_enrolled || is_admin;
    cJSON_AddBoolToObject(p, "can_view_full", full);
    cJSON_AddBoolToObject(p, "is_author", is_author);
    attach_days(ctx, p, id, full);

    cJSON *fb = db_rows(ctx->db,
        "SELECT f.rating, f.comment, f.created_at, u.first_name AS author "
        "FROM feedback f JOIN users u ON u.id = f.user_id "
        "WHERE f.target_type = 'program' AND f.target_id = ? ORDER BY f.created_at DESC LIMIT 20", "s", id);
    cJSON_AddItemToObject(p, "feedback", fb ? fb : cJSON_CreateArray());

    if (is_enrolled) {
        cJSON *mine = db_row(ctx->db,
            "SELECT rating, comment FROM feedback WHERE user_id = ? AND target_type = 'program' AND target_id = ?",
            "ss", ctx->user.id, id);
        cJSON_AddItemToObject(p, "my_feedback", mine ? mine : cJSON_CreateNull());
        cJSON_AddNumberToObject(p, "my_sessions", (double)db_int(ctx->db,
            "SELECT COUNT(*) FROM workout_logs WHERE user_id = ? AND program_id = ?", "ss", ctx->user.id, id));
    }

    http_send_data(ctx->sock, 200, p);
}

/* ------------------------------------------------------------------ */
/*  Creazione / modifica                                               */
/* ------------------------------------------------------------------ */

/* Valida i campi del programma. Ritorna 1 se tutto ok (altrimenti ha gia' risposto 400). */
static int validate_program(Ctx *ctx) {
    if (!require_text(ctx, body_str(ctx, "title"), "Titolo", 3, 120)) return 0;
    const char *desc = body_str(ctx, "description");
    if (desc && !require_text(ctx, desc, "Descrizione", 0, 2000)) return 0;
    if (!require_one_of(ctx, body_str(ctx, "goal"), "goal", GOALS)) return 0;
    if (!require_one_of(ctx, body_str(ctx, "level"), "level", LEVELS)) return 0;
    if (!require_range(ctx, body_int(ctx, "duration_weeks", 0), "Durata (settimane)", 1, 52)) return 0;
    if (!require_range(ctx, body_int(ctx, "sessions_per_week", 3), "Sessioni a settimana", 1, 7)) return 0;
    if (!require_range(ctx, body_int(ctx, "price_cents", 0), "Prezzo", 0, 100000)) return 0;

    cJSON *days = cJSON_GetObjectItem(ctx->body, "days");
    if (!cJSON_IsArray(days) || cJSON_GetArraySize(days) < 1) {
        http_send_error(ctx->sock, 400, "Il programma deve avere almeno un giorno di allenamento");
        return 0;
    }
    if (cJSON_GetArraySize(days) > 14) {
        http_send_error(ctx->sock, 400, "Massimo 14 giorni di allenamento per programma");
        return 0;
    }

    cJSON *day;
    cJSON_ArrayForEach(day, days) {
        cJSON *t = cJSON_GetObjectItem(day, "title");
        if (!cJSON_IsString(t) || !require_text(ctx, t->valuestring, "Titolo del giorno", 1, 80)) {
            if (!cJSON_IsString(t)) http_send_error(ctx->sock, 400, "Ogni giorno deve avere un titolo");
            return 0;
        }
        cJSON *ex = cJSON_GetObjectItem(day, "exercises");
        if (!cJSON_IsArray(ex) || cJSON_GetArraySize(ex) < 1) {
            http_send_error(ctx->sock, 400, "Ogni giorno deve avere almeno un esercizio");
            return 0;
        }
        if (cJSON_GetArraySize(ex) > 30) {
            http_send_error(ctx->sock, 400, "Massimo 30 esercizi per giorno");
            return 0;
        }
        cJSON *e;
        cJSON_ArrayForEach(e, ex) {
            cJSON *name = cJSON_GetObjectItem(e, "name");
            if (!cJSON_IsString(name) || !*name->valuestring) {
                http_send_error(ctx->sock, 400, "Ogni esercizio deve avere un nome");
                return 0;
            }
            if (!require_text(ctx, name->valuestring, "Nome esercizio", 1, 80)) return 0;
        }
    }
    return 1;
}

static int json_int_in(cJSON *obj, const char *key, int def, int min, int max) {
    cJSON *v = cJSON_GetObjectItem(obj, key);
    int n = cJSON_IsNumber(v) ? v->valueint : def;
    return n < min ? min : (n > max ? max : n);
}

static const char *json_str_in(cJSON *obj, const char *key, const char *def) {
    cJSON *v = cJSON_GetObjectItem(obj, key);
    return cJSON_IsString(v) ? v->valuestring : def;
}

/* Scrive giorni ed esercizi (dentro una transazione gia' aperta) */
static int save_days(Ctx *ctx, const char *program_id) {
    db_exec(ctx->db, "DELETE FROM program_days WHERE program_id = ?", "s", program_id);

    cJSON *days = cJSON_GetObjectItem(ctx->body, "days");
    cJSON *day;
    int pos = 0;
    cJSON_ArrayForEach(day, days) {
        char day_id[37];
        db_new_id(day_id);
        if (db_exec(ctx->db,
                "INSERT INTO program_days (id, program_id, position, title, est_minutes) VALUES (?, ?, ?, ?, ?)",
                "ssisi", day_id, program_id, pos++, json_str_in(day, "title", ""),
                json_int_in(day, "est_minutes", 45, 5, 300)) != SQLITE_OK) return 0;

        cJSON *e;
        int epos = 0;
        cJSON_ArrayForEach(e, cJSON_GetObjectItem(day, "exercises")) {
            char ex_id[37];
            db_new_id(ex_id);
            char reps[24];
            snprintf(reps, sizeof(reps), "%s", json_str_in(e, "reps", "10"));
            char notes[300];
            snprintf(notes, sizeof(notes), "%s", json_str_in(e, "notes", ""));
            if (db_exec(ctx->db,
                    "INSERT INTO program_exercises (id, day_id, position, name, sets, reps, rest_seconds, notes) "
                    "VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
                    "ssisisis", ex_id, day_id, epos++, json_str_in(e, "name", ""),
                    json_int_in(e, "sets", 3, 1, 20), reps,
                    json_int_in(e, "rest_seconds", 60, 0, 900), notes) != SQLITE_OK) return 0;
        }
    }
    return 1;
}

/* POST /programs */
void h_program_create(Ctx *ctx) {
    if (!validate_program(ctx)) return;

    char id[37];
    db_new_id(id);
    const char *desc = body_str(ctx, "description");

    db_begin(ctx->db);
    int ok = db_exec(ctx->db,
        "INSERT INTO programs (id, trainer_id, title, description, goal, level, duration_weeks, "
        "sessions_per_week, price_cents, published) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
        "ssssssiiii", id, ctx->user.id, body_str(ctx, "title"), desc ? desc : "",
        body_str(ctx, "goal"), body_str(ctx, "level"), body_int(ctx, "duration_weeks", 4),
        body_int(ctx, "sessions_per_week", 3), body_int(ctx, "price_cents", 0),
        body_int(ctx, "published", 1) ? 1 : 0) == SQLITE_OK
        && save_days(ctx, id);

    if (!ok) { db_rollback(ctx->db); send_server_error(ctx); return; }
    db_commit(ctx->db);

    snprintf(ctx->params[0], sizeof(ctx->params[0]), "%s", id);
    cJSON *res = cJSON_CreateObject();
    cJSON_AddStringToObject(res, "id", id);
    http_send_data(ctx->sock, 201, res);
}

static int owns_program(Ctx *ctx, const char *id) {
    return db_int(ctx->db, "SELECT COUNT(*) FROM programs WHERE id = ? AND trainer_id = ? AND archived = 0",
                  "ss", id, ctx->user.id) > 0;
}

/* PUT /programs/:id */
void h_program_update(Ctx *ctx) {
    const char *id = ctx->params[0];
    if (!owns_program(ctx, id)) { send_not_found(ctx, "Programma"); return; }
    if (!validate_program(ctx)) return;

    const char *desc = body_str(ctx, "description");
    db_begin(ctx->db);
    int ok = db_exec(ctx->db,
        "UPDATE programs SET title = ?, description = ?, goal = ?, level = ?, duration_weeks = ?, "
        "sessions_per_week = ?, price_cents = ?, published = ?, updated_at = CURRENT_TIMESTAMP WHERE id = ?",
        "ssssiiiis", body_str(ctx, "title"), desc ? desc : "", body_str(ctx, "goal"), body_str(ctx, "level"),
        body_int(ctx, "duration_weeks", 4), body_int(ctx, "sessions_per_week", 3),
        body_int(ctx, "price_cents", 0), body_int(ctx, "published", 1) ? 1 : 0, id) == SQLITE_OK
        && save_days(ctx, id);

    if (!ok) { db_rollback(ctx->db); send_server_error(ctx); return; }
    db_commit(ctx->db);
    http_send_message(ctx->sock, 200, "Programma aggiornato");
}

/* DELETE /programs/:id  -> archiviazione (chi l'ha acquistato continua a vederlo) */
void h_program_delete(Ctx *ctx) {
    const char *id = ctx->params[0];
    if (!owns_program(ctx, id)) { send_not_found(ctx, "Programma"); return; }
    db_exec(ctx->db, "UPDATE programs SET archived = 1, published = 0 WHERE id = ?", "s", id);
    http_send_message(ctx->sock, 200, "Programma archiviato");
}

/* GET /trainer/programs */
void h_trainer_programs(Ctx *ctx) {
    cJSON *rows = db_rows(ctx->db,
        "SELECT " PROGRAM_SUMMARY_COLUMNS ", "
        "(SELECT COALESCE(SUM(price_paid_cents), 0) FROM enrollments e WHERE e.program_id = p.id) AS revenue_cents "
        "FROM programs p JOIN users u ON u.id = p.trainer_id "
        "WHERE p.trainer_id = ?1 AND p.archived = 0 ORDER BY p.updated_at DESC",
        "s", ctx->user.id);
    if (!rows) { send_server_error(ctx); return; }
    http_send_data(ctx->sock, 200, rows);
}

/* POST /programs/:id/purchase  (pagamento simulato) */
void h_program_purchase(Ctx *ctx) {
    const char *id = ctx->params[0];
    cJSON *p = db_row(ctx->db,
        "SELECT trainer_id, price_cents FROM programs WHERE id = ? AND published = 1 AND archived = 0", "s", id);
    if (!p) { send_not_found(ctx, "Programma"); return; }

    if (db_int(ctx->db, "SELECT COUNT(*) FROM enrollments WHERE user_id = ? AND program_id = ?",
               "ss", ctx->user.id, id) > 0) {
        cJSON_Delete(p);
        http_send_error(ctx->sock, 409, "Hai gia' questo programma");
        return;
    }

    char trainer_id[37];
    snprintf(trainer_id, sizeof(trainer_id), "%s", cJSON_GetObjectItem(p, "trainer_id")->valuestring);
    int price = cJSON_GetObjectItem(p, "price_cents")->valueint;
    cJSON_Delete(p);

    char enr_id[37], link_id[37];
    db_new_id(enr_id);
    db_new_id(link_id);

    db_begin(ctx->db);
    int ok = db_exec(ctx->db,
        "INSERT INTO enrollments (id, user_id, program_id, price_paid_cents) VALUES (?, ?, ?, ?)",
        "sssi", enr_id, ctx->user.id, id, price) == SQLITE_OK
      /* chi acquista un programma diventa automaticamente cliente del trainer */
      && db_exec(ctx->db,
        "INSERT INTO coaching (id, client_id, professional_id, status) VALUES (?, ?, ?, 'active') "
        "ON CONFLICT (client_id, professional_id) DO UPDATE SET status = 'active'",
        "sss", link_id, ctx->user.id, trainer_id) == SQLITE_OK;

    if (!ok) { db_rollback(ctx->db); send_server_error(ctx); return; }
    db_commit(ctx->db);

    cJSON *res = cJSON_CreateObject();
    cJSON_AddStringToObject(res, "enrollment_id", enr_id);
    cJSON_AddNumberToObject(res, "price_paid_cents", price);
    http_send_data(ctx->sock, 201, res);
}

/* GET /me/programs  -> programmi acquistati con avanzamento e prossimo giorno */
void h_my_programs(Ctx *ctx) {
    cJSON *rows = db_rows(ctx->db,
        "SELECT " PROGRAM_SUMMARY_COLUMNS ", e.enrolled_at, e.status AS enrollment_status, "
        "(SELECT COUNT(*) FROM workout_logs w WHERE w.user_id = ?1 AND w.program_id = p.id) AS sessions_done, "
        "p.duration_weeks * p.sessions_per_week AS sessions_total "
        "FROM enrollments e JOIN programs p ON p.id = e.program_id JOIN users u ON u.id = p.trainer_id "
        "WHERE e.user_id = ?1 ORDER BY e.enrolled_at DESC",
        "s", ctx->user.id);
    if (!rows) { send_server_error(ctx); return; }

    /* Prossimo giorno da fare: si va in ordine e si ricomincia dopo l'ultimo */
    cJSON *p;
    cJSON_ArrayForEach(p, rows) {
        int days  = cJSON_GetObjectItem(p, "days_count")->valueint;
        int done  = cJSON_GetObjectItem(p, "sessions_done")->valueint;
        const char *pid = cJSON_GetObjectItem(p, "id")->valuestring;
        cJSON *next = days > 0 ? db_row(ctx->db,
            "SELECT id, title, est_minutes FROM program_days WHERE program_id = ? AND position = ?",
            "si", pid, done % days) : NULL;
        cJSON_AddItemToObject(p, "next_day", next ? next : cJSON_CreateNull());
    }
    http_send_data(ctx->sock, 200, rows);
}
