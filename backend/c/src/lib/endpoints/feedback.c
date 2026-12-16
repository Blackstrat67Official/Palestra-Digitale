#include <stdio.h>
#include <string.h>
#include "api.h"

/* POST /feedback { target_type: "program"|"nutrition", target_id, rating 1-5, comment } */
void h_feedback_save(Ctx *ctx) {
    const char *type    = body_str(ctx, "target_type");
    const char *target  = body_str(ctx, "target_id");
    const char *comment = body_str(ctx, "comment");
    int rating = body_int(ctx, "rating", 0);

    if (!require_one_of(ctx, type, "target_type", "program,nutrition")) return;
    if (!require_range(ctx, rating, "Voto", 1, 5)) return;
    if (comment && !require_text(ctx, comment, "Commento", 0, 1000)) return;
    if (!target) { http_send_error(ctx->sock, 400, "target_id obbligatorio"); return; }

    /* Si puo' recensire solo cio' che si e' usato davvero */
    int allowed = strcmp(type, "program") == 0
        ? db_int(ctx->db, "SELECT COUNT(*) FROM enrollments WHERE user_id = ? AND program_id = ?", "ss", ctx->user.id, target) > 0
        : db_int(ctx->db, "SELECT COUNT(*) FROM nutrition_plans WHERE client_id = ? AND id = ?", "ss", ctx->user.id, target) > 0;
    if (!allowed) {
        http_send_error(ctx->sock, 403, "Puoi lasciare un feedback solo su programmi o piani che stai seguendo");
        return;
    }

    char id[37];
    db_new_id(id);
    int rc = db_exec(ctx->db,
        "INSERT INTO feedback (id, user_id, target_type, target_id, rating, comment) VALUES (?, ?, ?, ?, ?, ?) "
        "ON CONFLICT (user_id, target_type, target_id) DO UPDATE SET "
        "rating = excluded.rating, comment = excluded.comment, created_at = CURRENT_TIMESTAMP",
        "ssssis", id, ctx->user.id, type, target, rating, comment ? comment : "");
    if (rc != SQLITE_OK) { send_server_error(ctx); return; }
    http_send_message(ctx->sock, 200, "Grazie per il tuo feedback!");
}

/* GET /feedback?target_type=program&target_id=... */
void h_feedback_list(Ctx *ctx) {
    char type[16], target[64];
    http_query_param(ctx->req, "target_type", type, sizeof(type));
    http_query_param(ctx->req, "target_id", target, sizeof(target));

    /* i feedback sui piani alimentari sono privati */
    if (strcmp(type, "program") != 0) {
        http_send_error(ctx->sock, 400, "Sono consultabili solo i feedback sui programmi (target_type=program)");
        return;
    }
    cJSON *rows = db_rows(ctx->db,
        "SELECT f.rating, f.comment, f.created_at, u.first_name AS author "
        "FROM feedback f JOIN users u ON u.id = f.user_id "
        "WHERE f.target_type = 'program' AND f.target_id = ? ORDER BY f.created_at DESC LIMIT 100",
        "s", target);
    if (!rows) { send_server_error(ctx); return; }
    http_send_data(ctx->sock, 200, rows);
}
