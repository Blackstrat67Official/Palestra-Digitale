#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "api.h"

#define USER_COLUMNS \
    "id, username, first_name, last_name, email, role, approved, gender, bio, specialty, registration_date"

void h_ping(Ctx *ctx) {
    http_send_message(ctx->sock, 200, "pong");
}

static int valid_username(const char *u) {
    size_t n = strlen(u);
    if (n < 3 || n > 32) return 0;
    for (size_t i = 0; i < n; i++)
        if (!isalnum((unsigned char)u[i]) && u[i] != '.' && u[i] != '_' && u[i] != '-') return 0;
    return 1;
}

static int valid_email(const char *e) {
    const char *at = strchr(e, '@');
    if (!at || at == e || strchr(at + 1, '@')) return 0;
    const char *dot = strrchr(at, '.');
    return dot && dot > at + 1 && dot[1] != '\0' && strlen(e) <= 254 && !strchr(e, ' ');
}

/* POST /register */
void h_register(Ctx *ctx) {
    const char *username   = body_str(ctx, "username");
    const char *email      = body_str(ctx, "email");
    const char *password   = body_str(ctx, "password");
    const char *first_name = body_str(ctx, "first_name");
    const char *last_name  = body_str(ctx, "last_name");
    const char *gender     = body_str(ctx, "gender");
    const char *role       = body_str(ctx, "role");
    const char *specialty  = body_str(ctx, "specialty");

    if (!role) role = "client";
    if (!gender || !*gender) gender = "ND";
    if (!specialty) specialty = "";

    if (!require_text(ctx, first_name, "Nome", 1, 50)) return;
    if (!require_text(ctx, last_name, "Cognome", 1, 50)) return;
    if (!username || !valid_username(username)) {
        http_send_error(ctx->sock, 400, "Lo username deve avere 3-32 caratteri: lettere, numeri, punto, trattino o underscore");
        return;
    }
    if (!email || !valid_email(email)) {
        http_send_error(ctx->sock, 400, "Indirizzo email non valido");
        return;
    }
    if (!require_text(ctx, password, "Password", 8, 128)) return;
    if (!require_one_of(ctx, role, "role", "client,trainer,nutritionist")) return;
    if (!require_one_of(ctx, gender, "gender", "M,F,ND,Altro")) return;
    if (!require_text(ctx, specialty, "Specializzazione", 0, 120)) return;

    if (db_int(ctx->db, "SELECT COUNT(*) FROM users WHERE username = ?", "s", username) > 0) {
        http_send_error(ctx->sock, 409, "Questo username e' gia' in uso");
        return;
    }
    if (db_int(ctx->db, "SELECT COUNT(*) FROM users WHERE email = ?", "s", email) > 0) {
        http_send_error(ctx->sock, 409, "Esiste gia' un account con questa email");
        return;
    }

    char id[37], hash[160];
    db_new_id(id);
    auth_hash_password(password, hash);
    int approved = strcmp(role, "client") == 0 ? 1 : 0; /* i professionisti li approva l'admin */

    int rc = db_exec(ctx->db,
        "INSERT INTO users (id, username, first_name, last_name, email, password_hash, role, approved, gender, specialty) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
        "sssssssiss", id, username, first_name, last_name, email, hash, role, approved, gender, specialty);

    if (rc != SQLITE_OK) { send_server_error(ctx); return; }

    http_send_message(ctx->sock, 201, approved
        ? "Registrazione completata!"
        : "Registrazione completata! Il profilo professionale sara' attivo dopo l'approvazione dell'amministratore.");
}

