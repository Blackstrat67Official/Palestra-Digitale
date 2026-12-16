// ./scripts/api.js — sessione e chiamate al server C
// Richiede config.js caricato prima.

window.PD = window.PD || {};

(function (PD) {
    const TOKEN_KEY = 'pd_token';
    const USER_KEY = 'pd_user';

    // Pulizia della vecchia sessione (versione precedente: solo l'utente, senza token)
    localStorage.removeItem('gym_user');

    PD.session = {
        get token() { return localStorage.getItem(TOKEN_KEY); },
        get user() {
            try { return JSON.parse(localStorage.getItem(USER_KEY)); } catch { return null; }
        },
        save(token, user) {
            if (token) localStorage.setItem(TOKEN_KEY, token);
            localStorage.setItem(USER_KEY, JSON.stringify(user));
        },
        clear() {
            localStorage.removeItem(TOKEN_KEY);
            localStorage.removeItem(USER_KEY);
        },
    };

    class ApiError extends Error {
        constructor(message, status) {
            super(message);
            this.status = status;
        }
    }
    PD.ApiError = ApiError;

    /**
     * Chiama il server e restituisce il campo "data" della risposta
     * (oppure l'intera risposta se non c'e' "data", es. i messaggi di conferma).
     * In caso di errore lancia ApiError con il messaggio del server.
     */
    PD.api = async function (method, path, body, { timeout = 15000, redirectOn401 = true } = {}) {
        const controller = new AbortController();
        const timer = setTimeout(() => controller.abort(), timeout);
        const headers = {};
        if (body !== undefined) headers['Content-Type'] = 'application/json';
        if (PD.session.token) headers['Authorization'] = 'Bearer ' + PD.session.token;

        let res;
        try {
            res = await fetch(CONFIG.API_BASE_URL + path, {
                method,
                headers,
                body: body !== undefined ? JSON.stringify(body) : undefined,
                signal: controller.signal,
            });
        } catch (err) {
            throw new ApiError(err.name === 'AbortError'
                ? 'Il server non risponde. Controlla che sia avviato e che l\'indirizzo in config.js sia corretto.'
                : 'Impossibile contattare il server. Controlla che sia avviato.', 0);
        } finally {
            clearTimeout(timer);
        }

        let json = {};
        try { json = await res.json(); } catch { /* risposta vuota */ }

        if (res.status === 401 && redirectOn401 && PD.session.token) {
            PD.session.clear();
            window.location.href = 'login.html?scaduta=1';
            throw new ApiError('Sessione scaduta', 401);
        }
        if (!res.ok || json.status === 'error') {
            throw new ApiError(json.message || `Errore ${res.status}`, res.status);
        }
        return json.data !== undefined ? json.data : json;
    };

    PD.get = (path) => PD.api('GET', path);
    PD.post = (path, body = {}) => PD.api('POST', path, body);
    PD.put = (path, body = {}) => PD.api('PUT', path, body);
    PD.del = (path) => PD.api('DELETE', path);

    PD.logout = async function () {
        try { await PD.api('POST', '/logout', undefined, { redirectOn401: false }); } catch { /* il token puo' essere gia' scaduto */ }
        PD.session.clear();
        window.location.href = 'login.html';
    };
})(window.PD);
