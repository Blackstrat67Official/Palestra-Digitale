"""
Test automatici delle API di Palestra Digitale.

Uso (con il server avviato e il comando "demo" gia' eseguito nella console):
    python3 api_test.py            # server su http://localhost:8089
    python3 api_test.py http://192.168.1.10:8089

Usa solo la libreria standard di Python.
"""
import json
import sys
import time
import urllib.request
import urllib.error

BASE = sys.argv[1] if len(sys.argv) > 1 else "http://localhost:8089"
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))  # niente proxy di sistema
passed = failed = 0


def call(method, path, body=None, token=None):
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(BASE + path, data=data, method=method)
    req.add_header("Content-Type", "application/json")
    if token:
        req.add_header("Authorization", "Bearer " + token)
    try:
        with opener.open(req, timeout=10) as r:
            return r.status, json.loads(r.read() or b"{}")
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read() or b"{}")


def check(name, cond, detail=""):
    global passed, failed
    if cond:
        passed += 1
        print(f"  ok   {name}")
    else:
        failed += 1
        print(f"  FAIL {name} {detail}")


def login(user, pw="demo1234"):
    s, r = call("POST", "/login", {"username": user, "password": pw})
    assert s == 200, f"login {user}: {s} {r}"
    return r["data"]["token"], r["data"]["user"]


print(f"Test su {BASE}\n")

# --- Sistema e autenticazione ---
print("Autenticazione")
s, r = call("GET", "/ping")
check("ping", s == 200 and r["message"] == "pong")
s, r = call("GET", "/me")
check("senza token -> 401", s == 401)
s, r = call("POST", "/login", {"username": "cliente.demo", "password": "sbagliata"})
check("password errata -> 401", s == 401)
s, r = call("POST", "/login", body=None)
check("login senza body -> 400", s == 400)

suffix = str(int(time.time()))
new_user = {"username": "test" + suffix, "email": f"test{suffix}@example.com", "password": "password123",
            "first_name": "Test", "last_name": "Utente", "gender": "ND"}
s, r = call("POST", "/register", new_user)
check("registrazione cliente", s == 201, r)
s, r = call("POST", "/register", new_user)
check("username duplicato -> 409", s == 409)
s, r = call("POST", "/register", {**new_user, "username": "x" + suffix, "email": "e" + new_user["email"], "password": "corta"})
check("password corta -> 400", s == 400)
s, r = call("POST", "/register", {**new_user, "username": "<script>", "email": "z" + new_user["email"]})
check("username non valido -> 400", s == 400)

s, r = call("POST", "/register", {**new_user, "username": "pro" + suffix, "email": "pro" + new_user["email"], "role": "trainer"})
check("registrazione trainer", s == 201)
pro_token, _ = login("pro" + suffix, "password123")
s, r = call("GET", "/trainer/programs", token=pro_token)
check("trainer non approvato -> 403", s == 403, r)

client_token, client = login("cliente.demo")
check("login restituisce token da 64 caratteri", len(client_token) == 64)
check("login restituisce il ruolo", client["role"] == "client")
check("la password non esce mai dal server", "password_hash" not in client)
s, r = call("GET", "/me", token=client_token)
check("GET /me", s == 200 and r["data"]["username"] == "cliente.demo")

# --- Programmi ---
print("\nProgrammi")
trainer_token, trainer = login("trainer.demo")
s, r = call("GET", "/programs", token=client_token)
check("catalogo programmi", s == 200 and len(r["data"]) >= 3)
s, r = call("GET", "/programs?level=principiante", token=client_token)
check("filtro per livello", s == 200 and all(p["level"] == "principiante" for p in r["data"]))
s, r = call("GET", "/programs?goal=massa&max_weeks=8", token=client_token)
check("filtro obiettivo + durata", s == 200 and all(p["goal"] == "massa" and p["duration_weeks"] <= 8 for p in r["data"]))

program = {"title": "Programma di test", "description": "creato dai test", "goal": "forza", "level": "avanzato",
           "duration_weeks": 2, "sessions_per_week": 2, "price_cents": 990,
           "days": [{"title": "Giorno 1", "est_minutes": 50, "exercises": [{"name": "Stacco", "sets": 5, "reps": "5", "rest_seconds": 180}]},
                    {"title": "Giorno 2", "exercises": [{"name": "Panca", "sets": 5, "reps": "5"}]}]}
s, r = call("POST", "/programs", program, token=client_token)
check("un cliente non puo' creare programmi -> 403", s == 403)
s, r = call("POST", "/programs", {**program, "days": []}, token=trainer_token)
check("programma senza giorni -> 400", s == 400)
s, r = call("POST", "/programs", {**program, "goal": "boh"}, token=trainer_token)
check("obiettivo non valido -> 400", s == 400)
s, r = call("POST", "/programs", program, token=trainer_token)
check("creazione programma", s == 201, r)
pid = r["data"]["id"]

