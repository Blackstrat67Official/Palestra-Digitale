#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "api.h"

/* GET /nutrition/plans  -> cliente: i suoi piani | nutrizionista: i piani che ha creato */
void h_plans_list(Ctx *ctx) {
    cJSON *rows;
    if (is_role(ctx, "client")) {
        rows = db_rows(ctx->db,
            "SELECT n.id, n.title, n.description, n.daily_kcal, n.active, n.created_at, n.updated_at, "
            "u.id AS nutritionist_id, u.first_name || ' ' || u.last_name AS nutritionist_name, "
            "(SELECT COUNT(*) FROM nutrition_meals m WHERE m.plan_id = n.id) AS meals_count, "
            "(SELECT ROUND(AVG(score)) FROM nutrition_adherence a WHERE a.plan_id = n.id AND a.day >= date('now', '-6 days')) AS adherence_7d, "
            "(SELECT score FROM nutrition_adherence a WHERE a.plan_id = n.id AND a.day = date('now')) AS today_score "
            "FROM nutrition_plans n JOIN users u ON u.id = n.nutritionist_id "
            "WHERE n.client_id = ? ORDER BY n.active DESC, n.updated_at DESC",
            "s", ctx->user.id);
    } else {
        rows = db_rows(ctx->db,
            "SELECT n.id, n.title, n.description, n.daily_kcal, n.active, n.created_at, n.updated_at, "
            "u.id AS client_id, u.first_name || ' ' || u.last_name AS client_name, "
            "(SELECT COUNT(*) FROM nutrition_meals m WHERE m.plan_id = n.id) AS meals_count, "
            "(SELECT ROUND(AVG(score)) FROM nutrition_adherence a WHERE a.plan_id = n.id AND a.day >= date('now', '-6 days')) AS adherence_7d "
            "FROM nutrition_plans n JOIN users u ON u.id = n.client_id "
            "WHERE n.nutritionist_id = ? ORDER BY n.active DESC, n.updated_at DESC",
            "s", ctx->user.id);
    }
    if (!rows) { send_server_error(ctx); return; }
    http_send_data(ctx->sock, 200, rows);
}

/* GET /nutrition/plans/:id */
void h_plan_get(Ctx *ctx) {
    const char *id = ctx->params[0];
    cJSON *p = db_row(ctx->db,
        "SELECT n.id, n.title, n.description, n.daily_kcal, n.active, n.created_at, n.updated_at, "
        "n.client_id, n.nutritionist_id, "
        "c.first_name || ' ' || c.last_name AS client_name, "
        "u.first_name || ' ' || u.last_name AS nutritionist_name "
        "FROM nutrition_plans n JOIN users u ON u.id = n.nutritionist_id JOIN users c ON c.id = n.client_id "
        "WHERE n.id = ?", "s", id);
    if (!p) { send_not_found(ctx, "Piano"); return; }

    const char *client_id = cJSON_GetObjectItem(p, "client_id")->valuestring;
    const char *nutr_id   = cJSON_GetObjectItem(p, "nutritionist_id")->valuestring;
    if (!is_role(ctx, "admin") && strcmp(client_id, ctx->user.id) != 0 && strcmp(nutr_id, ctx->user.id) != 0) {
        cJSON_Delete(p);
        send_not_found(ctx, "Piano");
        return;
    }

    cJSON *meals = db_rows(ctx->db,
        "SELECT id, position, name, description, kcal FROM nutrition_meals WHERE plan_id = ? ORDER BY position",
        "s", id);
    cJSON_AddItemToObject(p, "meals", meals ? meals : cJSON_CreateArray());

    cJSON *adh = db_rows(ctx->db,
        "SELECT day, score, note FROM nutrition_adherence WHERE plan_id = ? AND day >= date('now', '-13 days') ORDER BY day",
        "s", id);
    cJSON_AddItemToObject(p, "adherence", adh ? adh : cJSON_CreateArray());

    cJSON *fb = db_row(ctx->db,
        "SELECT rating, comment, created_at FROM feedback WHERE target_type = 'nutrition' AND target_id = ? AND user_id = ?",
        "ss", id, client_id);
    cJSON_AddItemToObject(p, "feedback", fb ? fb : cJSON_CreateNull());

    http_send_data(ctx->sock, 200, p);
}

