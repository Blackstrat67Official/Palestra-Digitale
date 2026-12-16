#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "http.h"

/* ------------------------------------------------------------------ */
/*  Lettura della richiesta                                            */
/* ------------------------------------------------------------------ */

static int strncasecmp_portable(const char *a, const char *b, size_t n);

/* Cerca un header (case-insensitive) nel blocco degli header e ne copia il valore. */
static int find_header(const char *headers, const char *name, char *out, size_t out_size) {
    size_t name_len = strlen(name);
    const char *line = headers;

    while (line && *line) {
        const char *eol = strstr(line, "\r\n");
        size_t line_len = eol ? (size_t)(eol - line) : strlen(line);

        if (line_len > name_len && line[name_len] == ':' &&
            strncasecmp_portable(line, name, name_len) == 0) {
            const char *val = line + name_len + 1;
            while (*val == ' ' || *val == '\t') val++;
            size_t val_len = line_len - (size_t)(val - line);
            if (val_len >= out_size) val_len = out_size - 1;
            memcpy(out, val, val_len);
            out[val_len] = '\0';
            return 1;
        }
        line = eol ? eol + 2 : NULL;
    }
    return 0;
}

static int strncasecmp_portable(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        int ca = tolower((unsigned char)a[i]);
        int cb = tolower((unsigned char)b[i]);
        if (ca != cb) return ca - cb;
        if (ca == '\0') return 0;
    }
    return 0;
}

static void set_recv_timeout(SOCKET s, int seconds) {
#ifdef _WIN32
    DWORD ms = (DWORD)seconds * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&ms, sizeof(ms));
#else
    struct timeval tv;
    tv.tv_sec = seconds;
    tv.tv_usec = 0;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
#endif
}

int http_read_request(SOCKET s, HttpRequest *req) {
    memset(req, 0, sizeof(*req));
    set_recv_timeout(s, 5); /* un client lento non blocca il server per sempre */

    char *buf = malloc(HTTP_MAX_HEADER_SIZE + 1);
    if (!buf) return 500;
    size_t used = 0;
    char *header_end = NULL;

    /* 1. Legge finche' non trova la fine degli header (\r\n\r\n) */
    while (!header_end) {
        if (used >= HTTP_MAX_HEADER_SIZE) { free(buf); return 413; }
        int n = recv(s, buf + used, (int)(HTTP_MAX_HEADER_SIZE - used), 0);
        if (n <= 0) { free(buf); return used ? 400 : -1; }
        used += (size_t)n;
        buf[used] = '\0';
        header_end = strstr(buf, "\r\n\r\n");
    }

    size_t header_len = (size_t)(header_end - buf) + 4;

    /* 2. Prima riga: METODO PERCORSO HTTP/1.1 */
    char target[1600] = {0};
    if (sscanf(buf, "%15s %1599s", req->method, target) != 2) { free(buf); return 400; }

    char *q = strchr(target, '?');
    if (q) {
        *q = '\0';
        snprintf(req->query, sizeof(req->query), "%s", q + 1);
    }
    if (strlen(target) >= sizeof(req->path)) { free(buf); return 400; }
    memcpy(req->path, target, strlen(target) + 1);

    /* Rimuove lo slash finale (tranne per "/") cosi' /programs/ == /programs */
    size_t plen = strlen(req->path);
    if (plen > 1 && req->path[plen - 1] == '/') req->path[plen - 1] = '\0';

    /* 3. Header utili */
    const char *headers_start = strstr(buf, "\r\n");
    headers_start = headers_start ? headers_start + 2 : buf;
    char saved = buf[header_len - 2];
    buf[header_len - 2] = '\0'; /* limita la ricerca al blocco header */

    char content_length_str[32] = "0";
    find_header(headers_start, "Content-Length", content_length_str, sizeof(content_length_str));
    find_header(headers_start, "Authorization", req->authorization, sizeof(req->authorization));
    buf[header_len - 2] = saved;

    long content_length = strtol(content_length_str, NULL, 10);
    if (content_length < 0) { free(buf); return 400; }
    if (content_length > HTTP_MAX_BODY_SIZE) { free(buf); return 413; }

    /* 4. Body: parte gia' ricevuta + il resto letto dal socket */
    req->body = malloc((size_t)content_length + 1);
    if (!req->body) { free(buf); return 500; }

    size_t already = used - header_len;
    if (already > (size_t)content_length) already = (size_t)content_length;
    memcpy(req->body, buf + header_len, already);
    free(buf);

    size_t got = already;
    while (got < (size_t)content_length) {
        int n = recv(s, req->body + got, (int)((size_t)content_length - got), 0);
        if (n <= 0) { http_free_request(req); return 400; }
        got += (size_t)n;
    }
    req->body[got] = '\0';
    req->body_len = got;
    return 0;
}

void http_free_request(HttpRequest *req) {
    free(req->body);
    req->body = NULL;
    req->body_len = 0;
}