s, r = call("GET", f"/programs/{pid}", token=client_token)
check("dettaglio prima dell'acquisto: esercizi nascosti", s == 200 and not r["data"]["can_view_full"] and "exercises" not in r["data"]["days"][0])
s, r = call("PUT", f"/programs/{pid}", {**program, "title": "Programma di test v2"}, token=trainer_token)
check("modifica programma", s == 200)
other_trainer = call("POST", "/register", {**new_user, "username": "t2" + suffix, "email": "t2" + new_user["email"], "role": "trainer"})

s, r = call("POST", f"/programs/{pid}/purchase", token=client_token)
check("acquisto programma", s == 201 and r["data"]["price_paid_cents"] == 990, r)
s, r = call("POST", f"/programs/{pid}/purchase", token=client_token)
check("acquisto doppio -> 409", s == 409)
s, r = call("GET", f"/programs/{pid}", token=client_token)
check("dopo l'acquisto esercizi visibili", r["data"]["can_view_full"] and r["data"]["days"][0]["exercises"][0]["name"] == "Stacco")
check("titolo aggiornato", r["data"]["title"] == "Programma di test v2")
s, r = call("GET", "/me/programs", token=client_token)
mine = [p for p in r["data"] if p["id"] == pid]
check("compare tra i miei programmi con il prossimo giorno", s == 200 and mine and mine[0]["next_day"]["title"] == "Giorno 1")

# --- Allenamenti ---
print("\nAllenamenti")
day_id = mine[0]["next_day"]["id"]
s, r = call("POST", "/workouts", {"program_id": pid, "day_id": day_id, "duration_minutes": 55, "effort": 8}, token=client_token)
check("registrazione sessione", s == 201, r)
s, r = call("POST", "/workouts", {"duration_minutes": 0}, token=client_token)
check("durata 0 -> 400", s == 400)
s, r = call("GET", "/workouts", token=client_token)
check("storico allenamenti", s == 200 and r["data"][0]["title"] == "Giorno 1")
s, r = call("GET", "/me/programs", token=client_token)
check("il prossimo giorno avanza", [p for p in r["data"] if p["id"] == pid][0]["next_day"]["title"] == "Giorno 2")
s, r = call("GET", "/me/stats", token=client_token)
check("statistiche", s == 200 and r["data"]["total_workouts"] > 0 and len(r["data"]["weeks"]) == 8, r)

# --- Feedback ---
print("\nFeedback")
s, r = call("POST", "/feedback", {"target_type": "program", "target_id": pid, "rating": 4, "comment": "Bello"}, token=client_token)
check("feedback su programma acquistato", s == 200)
s, r = call("POST", "/feedback", {"target_type": "program", "target_id": pid, "rating": 9}, token=client_token)
check("voto fuori scala -> 400", s == 400)
s, r = call("GET", f"/feedback?target_type=program&target_id={pid}", token=trainer_token)
check("lista feedback", s == 200 and r["data"][0]["rating"] == 4)
s, r = call("GET", "/pro/feedback", token=trainer_token)
check("feedback ricevuti dal trainer", s == 200 and len(r["data"]) >= 1)

# --- Coaching e progressi ---
print("\nProfessionisti e clienti")
s, r = call("GET", "/professionals", token=client_token)
check("elenco professionisti approvati", s == 200 and all(p["role"] in ("trainer", "nutritionist") for p in r["data"]))
s, r = call("GET", "/coaching", token=trainer_token)
check("clienti del trainer", s == 200 and any(c["first_name"] == "Luca" for c in r["data"]))
luca_id = client["id"]
s, r = call("GET", f"/pro/clients/{luca_id}", token=trainer_token)
check("scheda progressi del cliente", s == 200 and "frequency_per_week" in r["data"]["stats"], r)
new_client_token, new_client = login(new_user["username"], "password123")
s, r = call("GET", f"/pro/clients/{new_client['id']}", token=trainer_token)
check("cliente non collegato -> 403", s == 403)

nutri_token, nutri = login("nutri.demo")
s, r = call("POST", "/coaching", {"professional_id": nutri["id"]}, token=new_client_token)
check("richiesta di coaching", s == 201)
s, r = call("GET", "/coaching", token=nutri_token)
req = [c for c in r["data"] if c["client_id"] == new_client["id"]][0]
check("richiesta in attesa", req["status"] == "pending")
s, r = call("POST", "/nutrition/plans", {"client_id": new_client["id"], "title": "Piano"}, token=nutri_token)
check("piano a cliente non ancora accettato -> 403", s == 403)
s, r = call("POST", f"/coaching/{req['id']}/accept", token=nutri_token)
check("accettazione richiesta", s == 200)

# --- Nutrizione ---
print("\nNutrizione")
plan = {"client_id": new_client["id"], "title": "Piano equilibrato", "daily_kcal": 2200,
        "meals": [{"name": "Colazione", "description": "Yogurt e frutta", "kcal": 400}, {"name": "Pranzo", "kcal": 700}]}