static int validate_plan(Ctx *ctx) {
    if (!require_text(ctx, body_str(ctx, "title"), "Titolo", 3, 120)) return 0;
    const char *d = body_str(ctx, "description");
    if (d && !require_text(ctx, d, "Descrizione", 0, 3000)) return 0;
    int kcal = body_int(ctx, "daily_kcal", 0);
    if (kcal && !require_range(ctx, kcal, "Calorie giornaliere", 800, 6000)) return 0;

    cJSON *meals = cJSON_GetObjectItem(ctx->body, "meals");
    if (meals && !cJSON_IsArray(meals)) {
        http_send_error(ctx->sock, 400, "'meals' deve essere una lista");
        return 0;
    }
    if (cJSON_GetArraySize(meals) > 12) {
        http_send_error(ctx->sock, 400, "Massimo 12 pasti per piano");
        return 0;
    }
    cJSON *m;
    cJSON_ArrayForEach(m, meals) {
        cJSON *name = cJSON_GetObjectItem(m, "name");
        if (!cJSON_IsString(name) || !*name->valuestring) {
            http_send_error(ctx->sock, 400, "Ogni pasto deve avere un nome");
            return 0;
        }
        if (!require_text(ctx, name->valuestring, "Nome pasto", 1, 60)) return 0;
        cJSON *desc = cJSON_GetObjectItem(m, "description");
        if (cJSON_IsString(desc) && !require_text(ctx, desc->valuestring, "Descrizione pasto", 0, 1000)) return 0;
    }
    return 1;
}

static int save_meals(Ctx *ctx, const char *plan_id) {
    db_exec(ctx->db, "DELETE FROM nutrition_meals WHERE plan_id = ?", "s", plan_id);
    cJSON *m;
    int pos = 0;
    cJSON_ArrayForEach(m, cJSON_GetObjectItem(ctx->body, "meals")) {
        char id[37];
        db_new_id(id);
        cJSON *desc = cJSON_GetObjectItem(m, "description");
        cJSON *kcal = cJSON_GetObjectItem(m, "kcal");
        int k = cJSON_IsNumber(kcal) ? kcal->valueint : 0;
        if (k < 0 || k > 3000) k = 0;
        if (db_exec(ctx->db,
                "INSERT INTO nutrition_meals (id, plan_id, position, name, description, kcal) VALUES (?, ?, ?, ?, ?, NULLIF(?, 0))",
                "ssissi", id, plan_id, pos++, cJSON_GetObjectItem(m, "name")->valuestring,
                cJSON_IsString(desc) ? desc->valuestring : "", k) != SQLITE_OK) return 0;
    }
    return 1;
}

/* POST /nutrition/plans { client_id, title, description, daily_kcal, meals: [{name, description, kcal}] } */
void h_plan_create(Ctx *ctx) {
    const char *client_id = body_str(ctx, "client_id");
    if (!client_id || !has_active_link(ctx->db, client_id, ctx->user.id)) {
        http_send_error(ctx->sock, 403, "Puoi creare piani solo per i tuoi clienti attivi");
        return;
    }
    if (!validate_plan(ctx)) return;

    char id[37];
    db_new_id(id);
    const char *d = body_str(ctx, "description");

    db_begin(ctx->db);
    /* un solo piano attivo per cliente da parte dello stesso nutrizionista */
    db_exec(ctx->db, "UPDATE nutrition_plans SET active = 0 WHERE client_id = ? AND nutritionist_id = ?",
            "ss", client_id, ctx->user.id);
    int ok = db_exec(ctx->db,
        "INSERT INTO nutrition_plans (id, nutritionist_id, client_id, title, description, daily_kcal) "
        "VALUES (?, ?, ?, ?, ?, NULLIF(?, 0))",
        "sssssi", id, ctx->user.id, client_id, body_str(ctx, "title"), d ? d : "",
        body_int(ctx, "daily_kcal", 0)) == SQLITE_OK && save_meals(ctx, id);

    if (!ok) { db_rollback(ctx->db); send_server_error(ctx); return; }
    db_commit(ctx->db);

    cJSON *res = cJSON_CreateObject();
    cJSON_AddStringToObject(res, "id", id);
    http_send_data(ctx->sock, 201, res);
}

/* PUT /nutrition/plans/:id */
void h_plan_update(Ctx *ctx) {
    const char *id = ctx->params[0];
    if (db_int(ctx->db, "SELECT COUNT(*) FROM nutrition_plans WHERE id = ? AND nutritionist_id = ?",
               "ss", id, ctx->user.id) == 0) {
        send_not_found(ctx, "Piano");
        return;
    }
    if (!validate_plan(ctx)) return;

    const char *d = body_str(ctx, "description");
    db_begin(ctx->db);
    int ok = db_exec(ctx->db,
        "UPDATE nutrition_plans SET title = ?, description = ?, daily_kcal = NULLIF(?, 0), active = ?, "
        "updated_at = CURRENT_TIMESTAMP WHERE id = ?",
        "ssiis", body_str(ctx, "title"), d ? d : "", body_int(ctx, "daily_kcal", 0),
        body_int(ctx, "active", 1) ? 1 : 0, id) == SQLITE_OK && save_meals(ctx, id);

    if (!ok) { db_rollback(ctx->db); send_server_error(ctx); return; }
    db_commit(ctx->db);
    http_send_message(ctx->sock, 200, "Piano aggiornato");
}

