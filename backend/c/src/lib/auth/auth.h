#ifndef AUTH_H
#define AUTH_H

#include "../../sqlite3.h"

#define PASSWORD_ITERATIONS 60000   /* iterazioni PBKDF2: rendono lenti gli attacchi a forza bruta */
#define SESSION_DAYS        7       /* durata di un login */

typedef struct {
    char id[37];
    char username[64];
    char first_name[64];
    char role[16];      /* client | trainer | nutritionist | admin */
    int  approved;      /* i professionisti devono essere approvati dall'admin */
} AuthUser;

/* Crea la stringa da salvare in users.password_hash: "pbkdf2$<iterazioni>$<salt>$<hash>" */
void auth_hash_password(const char *password, char out[160]);

/* Verifica una password confrontandola con l'hash salvato (confronto a tempo costante) */
int  auth_verify_password(const char *password, const char *stored);

/* Crea una sessione e ne scrive il token (64 caratteri esadecimali) in out. Ritorna 1 se ok. */
int  auth_create_session(sqlite3 *db, const char *user_id, char out[65]);

/* Elimina la sessione indicata dall'header Authorization */
void auth_delete_session(sqlite3 *db, const char *authorization_header);

/* Legge l'header "Authorization: Bearer <token>" e carica l'utente. Ritorna 1 se il token e' valido. */
int  auth_load_user(sqlite3 *db, const char *authorization_header, AuthUser *out);

int  auth_is_professional(const AuthUser *u);

#endif /* AUTH_H */
