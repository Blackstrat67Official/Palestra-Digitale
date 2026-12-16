#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "api.h"

/* GET /professionals?role=trainer|nutritionist */
void h_professionals_list(Ctx *ctx) {
    char role[20];
    http_query_param(ctx->req, "role", role, sizeof(role));

    cJSON *rows = db_rows(ctx->db,
        "SELECT u.id, u.first_name, u.last_name, u.role, u.bio, u.specialty, u.gender, "
        "(SELECT COUNT(*) FROM programs p WHERE p.trainer_id = u.id AND p.published = 1 AND p.archived = 0) AS programs_count, "
        "(SELECT COUNT(*) FROM coaching c WHERE c.professional_id = u.id AND c.status = 'active') AS clients_count, "
        "(SELECT ROUND(AVG(f.rating), 1) FROM feedback f JOIN programs p ON p.id = f.target_id "
        "   WHERE f.target_type = 'program' AND p.trainer_id = u.id) AS rating, "
        "(SELECT c.status FROM coaching c WHERE c.professional_id = u.id AND c.client_id = ?1) AS my_link_status, "
        "(SELECT c.id FROM coaching c WHERE c.professional_id = u.id AND c.client_id = ?1) AS my_link_id "
        "FROM users u WHERE u.role IN ('trainer','nutritionist') AND u.approved = 1 "
        "AND (?2 = '' OR u.role = ?2) ORDER BY clients_count DESC, u.first_name",
        "ss", ctx->user.id, role);
    if (!rows) { send_server_error(ctx); return; }
    http_send_data(ctx->sock, 200, rows);
}

/* POST /coaching { professional_id }  -> richiesta del cliente */
void h_coaching_request(Ctx *ctx) {
    const char *pro_id = body_str(ctx, "professional_id");
    if (!pro_id || db_int(ctx->db,
            "SELECT COUNT(*) FROM users WHERE id = ? AND role IN ('trainer','nutritionist') AND approved = 1",
            "s", pro_id) == 0) {
        send_not_found(ctx, "Professionista");
        return;
    }

    cJSON *existing = db_row(ctx->db, "SELECT id, status FROM coaching WHERE client_id = ? AND professional_id = ?",
                             "ss", ctx->user.id, pro_id);
    if (existing) {
        const char *status = cJSON_GetObjectItem(existing, "status")->valuestring;
        if (strcmp(status, "ended") != 0) {
            cJSON_Delete(existing);
            http_send_error(ctx->sock, 409, "Hai gia' una richiesta o un percorso attivo con questo professionista");
            return;
        }
        db_exec(ctx->db, "UPDATE coaching SET status = 'pending', created_at = CURRENT_TIMESTAMP WHERE id = ?",
                "s", cJSON_GetObjectItem(existing, "id")->valuestring);
        cJSON_Delete(existing);
    } else {
        char id[37];
        db_new_id(id);
        if (db_exec(ctx->db, "INSERT INTO coaching (id, client_id, professional_id) VALUES (?, ?, ?)",
                    "sss", id, ctx->user.id, pro_id) != SQLITE_OK) {
            send_server_error(ctx);
            return;
        }
    }
    http_send_message(ctx->sock, 201, "Richiesta inviata! Il professionista dovra' accettarla.");
}

/*
 * GET /coaching
 *  - cliente:        i suoi professionisti
 *  - professionista: i suoi clienti con le statistiche principali
 */