/* GET /nutrition/tips?client_id=  */
void h_tips_list(Ctx *ctx) {
    cJSON *rows;
    if (is_role(ctx, "client")) {
        rows = db_rows(ctx->db,
            "SELECT t.id, t.tip_date, t.text, t.created_at, u.first_name || ' ' || u.last_name AS author "
            "FROM nutrition_tips t JOIN users u ON u.id = t.nutritionist_id "
            "WHERE t.client_id = ? ORDER BY t.tip_date DESC, t.created_at DESC LIMIT 30",
            "s", ctx->user.id);
    } else {
        char client_id[64];
        http_query_param(ctx->req, "client_id", client_id, sizeof(client_id));
        rows = db_rows(ctx->db,
            "SELECT t.id, t.tip_date, t.text, t.created_at, t.client_id, u.first_name || ' ' || u.last_name AS client_name "
            "FROM nutrition_tips t JOIN users u ON u.id = t.client_id "
            "WHERE t.nutritionist_id = ?1 AND (?2 = '' OR t.client_id = ?2) "
            "ORDER BY t.tip_date DESC, t.created_at DESC LIMIT 50",
            "ss", ctx->user.id, client_id);
    }
    if (!rows) { send_server_error(ctx); return; }
    http_send_data(ctx->sock, 200, rows);
}

/* POST /nutrition/tips { client_id, text, tip_date? } */
void h_tip_create(Ctx *ctx) {
    const char *client_id = body_str(ctx, "client_id");
    const char *text      = body_str(ctx, "text");
    const char *tip_date  = body_str(ctx, "tip_date");

    if (!client_id || !has_active_link(ctx->db, client_id, ctx->user.id)) {
        http_send_error(ctx->sock, 403, "Puoi inviare consigli solo ai tuoi clienti attivi");
        return;
    }
    if (!require_text(ctx, text, "Consiglio", 3, 600)) return;
    if (tip_date && *tip_date && db_int(ctx->db, "SELECT date(?) IS NOT NULL", "s", tip_date) == 0) {
        http_send_error(ctx->sock, 400, "Data non valida (formato AAAA-MM-GG)");
        return;
    }

    char id[37];
    db_new_id(id);
    int rc = db_exec(ctx->db,
        "INSERT INTO nutrition_tips (id, nutritionist_id, client_id, tip_date, text) "
        "VALUES (?, ?, ?, COALESCE(date(NULLIF(?, '')), date('now')), ?)",
        "sssss", id, ctx->user.id, client_id, tip_date ? tip_date : "", text);
    if (rc != SQLITE_OK) { send_server_error(ctx); return; }
    http_send_message(ctx->sock, 201, "Consiglio inviato");
}

/* POST /nutrition/adherence { plan_id, score (0-100), day?, note? } */
void h_adherence_save(Ctx *ctx) {
    const char *plan_id = body_str(ctx, "plan_id");
    const char *day     = body_str(ctx, "day");
    const char *note    = body_str(ctx, "note");
    int score = body_int(ctx, "score", -1);

    if (!plan_id || db_int(ctx->db, "SELECT COUNT(*) FROM nutrition_plans WHERE id = ? AND client_id = ?",
                           "ss", plan_id, ctx->user.id) == 0) {
        send_not_found(ctx, "Piano");
        return;
    }
    if (!require_range(ctx, score, "Aderenza", 0, 100)) return;
    if (note && !require_text(ctx, note, "Nota", 0, 300)) return;

    /* si puo' compilare solo oggi o i 6 giorni precedenti */
    if (day && *day) {
        if (db_int(ctx->db, "SELECT date(?1) IS NOT NULL AND date(?1) <= date('now') AND date(?1) >= date('now', '-6 days')",
                   "s", day) == 0) {
            http_send_error(ctx->sock, 400, "Puoi registrare l'aderenza solo per gli ultimi 7 giorni");
            return;
        }
    }

    char id[37];
    db_new_id(id);
    int rc = db_exec(ctx->db,
        "INSERT INTO nutrition_adherence (id, user_id, plan_id, day, score, note) "
        "VALUES (?, ?, ?, COALESCE(date(NULLIF(?, '')), date('now')), ?, ?) "
        "ON CONFLICT (user_id, plan_id, day) DO UPDATE SET score = excluded.score, note = excluded.note",
        "ssssis", id, ctx->user.id, plan_id, day ? day : "", score, note ? note : "");
    if (rc != SQLITE_OK) { send_server_error(ctx); return; }
    http_send_message(ctx->sock, 200, "Aderenza registrata");
}
