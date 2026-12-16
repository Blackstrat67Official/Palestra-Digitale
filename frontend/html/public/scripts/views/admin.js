// ./scripts/views/admin.js — viste dell'amministratore

(function (PD) {
    const h = PD.h;
    const L = PD.labels;

    async function updateUser(id, body, okMessage) {
        try {
            await PD.put('/admin/users/' + id, body);
            PD.toast(okMessage);
            PD.refresh();
        } catch (err) { PD.toast(err.message, 'error'); }
    }

    function statusTag(u) {
        if (u.approved) return h`<span class="tag tag-ok">Attivo</span>`;
        return u.role === 'client' ? h`<span class="tag tag-danger">Sospeso</span>` : h`<span class="tag tag-amber">Da approvare</span>`;
    }

    // =================================================================
    // PANORAMICA
    // =================================================================
    PD.route('/home', ['admin'], async () => {
        const [s, pending] = await Promise.all([PD.get('/admin/stats'), PD.get('/admin/users?pending=1')]);
        const toApprove = pending.filter((u) => u.role === 'trainer' || u.role === 'nutritionist');

        PD.onMount((view) => {
            view.querySelectorAll('[data-approve]').forEach((b) => b.addEventListener('click', () =>
                updateUser(b.dataset.approve, { approved: 1 }, 'Professionista approvato')));
        });

        return h`
        <header class="view-head"><div><h1 class="view-title">Panoramica</h1><p class="view-sub">Lo stato della piattaforma.</p></div></header>

        ${toApprove.length ? h`
        <section class="panel" style="margin-bottom:20px;border-color:rgba(255,181,71,.35)">
            <div class="panel-head"><h2 class="panel-title">Professionisti da approvare</h2><span class="tag tag-amber">${toApprove.length}</span></div>
            <div class="list">${toApprove.map((u) => h`
                <div class="row">
                    <span class="avatar">${PD.initials(u.first_name, u.last_name)}</span>
                    <div class="row-main"><div class="row-title">${PD.fullName(u)} <span class="faint" style="font-weight:400">@${u.username}</span></div>
                    <div class="row-sub">${L.role[u.role]}${u.specialty ? `, ${u.specialty}` : ''}. Registrato ${PD.fmt.relative(u.registration_date)}, ${u.email}</div></div>
                    <div class="row-side"><button class="btn btn-primary btn-sm" data-approve="${u.id}">Approva</button></div>
                </div>`)}</div>
        </section>` : ''}

        <div class="stats" style="margin-bottom:20px">
            <div class="stat"><div class="stat-value" data-count="${s.users_total}">${s.users_total}</div><div class="stat-label">utenti (${s.new_users_7d} nuovi in 7 gg)</div></div>
            <div class="stat"><div class="stat-value" data-count="${s.clients}">${s.clients}</div><div class="stat-label">clienti</div></div>
            <div class="stat"><div class="stat-value" data-count="${s.trainers + s.nutritionists}">${s.trainers + s.nutritionists}</div><div class="stat-label">professionisti (${s.trainers} trainer, ${s.nutritionists} nutriz.)</div></div>
            <div class="stat"><div class="stat-value" data-count="${s.programs}">${s.programs}</div><div class="stat-label">programmi</div></div>
        </div>
        <div class="stats" style="margin-bottom:20px">
            <div class="stat"><div class="stat-value" data-count="${s.enrollments}">${s.enrollments}</div><div class="stat-label">acquisti</div></div>
            <div class="stat"><div class="stat-value">${s.revenue_cents ? PD.fmt.money(s.revenue_cents) : '0 €'}</div><div class="stat-label">transato (simulato)</div></div>
            <div class="stat"><div class="stat-value" data-count="${s.workouts_7d}">${s.workouts_7d}</div><div class="stat-label">allenamenti negli ultimi 7 gg</div></div>
            <div class="stat"><div class="stat-value">${s.avg_rating !== null ? String(s.avg_rating).replace('.', ',') : '—'}</div><div class="stat-label">voto medio dei feedback</div></div>
        </div>
        <div class="grid grid-2">
            <section class="panel">
                <div class="panel-head"><h2 class="panel-title">Iscrizioni per settimana</h2></div>
                ${PD.weekBars(s.weeks, 'signups')}
            </section>
            <section class="panel">
                <div class="panel-head"><h2 class="panel-title">Allenamenti per settimana</h2></div>
                ${PD.weekBars(s.weeks, 'workouts')}
            </section>
        </div>`;
    });

    // =================================================================
    // UTENTI
    // =================================================================
    const state = { q: '', role: '' };

    function usersTable(users) {
        const me = PD.session.user;
        if (!users.length) return PD.empty('Nessun utente trovato', 'Prova con un\'altra ricerca.');
        return h`<div class="table-wrap"><table class="table">
            <thead><tr><th>Utente</th><th>Email</th><th>Ruolo</th><th>Stato</th><th>Iscritto</th><th></th></tr></thead>
            <tbody>${users.map((u) => h`
                <tr>
                    <td><div style="display:flex;gap:10px;align-items:center"><span class="avatar">${PD.initials(u.first_name, u.last_name)}</span>
                        <div><b>${PD.fullName(u)}</b><div class="faint" style="font-size:.8rem">@${u.username}</div></div></div></td>
                    <td>${u.email}</td>
                    <td>${u.id === me.id ? L.role[u.role] : h`
                        <select class="input input-sm" data-role="${u.id}" aria-label="Ruolo di ${u.username}" style="width:auto">
                            ${Object.entries(L.role).map(([k, l]) => h`<option value="${k}" ${k === u.role ? PD.raw('selected') : ''}>${l}</option>`)}
                        </select>`}</td>
                    <td>${statusTag(u)}</td>
                    <td class="nowrap">${PD.fmt.date(u.registration_date, { day: 'numeric', month: 'short', year: 'numeric' })}</td>
                    <td style="text-align:right;white-space:nowrap">${u.id === me.id ? h`<span class="faint">Sei tu</span>`
                        : u.approved ? h`<button class="btn btn-quiet btn-sm" data-suspend="${u.id}" data-name="${u.username}">Sospendi</button>`
                        : h`<button class="btn btn-primary btn-sm" data-activate="${u.id}">${u.role === 'client' ? 'Riattiva' : 'Approva'}</button>`}
                        ${u.role === 'client' && u.id !== me.id ? h`<a class="btn btn-quiet btn-sm" href="#/clienti/${u.id}">Progressi</a>` : ''}</td>
                </tr>`)}
            </tbody></table></div>`;
    }

    PD.route('/utenti', ['admin'], async () => {
        const load = () => {
            const qs = new URLSearchParams();
            if (state.q) qs.set('q', state.q);
            if (state.role) qs.set('role', state.role);
            return PD.get('/admin/users?' + qs);
        };
        const users = await load();

        PD.onMount((view) => {
            const box = view.querySelector('#users');
            const bind = () => {
                box.querySelectorAll('[data-activate]').forEach((b) => b.addEventListener('click', () =>
                    updateUser(b.dataset.activate, { approved: 1 }, 'Utente attivato')));
                box.querySelectorAll('[data-suspend]').forEach((b) => b.addEventListener('click', async () => {
                    if (!await PD.confirm(`Sospendere @${b.dataset.name}?`, 'L\'utente viene disconnesso subito e non potrà più accedere finché non lo riattivi.', 'Sospendi', true)) return;
                    updateUser(b.dataset.suspend, { approved: 0 }, 'Utente sospeso');
                }));
                box.querySelectorAll('[data-role]').forEach((s) => s.addEventListener('change', async () => {
                    const label = L.role[s.value];
                    if (!await PD.confirm('Cambiare ruolo?', `L'utente diventerà "${label}".`, 'Cambia ruolo')) { PD.refresh(); return; }
                    updateUser(s.dataset.role, { role: s.value }, 'Ruolo aggiornato');
                }));
            };
            const reload = async () => {
                try { box.innerHTML = usersTable(await load()).html; bind(); }
                catch (err) { PD.toast(err.message, 'error'); }
            };
            bind();
            const search = view.querySelector('#u-q');
            search.value = state.q;
            search.addEventListener('input', PD.debounce(() => { state.q = search.value.trim(); reload(); }));
            view.querySelectorAll('[data-filter-role]').forEach((c) => c.addEventListener('click', () => {
                state.role = c.dataset.filterRole;
                view.querySelectorAll('[data-filter-role]').forEach((x) => x.classList.toggle('active', x === c));
                reload();
            }));
        });

        const chip = (v, l) => h`<button class="chip ${state.role === v ? 'active' : ''}" data-filter-role="${v}">${l}</button>`;
        return h`
        <header class="view-head"><div><h1 class="view-title">Utenti</h1><p class="view-sub">Approva i professionisti, sospendi gli account, cambia i ruoli.</p></div></header>
        <div class="filters">
            <div class="chips">${chip('', 'Tutti')}${Object.entries(L.role).map(([k, l]) => chip(k, l))}</div>
            <label class="search"><span class="sr-only">Cerca</span>${PD.icon('search')}<input class="input input-sm" id="u-q" placeholder="Nome, username o email"></label>
        </div>
        <div id="users">${usersTable(users)}</div>`;
    });
})(window.PD);
