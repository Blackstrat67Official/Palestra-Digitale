#ifndef HTTP_H
#define HTTP_H

#include <stddef.h>
#include "../platform.h"
#include "../../cJSON.h"

#define HTTP_MAX_HEADER_SIZE  16384        /* 16 KB per la parte di header */
#define HTTP_MAX_BODY_SIZE    (1024*1024)  /* 1 MB massimo per il body     */

typedef struct {
    char   method[16];
    char   path[512];          /* percorso senza query string, es. /programs/abc */
    char   query[1024];        /* tutto cio' che segue '?', senza '?'            */
    char   authorization[300]; /* valore dell'header Authorization               */
    char  *body;               /* allocato con malloc, sempre terminato da '\0'  */
    size_t body_len;
} HttpRequest;

/*
 * Legge una richiesta HTTP completa dal socket (header + body secondo Content-Length).
 * Ritorna 0 se tutto ok, altrimenti il codice HTTP di errore da restituire al client
 * (400 richiesta malformata, 413 troppo grande) oppure -1 se il client si e' disconnesso.
 */
int  http_read_request(SOCKET s, HttpRequest *req);
void http_free_request(HttpRequest *req);

/* Legge un parametro della query string (gia' decodificato). Ritorna 1 se trovato. */
int  http_query_param(const HttpRequest *req, const char *key, char *out, size_t out_size);

/*
 * Confronta un percorso con uno schema tipo "/programs/:id/purchase".
 * I segmenti che iniziano con ':' vengono copiati in params (max_params elementi da 64 char).
 * Ritorna 1 se il percorso corrisponde.
 */
int  http_match(const char *pattern, const char *path, char params[][64], int max_params);

/* Invia una risposta JSON e libera l'oggetto cJSON passato. */
void http_send_json(SOCKET s, int status, cJSON *body);

/* Scorciatoie per le risposte piu' comuni: {"status":"success","data":...} e {"status":"error","message":...} */
void http_send_data(SOCKET s, int status, cJSON *data);
void http_send_message(SOCKET s, int status, const char *message);
void http_send_error(SOCKET s, int status, const char *message);
void http_send_no_content(SOCKET s);

#endif /* HTTP_H */
