// ./scripts/views/common.js — viste condivise tra piu' ruoli:
// catalogo e dettaglio programmi, chat, profilo, scheda progressi di un cliente.

(function (PD) {
    const h = PD.h;
    const L = PD.labels;

    // =================================================================
    // CATALOGO PROGRAMMI  (cliente, admin)
    // =================================================================
    const filters = { goal: '', level: '', max_weeks: '', q: '' };

    function programCard(p) {
        return h`
        <a class="pcard" href="#/programmi/${p.id}">
            <div class="pcard-top">
                <div style="display:flex;gap:6px;flex-wrap:wrap">
                    <span class="tag">${L.goal[p.goal] || p.goal}</span>
                    <span class="tag">${L.level[p.level] || p.level}</span>
                    ${p.enrolled ? h`<span class="tag tag-amber">Già tuo</span>` : ''}
                </div>
                <span class="price ${p.price_cents ? '' : 'free'}">${PD.fmt.money(p.price_cents)}</span>
            </div>
            <h3>${p.title}</h3>
            <p>${p.description}</p>
            <div class="pcard-meta">
                <span><b>${p.duration_weeks}</b> settimane</span>
                <span><b>${p.sessions_per_week}</b> a settimana</span>
                <span>${PD.stars(p.rating, p.rating_count)}</span>
            </div>
            <div class="faint" style="font-size:.85rem;margin-top:10px">con ${p.trainer_name}</div>
        </a>`;
    }

    async function loadCatalog(container, trainerId) {
        const qs = new URLSearchParams();
        Object.entries(filters).forEach(([k, v]) => { if (v) qs.set(k, v); });
        if (trainerId) qs.set('trainer_id', trainerId);
        const list = await PD.get('/programs?' + qs.toString());
        container.innerHTML = (list.length
            ? h`${list.map(programCard)}`
            : h`<div style="grid-column:1/-1">${PD.empty('Nessun programma con questi filtri', 'Prova a togliere qualche filtro.')}</div>`).html;
    }

    PD.route('/programmi', ['client', 'admin'], async (params, query) => {
        const chip = (key, value, label) => h`<button class="chip ${filters[key] === value ? 'active' : ''}" data-filter="${key}" data-value="${value}">${label}</button>`;
        let trainerName = '';
        if (query.trainer) {
            const pros = await PD.get('/professionals?role=trainer');
            const t = pros.find((p) => p.id === query.trainer);
            trainerName = t ? PD.fullName(t) : '';
        }

        PD.onMount((view) => {
            const grid = view.querySelector('#catalog');
            const reload = () => loadCatalog(grid, query.trainer).catch((e) => PD.toast(e.message, 'error'));
            reload();
            view.querySelectorAll('[data-filter]').forEach((btn) => btn.addEventListener('click', () => {
                const { filter, value } = btn.dataset;
                filters[filter] = value;
                view.querySelectorAll(`[data-filter="${filter}"]`).forEach((b) => b.classList.toggle('active', b === btn));
                reload();
            }));
            const weeks = view.querySelector('#f-weeks');
            weeks.value = filters.max_weeks;
            weeks.addEventListener('change', () => { filters.max_weeks = weeks.value; reload(); });
            const search = view.querySelector('#f-q');
            search.value = filters.q;
            search.addEventListener('input', PD.debounce(() => { filters.q = search.value.trim(); reload(); }, 300));
        });

        return h`
        <header class="view-head">
            <div>
                <h1 class="view-title">${trainerName ? `Programmi di ${trainerName}` : 'Programmi'}</h1>
                <p class="view-sub">Scegli per obiettivo, livello e durata.${trainerName ? h` <a href="#/programmi" style="text-decoration:underline">Mostra tutti</a>` : ''}</p>
            </div>
        </header>
        <div class="filters">
            <div class="chips" aria-label="Obiettivo">
                ${chip('goal', '', 'Tutti gli obiettivi')}
                ${Object.entries(L.goal).map(([k, v]) => chip('goal', k, v))}
            </div>
        </div>
        <div class="filters">
            <div class="chips" aria-label="Livello">
                ${chip('level', '', 'Ogni livello')}
                ${Object.entries(L.level).map(([k, v]) => chip('level', k, v))}
            </div>
            <select class="input input-sm" id="f-weeks" style="width:auto" aria-label="Durata">
                <option value="">Qualsiasi durata</option>
                <option value="4">Fino a 4 settimane</option>
                <option value="8">Fino a 8 settimane</option>
                <option value="12">Fino a 12 settimane</option>
            </select>
            <label class="search"><span class="sr-only">Cerca</span>${PD.icon('search')}<input class="input input-sm" id="f-q" placeholder="Cerca un programma"></label>
        </div>
        <div class="catalog" id="catalog">
            ${[1, 2, 3].map(() => h`<div class="skeleton" style="height:240px;border-radius:18px"></div>`)}
        </div>`;
    });

    // =================================================================
    // DETTAGLIO PROGRAMMA  (tutti)
    // =================================================================
    PD.route('/programmi/:id', ['client', 'trainer', 'admin'], async ({ id }) => {
        const p = await PD.get('/programs/' + id);
        const role = PD.role();
        const total = p.duration_weeks * p.sessions_per_week;
        const nextIndex = p.enrolled && p.days.length ? (p.my_sessions || 0) % p.days.length : -1;

        const dayBlock = (d, i) => h`
            <div class="day ${i === Math.max(0, nextIndex) ? 'open' : ''} ${i === nextIndex ? 'next' : ''}">
                <button class="day-head" aria-expanded="${i === Math.max(0, nextIndex) ? 'true' : 'false'}">
                    <span class="day-num">${i + 1}</span>
                    <span><b>${d.title}</b><br><span class="muted" style="font-size:.85rem">${d.exercises_count} esercizi · circa ${d.est_minutes} min${i === nextIndex ? ' · il prossimo' : ''}</span></span>
                    <span class="chev">${PD.icon('chev')}</span>
                </button>
                <div class="day-body"><div>
                    ${p.can_view_full ? h`
                        <table class="ex-table">
                            <thead><tr><th>Esercizio</th><th>Serie</th><th>Ripetizioni</th><th>Recupero</th></tr></thead>
                            <tbody>${d.exercises.map((e) => h`
                                <tr><td>${e.name}${e.notes ? h`<div class="faint" style="font-weight:400">${e.notes}</div>` : ''}</td>
                                <td>${e.sets}</td><td>${e.reps}</td><td>${e.rest_seconds ? `${e.rest_seconds} s` : '—'}</td></tr>`)}
                            </tbody>
                        </table>
                        ${role === 'client' && p.enrolled ? h`<div style="padding:14px 20px;border-top:1px solid var(--line)">
                            <button class="btn btn-amber btn-sm" data-log-day="${d.id}">${PD.icon('check')} Segna come fatto</button></div>` : ''}
                    ` : h`<div class="locked">${PD.icon('lock')} Gli esercizi si sbloccano dopo l'acquisto.</div>`}
                </div></div>
            </div>`;

        let side = '';
        if (role === 'client' && !p.enrolled) {
            side = h`
            <div class="panel buy-box">
                <div class="price ${p.price_cents ? '' : 'free'}">${PD.fmt.money(p.price_cents)}</div>
                <p class="muted" style="margin-bottom:18px">Accesso completo a tutti i giorni e agli esercizi. Il trainer potrà seguire i tuoi progressi.</p>
                <button class="btn btn-primary btn-block btn-lg" id="buy-btn">${p.price_cents ? 'Acquista il programma' : 'Inizia gratis'}</button>
            </div>`;
        } else if (role === 'client') {
            const done = p.my_sessions || 0;
            side = h`
            <div class="stack buy-box">
                <div class="panel">
                    <div class="panel-head"><h2 class="panel-title">Il tuo avanzamento</h2></div>
                    <div class="week-count" style="font-size:3.2rem">${done}<span>/${total}</span></div>
                    <p class="muted" style="margin:6px 0 14px">sessioni completate</p>
                    ${PD.progress((done / total) * 100, true)}
                    <button class="btn btn-amber btn-block" style="margin-top:20px" id="log-btn">${PD.icon('check')} Registra un allenamento</button>
                    <a class="btn btn-block" style="margin-top:10px" href="#/messaggi/${p.trainer_id}">Scrivi a ${p.trainer_name.split(' ')[0]}</a>
                </div>
                <form class="panel" id="fb-form">
                    <h2 class="panel-title" style="margin-bottom:12px">${p.my_feedback ? 'La tua recensione' : 'Com\'è questo programma?'}</h2>
                    ${PD.rateInput('rating', p.my_feedback ? p.my_feedback.rating : 0)}
                    <textarea class="input" name="comment" style="margin-top:12px" placeholder="Cosa ti è piaciuto, cosa cambieresti" maxlength="1000">${p.my_feedback ? p.my_feedback.comment : ''}</textarea>
                    <button class="btn btn-sm" style="margin-top:12px" type="submit">${p.my_feedback ? 'Aggiorna recensione' : 'Invia recensione'}</button>
                </form>
            </div>`;
        } else if (p.is_author) {
            side = h`
            <div class="panel buy-box">
                <div class="panel-head"><h2 class="panel-title">Il tuo programma</h2>${p.published ? h`<span class="tag tag-ok">Pubblicato</span>` : h`<span class="tag">Bozza</span>`}</div>
                <div class="facts" style="margin:0 0 20px">
                    <div class="fact"><b>${p.enrolled_count}</b><span>${p.enrolled_count === 1 ? 'iscritto' : 'iscritti'}</span></div>
                    <div class="fact"><b>${PD.fmt.money(p.price_cents)}</b><span>prezzo</span></div>
                </div>
                <a class="btn btn-primary btn-block" href="#/editor/${p.id}">${PD.icon('edit')} Modifica</a>
            </div>`;
        }

        PD.onMount((view) => {
            view.querySelectorAll('.day-head').forEach((btn) => btn.addEventListener('click', () => {
                const open = btn.parentElement.classList.toggle('open');
                btn.setAttribute('aria-expanded', String(open));
            }));
            const buy = view.querySelector('#buy-btn');
            if (buy) buy.addEventListener('click', () => PD.modal({
                title: p.price_cents ? 'Conferma acquisto' : 'Inizia il programma',
                sub: p.price_cents
                    ? `Stai acquistando "${p.title}" per ${PD.fmt.money(p.price_cents)}. Pagamento simulato: non viene addebitato nulla.`
                    : `"${p.title}" è gratuito. Lo trovi subito tra i tuoi programmi.`,
                submitLabel: p.price_cents ? `Paga ${PD.fmt.money(p.price_cents)}` : 'Inizia',
                onSubmit: async () => {
                    await PD.post(`/programs/${p.id}/purchase`);
                    PD.toast('Programma aggiunto ai tuoi programmi');
                    PD.refresh();
                },
            }));
            const log = view.querySelector('#log-btn');
            if (log) log.addEventListener('click', () => PD.logWorkout({ program_id: p.id }));
            view.querySelectorAll('[data-log-day]').forEach((b) => b.addEventListener('click', () =>
                PD.logWorkout({ program_id: p.id, day_id: b.dataset.logDay })));
            const fb = view.querySelector('#fb-form');
            if (fb) fb.addEventListener('submit', async (e) => {
                e.preventDefault();
                const v = PD.formValues(fb);
                if (!v.rating) { PD.toast('Scegli un voto da 1 a 5 stelle', 'error'); return; }
                try {
                    await PD.post('/feedback', { target_type: 'program', target_id: p.id, rating: v.rating, comment: v.comment });
                    PD.toast('Recensione salvata');
                    PD.refresh();
                } catch (err) { PD.toast(err.message, 'error'); }
            });
        });

        return h`
        <a class="back" href="${role === 'trainer' ? '#/miei-programmi' : '#/programmi'}">${PD.icon('back')} ${role === 'trainer' ? 'I miei programmi' : 'Programmi'}</a>
        <div class="program-hero">
            <div style="display:flex;gap:6px;flex-wrap:wrap">
                <span class="tag">${L.goal[p.goal]}</span><span class="tag">${L.level[p.level]}</span>
                ${p.enrolled ? h`<span class="tag tag-amber">Già tuo</span>` : ''}
            </div>
            <h1 class="view-title">${p.title}</h1>
            <p class="muted" style="font-size:1.1rem">${p.description}</p>
            <div class="facts">
                <div class="fact"><b>${p.duration_weeks}</b><span>settimane</span></div>
                <div class="fact"><b>${p.sessions_per_week}</b><span>allenamenti a settimana</span></div>
                <div class="fact"><b>${p.days.length}</b><span>giorni diversi</span></div>
                <div class="fact"><b>${p.rating !== null ? `${String(p.rating).replace('.', ',')}/5` : '—'}</b><span>${PD.plural(p.rating_count, 'recensione', 'recensioni')}</span></div>
            </div>
            <p class="faint" style="margin-top:18px">Creato da ${p.trainer_name}</p>
        </div>
        <div class="grid grid-main">
            <div class="stack">
                <div>${p.days.map(dayBlock)}</div>
                <div class="panel">
                    <div class="panel-head"><h2 class="panel-title">Recensioni</h2></div>
                    ${p.feedback.length ? h`<div class="list">${p.feedback.map((f) => h`
                        <div class="row"><div class="row-main">
                            <div>${PD.stars(f.rating)} <b style="margin-left:8px">${f.author}</b> <span class="faint" style="font-size:.8rem">· ${PD.fmt.relative(f.created_at)}</span></div>
                            ${f.comment ? h`<div class="row-sub" style="margin-top:6px">${f.comment}</div>` : ''}
                        </div></div>`)}</div>` : h`<p class="muted">Ancora nessuna recensione.</p>`}
                </div>
            </div>
            <div>${side}</div>
        </div>`;
    });

    // =================================================================
    // CHAT  (cliente, professionisti, admin)
    // =================================================================
    const chatRoute = async ({ id }) => {
        const threads = await PD.get('/messages');
        const me = PD.session.user;
        const active = id ? threads.find((t) => t.id === id) : null;
        // Su schermi larghi apriamo subito la conversazione piu' recente
        if (!id && threads.length && window.matchMedia('(min-width: 821px)').matches) {
            location.replace('#/messaggi/' + threads[0].id);
            return h``;
        }

        const threadItem = (t) => h`
            <a class="thread ${t.id === id ? 'active' : ''}" href="#/messaggi/${t.id}">
                <span class="avatar">${PD.initials(t.first_name, t.last_name)}</span>
                <span class="row-main">
                    <span class="row-title" style="display:flex;justify-content:space-between;gap:8px">
                        <span>${PD.fullName(t)}</span>
                        ${t.unread ? h`<span class="nav-badge" style="margin:0">${t.unread}</span>` : ''}
                    </span>
                    <span class="row-sub" style="display:block">${t.last_body || L.role[t.role]}</span>
                </span>
            </a>`;

        if (id && active) {
            let lastId = 0;
            let lastDay = '';
            let timer = null;

            const msgHtml = (m) => {
                const day = PD.fmt.dateLong(m.created_at);
                let sep = '';
                if (day !== lastDay) { sep = h`<div class="msg-day">${day}</div>`; lastDay = day; }
                return h`${sep}<div class="msg ${m.mine ? 'mine' : ''}">${m.body}<time>${PD.fmt.time(m.created_at)}</time></div>`;
            };

            const poll = async (log) => {
                try {
                    const msgs = await PD.get(`/messages/${id}?after=${lastId}`);
                    if (msgs.length) {
                        const empty = log.querySelector('.chat-empty');
                        if (empty) empty.remove();
                        log.insertAdjacentHTML('beforeend', h`${msgs.map(msgHtml)}`.html);
                        lastId = msgs[msgs.length - 1].id;
                        log.scrollTop = log.scrollHeight;
                        PD.updateUnread();
                    }
                } catch { /* riprova al prossimo giro */ }
            };

            PD.onMount(async (view) => {
                const log = view.querySelector('#chat-log');
                await poll(log);
                if (!lastId) log.innerHTML = h`<div class="chat-empty">Scrivi il primo messaggio a ${active.first_name}.</div>`.html;
                log.style.scrollBehavior = 'auto';
                log.scrollTop = log.scrollHeight;
                log.style.scrollBehavior = '';
                timer = setInterval(() => poll(log), 4000);

                const form = view.querySelector('#chat-form');
                const input = form.querySelector('input');
                input.focus();
                form.addEventListener('submit', async (e) => {
                    e.preventDefault();
                    const body = input.value.trim();
                    if (!body) return;
                    input.value = '';
                    try {
                        await PD.post('/messages', { to: id, body });
                        await poll(log);
                    } catch (err) {
                        input.value = body;
                        PD.toast(err.message, 'error');
                    }
                });
            });
            PD.onLeave(() => clearInterval(timer));
        }

        return h`
        <header class="view-head"><div><h1 class="view-title">Messaggi</h1>
            <p class="view-sub">${me.role === 'client' ? 'Parla con i professionisti che ti seguono.' : 'Le conversazioni con i tuoi clienti.'}</p></div></header>
        ${threads.length === 0
            ? PD.empty('Nessuna conversazione',
                me.role === 'client' ? 'Puoi scrivere ai professionisti che ti seguono. Inizia acquistando un programma o chiedendo a un professionista di seguirti.' : 'Quando avrai clienti attivi li troverai qui.',
                me.role === 'client' ? h`<a class="btn btn-primary" href="#/professionisti">Trova un professionista</a>` : '')
            : h`
            <div class="chat ${active ? 'has-active' : ''}">
                <div class="threads">${threads.map(threadItem)}</div>
                <div class="chat-pane">
                    ${active ? h`
                        <div class="chat-head">
                            <a href="#/messaggi" class="btn btn-quiet btn-sm mobile-only" aria-label="Indietro">${PD.icon('back')}</a>
                            <span class="avatar">${PD.initials(active.first_name, active.last_name)}</span>
                            <div><b>${PD.fullName(active)}</b><div class="faint" style="font-size:.8rem">${L.role[active.role]}</div></div>
                        </div>
                        <div class="chat-log" id="chat-log"></div>
                        <form class="chat-form" id="chat-form">
                            <input class="input" maxlength="2000" placeholder="Scrivi un messaggio" aria-label="Messaggio" autocomplete="off">
                            <button class="btn btn-primary" type="submit" aria-label="Invia">${PD.icon('send')}</button>
                        </form>`
                    : h`<div class="chat-empty">Scegli una conversazione.</div>`}
                </div>
            </div>`}`;
    };
    PD.route('/messaggi', ['client', 'trainer', 'nutritionist', 'admin'], chatRoute);
    PD.route('/messaggi/:id', ['client', 'trainer', 'nutritionist', 'admin'], chatRoute);

    // =================================================================
    // PROFILO  (tutti)
    // =================================================================
    PD.route('/profilo', ['client', 'trainer', 'nutritionist', 'admin', 'pending'], async () => {
        const u = await PD.get('/me');
        const pro = u.role === 'trainer' || u.role === 'nutritionist';

        PD.onMount((view) => {
            view.querySelector('#profile-form').addEventListener('submit', async (e) => {
                e.preventDefault();
                const btn = e.target.querySelector('[type=submit]');
                btn.classList.add('is-loading');
                try {
                    const updated = await PD.put('/me', PD.formValues(e.target));
                    PD.session.save(null, updated);
                    PD.toast('Profilo aggiornato');
                } catch (err) { PD.toast(err.message, 'error'); }
                btn.classList.remove('is-loading');
            });
            view.querySelector('#pw-form').addEventListener('submit', async (e) => {
                e.preventDefault();
                const v = PD.formValues(e.target);
                if (v.new_password !== v.confirm) { PD.toast('Le due password non coincidono', 'error'); return; }
                try {
                    await PD.put('/me', { current_password: v.current_password, new_password: v.new_password });
                    e.target.reset();
                    PD.toast('Password cambiata');
                } catch (err) { PD.toast(err.message, 'error'); }
            });
        });

        const opt = (v, label) => h`<option value="${v}" ${u.gender === v ? PD.raw('selected') : ''}>${label}</option>`;
        return h`
        <header class="view-head">
            <div style="display:flex;gap:18px;align-items:center">
                <span class="avatar avatar-lg">${PD.initials(u.first_name, u.last_name)}</span>
                <div><h1 class="view-title">${PD.fullName(u)}</h1>
                <p class="view-sub">${L.role[u.role]} · @${u.username} · iscritto dal ${PD.fmt.dateLong(u.registration_date)}</p></div>
            </div>
        </header>
        <div class="grid grid-2" style="align-items:start">
            <form class="panel" id="profile-form">
                <h2 class="panel-title" style="margin-bottom:18px">Dati personali</h2>
                <div class="form-grid">
                    <div class="field"><label for="p-first">Nome</label><input class="input" id="p-first" name="first_name" value="${u.first_name}" maxlength="50" required></div>
                    <div class="field"><label for="p-last">Cognome</label><input class="input" id="p-last" name="last_name" value="${u.last_name}" maxlength="50" required></div>
                    <div class="field full"><label for="p-gender">Genere</label>
                        <select class="input" id="p-gender" name="gender">${opt('ND', 'Preferisco non dirlo')}${opt('M', 'Uomo')}${opt('F', 'Donna')}${opt('Altro', 'Altro')}</select></div>
                    ${pro ? h`<div class="field full"><label for="p-spec">Specializzazione</label><input class="input" id="p-spec" name="specialty" value="${u.specialty}" maxlength="120"></div>` : ''}
                    <div class="field full"><label for="p-bio">${pro ? 'Presentazione (la vedono i clienti)' : 'Qualcosa su di te'}</label>
                        <textarea class="input" id="p-bio" name="bio" maxlength="600">${u.bio}</textarea></div>
                </div>
                <div style="margin-top:18px;display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap">
                    <span class="faint" style="font-size:.85rem">Email: ${u.email}</span>
                    <button class="btn btn-primary" type="submit">Salva modifiche</button>
                </div>
            </form>
            <form class="panel" id="pw-form">
                <h2 class="panel-title" style="margin-bottom:18px">Cambia password</h2>
                <div class="field"><label for="pw-cur">Password attuale</label><input class="input" type="password" id="pw-cur" name="current_password" autocomplete="current-password" required></div>
                <div class="field"><label for="pw-new">Nuova password</label><input class="input" type="password" id="pw-new" name="new_password" autocomplete="new-password" minlength="8" required></div>
                <div class="field"><label for="pw-conf">Ripeti la nuova password</label><input class="input" type="password" id="pw-conf" name="confirm" autocomplete="new-password" required></div>
                <button class="btn" type="submit">Cambia password</button>
                <div class="dropdown-divider" style="margin:24px 0"></div>
                <button class="btn btn-danger" type="button" onclick="PD.logout()">${PD.icon('logout')} Esci dall'account</button>
            </form>
        </div>`;
    });

    // =================================================================
    // SCHEDA PROGRESSI DI UN CLIENTE  (trainer, nutrizionista, admin)
    // =================================================================
    PD.route('/clienti/:id', ['trainer', 'nutritionist', 'admin'], async ({ id }) => {
        const c = await PD.get('/pro/clients/' + id);
        const s = c.stats || {};
        const role = PD.role();
        const isNutri = role === 'nutritionist';

        PD.onMount((view) => {
            const tipForm = view.querySelector('#tip-form');
            if (tipForm) tipForm.addEventListener('submit', async (e) => {
                e.preventDefault();
                const v = PD.formValues(tipForm);
                try {
                    await PD.post('/nutrition/tips', { client_id: id, text: v.text });
                    tipForm.reset();
                    PD.toast('Consiglio inviato');
                } catch (err) { PD.toast(err.message, 'error'); }
            });
        });

        return h`
        <a class="back" href="#/clienti">${PD.icon('back')} Clienti</a>
        <header class="view-head">
            <div style="display:flex;gap:18px;align-items:center">
                <span class="avatar avatar-lg">${PD.initials(c.first_name, c.last_name)}</span>
                <div><h1 class="view-title">${PD.fullName(c)}</h1>
                <p class="view-sub">Ultimo allenamento: ${PD.fmt.relative(s.last_workout)} · iscritto dal ${PD.fmt.dateLong(c.registration_date)}</p></div>
            </div>
            <div class="view-actions">
                ${role !== 'admin' ? h`<a class="btn" href="#/messaggi/${c.id}">${PD.icon('chat')} Scrivi</a>` : ''}
                ${isNutri ? h`<a class="btn btn-primary" href="#/piani/nuovo?cliente=${c.id}">${PD.icon('plus')} Nuovo piano</a>` : ''}
            </div>
        </header>

        <div class="stats" style="margin-bottom:20px">
            <div class="stat"><div class="stat-value">${String(s.frequency_per_week ?? 0).replace('.', ',')}</div><div class="stat-label">allenamenti a settimana (media 4 sett.)</div></div>
            <div class="stat ${s.participation_pct >= 80 ? 'lit' : ''}"><div class="stat-value">${s.participation_pct ?? '—'}<small>${s.participation_pct !== null && s.participation_pct !== undefined ? '%' : ''}</small></div><div class="stat-label">partecipazione al programma</div></div>
            <div class="stat"><div class="stat-value" data-count="${s.workouts_28d || 0}">${s.workouts_28d || 0}</div><div class="stat-label">sessioni ultime 4 settimane</div></div>
            <div class="stat"><div class="stat-value">${s.avg_effort_28d !== null && s.avg_effort_28d !== undefined ? String(s.avg_effort_28d).replace('.', ',') : '—'}</div><div class="stat-label">fatica media (1-10)</div></div>
            <div class="stat"><div class="stat-value">${s.adherence_30d ?? '—'}<small>${s.adherence_30d !== null && s.adherence_30d !== undefined ? '%' : ''}</small></div><div class="stat-label">aderenza alimentare (30 gg)</div></div>
        </div>

        <div class="grid grid-main">
            <div class="stack">
                <div class="panel">
                    <div class="panel-head"><h2 class="panel-title">Allenamenti per settimana</h2></div>
                    ${PD.weekBars(c.weeks)}
                </div>
                <div class="panel">
                    <div class="panel-head"><h2 class="panel-title">Storico recente</h2></div>
                    ${c.recent_workouts.length ? h`<div class="list">${c.recent_workouts.map((w) => h`
                        <div class="row">
                            <div class="row-main"><div class="row-title">${w.title}</div>
                            <div class="row-sub">${w.program_title || 'Allenamento libero'}${w.notes ? ` · ${w.notes}` : ''}</div></div>
                            <div class="row-side"><span class="muted nowrap">${w.duration_minutes} min</span>
                            ${w.effort ? h`<span class="tag">fatica ${w.effort}</span>` : ''}
                            <span class="faint nowrap" style="font-size:.85rem;min-width:80px;text-align:right">${PD.fmt.relative(w.completed_at)}</span></div>
                        </div>`)}</div>` : h`<p class="muted">Nessun allenamento registrato.</p>`}
                </div>
            </div>
            <div class="stack">
                <div class="panel">
                    <div class="panel-head"><h2 class="panel-title">Programmi</h2></div>
                    ${c.programs.length ? h`<div class="list">${c.programs.map((p) => h`
                        <div class="row"><div class="row-main">
                            <div class="row-title">${p.title}</div>
                            <div class="row-sub" style="margin-bottom:8px">${p.sessions_done} di ${p.sessions_total} sessioni${p.status === 'completed' ? ' · completato' : ''}</div>
                            ${PD.progress((p.sessions_done / p.sessions_total) * 100, true)}
                        </div></div>`)}</div>` : h`<p class="muted">Nessun programma acquistato.</p>`}
                </div>
                <div class="panel">
                    <div class="panel-head"><h2 class="panel-title">Alimentazione</h2></div>
                    <p class="muted" style="font-size:.85rem;margin-bottom:10px">Aderenza degli ultimi 14 giorni</p>
                    ${PD.adherenceGrid(c.adherence_14d)}
                    ${c.plans.length ? h`<div class="list" style="margin-top:12px">${c.plans.map((p) => h`
                        <${isNutri ? 'a' : 'div'} class="row" ${isNutri ? PD.raw(`href="#/piani/${PD.escape(p.id)}"`) : ''}><div class="row-main">
                            <div class="row-title">${p.title}</div>
                            <div class="row-sub">${p.nutritionist_name}${p.daily_kcal ? ` · ${p.daily_kcal} kcal` : ''}</div>
                        </div><div class="row-side">${p.active ? h`<span class="tag tag-ok">Attivo</span>` : h`<span class="tag">Archiviato</span>`}</div></${isNutri ? 'a' : 'div'}>`)}</div>`
                        : h`<p class="muted" style="margin-top:12px">Nessun piano alimentare.</p>`}
                </div>
                ${isNutri ? h`
                <form class="panel" id="tip-form">
                    <h2 class="panel-title" style="margin-bottom:12px">Invia un consiglio</h2>
                    <textarea class="input" name="text" required minlength="3" maxlength="600" placeholder="Es. Domani, giorno di gambe: aggiungi una porzione di carboidrati a pranzo."></textarea>
                    <button class="btn btn-primary btn-sm" style="margin-top:12px" type="submit">Invia consiglio</button>
                </form>` : ''}
            </div>
        </div>`;
    });
})(window.PD);