s, r = call("POST", "/nutrition/plans", plan, token=nutri_token)
check("creazione piano", s == 201, r)
plan_id = r["data"]["id"]
s, r = call("GET", "/nutrition/plans", token=new_client_token)
check("il cliente vede il piano", s == 200 and r["data"][0]["id"] == plan_id)
s, r = call("GET", f"/nutrition/plans/{plan_id}", token=client_token)
check("un altro cliente non lo vede -> 404", s == 404)
s, r = call("POST", "/nutrition/adherence", {"plan_id": plan_id, "score": 80}, token=new_client_token)
check("registrazione aderenza", s == 200)
s, r = call("POST", "/nutrition/adherence", {"plan_id": plan_id, "score": 90}, token=new_client_token)
check("aggiornamento aderenza stesso giorno", s == 200)
s, r = call("POST", "/nutrition/adherence", {"plan_id": plan_id, "score": 90, "day": "2020-01-01"}, token=new_client_token)
check("aderenza troppo vecchia -> 400", s == 400)
s, r = call("GET", f"/nutrition/plans/{plan_id}", token=new_client_token)
check("dettaglio piano con pasti e aderenza", len(r["data"]["meals"]) == 2 and r["data"]["adherence"][0]["score"] == 90)
s, r = call("POST", "/nutrition/tips", {"client_id": new_client["id"], "text": "Bevi piu' acqua"}, token=nutri_token)
check("invio consiglio", s == 201)
s, r = call("GET", "/nutrition/tips", token=new_client_token)
check("il cliente legge il consiglio", s == 200 and r["data"][0]["text"] == "Bevi piu' acqua")
s, r = call("PUT", f"/nutrition/plans/{plan_id}", {**plan, "title": "Piano v2", "meals": []}, token=nutri_token)
check("modifica piano", s == 200)

# --- Chat ---
print("\nChat")
s, r = call("POST", "/messages", {"to": nutri["id"], "body": "Ciao Giulia!"}, token=new_client_token)
check("invio messaggio", s == 201 and r["data"]["mine"] == 1, r)
first_id = r["data"]["id"]
s, r = call("POST", "/messages", {"to": trainer["id"], "body": "Ciao"}, token=new_client_token)
check("messaggio a chi non e' collegato -> 403", s == 403)
s, r = call("GET", "/messages", token=nutri_token)
th = [t for t in r["data"] if t["id"] == new_client["id"]]
check("conversazione con messaggio non letto", th and th[0]["unread"] == 1)
s, r = call("GET", f"/messages/{new_client['id']}", token=nutri_token)
check("lettura conversazione", s == 200 and r["data"][-1]["body"] == "Ciao Giulia!")
s, r = call("GET", f"/messages/{new_client['id']}?after={first_id}", token=nutri_token)
check("polling dopo l'ultimo id", s == 200 and r["data"] == [])
s, r = call("GET", "/messages", token=nutri_token)
check("messaggio segnato come letto", [t for t in r["data"] if t["id"] == new_client["id"]][0]["unread"] == 0)

# --- Admin ---
print("\nAmministrazione")
admin_token, _ = login("admin.demo")
s, r = call("GET", "/admin/stats", token=client_token)
check("un cliente non vede le statistiche admin -> 403", s == 403)
s, r = call("GET", "/admin/stats", token=admin_token)
check("statistiche admin", s == 200 and r["data"]["users_total"] >= 5 and len(r["data"]["weeks"]) == 8)
s, r = call("GET", "/admin/users?pending=1", token=admin_token)
pending = [u for u in r["data"] if u["username"] == "pro" + suffix]
check("professionista in attesa", pending and pending[0]["approved"] == 0)
s, r = call("PUT", f"/admin/users/{pending[0]['id']}", {"approved": 1}, token=admin_token)
check("approvazione", s == 200)
s, r = call("GET", "/trainer/programs", token=pro_token)
check("dopo l'approvazione il trainer lavora", s == 200)
s, r = call("PUT", f"/admin/users/{new_client['id']}", {"approved": 0}, token=admin_token)
s, r = call("GET", "/me", token=new_client_token)
check("utente sospeso perde la sessione", s == 401)
s, r = call("POST", "/login", {"username": new_user["username"], "password": "password123"})
check("utente sospeso non puo' entrare", s == 403)

# --- Robustezza HTTP ---
print("\nRobustezza")
s, r = call("GET", "/inesistente", token=client_token)
check("endpoint inesistente -> 404", s == 404)
s, r = call("DELETE", "/ping")
check("metodo sbagliato -> 405", s == 405)
big = "x" * 50000
s, r = call("PUT", "/me", {"bio": big}, token=client_token)
check("body grande (50 KB) letto per intero, bio troppo lunga -> 400", s == 400 and "Bio" in r["message"])
s, r = call("PUT", "/me", {"bio": "Mi alleno 4 volte a settimana"}, token=client_token)
check("aggiornamento profilo", s == 200 and r["data"]["bio"].startswith("Mi alleno"))
s, r = call("DELETE", f"/programs/{pid}", token=trainer_token)
check("archiviazione programma", s == 200)
s, r = call("GET", f"/programs/{pid}", token=client_token)
check("chi l'ha acquistato continua a vederlo", s == 200)
s, r = call("POST", "/logout", token=client_token)
s, r = call("GET", "/me", token=client_token)
check("dopo il logout il token non vale piu'", s == 401)

print(f"\n{passed} superati, {failed} falliti")
sys.exit(1 if failed else 0)
