/*
 * Dati dimostrativi: comando "demo" nella console del server.
 * Crea un admin, un trainer, una nutrizionista e due clienti (password per tutti: demo1234)
 * con programmi, allenamenti svolte nelle ultime settimane, un piano alimentare, feedback e messaggi.
 * Utile per presentare il progetto senza dover inserire tutto a mano.
 */
#include <stdio.h>
#include <string.h>
#include "console.h"
#include "../db/db.h"
#include "../auth/auth.h"

#define DEMO_PASSWORD "demo1234"

static void add_user(sqlite3 *db, char id[37], const char *username, const char *first, const char *last,
                     const char *role, const char *gender, const char *specialty, const char *bio) {
    char hash[160], email[128];
    db_new_id(id);
    auth_hash_password(DEMO_PASSWORD, hash);
    snprintf(email, sizeof(email), "%s@palestradigitale.demo", username);
    db_exec(db,
        "INSERT INTO users (id, username, first_name, last_name, email, password_hash, role, approved, gender, specialty, bio, "
        "registration_date) VALUES (?, ?, ?, ?, ?, ?, ?, 1, ?, ?, ?, datetime('now', '-60 days'))",
        "ssssssssss", id, username, first, last, email, hash, role, gender, specialty, bio);
}

typedef struct { const char *name; int sets; const char *reps; int rest; } DemoEx;

static void add_day(sqlite3 *db, const char *program_id, int pos, const char *title, int minutes,
                    const DemoEx *ex, int n) {
    char day_id[37];
    db_new_id(day_id);
    db_exec(db, "INSERT INTO program_days (id, program_id, position, title, est_minutes) VALUES (?, ?, ?, ?, ?)",
            "ssisi", day_id, program_id, pos, title, minutes);
    for (int i = 0; i < n; i++) {
        char ex_id[37];
        db_new_id(ex_id);
        db_exec(db,
            "INSERT INTO program_exercises (id, day_id, position, name, sets, reps, rest_seconds) VALUES (?, ?, ?, ?, ?, ?, ?)",
            "ssisisi", ex_id, day_id, i, ex[i].name, ex[i].sets, ex[i].reps, ex[i].rest);
    }
}

static void add_program(sqlite3 *db, char id[37], const char *trainer, const char *title, const char *desc,
                        const char *goal, const char *level, int weeks, int per_week, int price) {
    db_new_id(id);
    db_exec(db,
        "INSERT INTO programs (id, trainer_id, title, description, goal, level, duration_weeks, sessions_per_week, "
        "price_cents, created_at, updated_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, datetime('now', '-50 days'), datetime('now', '-50 days'))",
        "ssssssiii", id, trainer, title, desc, goal, level, weeks, per_week, price);
}

static void enroll(sqlite3 *db, const char *user, const char *program, int price, int days_ago) {
    char id[37], mod[24];
    db_new_id(id);
    snprintf(mod, sizeof(mod), "-%d days", days_ago);
    db_exec(db, "INSERT INTO enrollments (id, user_id, program_id, price_paid_cents, enrolled_at) VALUES (?, ?, ?, ?, datetime('now', ?))",
            "sssis", id, user, program, price, mod);
}

static void link_users(sqlite3 *db, const char *client, const char *pro, const char *status) {
    char id[37];
    db_new_id(id);
    db_exec(db, "INSERT INTO coaching (id, client_id, professional_id, status, created_at) VALUES (?, ?, ?, ?, datetime('now', '-40 days'))",
            "ssss", id, client, pro, status);
}

/* Allenamenti svolti: un giorno si' e uno no circa, con un po' di variazione */
static void add_logs(sqlite3 *db, const char *user, const char *program, int days_back, int every) {
    cJSON *days = db_rows(db, "SELECT id, title, est_minutes FROM program_days WHERE program_id = ? ORDER BY position", "s", program);
    int n = cJSON_GetArraySize(days), k = 0;
    if (n == 0) { cJSON_Delete(days); return; }

    /* si parte da ieri e si va indietro, cosi' la settimana corrente ha gia' qualche allenamento */
    for (int ago = 1; ago <= days_back; ago += every + (ago % 3 == 0 ? 1 : 0)) {
        cJSON *d = cJSON_GetArrayItem(days, k % n);
        char id[37], mod[24], hour[24];
        db_new_id(id);
        snprintf(mod, sizeof(mod), "-%d days", ago);
        snprintf(hour, sizeof(hour), "+%d hours", 7 + (ago * 5) % 12);
        int minutes = cJSON_GetObjectItem(d, "est_minutes")->valueint + (ago % 5) * 3 - 6;
        db_exec(db,
            "INSERT INTO workout_logs (id, user_id, program_id, day_id, title, duration_minutes, effort, completed_at) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, datetime(date('now', ?), ?))",
            "sssssiiss", id, user, program, cJSON_GetObjectItem(d, "id")->valuestring,
            cJSON_GetObjectItem(d, "title")->valuestring, minutes, 5 + ago % 5, mod, hour);
        k++;
    }
    cJSON_Delete(days);
}

