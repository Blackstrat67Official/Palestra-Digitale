// ./scripts/views/professional.js — viste di personal trainer e nutrizionisti

(function (PD) {
    const h = PD.h;
    const L = PD.labels;

    // =================================================================
    // Professionista in attesa di approvazione
    // =================================================================
    PD.route('/home', ['pending'], async () => {
        const u = PD.session.user;
        return h`
        <header class="view-head"><div><h1 class="view-title">Ciao, ${u.first_name}</h1>
            <p class="view-sub">Il tuo profilo di ${L.role[u.role].toLowerCase()} è stato creato.</p></div></header>
        <div class="notice" style="max-width:720px">
            ${PD.icon('shield')}
            <div><b>In attesa di approvazione</b>
            Un amministratore deve verificare il tuo profilo prima che tu possa pubblicare contenuti e seguire clienti.
            Nel frattempo completa la tua presentazione: è la prima cosa che vedranno i clienti.</div>
        </div>
        <div style="margin-top:20px"><a class="btn btn-primary" href="#/profilo">Completa il profilo</a></div>`;
    });

    // Richieste in attesa (comune a trainer e nutrizionista)
    function pendingRequests(list) {
        const pending = list.filter((c) => c.status === 'pending');
        if (!pending.length) return '';
        return h`
        <section class="panel" style="margin-bottom:20px;border-color:rgba(255,181,71,.35)">
            <div class="panel-head"><h2 class="panel-title">Nuove richieste</h2><span class="tag tag-amber">${pending.length}</span></div>
            <div class="list">${pending.map((c) => h`
                <div class="row">
                    <span class="avatar">${PD.initials(c.first_name, c.last_name)}</span>
                    <div class="row-main"><div class="row-title">${PD.fullName(c)}</div><div class="row-sub">Richiesta ${PD.fmt.relative(c.created_at)}</div></div>
                    <div class="row-side">
                        <button class="btn btn-quiet btn-sm" data-decline="${c.id}">Rifiuta</button>
                        <button class="btn btn-primary btn-sm" data-accept="${c.id}">Accetta</button>
                    </div>
                </div>`)}
            </div>
        </section>`;
    }
    function bindRequests(view) {
        view.querySelectorAll('[data-accept]').forEach((b) => b.addEventListener('click', async () => {
            try { await PD.post(`/coaching/${b.dataset.accept}/accept`); PD.toast('Richiesta accettata'); PD.refresh(); }
            catch (err) { PD.toast(err.message, 'error'); }
        }));
        view.querySelectorAll('[data-decline]').forEach((b) => b.addEventListener('click', async () => {
            if (!await PD.confirm('Rifiutare la richiesta?', 'Il cliente potrà inviarne una nuova in futuro.', 'Rifiuta', true)) return;
            try { await PD.post(`/coaching/${b.dataset.decline}/end`); PD.toast('Richiesta rifiutata'); PD.refresh(); }
            catch (err) { PD.toast(err.message, 'error'); }
        }));
    }

    function feedbackList(items, limit) {
        if (!items.length) return h`<p class="muted">Ancora nessun feedback.</p>`;
        return h`<div class="list">${items.slice(0, limit).map((f) => h`
            <div class="row"><div class="row-main">
                <div>${PD.stars(f.rating)} <b style="margin-left:8px">${f.author}</b></div>
                <div class="row-sub">${f.target_title} · ${PD.fmt.relative(f.created_at)}</div>
                ${f.comment ? h`<p style="margin-top:6px">${f.comment}</p>` : ''}
            </div></div>`)}</div>`;
    }

    // =================================================================
    // HOME TRAINER
    // =================================================================
    PD.route('/home', ['trainer'], async () => {
        const [programs, clients, feedback] = await Promise.all([PD.get('/trainer/programs'), PD.get('/coaching'), PD.get('/pro/feedback')]);
        const active = clients.filter((c) => c.status === 'active');
        const revenue = programs.reduce((s, p) => s + (p.revenue_cents || 0), 0);
        const enrolled = programs.reduce((s, p) => s + p.enrolled_count, 0);
        const avg = feedback.length ? (feedback.reduce((s, f) => s + f.rating, 0) / feedback.length).toFixed(1) : null;
        const idle = active.filter((c) => !c.last_workout || (Date.now() - PD.parseDate(c.last_workout)) > 7 * 86400000);

        PD.onMount(bindRequests);
        return h`
        <header class="view-head">
            <div><h1 class="view-title">Panoramica</h1><p class="view-sub">I tuoi clienti e i tuoi programmi a colpo d'occhio.</p></div>
            <div class="view-actions"><a class="btn btn-primary" href="#/editor/nuovo">${PD.icon('plus')} Nuovo programma</a></div>
        </header>
        ${pendingRequests(clients)}
        <div class="stats" style="margin-bottom:20px">
            <div class="stat"><div class="stat-value" data-count="${active.length}">${active.length}</div><div class="stat-label">clienti attivi</div></div>
            <div class="stat"><div class="stat-value" data-count="${enrolled}">${enrolled}</div><div class="stat-label">acquisti dei tuoi programmi</div></div>
            <div class="stat"><div class="stat-value">${PD.fmt.money(revenue) === 'Gratis' ? '0 €' : PD.fmt.money(revenue)}</div><div class="stat-label">incassi (simulati)</div></div>
            <div class="stat"><div class="stat-value">${avg ? avg.replace('.', ',') : '—'}</div><div class="stat-label">voto medio</div></div>
        </div>
        <div class="grid grid-main">
            <div class="stack">
                <section class="panel">
                    <div class="panel-head"><h2 class="panel-title">Da ricontattare</h2><a class="btn btn-quiet btn-sm" href="#/clienti">Tutti i clienti</a></div>
                    ${idle.length ? h`<p class="muted" style="font-size:.9rem;margin-bottom:6px">Clienti senza allenamenti da più di una settimana.</p>
                    <div class="list">${idle.map((c) => h`
                        <div class="row"><span class="avatar">${PD.initials(c.first_name, c.last_name)}</span>
                        <div class="row-main"><div class="row-title">${PD.fullName(c)}</div><div class="row-sub">Ultimo allenamento: ${PD.fmt.relative(c.last_workout)}</div></div>
                        <div class="row-side"><a class="btn btn-sm" href="#/messaggi/${c.client_id}">Scrivi</a></div></div>`)}</div>`
                    : h`<p class="muted">${active.length ? 'Tutti i tuoi clienti si sono allenati negli ultimi 7 giorni.' : 'Non hai ancora clienti attivi. Arrivano quando qualcuno acquista un tuo programma o ti chiede di seguirlo.'}</p>`}
                </section>
                <section class="panel">
                    <div class="panel-head"><h2 class="panel-title">I tuoi programmi</h2><a class="btn btn-quiet btn-sm" href="#/miei-programmi">Gestisci</a></div>
                    ${programs.length ? h`<div class="list">${programs.slice(0, 5).map((p) => h`
                        <a class="row" href="#/programmi/${p.id}"><div class="row-main"><div class="row-title">${p.title}</div>
                        <div class="row-sub">${PD.plural(p.enrolled_count, 'iscritto', 'iscritti')}, ${PD.fmt.money(p.price_cents).toLowerCase()}</div></div>
                        <div class="row-side">${PD.stars(p.rating)}</div></a>`)}</div>`
                    : PD.empty('Nessun programma', 'Crea il primo: i clienti lo troveranno nel catalogo.', h`<a class="btn btn-primary" href="#/editor/nuovo">Crea un programma</a>`)}
                </section>
            </div>
            <section class="panel">
                <div class="panel-head"><h2 class="panel-title">Ultimi feedback</h2><a class="btn btn-quiet btn-sm" href="#/feedback">Tutti</a></div>
                ${feedbackList(feedback, 4)}
            </section>
        </div>`;
    });

    // =================================================================
    // HOME NUTRIZIONISTA
    // =================================================================
    PD.route('/home', ['nutritionist'], async () => {
        const [clients, plans, feedback] = await Promise.all([PD.get('/coaching'), PD.get('/nutrition/plans'), PD.get('/pro/feedback')]);
        const active = clients.filter((c) => c.status === 'active');
        const activePlans = plans.filter((p) => p.active);
        const adh = activePlans.filter((p) => p.adherence_7d !== null);
        const avgAdh = adh.length ? Math.round(adh.reduce((s, p) => s + p.adherence_7d, 0) / adh.length) : null;
        const withoutPlan = active.filter((c) => !c.my_plans);

        PD.onMount(bindRequests);
        return h`
        <header class="view-head">
            <div><h1 class="view-title">Panoramica</h1><p class="view-sub">I tuoi clienti e i loro piani alimentari.</p></div>
            <div class="view-actions"><a class="btn btn-primary" href="#/piani/nuovo">${PD.icon('plus')} Nuovo piano</a></div>
        </header>
        ${pendingRequests(clients)}
        <div class="stats" style="margin-bottom:20px">
            <div class="stat"><div class="stat-value" data-count="${active.length}">${active.length}</div><div class="stat-label">clienti attivi</div></div>
            <div class="stat"><div class="stat-value" data-count="${activePlans.length}">${activePlans.length}</div><div class="stat-label">piani attivi</div></div>
            <div class="stat ${avgAdh >= 80 ? 'lit' : ''}"><div class="stat-value">${avgAdh ?? '—'}<small>${avgAdh !== null ? '%' : ''}</small></div><div class="stat-label">aderenza media (7 gg)</div></div>
            <div class="stat"><div class="stat-value" data-count="${withoutPlan.length}">${withoutPlan.length}</div><div class="stat-label">clienti senza piano</div></div>
        </div>
        <div class="grid grid-main">
            <section class="panel">
                <div class="panel-head"><h2 class="panel-title">Aderenza dei piani</h2><a class="btn btn-quiet btn-sm" href="#/piani">Tutti i piani</a></div>
                ${activePlans.length ? h`<div class="list">${activePlans.map((p) => h`
                    <a class="row" href="#/clienti/${p.client_id}"><div class="row-main"><div class="row-title">${p.client_name}</div>
                    <div class="row-sub" style="margin-bottom:8px">${p.title}</div>
                    ${PD.progress(p.adherence_7d || 0, true)}</div>
                    <div class="row-side" style="min-width:48px;justify-content:flex-end"><b>${p.adherence_7d !== null ? `${p.adherence_7d}%` : '—'}</b></div></a>`)}</div>`
                : PD.empty('Nessun piano attivo', 'Crea un piano per uno dei tuoi clienti.', h`<a class="btn btn-primary" href="#/piani/nuovo">Crea un piano</a>`)}
                ${withoutPlan.length ? h`<p class="muted" style="margin-top:16px;font-size:.9rem">Senza piano: ${withoutPlan.map((c, i) => h`${i ? ', ' : ''}<a href="#/piani/nuovo?cliente=${c.client_id}" style="text-decoration:underline">${PD.fullName(c)}</a>`)}</p>` : ''}
            </section>
            <section class="panel">
                <div class="panel-head"><h2 class="panel-title">Ultimi feedback</h2><a class="btn btn-quiet btn-sm" href="#/feedback">Tutti</a></div>
                ${feedbackList(feedback, 4)}
            </section>
        </div>`;
    });

    // =================================================================
    // CLIENTI (trainer e nutrizionista)
    // =================================================================
    PD.route('/clienti', ['trainer', 'nutritionist'], async () => {
        const clients = await PD.get('/coaching');
        const active = clients.filter((c) => c.status === 'active');
        const nutri = PD.role() === 'nutritionist';

        PD.onMount((view) => {
            bindRequests(view);
            view.querySelectorAll('[data-end]').forEach((b) => b.addEventListener('click', async () => {
                if (!await PD.confirm('Concludere il percorso?', `Non seguirai più ${b.dataset.name}: non potrai vedere i suoi progressi né scrivergli.`, 'Concludi', true)) return;
                try { await PD.post(`/coaching/${b.dataset.end}/end`); PD.toast('Percorso concluso'); PD.refresh(); }
                catch (err) { PD.toast(err.message, 'error'); }
            }));
        });

        return h`
        <header class="view-head"><div><h1 class="view-title">Clienti</h1>
            <p class="view-sub">${nutri ? 'Le persone che segui e quanto rispettano il piano.' : 'Le persone che segui e quanto si allenano.'}</p></div></header>
        ${pendingRequests(clients)}
        ${active.length === 0 ? PD.empty('Nessun cliente attivo', nutri
            ? 'I clienti ti trovano nella sezione Professionisti e ti inviano una richiesta.'
            : 'Diventano tuoi clienti quando acquistano un tuo programma o ti chiedono di seguirli.')
        : h`
        <div class="table-wrap"><table class="table">
            <thead><tr><th>Cliente</th><th>Allenamenti (30 gg)</th><th>Ultimo allenamento</th><th>Aderenza alimentare</th><th>${nutri ? 'Piano' : 'Tuoi programmi'}</th><th></th></tr></thead>
            <tbody>${active.map((c) => h`
                <tr>
                    <td><a href="#/clienti/${c.client_id}" style="display:flex;gap:10px;align-items:center;font-weight:600">
                        <span class="avatar">${PD.initials(c.first_name, c.last_name)}</span>${PD.fullName(c)}</a></td>
                    <td>${c.workouts_30d}</td>
                    <td>${PD.fmt.relative(c.last_workout)}</td>
                    <td>${c.adherence_30d !== null ? `${c.adherence_30d}%` : '—'}</td>
                    <td>${nutri ? (c.my_plans ? h`<span class="tag tag-ok">Attivo</span>` : h`<a class="btn btn-sm" href="#/piani/nuovo?cliente=${c.client_id}">Crea piano</a>`) : c.my_programs}</td>
                    <td style="text-align:right;white-space:nowrap">
                        <a class="btn btn-sm" href="#/clienti/${c.client_id}">Progressi</a>
                        <a class="btn btn-quiet btn-sm" href="#/messaggi/${c.client_id}" aria-label="Scrivi a ${PD.fullName(c)}">${PD.icon('chat')}</a>
                        <button class="btn btn-quiet btn-sm" data-end="${c.id}" data-name="${c.first_name}" title="Concludi il percorso" aria-label="Concludi il percorso">${PD.icon('trash')}</button>
                    </td>
                </tr>`)}
            </tbody>
        </table></div>`}`;
    });

    // =================================================================
    // FEEDBACK RICEVUTI
    // =================================================================
    PD.route('/feedback', ['trainer', 'nutritionist'], async () => {
        const list = await PD.get('/pro/feedback');
        const avg = list.length ? (list.reduce((s, f) => s + f.rating, 0) / list.length).toFixed(1) : null;
        return h`
        <header class="view-head"><div><h1 class="view-title">Feedback</h1>
            <p class="view-sub">${list.length ? `${list.length} recensioni, voto medio ${avg.replace('.', ',')}` : 'Cosa pensano i clienti dei tuoi contenuti.'}</p></div></header>
        <section class="panel">${feedbackList(list, 50)}</section>`;
    });

    // =================================================================
    // I MIEI PROGRAMMI (trainer)
    // =================================================================
    PD.route('/miei-programmi', ['trainer'], async () => {
        const programs = await PD.get('/trainer/programs');
        PD.onMount((view) => {
            view.querySelectorAll('[data-archive]').forEach((b) => b.addEventListener('click', async () => {
                if (!await PD.confirm('Archiviare il programma?', 'Sparisce dal catalogo. Chi l\'ha già acquistato continua a vederlo.', 'Archivia', true)) return;
                try { await PD.del('/programs/' + b.dataset.archive); PD.toast('Programma archiviato'); PD.refresh(); }
                catch (err) { PD.toast(err.message, 'error'); }
            }));
        });
        return h`
        <header class="view-head">
            <div><h1 class="view-title">I miei programmi</h1><p class="view-sub">Crea, modifica e pubblica i tuoi programmi di allenamento.</p></div>
            <div class="view-actions"><a class="btn btn-primary" href="#/editor/nuovo">${PD.icon('plus')} Nuovo programma</a></div>
        </header>
        ${programs.length === 0 ? PD.empty('Nessun programma', 'Il primo programma che pubblichi compare subito nel catalogo dei clienti.', h`<a class="btn btn-primary" href="#/editor/nuovo">Crea un programma</a>`)
        : h`<div class="table-wrap"><table class="table">
            <thead><tr><th>Programma</th><th>Stato</th><th>Prezzo</th><th>Iscritti</th><th>Incassi</th><th>Voto</th><th></th></tr></thead>
            <tbody>${programs.map((p) => h`
                <tr>
                    <td><a href="#/programmi/${p.id}" style="font-weight:600">${p.title}</a>
                        <div class="faint" style="font-size:.8rem">${L.goal[p.goal]}, ${L.level[p.level].toLowerCase()}, ${p.duration_weeks} sett.</div></td>
                    <td>${p.published ? h`<span class="tag tag-ok">Pubblicato</span>` : h`<span class="tag">Bozza</span>`}</td>
                    <td>${PD.fmt.money(p.price_cents)}</td>
                    <td>${p.enrolled_count}</td>
                    <td>${p.revenue_cents ? PD.fmt.money(p.revenue_cents) : '—'}</td>
                    <td>${PD.stars(p.rating, p.rating_count)}</td>
                    <td style="text-align:right;white-space:nowrap">
                        <a class="btn btn-sm" href="#/editor/${p.id}">Modifica</a>
                        <button class="btn btn-quiet btn-sm" data-archive="${p.id}" aria-label="Archivia ${p.title}">${PD.icon('trash')}</button>
                    </td>
                </tr>`)}
            </tbody></table></div>`}`;
    });

    // =================================================================
    // EDITOR PROGRAMMA (trainer)
    // =================================================================
    const exRow = (e = {}) => h`
        <div class="ex-row">
            <input class="input input-sm" data-k="name" value="${e.name || ''}" placeholder="Esercizio" maxlength="80" aria-label="Nome esercizio">
            <input class="input input-sm" data-k="sets" type="number" min="1" max="20" value="${e.sets || 3}" aria-label="Serie">
            <input class="input input-sm" data-k="reps" value="${e.reps || '10'}" maxlength="20" aria-label="Ripetizioni">
            <input class="input input-sm rest" data-k="rest_seconds" type="number" min="0" max="900" step="15" value="${e.rest_seconds ?? 60}" aria-label="Recupero in secondi">
            <button type="button" class="icon-action" data-remove-ex aria-label="Rimuovi esercizio">${PD.icon('trash')}</button>
        </div>`;

    const dayBlock = (d = {}, i = 0) => h`
        <div class="editor-day">
            <div class="editor-day-head">
                <span class="day-num" style="font-family:var(--font-display);font-weight:800;font-size:1.5rem;color:var(--dust-2)">${i + 1}</span>
                <input class="input" data-k="title" value="${d.title || ''}" placeholder="Titolo del giorno, es. Gambe" maxlength="80" aria-label="Titolo del giorno">
                <input class="input mins" data-k="est_minutes" type="number" min="5" max="300" value="${d.est_minutes || 45}" aria-label="Durata stimata in minuti" title="Minuti stimati" placeholder="min">
                <button type="button" class="icon-action" data-remove-day aria-label="Rimuovi giorno">${PD.icon('trash')}</button>
            </div>
            <div class="ex-row head"><span>Esercizio</span><span>Serie</span><span>Ripetizioni</span><span class="rest">Recupero (s)</span><span></span></div>
            <div class="ex-list">${(d.exercises && d.exercises.length ? d.exercises : [{}]).map((e) => exRow(e))}</div>
            <button type="button" class="btn btn-quiet btn-sm" data-add-ex>${PD.icon('plus')} Aggiungi esercizio</button>
        </div>`;

    PD.route('/editor/:id', ['trainer'], async ({ id }) => {
        const isNew = id === 'nuovo';
        const p = isNew
            ? { title: '', description: '', goal: 'tonificazione', level: 'principiante', duration_weeks: 4, sessions_per_week: 3, price_cents: 0, published: 1, days: [{ title: 'Giorno A', est_minutes: 45, exercises: [{}] }] }
            : await PD.get('/programs/' + id);
        if (!isNew && !p.is_author) throw new Error('Puoi modificare solo i tuoi programmi.');

        PD.onMount((view) => {
            const form = view.querySelector('#program-form');
            const days = view.querySelector('#days');
            const renumber = () => days.querySelectorAll('.editor-day .day-num').forEach((n, i) => { n.textContent = i + 1; });

            view.querySelector('#add-day').addEventListener('click', () => {
                const n = days.children.length;
                if (n >= 14) { PD.toast('Massimo 14 giorni', 'error'); return; }
                days.insertAdjacentHTML('beforeend', dayBlock({ title: '' }, n).html);
                days.lastElementChild.querySelector('[data-k="title"]').focus();
            });
            days.addEventListener('click', (e) => {
                const btn = e.target.closest('button');
                if (!btn) return;
                const day = btn.closest('.editor-day');
                if (btn.hasAttribute('data-add-ex')) {
                    const list = day.querySelector('.ex-list');
                    list.insertAdjacentHTML('beforeend', exRow().html);
                    list.lastElementChild.querySelector('input').focus();
                } else if (btn.hasAttribute('data-remove-ex')) {
                    if (day.querySelectorAll('.ex-list .ex-row').length > 1) btn.closest('.ex-row').remove();
                    else PD.toast('Ogni giorno deve avere almeno un esercizio', 'error');
                } else if (btn.hasAttribute('data-remove-day')) {
                    if (days.children.length > 1) { day.remove(); renumber(); }
                    else PD.toast('Serve almeno un giorno', 'error');
                }
            });

            form.addEventListener('submit', async (e) => {
                e.preventDefault();
                const v = PD.formValues(form);
                const body = {
                    title: v.title, description: v.description, goal: v.goal, level: v.level,
                    duration_weeks: v.duration_weeks, sessions_per_week: v.sessions_per_week,
                    price_cents: Math.round((Number(String(v.price).replace(',', '.')) || 0) * 100),
                    published: v.published ? 1 : 0,
                    days: [...days.querySelectorAll('.editor-day')].map((d) => ({
                        title: d.querySelector('[data-k="title"]').value.trim(),
                        est_minutes: Number(d.querySelector('[data-k="est_minutes"]').value) || 45,
                        exercises: [...d.querySelectorAll('.ex-list .ex-row')].map((r) => ({
                            name: r.querySelector('[data-k="name"]').value.trim(),
                            sets: Number(r.querySelector('[data-k="sets"]').value) || 3,
                            reps: r.querySelector('[data-k="reps"]').value.trim() || '10',
                            rest_seconds: Number(r.querySelector('[data-k="rest_seconds"]').value) || 0,
                        })).filter((x) => x.name),
                    })),
                };
                const btn = form.querySelector('[type=submit]');
                btn.classList.add('is-loading');
                try {
                    if (isNew) await PD.post('/programs', body); else await PD.put('/programs/' + id, body);
                    PD.toast(isNew ? 'Programma creato' : 'Modifiche salvate');
                    location.hash = '#/miei-programmi';
                } catch (err) {
                    PD.toast(err.message, 'error');
                    btn.classList.remove('is-loading');
                }
            });
        });

        const sel = (name, map, value) => h`<select class="input" name="${name}" id="e-${name}">${Object.entries(map).map(([k, l]) => h`<option value="${k}" ${k === value ? PD.raw('selected') : ''}>${l}</option>`)}</select>`;
        return h`
        <a class="back" href="#/miei-programmi">${PD.icon('back')} I miei programmi</a>
        <form id="program-form" novalidate>
            <header class="view-head">
                <div><h1 class="view-title">${isNew ? 'Nuovo programma' : 'Modifica programma'}</h1>
                <p class="view-sub">${isNew ? 'Definisci le informazioni principali e i giorni di allenamento.' : 'Le modifiche sono visibili subito a chi ha acquistato il programma.'}</p></div>
                <div class="view-actions">
                    <label class="toggle"><input type="checkbox" name="published" ${p.published ? PD.raw('checked') : ''}> Pubblicato nel catalogo</label>
                    <button class="btn btn-primary" type="submit">${isNew ? 'Crea programma' : 'Salva modifiche'}</button>
                </div>
            </header>
            <div class="grid grid-main">
                <div>
                    <div class="panel-head"><h2 class="panel-title">Giorni di allenamento</h2>
                        <button type="button" class="btn btn-sm" id="add-day">${PD.icon('plus')} Aggiungi giorno</button></div>
                    <div id="days">${p.days.map((d, i) => dayBlock(d, i))}</div>
                </div>
                <div class="panel buy-box">
                    <div class="field"><label for="e-title">Titolo</label><input class="input" id="e-title" name="title" value="${p.title}" maxlength="120" required placeholder="Es. Full body per principianti"></div>
                    <div class="field"><label for="e-desc">Descrizione</label><textarea class="input" id="e-desc" name="description" maxlength="2000" placeholder="A chi è adatto, cosa serve, cosa aspettarsi">${p.description}</textarea></div>
                    <div class="form-grid">
                        <div class="field"><label for="e-goal">Obiettivo</label>${sel('goal', L.goal, p.goal)}</div>
                        <div class="field"><label for="e-level">Livello</label>${sel('level', L.level, p.level)}</div>
                        <div class="field"><label for="e-weeks">Durata (settimane)</label><input class="input" type="number" id="e-weeks" name="duration_weeks" min="1" max="52" value="${p.duration_weeks}"></div>
                        <div class="field"><label for="e-spw">Allenamenti a settimana</label><input class="input" type="number" id="e-spw" name="sessions_per_week" min="1" max="7" value="${p.sessions_per_week}"></div>
                        <div class="field full"><label for="e-price">Prezzo in euro (0 = gratis)</label><input class="input" id="e-price" name="price" inputmode="decimal" value="${(p.price_cents / 100).toFixed(2).replace('.', ',')}"></div>
                    </div>
                </div>
            </div>
        </form>`;
    });

    // =================================================================
    // PIANI ALIMENTARI (nutrizionista)
    // =================================================================
    PD.route('/piani', ['nutritionist'], async () => {
        const plans = await PD.get('/nutrition/plans');
        return h`
        <header class="view-head">
            <div><h1 class="view-title">Piani alimentari</h1><p class="view-sub">Un piano attivo per cliente: quando ne crei uno nuovo, il precedente viene archiviato.</p></div>
            <div class="view-actions"><a class="btn btn-primary" href="#/piani/nuovo">${PD.icon('plus')} Nuovo piano</a></div>
        </header>
        ${plans.length === 0 ? PD.empty('Nessun piano', 'Crea il primo piano per uno dei tuoi clienti.', h`<a class="btn btn-primary" href="#/piani/nuovo">Crea un piano</a>`)
        : h`<div class="table-wrap"><table class="table">
            <thead><tr><th>Piano</th><th>Cliente</th><th>Calorie</th><th>Aderenza (7 gg)</th><th>Stato</th><th></th></tr></thead>
            <tbody>${plans.map((p) => h`
                <tr>
                    <td><b>${p.title}</b><div class="faint" style="font-size:.8rem">${p.meals_count} pasti, aggiornato ${PD.fmt.relative(p.updated_at)}</div></td>
                    <td><a href="#/clienti/${p.client_id}">${p.client_name}</a></td>
                    <td>${p.daily_kcal ? `${p.daily_kcal} kcal` : '—'}</td>
                    <td>${p.adherence_7d !== null ? `${p.adherence_7d}%` : '—'}</td>
                    <td>${p.active ? h`<span class="tag tag-ok">Attivo</span>` : h`<span class="tag">Archiviato</span>`}</td>
                    <td style="text-align:right"><a class="btn btn-sm" href="#/piani/${p.id}">Modifica</a></td>
                </tr>`)}
            </tbody></table></div>`}`;
    });

    const mealRow = (m = {}) => h`
        <div class="meal-row">
            <input class="input input-sm" data-k="name" value="${m.name || ''}" placeholder="Pasto, es. Colazione" maxlength="60" aria-label="Nome del pasto">
            <input class="input input-sm meal-desc" data-k="description" value="${m.description || ''}" placeholder="Cosa mangiare" maxlength="1000" aria-label="Descrizione">
            <input class="input input-sm meal-k" data-k="kcal" type="number" min="0" max="3000" value="${m.kcal || ''}" placeholder="kcal" aria-label="Calorie">
            <button type="button" class="icon-action" data-remove-meal aria-label="Rimuovi pasto">${PD.icon('trash')}</button>
        </div>`;

    PD.route('/piani/:id', ['nutritionist'], async ({ id }, query) => {
        const isNew = id === 'nuovo';
        const clients = (await PD.get('/coaching')).filter((c) => c.status === 'active');
        const plan = isNew
            ? { title: '', description: '', daily_kcal: '', active: 1, client_id: query.cliente || '',
                meals: [{ name: 'Colazione' }, { name: 'Pranzo' }, { name: 'Spuntino' }, { name: 'Cena' }] }
            : await PD.get('/nutrition/plans/' + id);

        if (isNew && !clients.length) {
            return h`<a class="back" href="#/piani">${PD.icon('back')} Piani</a>
            ${PD.empty('Nessun cliente attivo', 'Puoi creare piani solo per i clienti che segui. Accetta una richiesta dalla sezione Clienti.', h`<a class="btn btn-primary" href="#/clienti">Vai ai clienti</a>`)}`;
        }

        PD.onMount((view) => {
            const form = view.querySelector('#plan-form');
            const meals = view.querySelector('#meals');
            view.querySelector('#add-meal').addEventListener('click', () => {
                if (meals.children.length >= 12) { PD.toast('Massimo 12 pasti', 'error'); return; }
                meals.insertAdjacentHTML('beforeend', mealRow().html);
                meals.lastElementChild.querySelector('input').focus();
            });
            meals.addEventListener('click', (e) => {
                const btn = e.target.closest('[data-remove-meal]');
                if (btn) btn.closest('.meal-row').remove();
            });
            form.addEventListener('submit', async (e) => {
                e.preventDefault();
                const v = PD.formValues(form);
                const body = {
                    title: v.title, description: v.description, daily_kcal: v.daily_kcal || 0,
                    active: isNew ? 1 : (v.active ? 1 : 0),
                    meals: [...meals.querySelectorAll('.meal-row')].map((r) => ({
                        name: r.querySelector('[data-k="name"]').value.trim(),
                        description: r.querySelector('[data-k="description"]').value.trim(),
                        kcal: Number(r.querySelector('[data-k="kcal"]').value) || 0,
                    })).filter((m) => m.name),
                };
                if (isNew) body.client_id = v.client_id;
                const btn = form.querySelector('[type=submit]');
                btn.classList.add('is-loading');
                try {
                    if (isNew) await PD.post('/nutrition/plans', body); else await PD.put('/nutrition/plans/' + id, body);
                    PD.toast(isNew ? 'Piano creato' : 'Modifiche salvate');
                    location.hash = '#/piani';
                } catch (err) {
                    PD.toast(err.message, 'error');
                    btn.classList.remove('is-loading');
                }
            });
        });

        return h`
        <a class="back" href="#/piani">${PD.icon('back')} Piani</a>
        <form id="plan-form" novalidate>
            <header class="view-head">
                <div><h1 class="view-title">${isNew ? 'Nuovo piano' : 'Modifica piano'}</h1>
                <p class="view-sub">${isNew ? 'Il cliente lo vedrà subito nella sua sezione Nutrizione.' : `Piano di ${plan.client_name}`}</p></div>
                <div class="view-actions">
                    ${!isNew ? h`<label class="toggle"><input type="checkbox" name="active" ${plan.active ? PD.raw('checked') : ''}> Attivo</label>` : ''}
                    <button class="btn btn-primary" type="submit">${isNew ? 'Crea piano' : 'Salva modifiche'}</button>
                </div>
            </header>
            <div class="grid grid-main">
                <section class="panel">
                    <div class="panel-head"><h2 class="panel-title">Pasti</h2>
                        <button type="button" class="btn btn-sm" id="add-meal">${PD.icon('plus')} Aggiungi pasto</button></div>
                    <div id="meals">${plan.meals.map((m) => mealRow(m))}</div>
                </section>
                <section class="panel">
                    ${isNew ? h`<div class="field"><label for="pl-client">Cliente</label>
                        <select class="input" id="pl-client" name="client_id" required>
                            ${clients.map((c) => h`<option value="${c.client_id}" ${c.client_id === plan.client_id ? PD.raw('selected') : ''}>${PD.fullName(c)}</option>`)}
                        </select></div>` : ''}
                    <div class="field"><label for="pl-title">Titolo</label><input class="input" id="pl-title" name="title" value="${plan.title}" maxlength="120" required placeholder="Es. Ricomposizione corporea"></div>
                    <div class="field"><label for="pl-kcal">Calorie giornaliere</label><input class="input" type="number" id="pl-kcal" name="daily_kcal" min="800" max="6000" step="50" value="${plan.daily_kcal || ''}" placeholder="Es. 2200"></div>
                    <div class="field"><label for="pl-desc">Indicazioni generali</label><textarea class="input" id="pl-desc" name="description" maxlength="3000" rows="6" placeholder="Idratazione, sostituzioni consentite, orari">${plan.description}</textarea></div>
                </section>
            </div>
        </form>`;
    });
})(window.PD);
