#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "auth.h"
#include "sha256.h"
#include "../db/db.h"

static void to_hex(const uint8_t *in, size_t len, char *out) {
    static const char *hex = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) {
        out[i*2]   = hex[in[i] >> 4];
        out[i*2+1] = hex[in[i] & 0x0F];
    }
    out[len*2] = '\0';
}

static int from_hex(const char *in, uint8_t *out, size_t max) {
    size_t n = strlen(in);
    if (n % 2 || n / 2 > max) return -1;
    for (size_t i = 0; i < n / 2; i++) {
        unsigned v;
        if (sscanf(in + i*2, "%2x", &v) != 1) return -1;
        out[i] = (uint8_t)v;
    }
    return (int)(n / 2);
}

void auth_hash_password(const char *password, char out[160]) {
    uint8_t salt[16], hash[32];
    char salt_hex[33], hash_hex[65];

    sqlite3_randomness(sizeof(salt), salt);
    pbkdf2_sha256(password, salt, sizeof(salt), PASSWORD_ITERATIONS, hash);
    to_hex(salt, sizeof(salt), salt_hex);
    to_hex(hash, sizeof(hash), hash_hex);
    snprintf(out, 160, "pbkdf2$%d$%s$%s", PASSWORD_ITERATIONS, salt_hex, hash_hex);
}

int auth_verify_password(const char *password, const char *stored) {
    int iterations;
    char salt_hex[65] = {0}, hash_hex[65] = {0};
    if (sscanf(stored, "pbkdf2$%d$%64[0-9a-f]$%64[0-9a-f]", &iterations, salt_hex, hash_hex) != 3) return 0;
    if (iterations < 1 || iterations > 10000000) return 0;

    uint8_t salt[32], expected[32], actual[32];
    int salt_len = from_hex(salt_hex, salt, sizeof(salt));
    if (salt_len <= 0 || from_hex(hash_hex, expected, sizeof(expected)) != 32) return 0;

    pbkdf2_sha256(password, salt, (size_t)salt_len, iterations, actual);

    unsigned char diff = 0;
    for (int i = 0; i < 32; i++) diff |= (unsigned char)(actual[i] ^ expected[i]);
    return diff == 0;
}

int auth_create_session(sqlite3 *db, const char *user_id, char out[65]) {
    uint8_t raw[32];
    sqlite3_randomness(sizeof(raw), raw);
    to_hex(raw, sizeof(raw), out);

    /* pulizia delle sessioni scadute, cosi' la tabella non cresce all'infinito */
    db_exec(db, "DELETE FROM sessions WHERE expires_at < datetime('now')", "");

    char modifier[32];
    snprintf(modifier, sizeof(modifier), "+%d days", SESSION_DAYS);
    return db_exec(db,
        "INSERT INTO sessions (token, user_id, expires_at) VALUES (?, ?, datetime('now', ?))",
        "sss", out, user_id, modifier) == SQLITE_OK;
}

/* Estrae il token da "Bearer <token>" */
static const char *bearer_token(const char *header) {
    if (!header || strncmp(header, "Bearer ", 7) != 0) return NULL;
    const char *t = header + 7;
    while (*t == ' ') t++;
    return strlen(t) == 64 ? t : NULL;
}

void auth_delete_session(sqlite3 *db, const char *authorization_header) {
    const char *token = bearer_token(authorization_header);
    if (token) db_exec(db, "DELETE FROM sessions WHERE token = ?", "s", token);
}

int auth_load_user(sqlite3 *db, const char *authorization_header, AuthUser *out) {
    const char *token = bearer_token(authorization_header);
    if (!token) return 0;

    const char *sql =
        "SELECT u.id, u.username, u.first_name, u.role, u.approved "
        "FROM sessions s JOIN users u ON u.id = s.user_id "
        "WHERE s.token = ? AND s.expires_at > datetime('now')";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_text(stmt, 1, token, -1, SQLITE_TRANSIENT);

    int ok = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        snprintf(out->id,         sizeof(out->id),         "%s", sqlite3_column_text(stmt, 0));
        snprintf(out->username,   sizeof(out->username),   "%s", sqlite3_column_text(stmt, 1));
        snprintf(out->first_name, sizeof(out->first_name), "%s", sqlite3_column_text(stmt, 2));
        snprintf(out->role,       sizeof(out->role),       "%s", sqlite3_column_text(stmt, 3));
        out->approved = sqlite3_column_int(stmt, 4);
        ok = 1;
    }
    sqlite3_finalize(stmt);
    return ok;
}

int auth_is_professional(const AuthUser *u) {
    return strcmp(u->role, "trainer") == 0 || strcmp(u->role, "nutritionist") == 0;
}