void demo_seed(sqlite3 *db) {
    if (db_int(db, "SELECT COUNT(*) FROM users WHERE username = 'trainer.demo'", "") > 0) {
        printf("[DEMO] I dati di esempio sono gia' presenti.\n");
        return;
    }
    db_begin(db);

    char admin[37], trainer[37], nutri[37], luca[37], sara[37];
    add_user(db, admin,   "admin.demo",   "Admin",  "Palestra", "admin",        "ND", "", "");
    add_user(db, trainer, "trainer.demo", "Marco",  "Bianchi",  "trainer",      "M",
             "Ipertrofia e ricomposizione corporea",
             "Personal trainer certificato, 8 anni di esperienza tra sala pesi e allenamento funzionale.");
    add_user(db, nutri,   "nutri.demo",   "Giulia", "Neri",     "nutritionist", "F",
             "Nutrizione sportiva",
             "Biologa nutrizionista: piani alimentari sostenibili per chi si allena.");
    add_user(db, luca,    "cliente.demo", "Luca",   "Russo",    "client",       "M", "", "");
    add_user(db, sara,    "sara.demo",    "Sara",   "Conti",    "client",       "F", "", "");

    /* --- Programmi --- */
    char p1[37], p2[37], p3[37];
    add_program(db, p1, trainer, "Full Body Start",
        "Il primo passo: tre allenamenti a settimana a corpo libero e con manubri per imparare i movimenti base.",
        "tonificazione", "principiante", 6, 3, 0);
    add_program(db, p2, trainer, "Ipertrofia 8 settimane",
        "Split su quattro giorni con progressione dei carichi, pensata per aumentare la massa muscolare.",
        "massa", "intermedio", 8, 4, 2900);
    add_program(db, p3, trainer, "HIIT Brucia Grassi",
        "Circuiti ad alta intensita' da 30 minuti, ideali da fare a casa con poca attrezzatura.",
        "dimagrimento", "intermedio", 4, 3, 1900);

    DemoEx fb_a[] = { {"Squat a corpo libero",3,"15",60}, {"Piegamenti sulle ginocchia",3,"10",60},
                      {"Rematore con manubrio",3,"12",60}, {"Plank",3,"30 s",45} };
    DemoEx fb_b[] = { {"Affondi alternati",3,"10 per gamba",60}, {"Military press manubri",3,"10",75},
                      {"Ponte glutei",3,"15",45}, {"Dead bug",3,"12",45} };
    DemoEx fb_c[] = { {"Stacco rumeno manubri",3,"12",75}, {"Panca con manubri",3,"10",75},
                      {"Lat machine o trazioni assistite",3,"10",75}, {"Mountain climber",3,"30 s",45} };
    add_day(db, p1, 0, "Giorno A - Basi",        40, fb_a, 4);
    add_day(db, p1, 1, "Giorno B - Equilibrio",  40, fb_b, 4);
    add_day(db, p1, 2, "Giorno C - Catena posteriore", 45, fb_c, 4);

    DemoEx hy_a[] = { {"Panca piana",4,"8-10",120}, {"Spinte manubri inclinata",3,"10",90},
                      {"Croci ai cavi",3,"12",60}, {"French press",3,"12",60} };
    DemoEx hy_b[] = { {"Trazioni",4,"6-8",120}, {"Rematore bilanciere",4,"8",90},
                      {"Pulley basso",3,"12",60}, {"Curl manubri",3,"12",60} };
    DemoEx hy_c[] = { {"Squat",4,"6-8",150}, {"Pressa",3,"10",90},
                      {"Leg curl",3,"12",60}, {"Calf raise",4,"15",45} };
    DemoEx hy_d[] = { {"Military press",4,"8",120}, {"Alzate laterali",4,"12",60},
                      {"Face pull",3,"15",60}, {"Crunch ai cavi",3,"15",45} };
    add_day(db, p2, 0, "Petto e tricipiti", 65, hy_a, 4);
    add_day(db, p2, 1, "Dorso e bicipiti",  65, hy_b, 4);
    add_day(db, p2, 2, "Gambe",             70, hy_c, 4);
    add_day(db, p2, 3, "Spalle e core",     55, hy_d, 4);

    DemoEx hi_a[] = { {"Burpees",4,"40 s",20}, {"Jump squat",4,"40 s",20},
                      {"Push-up",4,"40 s",20}, {"High knees",4,"40 s",20} };
    DemoEx hi_b[] = { {"Kettlebell swing",4,"40 s",20}, {"Affondi saltati",4,"40 s",20},
                      {"Plank jack",4,"40 s",20}, {"Skater",4,"40 s",20} };
    add_day(db, p3, 0, "Circuito Esplosivo", 30, hi_a, 4);
    add_day(db, p3, 1, "Circuito Cardio",    30, hi_b, 4);

    /* --- Iscrizioni, collegamenti e storico --- */
    enroll(db, luca, p2, 2900, 42);
    enroll(db, sara, p1, 0, 30);
    enroll(db, sara, p3, 1900, 20);
    link_users(db, luca, trainer, "active");
    link_users(db, sara, trainer, "active");
    link_users(db, luca, nutri, "active");
    link_users(db, sara, nutri, "pending");

    add_logs(db, luca, p2, 40, 2);
    add_logs(db, sara, p1, 28, 3);
    add_logs(db, sara, p3, 18, 4);

    /* --- Piano alimentare per Luca --- */
    char plan[37];
    db_new_id(plan);
    db_exec(db,
        "INSERT INTO nutrition_plans (id, nutritionist_id, client_id, title, description, daily_kcal, created_at, updated_at) "
        "VALUES (?, ?, ?, 'Massa pulita', 'Leggero surplus calorico con proteine distribuite su 5 pasti. Bevi almeno 2 litri d''acqua al giorno.', 2700, "
        "datetime('now', '-35 days'), datetime('now', '-10 days'))",
        "sss", plan, nutri, luca);
    const char *meals[][3] = {
        {"Colazione",   "Porridge d'avena con latte, banana e burro d'arachidi", "650"},
        {"Spuntino",    "Yogurt greco con frutti di bosco e noci",               "300"},
        {"Pranzo",      "Riso basmati, petto di pollo, verdure grigliate, olio EVO", "750"},
        {"Pre-workout", "Pane integrale con bresaola e una mela",                "350"},
        {"Cena",        "Salmone al forno, patate e insalata mista",             "650"},
    };
    for (int i = 0; i < 5; i++) {
        char id[37];
        db_new_id(id);
        db_exec(db, "INSERT INTO nutrition_meals (id, plan_id, position, name, description, kcal) VALUES (?, ?, ?, ?, ?, CAST(? AS INTEGER))",
                "ssisss", id, plan, i, meals[i][0], meals[i][1], meals[i][2]);
    }
    for (int ago = 13; ago >= 1; ago--) {
        char id[37], mod[24];
        db_new_id(id);
        snprintf(mod, sizeof(mod), "-%d days", ago);
        db_exec(db, "INSERT INTO nutrition_adherence (id, user_id, plan_id, day, score) VALUES (?, ?, ?, date('now', ?), ?)",
                "ssssi", id, luca, plan, mod, 60 + (ago * 7) % 40);
    }
    const char *tips[] = {
        "Nei giorni di gambe aggiungi una porzione di carboidrati a pranzo.",
        "Prova a spostare lo spuntino 60-90 minuti prima dell'allenamento.",
        "Ottima costanza questa settimana: continua cosi' con l'idratazione!",
    };
    for (int i = 0; i < 3; i++) {
        char id[37], mod[24];
        db_new_id(id);
        snprintf(mod, sizeof(mod), "-%d days", i * 4);
        db_exec(db, "INSERT INTO nutrition_tips (id, nutritionist_id, client_id, tip_date, text) VALUES (?, ?, ?, date('now', ?), ?)",
                "sssss", id, nutri, luca, mod, tips[i]);
    }

    /* --- Feedback e messaggi --- */
    char f1[37], f2[37];
    db_new_id(f1); db_new_id(f2);
    db_exec(db, "INSERT INTO feedback (id, user_id, target_type, target_id, rating, comment) VALUES (?, ?, 'program', ?, 5, ?)",
            "ssss", f1, luca, p2, "Schede chiarissime, in 6 settimane ho visto i primi risultati.");
    db_exec(db, "INSERT INTO feedback (id, user_id, target_type, target_id, rating, comment) VALUES (?, ?, 'program', ?, 4, ?)",
            "ssss", f2, sara, p1, "Perfetto per ricominciare, avrei voluto qualche video in piu'.");

    const char *chat[][3] = {
        {"L", "T", "Ciao Marco! Oggi la panca e' andata bene, posso aumentare il carico?"},
        {"T", "L", "Ottimo Luca! Se hai chiuso tutte le serie a 10 ripetizioni sali di 2,5 kg."},
        {"L", "T", "Perfetto, giovedi' ci provo."},
    };
    for (int i = 0; i < 3; i++) {
        const char *from = chat[i][0][0] == 'L' ? luca : trainer;
        const char *to   = chat[i][1][0] == 'L' ? luca : trainer;
        char mod[24];
        snprintf(mod, sizeof(mod), "-%d hours", 30 - i * 2);
        db_exec(db, "INSERT INTO messages (sender_id, receiver_id, body, created_at, read_at) "
                    "VALUES (?, ?, ?, datetime('now', ?), datetime('now', ?))",
                "sssss", from, to, chat[i][2], mod, mod);
    }

    db_commit(db);
    printf("[DEMO] Dati di esempio creati. Password per tutti: %s\n", DEMO_PASSWORD);
    printf("       admin.demo | trainer.demo | nutri.demo | cliente.demo | sara.demo\n");
}