void h_coaching_list(Ctx *ctx) {
    cJSON *rows;
    if (is_role(ctx, "client")) {
        rows = db_rows(ctx->db,
            "SELECT c.id, c.status, c.created_at, u.id AS professional_id, u.first_name, u.last_name, "
            "u.role, u.specialty, u.bio "
            "FROM coaching c JOIN users u ON u.id = c.professional_id "
            "WHERE c.client_id = ? AND c.status != 'ended' ORDER BY c.status, u.first_name",
            "s", ctx->user.id);
    } else {
        rows = db_rows(ctx->db,
            "SELECT c.id, c.status, c.created_at, u.id AS client_id, u.first_name, u.last_name, u.gender, "
            "(SELECT COUNT(*) FROM workout_logs w WHERE w.user_id = u.id AND w.completed_at >= datetime('now', '-30 days')) AS workouts_30d, "
            "(SELECT MAX(completed_at) FROM workout_logs w WHERE w.user_id = u.id) AS last_workout, "
            "(SELECT ROUND(AVG(score)) FROM nutrition_adherence a WHERE a.user_id = u.id AND a.day >= date('now', '-29 days')) AS adherence_30d, "
            "(SELECT COUNT(*) FROM enrollments e JOIN programs p ON p.id = e.program_id "
            "   WHERE e.user_id = u.id AND p.trainer_id = ?1) AS my_programs, "
            "(SELECT COUNT(*) FROM nutrition_plans n WHERE n.client_id = u.id AND n.nutritionist_id = ?1 AND n.active = 1) AS my_plans "
            "FROM coaching c JOIN users u ON u.id = c.client_id "
            "WHERE c.professional_id = ?1 AND c.status != 'ended' "
            "ORDER BY c.status DESC, u.first_name",
            "s", ctx->user.id);
    }
    if (!rows) { send_server_error(ctx); return; }
    http_send_data(ctx->sock, 200, rows);
}

/* POST /coaching/:id/accept */
void h_coaching_accept(Ctx *ctx) {
    if (db_int(ctx->db, "SELECT COUNT(*) FROM coaching WHERE id = ? AND professional_id = ? AND status = 'pending'",
               "ss", ctx->params[0], ctx->user.id) == 0) {
        send_not_found(ctx, "Richiesta");
        return;
    }
    db_exec(ctx->db, "UPDATE coaching SET status = 'active' WHERE id = ?", "s", ctx->params[0]);
    http_send_message(ctx->sock, 200, "Richiesta accettata");
}

/* POST /coaching/:id/end  (puo' chiuderlo sia il cliente che il professionista) */
void h_coaching_end(Ctx *ctx) {
    if (db_int(ctx->db, "SELECT COUNT(*) FROM coaching WHERE id = ?1 AND (client_id = ?2 OR professional_id = ?2)",
               "ss", ctx->params[0], ctx->user.id) == 0) {
        send_not_found(ctx, "Collegamento");
        return;
    }
    db_exec(ctx->db, "UPDATE coaching SET status = 'ended' WHERE id = ?", "s", ctx->params[0]);
    http_send_message(ctx->sock, 200, "Percorso concluso");
}

