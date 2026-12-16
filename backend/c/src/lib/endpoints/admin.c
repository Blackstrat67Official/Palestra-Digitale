#include <stdio.h>
#include <string.h>
#include "api.h"

/* GET /admin/stats */
void h_admin_stats(Ctx *ctx) {
    cJSON *s = db_row(ctx->db,
        "SELECT "
        "(SELECT COUNT(*) FROM users) AS users_total, "
        "(SELECT COUNT(*) FROM users WHERE role = 'client') AS clients, "
        "(SELECT COUNT(*) FROM users WHERE role = 'trainer') AS trainers, "
        "(SELECT COUNT(*) FROM users WHERE role = 'nutritionist') AS nutritionists, "
        "(SELECT COUNT(*) FROM users WHERE role IN ('trainer','nutritionist') AND approved = 0) AS pending_professionals, "
        "(SELECT COUNT(*) FROM users WHERE registration_date >= datetime('now', '-7 days')) AS new_users_7d, "
        "(SELECT COUNT(*) FROM programs WHERE archived = 0) AS programs, "
        "(SELECT COUNT(*) FROM enrollments) AS enrollments, "
        "(SELECT COALESCE(SUM(price_paid_cents), 0) FROM enrollments) AS revenue_cents, "
        "(SELECT COUNT(*) FROM nutrition_plans WHERE active = 1) AS active_plans, "
        "(SELECT COUNT(*) FROM workout_logs) AS workouts_total, "
        "(SELECT COUNT(*) FROM workout_logs WHERE completed_at >= datetime('now', '-7 days')) AS workouts_7d, "
        "(SELECT COUNT(*) FROM messages) AS messages_total, "
        "(SELECT ROUND(AVG(rating), 1) FROM feedback) AS avg_rating",
        "");
    if (!s) { send_server_error(ctx); return; }

    /* Iscrizioni per settimana (ultime 8) */
    cJSON *weeks = cJSON_CreateArray();
    for (int i = 7; i >= 0; i--) {
        char offset[24];
        snprintf(offset, sizeof(offset), "-%d days", i * 7);
        cJSON *row = db_row(ctx->db,
            "SELECT date('now', 'weekday 0', '-6 days', ?1) AS week_start, "
            "(SELECT COUNT(*) FROM users WHERE registration_date >= date('now', 'weekday 0', '-6 days', ?1) "
            "  AND registration_date < date('now', 'weekday 0', '-6 days', ?1, '+7 days')) AS signups, "
            "(SELECT COUNT(*) FROM workout_logs WHERE completed_at >= date('now', 'weekday 0', '-6 days', ?1) "
            "  AND completed_at < date('now', 'weekday 0', '-6 days', ?1, '+7 days')) AS workouts",
            "s", offset);
        if (row) cJSON_AddItemToArray(weeks, row);
    }
    cJSON_AddItemToObject(s, "weeks", weeks);
    http_send_data(ctx->sock, 200, s);
}

/* GET /admin/users?q=&role=&pending=1 */
void h_admin_users(Ctx *ctx) {
    char q[100], role[20], pending[4];
    http_query_param(ctx->req, "q", q, sizeof(q));
    http_query_param(ctx->req, "role", role, sizeof(role));
    http_query_param(ctx->req, "pending", pending, sizeof(pending));

    cJSON *rows = db_rows(ctx->db,
        "SELECT id, username, first_name, last_name, email, role, approved, specialty, registration_date "
        "FROM users WHERE (?1 = '' OR username LIKE '%' || ?1 || '%' OR email LIKE '%' || ?1 || '%' "
        "   OR first_name || ' ' || last_name LIKE '%' || ?1 || '%') "
        "AND (?2 = '' OR role = ?2) AND (?3 = '' OR approved = 0) "
        "ORDER BY approved, registration_date DESC LIMIT 300",
        "sss", q, role, strcmp(pending, "1") == 0 ? "1" : "");
    if (!rows) { send_server_error(ctx); return; }
    http_send_data(ctx->sock, 200, rows);
}

/* PUT /admin/users/:id { approved?: 0|1, role?: "..." } */
void h_admin_user_update(Ctx *ctx) {
    const char *id = ctx->params[0];
    if (db_int(ctx->db, "SELECT COUNT(*) FROM users WHERE id = ?", "s", id) == 0) {
        send_not_found(ctx, "Utente");
        return;
    }
    if (strcmp(id, ctx->user.id) == 0) {
        http_send_error(ctx->sock, 400, "Non puoi modificare il tuo stesso account da qui");
        return;
    }

    const char *role = body_str(ctx, "role");
    if (role && !require_one_of(ctx, role, "role", "client,trainer,nutritionist,admin")) return;
    int approved = body_has(ctx, "approved") ? (body_int(ctx, "approved", 1) ? 1 : 0) : -1;

    if (role) db_exec(ctx->db, "UPDATE users SET role = ? WHERE id = ?", "ss", role, id);
    if (approved >= 0) {
        db_exec(ctx->db, "UPDATE users SET approved = ? WHERE id = ?", "is", approved, id);
        /* chi viene sospeso perde subito le sessioni aperte */
        if (!approved) db_exec(ctx->db, "DELETE FROM sessions WHERE user_id = ?", "s", id);
    }
    http_send_message(ctx->sock, 200, "Utente aggiornato");
}
