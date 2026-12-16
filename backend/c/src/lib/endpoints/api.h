#ifndef API_H
#define API_H

/*
 * Tutto cio' che serve agli endpoint: il contesto della richiesta (Ctx),
 * qualche funzione di utilita' e l'elenco degli handler.
 *
 * Ogni handler riceve un Ctx gia' pronto:
 *   - ctx->params[]  i pezzi variabili del percorso (es. l'id in /programs/:id)
 *   - ctx->user      l'utente loggato (se la rotta richiede il login)
 *   - ctx->body      il body JSON gia' decodificato (oppure NULL)
 */

#include "../platform.h"
#include "../http/http.h"
#include "../auth/auth.h"
#include "../db/db.h"
#include "../../cJSON.h"

typedef struct {
    SOCKET       sock;
    sqlite3     *db;
    HttpRequest *req;
    char         params[4][64];
    int          authed;
    AuthUser     user;
    cJSON       *body;
} Ctx;

/* --- Utilita' (api_utils.c) --- */
const char *body_str(Ctx *ctx, const char *key);            /* NULL se assente o non stringa     */
int         body_int(Ctx *ctx, const char *key, int def);   /* def se assente                    */
int         body_has(Ctx *ctx, const char *key);
int         is_role(Ctx *ctx, const char *role);

/* Valida la lunghezza di un campo testo; se non va bene risponde 400 e ritorna 0 */
int  require_text(Ctx *ctx, const char *value, const char *field_label, int min_len, int max_len);
/* Valida un intero in un intervallo; se non va bene risponde 400 e ritorna 0 */
int  require_range(Ctx *ctx, int value, const char *field_label, int min, int max);
/* Controlla che value sia uno dei valori ammessi (lista separata da virgole) */
int  require_one_of(Ctx *ctx, const char *value, const char *field_label, const char *allowed);

void send_server_error(Ctx *ctx);
void send_not_found(Ctx *ctx, const char *what);
void send_forbidden(Ctx *ctx);

/* Relazione attiva cliente <-> professionista */
int  has_active_link(sqlite3 *db, const char *client_id, const char *professional_id);

/* Allenamenti e minuti per settimana nelle ultime N settimane (workouts.c) */
cJSON *weekly_series(sqlite3 *db, const char *user_id, int weeks);

/* --- Router (router.c) --- */
void api_dispatch(SOCKET sock, sqlite3 *db, HttpRequest *req);

/* --- Handler --- */
/* users.c */
void h_ping(Ctx *ctx);
void h_register(Ctx *ctx);
void h_login(Ctx *ctx);
void h_logout(Ctx *ctx);
void h_me_get(Ctx *ctx);
void h_me_update(Ctx *ctx);

/* programs.c */
void h_programs_list(Ctx *ctx);
void h_program_get(Ctx *ctx);
void h_program_create(Ctx *ctx);
void h_program_update(Ctx *ctx);
void h_program_delete(Ctx *ctx);
void h_trainer_programs(Ctx *ctx);
void h_program_purchase(Ctx *ctx);
void h_my_programs(Ctx *ctx);

/* workouts.c */
void h_workout_create(Ctx *ctx);
void h_workouts_list(Ctx *ctx);
void h_my_stats(Ctx *ctx);

/* coaching.c */
void h_professionals_list(Ctx *ctx);
void h_coaching_request(Ctx *ctx);
void h_coaching_list(Ctx *ctx);
void h_coaching_accept(Ctx *ctx);
void h_coaching_end(Ctx *ctx);
void h_pro_client_detail(Ctx *ctx);
void h_pro_feedback(Ctx *ctx);

/* nutrition.c */
void h_plans_list(Ctx *ctx);
void h_plan_get(Ctx *ctx);
void h_plan_create(Ctx *ctx);
void h_plan_update(Ctx *ctx);
void h_tips_list(Ctx *ctx);
void h_tip_create(Ctx *ctx);
void h_adherence_save(Ctx *ctx);

/* feedback.c */
void h_feedback_save(Ctx *ctx);
void h_feedback_list(Ctx *ctx);

/* messages.c */
void h_threads(Ctx *ctx);
void h_messages_get(Ctx *ctx);
void h_message_send(Ctx *ctx);

/* admin.c */
void h_admin_stats(Ctx *ctx);
void h_admin_users(Ctx *ctx);
void h_admin_user_update(Ctx *ctx);

#endif /* API_H */
