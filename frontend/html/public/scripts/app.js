// ./scripts/app.js — area personale: menu per ruolo e router basato sull'hash (#/percorso)
//
// Ogni vista si registra con PD.route('/percorso/:id', ['ruoli'], async (params, query) => PD.h`...`).
// Dopo aver inserito l'HTML vengono eseguite le funzioni registrate con PD.onMount(fn);
// quando si cambia pagina vengono eseguite quelle registrate con PD.onLeave(fn) (es. per fermare un timer).

window.PD = window.PD || {};

(function (PD) {
    const h = PD.h;
    const routes = [];
    let mountQueue = [];
    let leaveQueue = [];
    let renderToken = 0;

    PD.route = (pattern, roles, render) => {
        const keys = [];
        const regex = new RegExp('^' + pattern.replace(/:(\w+)/g, (_, k) => { keys.push(k); return '([^/]+)'; }) + '$');
        routes.push({ pattern, regex, keys, roles, render });
    };
    PD.onMount = (fn) => mountQueue.push(fn);
    PD.onLeave = (fn) => leaveQueue.push(fn);
    PD.go = (hash) => { if (location.hash === hash) PD.refresh(); else location.hash = hash; };
    PD.refresh = () => renderRoute(true);

    // Il ruolo "effettivo": un professionista non ancora approvato vede solo la sala d'attesa
    PD.role = () => {
        const u = PD.session.user;
        if (!u) return null;
        if ((u.role === 'trainer' || u.role === 'nutritionist') && !u.approved) return 'pending';
        return u.role;
    };

    // ------------------------------------------------------------------
    // Menu laterale per ruolo
    // ------------------------------------------------------------------
    const NAV = {
        client: [
            ['#/home', 'Oggi', 'home'],
            ['#/programmi', 'Programmi', 'dumbbell'],
            ['#/allenamenti', 'Allenamenti', 'history'],
            ['#/nutrizione', 'Nutrizione', 'food'],
            ['#/professionisti', 'Professionisti', 'people'],
            ['#/messaggi', 'Messaggi', 'chat'],
            ['#/profilo', 'Profilo', 'user'],
        ],
        trainer: [
            ['#/home', 'Panoramica', 'home'],
            ['#/miei-programmi', 'I miei programmi', 'dumbbell'],
            ['#/clienti', 'Clienti', 'people'],
            ['#/feedback', 'Feedback', 'star'],
            ['#/messaggi', 'Messaggi', 'chat'],
            ['#/profilo', 'Profilo', 'user'],
        ],
        nutritionist: [
            ['#/home', 'Panoramica', 'home'],
            ['#/clienti', 'Clienti', 'people'],
            ['#/piani', 'Piani alimentari', 'clipboard'],
            ['#/feedback', 'Feedback', 'star'],
            ['#/messaggi', 'Messaggi', 'chat'],
            ['#/profilo', 'Profilo', 'user'],
        ],
        admin: [
            ['#/home', 'Panoramica', 'chart'],
            ['#/utenti', 'Utenti', 'shield'],
            ['#/programmi', 'Programmi', 'dumbbell'],
            ['#/profilo', 'Profilo', 'user'],
        ],
        pending: [
            ['#/home', 'Stato account', 'home'],
            ['#/profilo', 'Profilo', 'user'],
        ],
    };

    function renderShell() {
        const user = PD.session.user;
        const items = NAV[PD.role()] || [];
        document.getElementById('app-nav').innerHTML = h`${items.map(([href, label, icon]) => h`
            <a class="nav-link" href="${href}" data-nav="${href}">${PD.icon(icon)}<span>${label}</span>
            ${href === '#/messaggi' ? h`<span class="nav-badge" id="unread-badge" hidden></span>` : ''}</a>`)}`.html;

        document.getElementById('side-user').innerHTML = h`
            <span class="avatar">${PD.initials(user.first_name, user.last_name)}</span>
            <span class="who"><b>${PD.fullName(user) || user.username}</b><small>${PD.labels.role[user.role]}</small></span>
            <button class="btn btn-quiet btn-sm" id="logout-btn" title="Esci" aria-label="Esci">${PD.icon('logout')}</button>`.html;
        document.getElementById('logout-btn').addEventListener('click', PD.logout);
    }

    function highlightNav(path) {
        document.querySelectorAll('[data-nav]').forEach((a) => {
            const target = a.dataset.nav.slice(1);
            const active = path === target || (target !== '/home' && path.startsWith(target + '/'));
            a.classList.toggle('active', active);
            if (active) a.setAttribute('aria-current', 'page'); else a.removeAttribute('aria-current');
        });
    }

    // ------------------------------------------------------------------
    // Router
    // ------------------------------------------------------------------
    async function renderRoute(keepScroll = false) {
        const raw = location.hash.slice(1) || '/home';
        const [path, qs] = raw.split('?');
        const query = Object.fromEntries(new URLSearchParams(qs || ''));
        const role = PD.role();

        leaveQueue.forEach((fn) => { try { fn(); } catch { /* ignora */ } });
        leaveQueue = [];
        mountQueue = [];

        const route = routes.find((r) => r.regex.test(path) && r.roles.includes(role));
        const view = document.getElementById('view');
        highlightNav(path);

        if (!route) {
            if (path !== '/home') { location.replace('#/home'); return; }
            view.innerHTML = PD.empty('Pagina non disponibile', 'Questa sezione non esiste per il tuo profilo.').html;
            return;
        }

        const params = {};
        const m = path.match(route.regex);
        route.keys.forEach((k, i) => { params[k] = decodeURIComponent(m[i + 1]); });

        const token = ++renderToken;
        if (!keepScroll) {
            view.innerHTML = PD.skeleton().html;
            window.scrollTo({ top: 0 });
        }

        let html;
        try {
            html = await route.render(params, query);
        } catch (err) {
            if (token !== renderToken || err.status === 401) return; // 401: gia' reindirizzati al login
            console.error(err);
            html = h`<div class="error-state"><h2>Qualcosa non ha funzionato</h2><p style="margin:0 auto 20px">${err.message}</p>
                <button class="btn" onclick="PD.refresh()">Riprova</button></div>`;
            mountQueue = [];
        }
        if (token !== renderToken) return; // nel frattempo l'utente ha cambiato pagina

        view.innerHTML = html.html !== undefined ? html.html : String(html);
        if (!keepScroll) {
            view.classList.remove('entering');
            void view.offsetWidth; // riavvia l'animazione di ingresso
            view.classList.add('entering');
        }
        const queue = mountQueue;
        mountQueue = [];
        queue.forEach((fn) => fn(view));
        PD.countUp(view);
        const title = view.querySelector('.view-title');
        document.title = (title ? title.textContent + ' · ' : '') + 'Palestra Digitale';
    }

    // ------------------------------------------------------------------
    // Messaggi non letti (badge nel menu)
    // ------------------------------------------------------------------
    async function updateUnread() {
        const badge = document.getElementById('unread-badge');
        if (!badge || document.hidden) return;
        try {
            const threads = await PD.get('/messages');
            const n = threads.reduce((s, t) => s + (t.unread || 0), 0);
            badge.hidden = n === 0;
            badge.textContent = n > 9 ? '9+' : String(n);
        } catch { /* rete assente: riprova al prossimo giro */ }
    }
    PD.updateUnread = updateUnread;

    // ------------------------------------------------------------------
    // Avvio
    // ------------------------------------------------------------------
    document.addEventListener('DOMContentLoaded', async () => {
        if (!PD.session.token) {
            window.location.replace('login.html');
            return;
        }
        // Ricarichiamo i dati dal server: il ruolo o l'approvazione potrebbero essere cambiati
        try {
            const me = await PD.get('/me');
            PD.session.save(null, me);
        } catch (err) {
            if (err.status === 401) return; // gia' reindirizzato al login
            document.getElementById('view').innerHTML = h`<div class="error-state"><h2>Server non raggiungibile</h2>
                <p style="margin:0 auto 20px">${err.message}</p><button class="btn" onclick="location.reload()">Riprova</button></div>`.html;
            return;
        }

        renderShell();
        window.addEventListener('hashchange', () => renderRoute());
        renderRoute();

        if (document.getElementById('unread-badge')) {
            updateUnread();
            setInterval(updateUnread, 15000);
        }
    });
})(window.PD);
