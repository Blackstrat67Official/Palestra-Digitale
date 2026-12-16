#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "api.h"

/* Inizio della settimana corrente (lunedi') piu' uno spostamento in settimane */
#define WEEK_START "date('now', 'weekday 0', '-6 days')"

/* POST /workouts { program_id?, day_id?, title?, duration_minutes, effort?, notes? } */
void h_workout_create(Ctx *ctx) {
    const char *program_id = body_str(ctx, "program_id");
    const char *day_id     = body_str(ctx, "day_id");
    const char *title      = body_str(ctx, "title");
    const char *notes      = body_str(ctx, "notes");
    int duration = body_int(ctx, "duration_minutes", 0);
    int effort   = body_int(ctx, "effort", 0);

    if (program_id && !*program_id) program_id = NULL;
    if (day_id && !*day_id) day_id = NULL;

    if (!require_range(ctx, duration, "Durata (minuti)", 1, 600)) return;
    if (effort && !require_range(ctx, effort, "Fatica percepita", 1, 10)) return;
    if (notes && !require_text(ctx, notes, "Note", 0, 1000)) return;

    char day_title[100] = "";
    if (program_id) {
        if (db_int(ctx->db, "SELECT COUNT(*) FROM enrollments WHERE user_id = ? AND program_id = ?",
                   "ss", ctx->user.id, program_id) == 0) {
            http_send_error(ctx->sock, 403, "Puoi registrare sessioni solo per i programmi che hai acquistato");
            return;
        }
        if (day_id) {
            cJSON *d = db_row(ctx->db, "SELECT title FROM program_days WHERE id = ? AND program_id = ?",
                              "ss", day_id, program_id);
            if (!d) { send_not_found(ctx, "Giorno del programma"); return; }
            snprintf(day_title, sizeof(day_title), "%s", cJSON_GetObjectItem(d, "title")->valuestring);
            cJSON_Delete(d);
        }
    } else {
        day_id = NULL;
    }

    if (!title || !*title) title = *day_title ? day_title : "Allenamento libero";
    if (!require_text(ctx, title, "Titolo", 1, 100)) return;

    char id[37];
    db_new_id(id);
    int rc = db_exec(ctx->db,
        "INSERT INTO workout_logs (id, user_id, program_id, day_id, title, duration_minutes, effort, notes) "
        "VALUES (?, ?, ?, ?, ?, ?, NULLIF(?, 0), ?)",
        "sssssiis", id, ctx->user.id, program_id, day_id, title, duration, effort, notes ? notes : "");
    if (rc != SQLITE_OK) { send_server_error(ctx); return; }

    /* Se il programma e' stato completato lo segniamo */
    if (program_id) {
        db_exec(ctx->db,
            "UPDATE enrollments SET status = 'completed' WHERE user_id = ?1 AND program_id = ?2 AND "
            "(SELECT COUNT(*) FROM workout_logs WHERE user_id = ?1 AND program_id = ?2) >= "
            "(SELECT duration_weeks * sessions_per_week FROM programs WHERE id = ?2)",
            "ss", ctx->user.id, program_id);
    }

    cJSON *res = cJSON_CreateObject();
    cJSON_AddStringToObject(res, "id", id);
    http_send_data(ctx->sock, 201, res);
}

/* GET /workouts?limit=50 */
void h_workouts_list(Ctx *ctx) {
    char lim[8];
    http_query_param(ctx->req, "limit", lim, sizeof(lim));
    int limit = atoi(lim);
    if (limit <= 0 || limit > 500) limit = 50;

    cJSON *rows = db_rows(ctx->db,
        "SELECT w.id, w.title, w.duration_minutes, w.effort, w.notes, w.completed_at, "
        "w.program_id, p.title AS program_title "
        "FROM workout_logs w LEFT JOIN programs p ON p.id = w.program_id "
        "WHERE w.user_id = ? ORDER BY w.completed_at DESC LIMIT ?",
        "si", ctx->user.id, limit);
    if (!rows) { send_server_error(ctx); return; }
    http_send_data(ctx->sock, 200, rows);
}