/* GET /pro/clients/:id  -> scheda progressi di un cliente */
void h_pro_client_detail(Ctx *ctx) {
    const char *client_id = ctx->params[0];
    int admin = is_role(ctx, "admin");

    if (!admin && !has_active_link(ctx->db, client_id, ctx->user.id)) {
        http_send_error(ctx->sock, 403, "Questo utente non e' tra i tuoi clienti attivi");
        return;
    }

    cJSON *c = db_row(ctx->db,
        "SELECT id, first_name, last_name, gender, bio, registration_date FROM users WHERE id = ? AND role = 'client'",
        "s", client_id);
    if (!c) { send_not_found(ctx, "Cliente"); return; }

    /*
     * Partecipazione = allenamenti delle ultime 4 settimane / allenamenti previsti dai programmi attivi.
     * Frequenza      = media degli allenamenti a settimana nelle ultime 4 settimane.
     */
    cJSON *stats = db_row(ctx->db,
        "SELECT "
        "(SELECT COUNT(*) FROM workout_logs WHERE user_id = ?1) AS total_workouts, "
        "(SELECT COUNT(*) FROM workout_logs WHERE user_id = ?1 AND completed_at >= datetime('now', '-28 days')) AS workouts_28d, "
        "(SELECT COALESCE(SUM(duration_minutes), 0) FROM workout_logs WHERE user_id = ?1 AND completed_at >= datetime('now', '-28 days')) AS minutes_28d, "
        "(SELECT ROUND(AVG(effort), 1) FROM workout_logs WHERE user_id = ?1 AND completed_at >= datetime('now', '-28 days')) AS avg_effort_28d, "
        "(SELECT COALESCE(SUM(p.sessions_per_week), 0) * 4 FROM enrollments e JOIN programs p ON p.id = e.program_id "
        "   WHERE e.user_id = ?1 AND e.status = 'active') AS planned_28d, "
        "(SELECT MAX(completed_at) FROM workout_logs WHERE user_id = ?1) AS last_workout, "
        "(SELECT ROUND(AVG(score)) FROM nutrition_adherence WHERE user_id = ?1 AND day >= date('now', '-29 days')) AS adherence_30d",
        "s", client_id);

    if (stats) {
        int done    = cJSON_GetObjectItem(stats, "workouts_28d")->valueint;
        int planned = cJSON_GetObjectItem(stats, "planned_28d")->valueint;
        double freq = done / 4.0;
        int participation = planned > 0 ? (int)(100.0 * done / planned + 0.5) : -1;
        if (participation > 100) participation = 100;
        cJSON_AddNumberToObject(stats, "frequency_per_week", ((int)(freq * 10 + 0.5)) / 10.0);
        if (participation >= 0) cJSON_AddNumberToObject(stats, "participation_pct", participation);
        else                    cJSON_AddNullToObject(stats, "participation_pct");
        cJSON_AddItemToObject(c, "stats", stats);
    }

    cJSON_AddItemToObject(c, "weeks", weekly_series(ctx->db, client_id, 8));

    cJSON *logs = db_rows(ctx->db,
        "SELECT w.title, w.duration_minutes, w.effort, w.notes, w.completed_at, p.title AS program_title "
        "FROM workout_logs w LEFT JOIN programs p ON p.id = w.program_id "
        "WHERE w.user_id = ? ORDER BY w.completed_at DESC LIMIT 20", "s", client_id);
    cJSON_AddItemToObject(c, "recent_workouts", logs ? logs : cJSON_CreateArray());

    cJSON *programs = db_rows(ctx->db,
        "SELECT p.id, p.title, p.sessions_per_week, p.duration_weeks, e.status, e.enrolled_at, "
        "(SELECT COUNT(*) FROM workout_logs w WHERE w.user_id = ?1 AND w.program_id = p.id) AS sessions_done, "
        "p.duration_weeks * p.sessions_per_week AS sessions_total "
        "FROM enrollments e JOIN programs p ON p.id = e.program_id WHERE e.user_id = ?1 "
        "ORDER BY e.enrolled_at DESC", "s", client_id);
    cJSON_AddItemToObject(c, "programs", programs ? programs : cJSON_CreateArray());

    cJSON *plans = db_rows(ctx->db,
        "SELECT n.id, n.title, n.daily_kcal, n.active, n.updated_at, "
        "u.first_name || ' ' || u.last_name AS nutritionist_name, "
        "(SELECT ROUND(AVG(score)) FROM nutrition_adherence a WHERE a.plan_id = n.id AND a.day >= date('now', '-6 days')) AS adherence_7d "
        "FROM nutrition_plans n JOIN users u ON u.id = n.nutritionist_id WHERE n.client_id = ? "
        "ORDER BY n.active DESC, n.updated_at DESC", "s", client_id);
    cJSON_AddItemToObject(c, "plans", plans ? plans : cJSON_CreateArray());

    cJSON *adherence = db_rows(ctx->db,
        "SELECT day, ROUND(AVG(score)) AS score FROM nutrition_adherence "
        "WHERE user_id = ? AND day >= date('now', '-13 days') GROUP BY day ORDER BY day", "s", client_id);
    cJSON_AddItemToObject(c, "adherence_14d", adherence ? adherence : cJSON_CreateArray());

    http_send_data(ctx->sock, 200, c);
}

/* GET /pro/feedback  -> feedback ricevuti su programmi (trainer) o piani (nutrizionista) */
void h_pro_feedback(Ctx *ctx) {
    cJSON *rows = db_rows(ctx->db,
        "SELECT f.rating, f.comment, f.created_at, f.target_type, u.first_name || ' ' || u.last_name AS author, "
        "COALESCE(p.title, n.title) AS target_title "
        "FROM feedback f JOIN users u ON u.id = f.user_id "
        "LEFT JOIN programs p ON f.target_type = 'program' AND p.id = f.target_id "
        "LEFT JOIN nutrition_plans n ON f.target_type = 'nutrition' AND n.id = f.target_id "
        "WHERE p.trainer_id = ?1 OR n.nutritionist_id = ?1 ORDER BY f.created_at DESC LIMIT 50",
        "s", ctx->user.id);
    if (!rows) { send_server_error(ctx); return; }
    http_send_data(ctx->sock, 200, rows);
}
