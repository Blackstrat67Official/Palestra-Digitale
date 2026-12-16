#include <stdio.h>
#include <string.h>
#include "api.h"

const char *body_str(Ctx *ctx, const char *key) {
    if (!ctx->body) return NULL;
    cJSON *item = cJSON_GetObjectItemCaseSensitive(ctx->body, key);
    return cJSON_IsString(item) ? item->valuestring : NULL;
}

int body_int(Ctx *ctx, const char *key, int def) {
    if (!ctx->body) return def;
    cJSON *item = cJSON_GetObjectItemCaseSensitive(ctx->body, key);
    if (cJSON_IsNumber(item)) return item->valueint;
    if (cJSON_IsBool(item))   return cJSON_IsTrue(item) ? 1 : 0;
    return def;
}

int body_has(Ctx *ctx, const char *key) {
    return ctx->body && cJSON_GetObjectItemCaseSensitive(ctx->body, key) != NULL;
}

int is_role(Ctx *ctx, const char *role) {
    return ctx->authed && strcmp(ctx->user.role, role) == 0;
}

/* Conta i caratteri UTF-8 (non i byte), cosi' "perché" vale 6 e non 7 */
static int utf8_len(const char *s) {
    int n = 0;
    for (; *s; s++) if (((unsigned char)*s & 0xC0) != 0x80) n++;
    return n;
}

int require_text(Ctx *ctx, const char *value, const char *field_label, int min_len, int max_len) {
    char msg[200];
    int len = value ? utf8_len(value) : 0;
    if (!value || len < min_len) {
        if (min_len <= 1) snprintf(msg, sizeof(msg), "Il campo '%s' e' obbligatorio", field_label);
        else snprintf(msg, sizeof(msg), "Il campo '%s' deve avere almeno %d caratteri", field_label, min_len);
        http_send_error(ctx->sock, 400, msg);
        return 0;
    }
    if (len > max_len) {
        snprintf(msg, sizeof(msg), "Il campo '%s' puo' avere al massimo %d caratteri", field_label, max_len);
        http_send_error(ctx->sock, 400, msg);
        return 0;
    }
    return 1;
}

int require_range(Ctx *ctx, int value, const char *field_label, int min, int max) {
    if (value < min || value > max) {
        char msg[200];
        snprintf(msg, sizeof(msg), "Il campo '%s' deve essere tra %d e %d", field_label, min, max);
        http_send_error(ctx->sock, 400, msg);
        return 0;
    }
    return 1;
}

int require_one_of(Ctx *ctx, const char *value, const char *field_label, const char *allowed) {
    if (value) {
        size_t vlen = strlen(value);
        const char *p = allowed;
        while (*p) {
            const char *comma = strchr(p, ',');
            size_t len = comma ? (size_t)(comma - p) : strlen(p);
            if (len == vlen && strncmp(p, value, len) == 0) return 1;
            if (!comma) break;
            p = comma + 1;
        }
    }
    char msg[300];
    snprintf(msg, sizeof(msg), "Valore non valido per '%s' (ammessi: %s)", field_label, allowed);
    http_send_error(ctx->sock, 400, msg);
    return 0;
}

void send_server_error(Ctx *ctx) {
    http_send_error(ctx->sock, 500, "Errore interno del server");
}

void send_not_found(Ctx *ctx, const char *what) {
    char msg[128];
    snprintf(msg, sizeof(msg), "%s non trovato", what);
    http_send_error(ctx->sock, 404, msg);
}

void send_forbidden(Ctx *ctx) {
    http_send_error(ctx->sock, 403, "Non hai i permessi per questa operazione");
}

int has_active_link(sqlite3 *db, const char *client_id, const char *professional_id) {
    return db_int(db,
        "SELECT COUNT(*) FROM coaching WHERE client_id = ? AND professional_id = ? AND status = 'active'",
        "ss", client_id, professional_id) > 0;
}
