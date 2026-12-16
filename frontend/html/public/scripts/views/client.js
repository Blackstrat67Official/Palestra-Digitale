// ./scripts/views/client.js — viste del cliente

(function (PD) {
    const h = PD.h;
    const L = PD.labels;

    // =================================================================
    // Registrazione di un allenamento (modale riusato in piu' pagine)
    // =================================================================
    PD.logWorkout = async function ({ program_id = '', day_id = '' } = {}) {
        const programs = (await PD.get('/me/programs')).filter((p) => p.days_count > 0);
        const details = {};
        const loadDays = async (pid) => {
            if (!pid) return [];
            if (!details[pid]) details[pid] = (await PD.get('/programs/' + pid)).days;
            return details[pid];
        };
        if (!program_id && programs.length) program_id = programs[0].id;
        const current = programs.find((p) => p.id === program_id);
        if (!day_id && current && current.next_day) day_id = current.next_day.id;
        const days = await loadDays(program_id);
        const est = (days.find((d) => d.id === day_id) || {}).est_minutes || 45;

        const dayOptions = (list, selected) => h`${list.map((d, i) => h`<option value="${d.id}" ${d.id === selected ? PD.raw('selected') : ''}>Giorno ${i + 1}: ${d.title}</option>`)}`;

        PD.modal({
            title: 'Registra allenamento',
            sub: 'Ogni sessione entra nel tuo storico e la vede anche chi ti segue.',
            submitLabel: 'Salva sessione',
            submitClass: 'btn-amber',
            body: h`
                <div class="field"><label for="w-prog">Programma</label>
                    <select class="input" id="w-prog" name="program_id">
                        ${programs.map((p) => h`<option value="${p.id}" ${p.id === program_id ? PD.raw('selected') : ''}>${p.title}</option>`)}
                        <option value="" ${!program_id ? PD.raw('selected') : ''}>Allenamento libero</option>
                    </select></div>
                <div class="field" id="w-day-field" ${!program_id ? PD.raw('hidden') : ''}><label for="w-day">Giorno</label>
                    <select class="input" id="w-day" name="day_id">${dayOptions(days, day_id)}</select></div>
                <div class="field" id="w-title-field" ${program_id ? PD.raw('hidden') : ''}><label for="w-title">Cosa hai fatto</label>
                    <input class="input" id="w-title" name="title" maxlength="100" placeholder="Es. Corsa al parco"></div>
                <div class="form-grid">
                    <div class="field"><label for="w-min">Durata (minuti)</label>
                        <input class="input" type="number" id="w-min" name="duration_minutes" min="1" max="600" value="${est}" required></div>
                    <div class="field"><label for="w-eff">Fatica percepita: <b id="w-eff-val">6</b>/10</label>
                        <input type="range" id="w-eff" name="effort" min="1" max="10" value="6" style="margin-top:12px"></div>
                </div>
                <div class="field" style="margin-top:16px"><label for="w-notes">Note (facoltative)</label>
                    <textarea class="input" id="w-notes" name="notes" maxlength="1000" placeholder="Carichi usati, sensazioni, dolori"></textarea></div>`,
            onMount(form) {
                const prog = form.querySelector('#w-prog');
                const day = form.querySelector('#w-day');
                const eff = form.querySelector('#w-eff');
                eff.addEventListener('input', () => { form.querySelector('#w-eff-val').textContent = eff.value; });
                prog.addEventListener('change', async () => {
                    const free = !prog.value;
                    form.querySelector('#w-day-field').hidden = free;
                    form.querySelector('#w-title-field').hidden = !free;
                    if (!free) {
                        const list = await loadDays(prog.value);
                        const p = programs.find((x) => x.id === prog.value);
                        day.innerHTML = dayOptions(list, p && p.next_day ? p.next_day.id : '').html;
                    }
                });
                day.addEventListener('change', () => {
                    const d = (details[prog.value] || []).find((x) => x.id === day.value);
                    if (d) form.querySelector('#w-min').value = d.est_minutes;
                });
            },
            async onSubmit(v) {
                if (!v.duration_minutes || v.duration_minutes < 1) throw new Error('Inserisci la durata in minuti.');
                if (!v.program_id && !v.title) throw new Error('Scrivi che allenamento hai fatto.');
                const body = { duration_minutes: v.duration_minutes, effort: v.effort, notes: v.notes };
                if (v.program_id) { body.program_id = v.program_id; body.day_id = v.day_id; } else body.title = v.title;
                await PD.post('/workouts', body);
                PD.toast('Sessione registrata. Ottimo lavoro!');
                PD.refresh();
            },
        });
    };

    // Barra della settimana: uno spazio per ogni allenamento previsto
    function weekTrack(done, goal) {
        const slots = Math.max(goal, done);
        const items = [];
        for (let i = 0; i < slots; i++) {
            items.push(h`<span class="slot ${i < done ? 'done' : ''} ${i >= goal ? 'extra' : ''}" style="--i:${i}"></span>`);
        }
        return h`<div class="week-track" style="--slots:${slots}" role="img" aria-label="${done} allenamenti su ${goal} questa settimana">${items}</div>`;
    }

    // =================================================================
    // HOME CLIENTE
    // =================================================================
    PD.route('/home', ['client'], async () => {
        const [stats, programs, tips, plans] = await Promise.all([
            PD.get('/me/stats'), PD.get('/me/programs'), PD.get('/nutrition/tips'), PD.get('/nutrition/plans'),
        ]);
        const user = PD.session.user;
        const active = programs.filter((p) => p.enrollment_status === 'active' && p.next_day);
        const next = active[0];
        const plan = plans.find((p) => p.active);
        const done = stats.week_workouts, goal = stats.weekly_goal;
        const left = Math.max(0, goal - done);
        const hour = new Date().getHours();
        const greet = hour < 12 ? 'Buongiorno' : hour < 18 ? 'Ciao' : 'Buonasera';

        PD.onMount((view) => {
            view.querySelectorAll('[data-log]').forEach((b) => b.addEventListener('click', () =>
                PD.logWorkout({ program_id: b.dataset.program || '', day_id: b.dataset.day || '' })));
            const adh = view.querySelector('[data-adherence]');
            if (adh) adh.addEventListener('click', () => PD.adherenceModal(plan));
        });

        return h`
        <header class="view-head">
            <div>
                <h1 class="view-title">${greet}, ${user.first_name}</h1>
                <p class="view-sub">${new Date().toLocaleDateString('it-IT', { weekday: 'long', day: 'numeric', month: 'long' })}</p>
            </div>
            <div class="view-actions"><button class="btn btn-amber" data-log>${PD.icon('check')} Registra allenamento</button></div>
        </header>

        <div class="grid grid-main" style="margin-bottom:20px">
            <section class="panel week">
                <div class="week-top">
                    <div>
                        <div class="week-count">${done}<span>/${goal}</span></div>
                        <div class="muted" style="margin-top:6px">allenamenti questa settimana</div>
                    </div>
                    <div style="text-align:right">
                        <div style="font-weight:600">${left === 0 ? 'Obiettivo raggiunto' : `Ne mancano ${left}`}</div>
                        <div class="faint" style="font-size:.85rem">${PD.fmt.minutes(stats.week_minutes)} di allenamento</div>
                    </div>
                </div>
                ${weekTrack(done, goal)}
            </section>

            <section class="panel">
                <div class="panel-head"><h2 class="panel-title">Prossimo allenamento</h2></div>
                ${next ? h`
                    <div style="font-family:var(--font-display);font-weight:800;font-size:2rem;line-height:1">${next.next_day.title}</div>
                    <p class="muted" style="margin:8px 0 18px">${next.title} · circa ${next.next_day.est_minutes} min</p>
                    <div style="display:flex;gap:10px;flex-wrap:wrap">
                        <a class="btn" href="#/programmi/${next.id}">Vedi esercizi</a>
                        <button class="btn btn-amber" data-log data-program="${next.id}" data-day="${next.next_day.id}">Fatto</button>
                    </div>`
                : h`<p class="muted" style="margin-bottom:16px">Non hai ancora un programma attivo.</p>
                    <a class="btn btn-primary" href="#/programmi">Sfoglia i programmi</a>`}
            </section>
        </div>

        <div class="stats" style="margin-bottom:20px">
            <div class="stat ${stats.streak_days >= 3 ? 'lit' : ''}"><div class="stat-value" data-count="${stats.streak_days}">${stats.streak_days}</div><div class="stat-label">${stats.streak_days === 1 ? 'giorno di fila' : 'giorni di fila'}</div></div>
            <div class="stat"><div class="stat-value" data-count="${stats.total_workouts}">${stats.total_workouts}</div><div class="stat-label">allenamenti totali</div></div>
            <div class="stat"><div class="stat-value">${Math.round(stats.total_minutes / 60)}<small>h</small></div><div class="stat-label">ore di allenamento</div></div>
            <div class="stat"><div class="stat-value">${stats.adherence_7d ?? '—'}<small>${stats.adherence_7d !== null ? '%' : ''}</small></div><div class="stat-label">aderenza alimentare (7 gg)</div></div>
        </div>

        <div class="grid grid-main">
            <div class="stack">
                <section class="panel">
                    <div class="panel-head"><h2 class="panel-title">Le ultime 8 settimane</h2><a class="btn btn-quiet btn-sm" href="#/allenamenti">Storico</a></div>
                    ${PD.weekBars(stats.weeks)}
                </section>
                ${active.length > 1 || programs.length ? h`
                <section class="panel">
                    <div class="panel-head"><h2 class="panel-title">I tuoi programmi</h2></div>
                    <div class="list">${programs.map((p) => h`
                        <a class="row" href="#/programmi/${p.id}"><div class="row-main">
                            <div class="row-title">${p.title}</div>
                            <div class="row-sub" style="margin-bottom:8px">${p.sessions_done} di ${p.sessions_total} sessioni · con ${p.trainer_name}</div>
                            ${PD.progress((p.sessions_done / p.sessions_total) * 100, true)}
                        </div><div class="row-side">${p.enrollment_status === 'completed' ? h`<span class="tag tag-ok">Completato</span>` : ''}</div></a>`)}
                    </div>
                </section>` : ''}
            </div>
            <div class="stack">
                <section class="panel">
                    <div class="panel-head"><h2 class="panel-title">Alimentazione</h2>${plan ? h`<a class="btn btn-quiet btn-sm" href="#/nutrizione">Piano</a>` : ''}</div>
                    ${plan ? h`
                        <b>${plan.title}</b>
                        <p class="muted" style="font-size:.9rem;margin:4px 0 14px">${plan.daily_kcal ? `${plan.daily_kcal} kcal al giorno · ` : ''}${plan.nutritionist_name}</p>
                        ${plan.today_score !== null
                            ? h`<p style="margin-bottom:12px">Oggi hai seguito il piano al <b>${plan.today_score}%</b>.</p>`
                            : h`<p class="muted" style="margin-bottom:12px">Non hai ancora segnato la giornata di oggi.</p>`}
                        <button class="btn btn-sm" data-adherence>${plan.today_score !== null ? 'Modifica la giornata' : 'Segna la giornata'}</button>`
                    : h`<p class="muted" style="margin-bottom:14px">Nessun piano alimentare. Chiedi a un nutrizionista di seguirti.</p>
                        <a class="btn btn-sm" href="#/professionisti?ruolo=nutritionist">Trova un nutrizionista</a>`}
                </section>
                ${tips.length ? h`
                <section class="panel">
                    <div class="panel-head"><h2 class="panel-title">Consigli</h2></div>
                    ${tips.slice(0, 3).map((t) => h`<div class="tip"><div class="tip-date">${PD.fmt.relative(t.tip_date)} da ${t.author}</div>${t.text}</div>`)}
                </section>` : ''}
            </div>
        </div>`;
    });

    // =================================================================
    // STORICO ALLENAMENTI
    // =================================================================
    PD.route('/allenamenti', ['client'], async () => {
        const [stats, logs] = await Promise.all([PD.get('/me/stats'), PD.get('/workouts?limit=200')]);

        PD.onMount((view) => view.querySelector('[data-log]').addEventListener('click', () => PD.logWorkout()));

        // raggruppa per mese
        const groups = [];
        logs.forEach((w) => {
            const key = PD.fmt.date(w.completed_at, { month: 'long', year: 'numeric' });
            let g = groups.find((x) => x.key === key);
            if (!g) { g = { key, items: [] }; groups.push(g); }
            g.items.push(w);
        });

        return h`
        <header class="view-head">
            <div><h1 class="view-title">Allenamenti</h1><p class="view-sub">Tutte le sessioni che hai registrato.</p></div>
            <div class="view-actions"><button class="btn btn-amber" data-log>${PD.icon('check')} Registra allenamento</button></div>
        </header>
        <div class="stats" style="margin-bottom:20px">
            <div class="stat"><div class="stat-value" data-count="${stats.total_workouts}">${stats.total_workouts}</div><div class="stat-label">sessioni</div></div>
            <div class="stat"><div class="stat-value">${PD.fmt.num(stats.total_minutes)}<small>min</small></div><div class="stat-label">tempo totale</div></div>
            <div class="stat"><div class="stat-value">${stats.total_workouts ? Math.round(stats.total_minutes / stats.total_workouts) : 0}<small>min</small></div><div class="stat-label">durata media</div></div>
            <div class="stat ${stats.streak_days >= 3 ? 'lit' : ''}"><div class="stat-value">${stats.streak_days}</div><div class="stat-label">giorni di fila</div></div>
        </div>
        <section class="panel" style="margin-bottom:20px">
            <div class="panel-head"><h2 class="panel-title">Minuti per settimana</h2></div>
            ${PD.weekBars(stats.weeks, 'minutes')}
        </section>
        ${logs.length === 0 ? PD.empty('Ancora nessun allenamento', 'Registra la prima sessione: comparirà qui con durata e fatica.', h`<button class="btn btn-amber" onclick="PD.logWorkout()">Registra allenamento</button>`)
        : groups.map((g) => h`
            <section class="panel" style="margin-bottom:20px">
                <div class="panel-head"><h2 class="panel-title" style="text-transform:capitalize">${g.key}</h2><span class="muted">${g.items.length} sessioni</span></div>
                <div class="list">${g.items.map((w) => h`
                    <div class="row">
                        <div style="width:54px;text-align:center;flex:none">
                            <div style="font-family:var(--font-display);font-weight:800;font-size:1.6rem;line-height:1">${PD.parseDate(w.completed_at).getDate()}</div>
                            <div class="faint" style="font-size:.75rem">${PD.fmt.date(w.completed_at, { weekday: 'short' })}</div>
                        </div>
                        <div class="row-main"><div class="row-title">${w.title}</div>
                            <div class="row-sub">${w.program_title || 'Allenamento libero'}${w.notes ? ` · ${w.notes}` : ''}</div></div>
                        <div class="row-side"><span class="nowrap">${w.duration_minutes} min</span>
                            ${w.effort ? h`<span class="tag ${w.effort >= 8 ? 'tag-amber' : ''}">fatica ${w.effort}</span>` : ''}</div>
                    </div>`)}
                </div>
            </section>`)}`;
    });

    // =================================================================
    // NUTRIZIONE
    // =================================================================
    PD.adherenceModal = (plan) => PD.modal({
        title: 'Com\'è andata oggi?',
        sub: `Quanto hai seguito "${plan.title}" oggi.`,
        submitLabel: 'Salva',
        submitClass: 'btn-amber',
        body: h`
            <div class="field"><label for="a-score">Aderenza: <b id="a-val">${plan.today_score ?? 80}</b>%</label>
                <input type="range" id="a-score" name="score" min="0" max="100" step="10" value="${plan.today_score ?? 80}"></div>
            <div class="field"><label for="a-note">Nota (facoltativa)</label>
                <input class="input" id="a-note" name="note" maxlength="300" placeholder="Es. cena fuori con amici"></div>`,
        onMount(form) {
            const r = form.querySelector('#a-score');
            r.addEventListener('input', () => { form.querySelector('#a-val').textContent = r.value; });
        },
        async onSubmit(v) {
            await PD.post('/nutrition/adherence', { plan_id: plan.id, score: v.score, note: v.note });
            PD.toast('Giornata salvata');
            PD.refresh();
        },
    });

    PD.route('/nutrizione', ['client'], async () => {
        const [plans, tips] = await Promise.all([PD.get('/nutrition/plans'), PD.get('/nutrition/tips')]);
        if (!plans.length) {
            return h`
            <header class="view-head"><div><h1 class="view-title">Nutrizione</h1><p class="view-sub">Piani alimentari e consigli del tuo nutrizionista.</p></div></header>
            ${PD.empty('Nessun piano alimentare', 'Quando un nutrizionista ti segue, qui trovi il tuo piano, i pasti della giornata e i suoi consigli.',
                h`<a class="btn btn-primary" href="#/professionisti?ruolo=nutritionist">Trova un nutrizionista</a>`)}`;
        }
        const active = plans.find((p) => p.active) || plans[0];
        const plan = await PD.get('/nutrition/plans/' + active.id);
        const others = plans.filter((p) => p.id !== plan.id);
        const todayScore = (plan.adherence.find((a) => a.day === PD.today()) || {}).score;
        const total = plan.meals.reduce((s, m) => s + (m.kcal || 0), 0);

        PD.onMount((view) => {
            view.querySelector('[data-adherence]').addEventListener('click', () =>
                PD.adherenceModal({ id: plan.id, title: plan.title, today_score: todayScore ?? null }));
            const fb = view.querySelector('#plan-fb');
            fb.addEventListener('submit', async (e) => {
                e.preventDefault();
                const v = PD.formValues(fb);
                if (!v.rating) { PD.toast('Scegli un voto da 1 a 5 stelle', 'error'); return; }
                try {
                    await PD.post('/feedback', { target_type: 'nutrition', target_id: plan.id, rating: v.rating, comment: v.comment });
                    PD.toast('Feedback inviato a ' + plan.nutritionist_name.split(' ')[0]);
                } catch (err) { PD.toast(err.message, 'error'); }
            });
        });

        return h`
        <header class="view-head">
            <div><h1 class="view-title">${plan.title}</h1>
            <p class="view-sub">Piano di ${plan.nutritionist_name}, aggiornato ${PD.fmt.relative(plan.updated_at)}${plan.active ? '' : ' (archiviato)'}</p></div>
            <div class="view-actions">
                <a class="btn" href="#/messaggi/${plan.nutritionist_id}">${PD.icon('chat')} Scrivi</a>
                <button class="btn btn-amber" data-adherence>${todayScore !== undefined ? `Oggi: ${todayScore}%` : 'Segna la giornata'}</button>
            </div>
        </header>
        <div class="grid grid-main">
            <div class="stack">
                <section class="panel">
                    <div class="panel-head"><h2 class="panel-title">I pasti della giornata</h2>
                        ${plan.daily_kcal ? h`<span class="tag">${plan.daily_kcal} kcal</span>` : total ? h`<span class="tag">${total} kcal</span>` : ''}</div>
                    ${plan.description ? h`<p class="muted" style="margin-bottom:10px">${plan.description}</p>` : ''}
                    <div class="meals">${plan.meals.map((m) => h`
                        <div class="meal"><span class="meal-name">${m.name}</span><span class="meal-desc">${m.description}</span>
                        <span class="meal-kcal">${m.kcal ? `${m.kcal} kcal` : ''}</span></div>`)}
                    </div>
                </section>
                <section class="panel">
                    <div class="panel-head"><h2 class="panel-title">Ultime due settimane</h2></div>
                    ${PD.adherenceGrid(plan.adherence)}
                    <p class="faint" style="font-size:.85rem;margin-top:10px">Più il quadrato è acceso, più hai seguito il piano quel giorno.</p>
                </section>
            </div>
            <div class="stack">
                <section class="panel">
                    <div class="panel-head"><h2 class="panel-title">Consigli</h2></div>
                    ${tips.length ? tips.slice(0, 6).map((t) => h`<div class="tip"><div class="tip-date">${PD.fmt.dateLong(t.tip_date)}</div>${t.text}</div>`)
                        : h`<p class="muted">Ancora nessun consiglio.</p>`}
                </section>
                <form class="panel" id="plan-fb">
                    <h2 class="panel-title" style="margin-bottom:12px">Com'è questo piano?</h2>
                    ${PD.rateInput('rating', plan.feedback ? plan.feedback.rating : 0)}
                    <textarea class="input" name="comment" style="margin-top:12px" maxlength="1000" placeholder="Fai sapere al nutrizionista cosa funziona">${plan.feedback ? plan.feedback.comment : ''}</textarea>
                    <button class="btn btn-sm" style="margin-top:12px" type="submit">Invia feedback</button>
                </form>
                ${others.length ? h`<section class="panel"><div class="panel-head"><h2 class="panel-title">Altri piani</h2></div>
                    <div class="list">${others.map((p) => h`<div class="row"><div class="row-main"><div class="row-title">${p.title}</div>
                    <div class="row-sub">${p.nutritionist_name}</div></div><span class="tag">${p.active ? 'Attivo' : 'Archiviato'}</span></div>`)}</div></section>` : ''}
            </div>
        </div>`;
    });

    // =================================================================
    // PROFESSIONISTI
    // =================================================================
    PD.route('/professionisti', ['client'], async (params, query) => {
        const role = query.ruolo === 'trainer' || query.ruolo === 'nutritionist' ? query.ruolo : '';
        const list = await PD.get('/professionals' + (role ? '?role=' + role : ''));

        PD.onMount((view) => {
            view.querySelectorAll('[data-request]').forEach((b) => b.addEventListener('click', async () => {
                b.classList.add('is-loading');
                try {
                    await PD.post('/coaching', { professional_id: b.dataset.request });
                    PD.toast('Richiesta inviata');
                    PD.refresh();
                } catch (err) { PD.toast(err.message, 'error'); b.classList.remove('is-loading'); }
            }));
        });

        const chip = (value, label) => h`<a class="chip ${role === value ? 'active' : ''}" href="#/professionisti${value ? '?ruolo=' + value : ''}">${label}</a>`;
        return h`
        <header class="view-head"><div><h1 class="view-title">Professionisti</h1>
            <p class="view-sub">Chiedi a un trainer o a un nutrizionista di seguirti: potrà vedere i tuoi progressi e scriverti.</p></div></header>
        <div class="filters"><div class="chips">${chip('', 'Tutti')}${chip('trainer', 'Personal trainer')}${chip('nutritionist', 'Nutrizionisti')}</div></div>
        ${list.length === 0 ? PD.empty('Nessun professionista disponibile', 'Riprova più tardi.') : h`
        <div class="people">${list.map((p) => h`
            <article class="person">
                <div class="person-head">
                    <span class="avatar avatar-lg">${PD.initials(p.first_name, p.last_name)}</span>
                    <div><h3>${PD.fullName(p)}</h3><span class="tag">${L.role[p.role]}</span></div>
                </div>
                ${p.specialty ? h`<b style="font-size:.95rem">${p.specialty}</b>` : ''}
                <p>${p.bio || 'Nessuna presentazione.'}</p>
                <div class="pcard-meta" style="margin-top:0">
                    <span><b>${p.clients_count}</b> clienti</span>
                    ${p.role === 'trainer' ? h`<span><b>${p.programs_count}</b> programmi</span><span>${PD.stars(p.rating)}</span>` : ''}
                </div>
                <div style="display:flex;gap:8px;flex-wrap:wrap">
                    ${p.my_link_status === 'active' ? h`<span class="tag tag-ok">Ti segue</span><a class="btn btn-sm" href="#/messaggi/${p.id}">Scrivi</a>`
                    : p.my_link_status === 'pending' ? h`<span class="tag tag-amber">Richiesta inviata</span>`
                    : h`<button class="btn btn-primary btn-sm" data-request="${p.id}">Chiedi di seguirti</button>`}
                    ${p.role === 'trainer' && p.programs_count ? h`<a class="btn btn-quiet btn-sm" href="#/programmi?trainer=${p.id}">Programmi</a>` : ''}
                </div>
            </article>`)}
        </div>`}`;
    });
})(window.PD);
