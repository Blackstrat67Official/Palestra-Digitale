/* Utility condivise per le pagine di login e registrazione */

// fetch con timeout: se il server non risponde entro `ms` la richiesta viene annullata
async function fetchWithTimeout(url, options = {}, ms = 15000) {
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), ms);
    console.info('[auth] richiesta a:', url);
    try {
        return await fetch(url, { ...options, signal: controller.signal });
    } catch (err) {
        if (err.name === 'AbortError') {
            const e = new Error(`Il server non risponde (${url}). Controlla che sia avviato e che l'indirizzo in config.js sia corretto.`);
            e.isTimeout = true;
            throw e;
        }
        throw err;
    } finally {
        clearTimeout(timer);
    }
}

// Mostra un messaggio di esito (usa textContent: nessun rischio di iniezione HTML)
function showMessage(box, type, text) {
    box.className = 'alert alert-' + (type === 'success' ? 'success' : 'error') + ' show';
    box.textContent = text;
}

function hideMessage(box) {
    box.className = 'alert';
    box.textContent = '';
}

// Attiva/disattiva lo stato di caricamento di un bottone
function setLoading(btn, loading, label) {
    btn.disabled = loading;
    btn.classList.toggle('is-loading', loading);
    btn.querySelector('.btn-label').textContent = label;
}

// Pulsanti "mostra/nascondi password"
document.querySelectorAll('[data-toggle-password]').forEach((toggle) => {
    toggle.addEventListener('click', () => {
        const input = document.getElementById(toggle.dataset.togglePassword);
        const show = input.type === 'password';
        input.type = show ? 'text' : 'password';
        toggle.setAttribute('aria-pressed', String(show));
        toggle.setAttribute('aria-label', show ? 'Nascondi password' : 'Mostra password');
    });
});