/* POST /login  { "username": "...", "password": "..." }  (username oppure email) */
void h_login(Ctx *ctx) {
    const char *username = body_str(ctx, "username");
    const char *password = body_str(ctx, "password");

    if (!username || !password || !*username || !*password) {
        http_send_error(ctx->sock, 400, "Username e password sono obbligatori");
        return;
    }

    cJSON *row = db_row(ctx->db,
        "SELECT id, password_hash, (role = 'client' AND approved = 0) AS suspended "
        "FROM users WHERE username = ? OR email = ?", "ss", username, username);

    const char *stored = row ? cJSON_GetObjectItem(row, "password_hash")->valuestring : NULL;
    int ok = stored && auth_verify_password(password, stored);
    if (!ok) {
        cJSON_Delete(row);
        http_send_error(ctx->sock, 401, "Credenziali errate");
        return;
    }
    if (cJSON_GetObjectItem(row, "suspended")->valueint) {
        cJSON_Delete(row);
        http_send_error(ctx->sock, 403, "Il tuo account e' stato sospeso dall'amministratore");
        return;
    }

    char user_id[37];
    snprintf(user_id, sizeof(user_id), "%s", cJSON_GetObjectItem(row, "id")->valuestring);
    cJSON_Delete(row);

    char token[65];
    if (!auth_create_session(ctx->db, user_id, token)) { send_server_error(ctx); return; }

    cJSON *user = db_row(ctx->db, "SELECT " USER_COLUMNS " FROM users WHERE id = ?", "s", user_id);
    cJSON *data = cJSON_CreateObject();
    cJSON_AddStringToObject(data, "token", token);
    cJSON_AddItemToObject(data, "user", user ? user : cJSON_CreateNull());
    http_send_data(ctx->sock, 200, data);
}

/* POST /logout */
void h_logout(Ctx *ctx) {
    auth_delete_session(ctx->db, ctx->req->authorization);
    http_send_message(ctx->sock, 200, "Logout effettuato");
}

/* GET /me */
void h_me_get(Ctx *ctx) {
    cJSON *user = db_row(ctx->db, "SELECT " USER_COLUMNS " FROM users WHERE id = ?", "s", ctx->user.id);
    if (!user) { send_not_found(ctx, "Utente"); return; }
    http_send_data(ctx->sock, 200, user);
}

/* PUT /me  { first_name, last_name, bio, specialty, gender, current_password, new_password } */
void h_me_update(Ctx *ctx) {
    const char *first_name = body_str(ctx, "first_name");
    const char *last_name  = body_str(ctx, "last_name");
    const char *bio        = body_str(ctx, "bio");
    const char *specialty  = body_str(ctx, "specialty");
    const char *gender     = body_str(ctx, "gender");
    const char *cur_pw     = body_str(ctx, "current_password");
    const char *new_pw     = body_str(ctx, "new_password");

    if (first_name && !require_text(ctx, first_name, "Nome", 1, 50)) return;
    if (last_name  && !require_text(ctx, last_name, "Cognome", 1, 50)) return;
    if (bio        && !require_text(ctx, bio, "Bio", 0, 600)) return;
    if (specialty  && !require_text(ctx, specialty, "Specializzazione", 0, 120)) return;
    if (gender     && !require_one_of(ctx, gender, "gender", "M,F,ND,Altro")) return;

    if (new_pw) {
        if (!require_text(ctx, new_pw, "Nuova password", 8, 128)) return;
        cJSON *row = db_row(ctx->db, "SELECT password_hash FROM users WHERE id = ?", "s", ctx->user.id);
        int ok = row && cur_pw && auth_verify_password(cur_pw, cJSON_GetObjectItem(row, "password_hash")->valuestring);
        cJSON_Delete(row);
        if (!ok) { http_send_error(ctx->sock, 400, "La password attuale non e' corretta"); return; }

        char hash[160];
        auth_hash_password(new_pw, hash);
        db_exec(ctx->db, "UPDATE users SET password_hash = ? WHERE id = ?", "ss", hash, ctx->user.id);
    }

    /* COALESCE: se il campo non e' stato inviato resta il valore attuale */
    int rc = db_exec(ctx->db,
        "UPDATE users SET first_name = COALESCE(?, first_name), last_name = COALESCE(?, last_name), "
        "bio = COALESCE(?, bio), specialty = COALESCE(?, specialty), gender = COALESCE(?, gender) WHERE id = ?",
        "ssssss", first_name, last_name, bio, specialty, gender, ctx->user.id);
    if (rc != SQLITE_OK) { send_server_error(ctx); return; }

    h_me_get(ctx);
}
