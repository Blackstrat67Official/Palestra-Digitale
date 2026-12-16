/* Utility condivise per le pagine di login e registrazione */

// Mostra un messaggio di esito (usa textContent: nessun rischio di iniezione HTML)
function showMessage(box, type, text) {
    box.className = 'alert alert-' + (type === 'success' ? 'success' : type === 'info' ? 'info' : 'error') + ' show';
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

// Se sei gia' loggato non ha senso restare su login/registrazione
if (PD.session.token && PD.session.user) {
    window.location.replace('dashboard.html');
}
