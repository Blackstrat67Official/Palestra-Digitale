# Palestra Digitale

Piattaforma per allenarsi da casa: i **clienti** seguono programmi di allenamento e piani alimentari,
i **personal trainer** e i **nutrizionisti** creano i contenuti e seguono i progressi dei loro clienti,
l'**amministratore** approva i professionisti e controlla la piattaforma.

- **Frontend**: HTML, CSS e JavaScript senza librerie (`frontend/html/public`)
- **Backend**: server HTTP scritto in C con SQLite e cJSON (`backend/c/src`)

```
Palestra-Digitale/
├── frontend/html/public/
│   ├── index.html, login.html, register.html   sito pubblico
│   ├── dashboard.html                          area personale (una pagina, viste per ruolo)
│   ├── css/style.css, css/fonts/               stile unico + font inclusi
│   └── scripts/
│       ├── config.js      indirizzo del server
│       ├── api.js         sessione (token) e chiamate al server
│       ├── ui.js          template sicuri, modali, notifiche, grafici
│       ├── app.js         menu per ruolo e router (#/percorso)
│       └── views/         common.js, client.js, professional.js, admin.js
└── backend/c/
    ├── src/
    │   ├── main.c                 avvio, thread di rete, console
    │   ├── makefile
    │   └── lib/
    │       ├── http/              lettura richieste, risposte JSON, CORS
    │       ├── db/                schema del database e helper SQLite
    │       ├── auth/              SHA-256, PBKDF2, sessioni
    │       ├── endpoints/         router + un file per area (programmi, nutrizione, chat...)
    │       └── terminal/          comandi della console e dati demo
    └── tests/api_test.py          test automatici delle API
```

## Avvio rapido

### 1. Backend

Serve `gcc` e `make` (su Windows MinGW).

```bash
cd backend/c/src
make            # crea "server" (Linux/Mac) o "server.exe" (Windows)
./server        # oppure server.exe
```

Al primo avvio viene creato `gym.db` vuoto con tutte le tabelle. Il file è escluso da git perché contiene i dati degli utenti.

Nella console del server:

| Comando | Cosa fa |
|---|---|
| `demo` | crea utenti e dati di esempio (password per tutti: `demo1234`) |
| `users` | elenca gli utenti con ruolo e stato |
| `promote <username>` | rende un utente amministratore |
| `approve <username>` | approva un trainer o un nutrizionista |
| `sql <query>` | esegue una query sul database |
| `status`, `help`, `quit` | stato, aiuto, spegnimento |

Utenti creati da `demo`: `admin.demo`, `trainer.demo`, `nutri.demo`, `cliente.demo`, `sara.demo`.

### 2. Frontend

Il server ascolta su `http://localhost:8089` (modificabile in `scripts/config.js`).
Aprite le pagine con un piccolo server web, per esempio:

```bash
cd frontend/html/public
python -m http.server 8000      # poi aprite http://localhost:8000
```

Va bene anche l'estensione *Live Server* di VS Code.

### 3. Test

Con il server avviato e il comando `demo` già eseguito:

```bash
python backend/c/tests/api_test.py
```

## Ruoli e funzionalità

| | Cliente | Trainer | Nutrizionista | Admin |
|---|---|---|---|---|
| Catalogo programmi con filtri (obiettivo, livello, durata) | ✓ | | | ✓ |
| Acquisto programmi (pagamento simulato) | ✓ | | | |
| Registrazione sessioni, storico, obiettivo settimanale | ✓ | | | |
| Piano alimentare, consigli, aderenza giornaliera | ✓ | | crea e modifica | |
| Feedback su programmi e piani | lascia | legge | legge | |
| Chat | con i suoi professionisti | con i suoi clienti | con i suoi clienti | |
| Clienti seguiti e scheda progressi | | ✓ | ✓ | ✓ |
| Editor programmi (giorni ed esercizi) | | ✓ | | |
| Approvazione professionisti, sospensione utenti, ruoli | | | | ✓ |

Un cliente diventa "seguito" da un trainer quando acquista un suo programma, oppure inviando una richiesta
dalla pagina *Professionisti*, che il professionista accetta.

## Sicurezza

- Le password sono salvate con **PBKDF2-HMAC-SHA256** (60.000 iterazioni, salt casuale), mai in chiaro.
- Dopo il login il server rilascia un **token di sessione** (valido 7 giorni) da inviare in `Authorization: Bearer <token>`.
  Ruoli e permessi vengono controllati **dal server** a ogni richiesta: modificare il browser non dà accesso a nulla.
- Tutte le query usano parametri (`?`), quindi niente SQL injection.
- Il frontend inserisce i dati degli utenti solo come testo (template `PD.h` in `ui.js`), quindi niente XSS.
- Il server legge le richieste per intero secondo `Content-Length` (fino a 1 MB) e scarta i client lenti dopo 5 secondi.

## API

Tutte le risposte sono JSON: `{"status":"success","data":...}` oppure `{"status":"error","message":"..."}`.

| Metodo | Percorso | Chi | Descrizione |
|---|---|---|---|
| GET | `/ping` | tutti | verifica che il server risponda |
| POST | `/register` | tutti | registrazione (`role`: client, trainer, nutritionist) |
| POST | `/login` | tutti | restituisce `token` e `user` |
| POST | `/logout` | loggati | chiude la sessione |
| GET/PUT | `/me` | loggati | profilo e cambio password |
| GET | `/me/stats` | cliente | numeri della dashboard |
| GET | `/me/programs` | cliente | programmi acquistati con avanzamento |
| GET | `/programs?goal=&level=&max_weeks=&q=` | loggati | catalogo |
| GET | `/programs/:id` | loggati | dettaglio (esercizi solo dopo l'acquisto) |
| POST/PUT/DELETE | `/programs[/:id]` | trainer | crea, modifica, archivia |
| POST | `/programs/:id/purchase` | cliente | acquisto simulato |
| GET | `/trainer/programs` | trainer | i propri programmi con iscritti e incassi |
| GET/POST | `/workouts` | cliente | storico / nuova sessione |
| GET | `/professionals?role=` | loggati | professionisti approvati |
| GET/POST | `/coaching` | cliente, professionisti | collegamenti cliente ↔ professionista |
| POST | `/coaching/:id/accept`, `/coaching/:id/end` | professionisti | accetta / conclude |
| GET | `/pro/clients/:id` | professionisti, admin | progressi di un cliente |
| GET | `/pro/feedback` | professionisti | feedback ricevuti |
| GET/POST/PUT | `/nutrition/plans[/:id]` | cliente, nutrizionista | piani alimentari |
| GET/POST | `/nutrition/tips` | cliente, nutrizionista | consigli giornalieri |
| POST | `/nutrition/adherence` | cliente | aderenza del giorno (0-100%) |
| GET/POST | `/feedback` | loggati / cliente | recensioni |
| GET | `/messages`, `/messages/:id?after=` | chat | conversazioni e messaggi nuovi |
| POST | `/messages` | chat | invia un messaggio |
| GET | `/admin/stats`, `/admin/users` | admin | statistiche e utenti |
| PUT | `/admin/users/:id` | admin | approva, sospende, cambia ruolo |

## Crediti

Font *Big Shoulders Display* e *Figtree* con licenza SIL Open Font License (vedi `css/fonts/`).