/* Serie delle ultime N settimane per un utente: [{week_start, workouts, minutes}, ...] dalla piu' vecchia */
cJSON *weekly_series(sqlite3 *db, const char *user_id, int weeks) {
    cJSON *arr = cJSON_CreateArray();
    for (int i = weeks - 1; i >= 0; i--) {
        char offset[24];
        snprintf(offset, sizeof(offset), "-%d days", i * 7);
        cJSON *row = db_row(db,
            "SELECT date(" WEEK_START ", ?2) AS week_start, COUNT(*) AS workouts, "
            "COALESCE(SUM(duration_minutes), 0) AS minutes FROM workout_logs "
            "WHERE user_id = ?1 AND completed_at >= date(" WEEK_START ", ?2) "
            "AND completed_at < date(" WEEK_START ", ?2, '+7 days')",
            "ss", user_id, offset);
        if (row) cJSON_AddItemToArray(arr, row);
    }
    return arr;
}

/* Giorni consecutivi (fino a oggi o ieri) con almeno un allenamento */
static int current_streak(sqlite3 *db, const char *user_id) {
    cJSON *days = db_rows(db,
        "SELECT DISTINCT date(completed_at) AS d, "
        "CAST(julianday(date('now')) - julianday(date(completed_at)) AS INTEGER) AS ago "
        "FROM workout_logs WHERE user_id = ? ORDER BY d DESC LIMIT 400", "s", user_id);
    int streak = 0, expected = -1;
    cJSON *d;
    cJSON_ArrayForEach(d, days) {
        int ago = cJSON_GetObjectItem(d, "ago")->valueint;
        if (expected == -1) {
            if (ago > 1) break;      /* l'ultimo allenamento e' troppo vecchio */
            expected = ago;
        }
        if (ago != expected) break;
        streak++;
        expected++;
    }
    cJSON_Delete(days);
    return streak;
}

/* GET /me/stats  -> numeri per la dashboard del cliente */
void h_my_stats(Ctx *ctx) {
    const char *uid = ctx->user.id;
    cJSON *s = db_row(ctx->db,
        "SELECT "
        "(SELECT COUNT(*) FROM workout_logs WHERE user_id = ?1) AS total_workouts, "
        "(SELECT COALESCE(SUM(duration_minutes), 0) FROM workout_logs WHERE user_id = ?1) AS total_minutes, "
        "(SELECT COUNT(*) FROM workout_logs WHERE user_id = ?1 AND completed_at >= " WEEK_START ") AS week_workouts, "
        "(SELECT COALESCE(SUM(duration_minutes), 0) FROM workout_logs WHERE user_id = ?1 AND completed_at >= " WEEK_START ") AS week_minutes, "
        "(SELECT COALESCE(SUM(p.sessions_per_week), 0) FROM enrollments e JOIN programs p ON p.id = e.program_id "
        "   WHERE e.user_id = ?1 AND e.status = 'active') AS weekly_goal, "
        "(SELECT COUNT(*) FROM enrollments WHERE user_id = ?1 AND status = 'active') AS active_programs, "
        "(SELECT COUNT(*) FROM nutrition_plans WHERE client_id = ?1 AND active = 1) AS active_plans, "
        "(SELECT ROUND(AVG(score)) FROM nutrition_adherence WHERE user_id = ?1 AND day >= date('now', '-6 days')) AS adherence_7d, "
        "(SELECT COUNT(*) FROM messages WHERE receiver_id = ?1 AND read_at IS NULL) AS unread_messages",
        "s", uid);
    if (!s) { send_server_error(ctx); return; }

    /* Senza programmi attivi l'obiettivo di default e' 3 allenamenti a settimana */
    if (cJSON_GetObjectItem(s, "weekly_goal")->valueint == 0)
        cJSON_ReplaceItemInObject(s, "weekly_goal", cJSON_CreateNumber(3));

    cJSON_AddNumberToObject(s, "streak_days", current_streak(ctx->db, uid));
    cJSON_AddItemToObject(s, "weeks", weekly_series(ctx->db, uid, 8));
    http_send_data(ctx->sock, 200, s);
}