/* ------------------------------------------------------------------ */
/*  Query string e routing                                             */
/* ------------------------------------------------------------------ */

static int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Decodifica %XX e '+' (spazio) */
static void url_decode(const char *src, size_t len, char *out, size_t out_size) {
    size_t o = 0;
    for (size_t i = 0; i < len && o + 1 < out_size; i++) {
        if (src[i] == '+') {
            out[o++] = ' ';
        } else if (src[i] == '%' && i + 2 < len && hexval(src[i+1]) >= 0 && hexval(src[i+2]) >= 0) {
            out[o++] = (char)(hexval(src[i+1]) * 16 + hexval(src[i+2]));
            i += 2;
        } else {
            out[o++] = src[i];
        }
    }
    out[o] = '\0';
}

int http_query_param(const HttpRequest *req, const char *key, char *out, size_t out_size) {
    size_t key_len = strlen(key);
    const char *p = req->query;
    out[0] = '\0';

    while (*p) {
        const char *amp = strchr(p, '&');
        size_t pair_len = amp ? (size_t)(amp - p) : strlen(p);
        const char *eq = memchr(p, '=', pair_len);

        if (eq && (size_t)(eq - p) == key_len && strncmp(p, key, key_len) == 0) {
            url_decode(eq + 1, pair_len - key_len - 1, out, out_size);
            return 1;
        }
        if (!amp) break;
        p = amp + 1;
    }
    return 0;
}

int http_match(const char *pattern, const char *path, char params[][64], int max_params) {
    int n_params = 0;
    const char *p = pattern, *u = path;

    while (*p && *u) {
        if (*p != '/' || *u != '/') return 0;
        p++; u++;

        const char *p_end = strchr(p, '/'); if (!p_end) p_end = p + strlen(p);
        const char *u_end = strchr(u, '/'); if (!u_end) u_end = u + strlen(u);
        size_t p_len = (size_t)(p_end - p), u_len = (size_t)(u_end - u);

        if (*p == ':') {
            if (u_len == 0 || u_len >= 64 || n_params >= max_params) return 0;
            memcpy(params[n_params], u, u_len);
            params[n_params][u_len] = '\0';
            n_params++;
        } else if (p_len != u_len || strncmp(p, u, p_len) != 0) {
            return 0;
        }
        p = p_end; u = u_end;
    }
    return *p == '\0' && *u == '\0';
}

/* ------------------------------------------------------------------ */
/*  Risposte                                                           */
/* ------------------------------------------------------------------ */

static const char *status_text(int code) {
    switch (code) {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        case 422: return "Unprocessable Entity";
        default:  return code >= 500 ? "Internal Server Error" : "Unknown";
    }
}

#define CORS_HEADERS \
    "Access-Control-Allow-Origin: *\r\n" \
    "Access-Control-Allow-Methods: GET, POST, PUT, DELETE, OPTIONS\r\n" \
    "Access-Control-Allow-Headers: Content-Type, Authorization\r\n" \
    "Access-Control-Max-Age: 600\r\n"

static void send_all(SOCKET s, const char *data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = send(s, data + sent, (int)(len - sent), 0);
        if (n <= 0) return;
        sent += (size_t)n;
    }
}

void http_send_json(SOCKET s, int status, cJSON *body) {
    char *json = body ? cJSON_PrintUnformatted(body) : NULL;
    const char *payload = json ? json : "{}";
    size_t len = strlen(payload);

    char header[512];
    int hlen = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: application/json; charset=utf-8\r\n"
        CORS_HEADERS
        "Connection: close\r\n"
        "Content-Length: %zu\r\n"
        "\r\n",
        status, status_text(status), len);

    send_all(s, header, (size_t)hlen);
    send_all(s, payload, len);

    free(json);
    cJSON_Delete(body);
}

void http_send_data(SOCKET s, int status, cJSON *data) {
    cJSON *res = cJSON_CreateObject();
    cJSON_AddStringToObject(res, "status", "success");
    cJSON_AddItemToObject(res, "data", data ? data : cJSON_CreateNull());
    http_send_json(s, status, res);
}

void http_send_message(SOCKET s, int status, const char *message) {
    cJSON *res = cJSON_CreateObject();
    cJSON_AddStringToObject(res, "status", "success");
    cJSON_AddStringToObject(res, "message", message);
    http_send_json(s, status, res);
}

void http_send_error(SOCKET s, int status, const char *message) {
    cJSON *res = cJSON_CreateObject();
    cJSON_AddStringToObject(res, "status", "error");
    cJSON_AddStringToObject(res, "message", message);
    http_send_json(s, status, res);
}

void http_send_no_content(SOCKET s) {
    const char *res =
        "HTTP/1.1 204 No Content\r\n"
        CORS_HEADERS
        "Connection: close\r\n"
        "Content-Length: 0\r\n\r\n";
    send_all(s, res, strlen(res));
}
