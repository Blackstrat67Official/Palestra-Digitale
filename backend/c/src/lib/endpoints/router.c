#include <stdio.h>
#include <string.h>
#include "api.h"

/*
 * Tabella delle rotte.
 * roles:
 *   NULL           rotta pubblica (nessun login)
 *   "*"            qualsiasi utente loggato
 *   "client" ...   solo i ruoli elencati (separati da virgola)
 *   "pro"          trainer o nutrizionista approvato
 */
typedef void (*Handler)(Ctx *ctx);

typedef struct {
    const char *method;
    const char *pattern;
    Handler     handler;
    const char *roles;
} Route;

static const Route ROUTES[] = {
    /* Sistema e autenticazione */
    { "GET",    "/ping",                         h_ping,              NULL },
    { "POST",   "/register",                     h_register,          NULL },
    { "POST",   "/login",                        h_login,             NULL },
    { "POST",   "/logout",                       h_logout,            "*" },
    { "GET",    "/me",                           h_me_get,            "*" },
    { "PUT",    "/me",                           h_me_update,         "*" },
    { "GET",    "/me/stats",                     h_my_stats,          "client" },
    { "GET",    "/me/programs",                  h_my_programs,       "client" },

    /* Programmi di allenamento */
    { "GET",    "/programs",                     h_programs_list,     "*" },
    { "POST",   "/programs",                     h_program_create,    "trainer" },
    { "GET",    "/programs/:id",                 h_program_get,       "*" },
    { "PUT",    "/programs/:id",                 h_program_update,    "trainer" },
    { "DELETE", "/programs/:id",                 h_program_delete,    "trainer" },
    { "POST",   "/programs/:id/purchase",        h_program_purchase,  "client" },
    { "GET",    "/trainer/programs",             h_trainer_programs,  "trainer" },

    /* Sessioni di allenamento (storico) */
    { "GET",    "/workouts",                     h_workouts_list,     "client" },
    { "POST",   "/workouts",                     h_workout_create,    "client" },

    /* Professionisti e clienti seguiti */
    { "GET",    "/professionals",                h_professionals_list,"*" },
    { "GET",    "/coaching",                     h_coaching_list,     "client,pro" },
    { "POST",   "/coaching",                     h_coaching_request,  "client" },
    { "POST",   "/coaching/:id/accept",          h_coaching_accept,   "pro" },
    { "POST",   "/coaching/:id/end",             h_coaching_end,      "client,pro" },
    { "GET",    "/pro/clients/:id",              h_pro_client_detail, "pro,admin" },
    { "GET",    "/pro/feedback",                 h_pro_feedback,      "pro" },

    /* Nutrizione */
    { "GET",    "/nutrition/plans",              h_plans_list,        "client,nutritionist" },
    { "POST",   "/nutrition/plans",              h_plan_create,       "nutritionist" },
    { "GET",    "/nutrition/plans/:id",          h_plan_get,          "client,nutritionist,admin" },
    { "PUT",    "/nutrition/plans/:id",          h_plan_update,       "nutritionist" },
    { "GET",    "/nutrition/tips",               h_tips_list,         "client,nutritionist" },
    { "POST",   "/nutrition/tips",               h_tip_create,        "nutritionist" },
    { "POST",   "/nutrition/adherence",          h_adherence_save,    "client" },

    /* Feedback */
    { "GET",    "/feedback",                     h_feedback_list,     "*" },
    { "POST",   "/feedback",                     h_feedback_save,     "client" },

    /* Chat */
    { "GET",    "/messages",                     h_threads,           "client,pro,admin" },
    { "GET",    "/messages/:id",                 h_messages_get,      "client,pro,admin" },
    { "POST",   "/messages",                     h_message_send,      "client,pro,admin" },

    /* Amministrazione */
    { "GET",    "/admin/stats",                  h_admin_stats,       "admin" },
    { "GET",    "/admin/users",                  h_admin_users,       "admin" },
    { "PUT",    "/admin/users/:id",              h_admin_user_update, "admin" },
};

#define N_ROUTES (sizeof(ROUTES) / sizeof(ROUTES[0]))

static int list_contains(const char *list, const char *word) {
    size_t wlen = strlen(word);
    const char *p = list;
    while (*p) {
        const char *comma = strchr(p, ',');
        size_t len = comma ? (size_t)(comma - p) : strlen(p);
        if (len == wlen && strncmp(p, word, len) == 0) return 1;
        if (!comma) break;
        p = comma + 1;
    }
    return 0;
}

/* Ritorna 1 se l'utente puo' usare la rotta, altrimenti invia l'errore e ritorna 0 */
static int check_roles(Ctx *ctx, const char *roles) {
    if (strcmp(roles, "*") == 0) return 1;

    const AuthUser *u = &ctx->user;
    int allowed = list_contains(roles, u->role) || (list_contains(roles, "pro") && auth_is_professional(u));

    if (allowed && auth_is_professional(u) && !u->approved) {
        http_send_error(ctx->sock, 403,
            "Il tuo profilo professionale e' in attesa di approvazione da parte dell'amministratore");
        return 0;
    }
    if (allowed) return 1;
    send_forbidden(ctx);
    return 0;
}

void api_dispatch(SOCKET sock, sqlite3 *db, HttpRequest *req) {
    /* Richiesta preliminare CORS del browser */
    if (strcmp(req->method, "OPTIONS") == 0) {
        http_send_no_content(sock);
        return;
    }

    Ctx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.sock = sock;
    ctx.db   = db;
    ctx.req  = req;

    int path_found = 0;
    for (size_t i = 0; i < N_ROUTES; i++) {
        const Route *r = &ROUTES[i];
        char params[4][64];
        memset(params, 0, sizeof(params));
        if (!http_match(r->pattern, req->path, params, 4)) continue;
        path_found = 1;
        if (strcmp(r->method, req->method) != 0) continue;

        memcpy(ctx.params, params, sizeof(params));

        /* Autenticazione */
        if (r->roles) {
            if (!auth_load_user(db, req->authorization, &ctx.user)) {
                http_send_error(sock, 401, "Sessione non valida o scaduta: effettua di nuovo l'accesso");
                return;
            }
            ctx.authed = 1;
            if (strcmp(ctx.user.role, "client") == 0 && !ctx.user.approved) {
                http_send_error(sock, 403, "Il tuo account e' stato sospeso dall'amministratore");
                return;
            }
            if (!check_roles(&ctx, r->roles)) return;
        }

        /* Body JSON */
        if (req->body_len > 0) {
            ctx.body = cJSON_Parse(req->body);
            if (!ctx.body || !cJSON_IsObject(ctx.body)) {
                cJSON_Delete(ctx.body);
                http_send_error(sock, 400, "Il body della richiesta non e' un JSON valido");
                return;
            }
        }

        r->handler(&ctx);
        cJSON_Delete(ctx.body);
        return;
    }

    if (path_found) http_send_error(sock, 405, "Metodo non consentito per questo endpoint");
    else            http_send_error(sock, 404, "Endpoint inesistente");
}
