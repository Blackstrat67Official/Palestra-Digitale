#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "api.h"

/*
 * Chat tra cliente e professionista.
 * Si puo' scrivere solo a chi ha un percorso attivo con te (o, per l'admin, a chiunque).
 * Il frontend chiede i messaggi nuovi ogni pochi secondi passando ?after=<ultimo id>.
 */

static int can_chat(Ctx *ctx, const char *other_id) {
    if (is_role(ctx, "admin")) return 1;
    return db_int(ctx->db,
        "SELECT COUNT(*) FROM coaching WHERE status = 'active' AND "
        "((client_id = ?1 AND professional_id = ?2) OR (client_id = ?2 AND professional_id = ?1))",
        "ss", ctx->user.id, other_id) > 0
        /* chiunque puo' rispondere all'admin */
        || db_int(ctx->db, "SELECT COUNT(*) FROM users WHERE id = ? AND role = 'admin'", "s", other_id) > 0;
}

/* GET /messages  -> elenco conversazioni (contatti attivi + chi ti ha scritto) */
void h_threads(Ctx *ctx) {
    cJSON *rows = db_rows(ctx->db,
        "SELECT u.id, u.first_name, u.last_name, u.role, "
        "(SELECT body FROM messages m WHERE (m.sender_id = u.id AND m.receiver_id = ?1) "
        "   OR (m.sender_id = ?1 AND m.receiver_id = u.id) ORDER BY m.id DESC LIMIT 1) AS last_body, "
        "(SELECT created_at FROM messages m WHERE (m.sender_id = u.id AND m.receiver_id = ?1) "
        "   OR (m.sender_id = ?1 AND m.receiver_id = u.id) ORDER BY m.id DESC LIMIT 1) AS last_at, "
        "(SELECT COUNT(*) FROM messages m WHERE m.sender_id = u.id AND m.receiver_id = ?1 AND m.read_at IS NULL) AS unread "
        "FROM users u WHERE u.id IN ("
        "   SELECT professional_id FROM coaching WHERE client_id = ?1 AND status = 'active' "
        "   UNION SELECT client_id FROM coaching WHERE professional_id = ?1 AND status = 'active' "
        "   UNION SELECT sender_id FROM messages WHERE receiver_id = ?1 "
        "   UNION SELECT receiver_id FROM messages WHERE sender_id = ?1) "
        "ORDER BY last_at IS NULL, last_at DESC, u.first_name",
        "s", ctx->user.id);
    if (!rows) { send_server_error(ctx); return; }
    http_send_data(ctx->sock, 200, rows);
}

/* GET /messages/:user_id?after=<id> */
void h_messages_get(Ctx *ctx) {
    const char *other = ctx->params[0];
    char after_s[24];
    http_query_param(ctx->req, "after", after_s, sizeof(after_s));
    int after = atoi(after_s);

    cJSON *rows = db_rows(ctx->db,
        "SELECT * FROM (SELECT id, sender_id, body, created_at, read_at, (sender_id = ?1) AS mine "
        "FROM messages WHERE id > ?3 AND ((sender_id = ?1 AND receiver_id = ?2) OR (sender_id = ?2 AND receiver_id = ?1)) "
        "ORDER BY id DESC LIMIT 200) ORDER BY id",
        "ssi", ctx->user.id, other, after);
    if (!rows) { send_server_error(ctx); return; }

    /* segna come letti i messaggi ricevuti */
    db_exec(ctx->db,
        "UPDATE messages SET read_at = CURRENT_TIMESTAMP WHERE sender_id = ? AND receiver_id = ? AND read_at IS NULL",
        "ss", other, ctx->user.id);

    http_send_data(ctx->sock, 200, rows);
}

/* POST /messages { to, body } */
void h_message_send(Ctx *ctx) {
    const char *to   = body_str(ctx, "to");
    const char *body = body_str(ctx, "body");

    if (!to || strcmp(to, ctx->user.id) == 0) { http_send_error(ctx->sock, 400, "Destinatario non valido"); return; }
    if (!require_text(ctx, body, "Messaggio", 1, 2000)) return;
    if (!can_chat(ctx, to)) {
        http_send_error(ctx->sock, 403, "Puoi scrivere solo ai professionisti o ai clienti con cui hai un percorso attivo");
        return;
    }

    int rc = db_exec(ctx->db, "INSERT INTO messages (sender_id, receiver_id, body) VALUES (?, ?, ?)",
                     "sss", ctx->user.id, to, body);
    if (rc != SQLITE_OK) { send_server_error(ctx); return; }

    cJSON *msg = db_row(ctx->db,
        "SELECT id, sender_id, body, created_at, read_at, 1 AS mine FROM messages WHERE id = ?",
        "i", (int)sqlite3_last_insert_rowid(ctx->db));
    http_send_data(ctx->sock, 201, msg);
}
