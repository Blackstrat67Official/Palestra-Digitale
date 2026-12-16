// ./scripts/ui.js — strumenti per costruire l'interfaccia in modo sicuro
//
// PD.h`...`   template HTML: ogni valore inserito con ${...} viene "escapato",
//             quindi un nome come <script>alert(1)</script> appare come testo.
//             Per inserire HTML gia' sicuro (un altro PD.h, un'icona) basta passarlo cosi' com'e'.

window.PD = window.PD || {};

(function (PD) {
    class Raw {
        constructor(html) { this.html = html; }
        toString() { return this.html; }
    }

    const ESC = { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' };
    const escape = (s) => String(s).replace(/[&<>"']/g, (c) => ESC[c]);

    function render(v) {
        if (v === null || v === undefined || v === false) return '';
        if (v instanceof Raw) return v.html;
        if (Array.isArray(v)) return v.map(render).join('');
        return escape(v);
    }

    PD.h = function (strings, ...values) {
        let out = '';
        strings.forEach((s, i) => {
            out += s;
            if (i < values.length) out += render(values[i]);
        });
        return new Raw(out);
    };
    PD.raw = (html) => new Raw(html);
    PD.escape = escape;
    const h = PD.h;

    // ------------------------------------------------------------------
    // Icone (tracciati SVG semplici)
    // ------------------------------------------------------------------
    const ICONS = {
        home: '<path d="M3 10.5 12 3l9 7.5V20a1 1 0 0 1-1 1h-5v-6H9v6H4a1 1 0 0 1-1-1z"/>',
        dumbbell: '<path d="M6.5 6.5v11M17.5 6.5v11M3 9v6M21 9v6M6.5 12h11"/>',
        history: '<path d="M3 12a9 9 0 1 0 3-6.7L3 8"/><path d="M3 3v5h5M12 7v5l3 2"/>',
        food: '<path d="M7 3v8M4 3v5a3 3 0 0 0 6 0V3M7 11v10M17 3c-2 2-3 4.5-3 8h3v10"/>',
        people: '<circle cx="9" cy="8" r="3.5"/><path d="M2.5 20c.8-3.5 3.4-5.5 6.5-5.5s5.7 2 6.5 5.5"/><path d="M16 4.5a3.5 3.5 0 0 1 0 7M18.5 14.8c1.5.8 2.6 2.6 3 5.2"/>',
        chat: '<path d="M21 12a8 8 0 0 1-11.6 7.1L4 20.5l1.4-4.6A8 8 0 1 1 21 12z"/>',
        user: '<circle cx="12" cy="8" r="4"/><path d="M4 21c1-4 4-6 8-6s7 2 8 6"/>',
        star: '<path d="m12 3 2.7 5.6 6.1.9-4.4 4.3 1 6.1L12 17l-5.4 2.9 1-6.1L3.2 9.5l6.1-.9z"/>',
        clipboard: '<rect x="5" y="4" width="14" height="17" rx="2"/><path d="M9 4V3h6v1M9 10h6M9 14h6M9 18h3"/>',
        shield: '<path d="M12 3 4 6v6c0 4.5 3.4 8.3 8 9 4.6-.7 8-4.5 8-9V6z"/>',
        chart: '<path d="M4 20V10M10 20V4M16 20v-7M22 20H2"/>',
        plus: '<path d="M12 5v14M5 12h14"/>',
        trash: '<path d="M4 7h16M10 11v6M14 11v6M6 7l1 13h10l1-13M9 7V4h6v3"/>',
        search: '<circle cx="11" cy="11" r="7"/><path d="m20 20-4-4"/>',
        back: '<path d="M15 18l-6-6 6-6"/>',
        chev: '<path d="m6 9 6 6 6-6"/>',
        lock: '<rect x="5" y="11" width="14" height="10" rx="2"/><path d="M8 11V7a4 4 0 0 1 8 0v4"/>',
        send: '<path d="M4 12 20 4l-6 16-3-7z"/>',
        logout: '<path d="M15 4h4a1 1 0 0 1 1 1v14a1 1 0 0 1-1 1h-4M10 16l4-4-4-4M14 12H4"/>',
        check: '<path d="m5 12 5 5 9-10"/>',
        edit: '<path d="M4 20h4L19 9l-4-4L4 16z"/>',
        bolt: '<path d="M13 3 5 14h6l-1 7 8-11h-6z"/>',
    };
    PD.icon = (name, cls = '') => PD.raw(`<svg class="icon ${cls}" viewBox="0 0 24 24" aria-hidden="true">${ICONS[name] || ''}</svg>`);

    // ------------------------------------------------------------------
    // Etichette leggibili
    // ------------------------------------------------------------------
    PD.labels = {
        goal: { dimagrimento: 'Dimagrimento', massa: 'Massa muscolare', tonificazione: 'Tonificazione', resistenza: 'Resistenza', mobilita: 'Mobilità', forza: 'Forza' },
        level: { principiante: 'Principiante', intermedio: 'Intermedio', avanzato: 'Avanzato' },
        role: { client: 'Cliente', trainer: 'Personal trainer', nutritionist: 'Nutrizionista', admin: 'Amministratore' },
        gender: { M: 'Uomo', F: 'Donna', ND: 'Non specificato', Altro: 'Altro' },
    };

    // ------------------------------------------------------------------
    // Formattazione
    // ------------------------------------------------------------------
    // Le date del server sono in UTC ("2026-12-16 08:30:00")
    PD.parseDate = (s) => {
        if (!s) return null;
        if (/^\d{4}-\d{2}-\d{2}$/.test(s)) {
            const [y, m, d] = s.split('-').map(Number);
            return new Date(y, m - 1, d);
        }
        return new Date(s.replace(' ', 'T') + 'Z');
    };
    PD.fmt = {
        date(s, opts = { day: 'numeric', month: 'short' }) {
            const d = PD.parseDate(s);
            return d ? d.toLocaleDateString('it-IT', opts) : '';
        },
        dateLong(s) { return PD.fmt.date(s, { day: 'numeric', month: 'long', year: 'numeric' }); },
        time(s) {
            const d = PD.parseDate(s);
            return d ? d.toLocaleTimeString('it-IT', { hour: '2-digit', minute: '2-digit' }) : '';
        },
        relative(s) {
            const d = PD.parseDate(s);
            if (!d) return 'mai';
            const days = Math.floor((startOfDay(new Date()) - startOfDay(d)) / 86400000);
            if (days <= 0) return 'oggi';
            if (days === 1) return 'ieri';
            if (days < 7) return `${days} giorni fa`;
            if (days < 30) return `${Math.floor(days / 7)} sett. fa`;
            return PD.fmt.date(s);
        },
        money(cents) {
            if (!cents) return 'Gratis';
            return (cents / 100).toLocaleString('it-IT', { style: 'currency', currency: 'EUR' });
        },
        minutes(m) {
            m = Number(m) || 0;
            if (m < 60) return `${m} min`;
            const hh = Math.floor(m / 60), mm = m % 60;
            return mm ? `${hh} h ${mm} min` : `${hh} h`;
        },
        num: (n) => (Number(n) || 0).toLocaleString('it-IT'),
    };
    function startOfDay(d) { return new Date(d.getFullYear(), d.getMonth(), d.getDate()); }
    PD.today = () => {
        const d = new Date();
        return `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}`;
    };

    // "1 iscritto" / "3 iscritti"
    PD.plural = (n, one, many) => `${n} ${n === 1 ? one : many}`;

    PD.initials = (first, last) => (((first || '?')[0] || '?') + ((last || '')[0] || '')).toUpperCase();
    PD.fullName = (o) => `${o.first_name || ''} ${o.last_name || ''}`.trim();

    PD.stars = (rating, count) => {
        if (rating === null || rating === undefined) return h`<span class="faint" style="font-size:.85rem">Nessuna recensione</span>`;
        const full = Math.round(rating);
        const s = [];
        for (let i = 1; i <= 5; i++) s.push(i <= full ? h`★` : h`<span class="off">★</span>`);
        return h`<span class="stars" title="${String(rating).replace('.', ',')} su 5">${s}</span>${count !== undefined ? h` <span class="faint" style="font-size:.8rem">(${count})</span>` : ''}`;
    };

    // Campo stelle per i feedback
    PD.rateInput = (name, value = 0) => {
        const out = [];
        for (let i = 5; i >= 1; i--) {
            out.push(h`<input type="radio" id="${name}-${i}" name="${name}" value="${i}" ${i === value ? PD.raw('checked') : ''}><label for="${name}-${i}" title="${i} su 5">★</label>`);
        }
        return h`<div class="rate-input" role="radiogroup" aria-label="Voto">${out}</div>`;
    };

    // ------------------------------------------------------------------
    // Componenti
    // ------------------------------------------------------------------
    PD.empty = (title, text, action) => h`
        <div class="empty">
            <h3>${title}</h3>
            ${text ? h`<p>${text}</p>` : ''}
            ${action || ''}
        </div>`;

    PD.skeleton = () => h`
        <div class="view-head"><div><div class="skeleton" style="width:260px;height:44px"></div>
        <div class="skeleton" style="width:180px;height:16px;margin-top:12px"></div></div></div>
        <div class="grid grid-main">
            <div class="skeleton" style="height:240px;border-radius:18px"></div>
            <div class="skeleton" style="height:240px;border-radius:18px"></div>
        </div>`;

    // Grafico a colonne: items = [{label, value, current}]
    PD.bars = (items, unit = '') => {
        const max = Math.max(1, ...items.map((i) => i.value));
        return h`<div class="bars" style="--n:${items.length}">
            ${items.map((it, i) => h`
                <div class="bar ${it.current ? 'current' : ''}" title="${it.label}: ${it.value}${unit}">
                    <span class="bar-val">${it.value || ''}</span>
                    <span class="bar-fill" style="--h:${(it.value / max) * 100}%;--i:${i}"></span>
                    <span class="bar-label">${it.label}</span>
                </div>`)}
        </div>`;
    };

    PD.weekBars = (weeks, key = 'workouts') => PD.bars(weeks.map((w, i) => ({
        label: PD.fmt.date(w.week_start, { day: 'numeric', month: 'numeric' }),
        value: w[key],
        current: i === weeks.length - 1,
    })));

    PD.progress = (pct, amber = false) => h`<div class="progress ${amber ? 'amber' : ''}"><span style="--p:${Math.max(0, Math.min(100, pct))}%"></span></div>`;

    // Griglia aderenza 14 giorni
    PD.adherenceGrid = (rows) => {
        const map = {};
        (rows || []).forEach((r) => { map[r.day] = r.score; });
        const cells = [];
        for (let i = 13; i >= 0; i--) {
            const d = new Date(); d.setDate(d.getDate() - i);
            const key = `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}`;
            const s = map[key];
            const label = d.toLocaleDateString('it-IT', { weekday: 'short', day: 'numeric' });
            cells.push(s === undefined
                ? h`<span class="adh-day" title="${label}: non registrato"></span>`
                : h`<span class="adh-day" data-s style="--s:${Math.max(15, s)}" title="${label}: ${s}%"></span>`);
        }
        return h`<div class="adherence">${cells}</div>`;
    };

    // Numeri che salgono da 0 al valore (solo animazione visiva)
    PD.countUp = (root) => {
        if (window.matchMedia('(prefers-reduced-motion: reduce)').matches) return;
        root.querySelectorAll('[data-count]').forEach((el) => {
            const target = Number(el.dataset.count);
            if (!Number.isFinite(target) || target === 0) return;
            const start = performance.now(), dur = 700;
            const step = (t) => {
                const p = Math.min(1, (t - start) / dur);
                const eased = 1 - Math.pow(1 - p, 3);
                el.textContent = Math.round(target * eased).toLocaleString('it-IT');
                if (p < 1) requestAnimationFrame(step);
            };
            el.textContent = '0';
            requestAnimationFrame(step);
        });
    };

    // ------------------------------------------------------------------
    // Notifiche
    // ------------------------------------------------------------------
    PD.toast = (message, type = 'ok') => {
        let box = document.getElementById('toasts');
        if (!box) {
            box = document.createElement('div');
            box.id = 'toasts';
            box.className = 'toasts';
            box.setAttribute('aria-live', 'polite');
            document.body.appendChild(box);
        }
        const t = document.createElement('div');
        t.className = 'toast' + (type === 'error' ? ' error' : '');
        t.textContent = message;
        box.appendChild(t);
        setTimeout(() => {
            t.classList.add('leaving');
            setTimeout(() => t.remove(), 260);
        }, type === 'error' ? 5000 : 3200);
    };

    // ------------------------------------------------------------------
    // Finestra modale con form
    //   PD.modal({ title, sub, body, submitLabel, onSubmit(values, form) })
    //   onSubmit puo' lanciare un errore: il messaggio viene mostrato nel modale.
    // ------------------------------------------------------------------
    PD.modal = function ({ title, sub, body, submitLabel = 'Salva', submitClass = 'btn-primary', onSubmit, onMount, onClose }) {
        const backdrop = document.createElement('div');
        backdrop.className = 'modal-backdrop';
        backdrop.innerHTML = h`
            <form class="modal" role="dialog" aria-modal="true" aria-labelledby="modal-title" novalidate>
                <h2 id="modal-title">${title}</h2>
                ${sub ? h`<p class="modal-sub">${sub}</p>` : h`<div style="height:14px"></div>`}
                <div class="modal-body">${body || ''}</div>
                <div class="alert" role="alert"></div>
                <div class="modal-foot">
                    <button type="button" class="btn btn-quiet" data-close>Annulla</button>
                    <button type="submit" class="btn ${submitClass}"><span class="btn-label">${submitLabel}</span></button>
                </div>
            </form>`.html;

        const previousFocus = document.activeElement;
        document.body.appendChild(backdrop);
        const form = backdrop.querySelector('form');
        const alertBox = form.querySelector('.alert');
        const submitBtn = form.querySelector('[type="submit"]');

        const close = () => {
            if (backdrop.classList.contains('closing')) return;
            backdrop.classList.add('closing');
            setTimeout(() => backdrop.remove(), 200); // la durata dell'animazione di uscita
            document.removeEventListener('keydown', onKey);
            if (previousFocus) previousFocus.focus();
            if (onClose) onClose();
        };
        const onKey = (e) => { if (e.key === 'Escape') close(); };
        document.addEventListener('keydown', onKey);
        backdrop.addEventListener('mousedown', (e) => { if (e.target === backdrop) close(); });
        form.querySelector('[data-close]').addEventListener('click', close);

        form.addEventListener('submit', async (e) => {
            e.preventDefault();
            alertBox.className = 'alert';
            submitBtn.disabled = true;
            submitBtn.classList.add('is-loading');
            try {
                const keepOpen = await onSubmit(PD.formValues(form), form);
                if (keepOpen !== true) close();
            } catch (err) {
                alertBox.textContent = err.message;
                alertBox.className = 'alert alert-error show';
            } finally {
                submitBtn.disabled = false;
                submitBtn.classList.remove('is-loading');
            }
        });

        if (onMount) onMount(form);
        const first = form.querySelector('input:not([type=hidden]):not([type=radio]), select, textarea');
        (first || submitBtn).focus();
        return { close, form };
    };

    PD.confirm = (title, text, label = 'Conferma', danger = false) => new Promise((resolve) => {
        let done = false;
        PD.modal({
            title, sub: text, submitLabel: label, submitClass: danger ? 'btn-danger' : 'btn-primary',
            onSubmit: () => { done = true; resolve(true); },
            onClose: () => { if (!done) resolve(false); },
        });
    });

    // Legge i campi di un form in un oggetto (numeri convertiti se il campo e' type=number o range)
    PD.formValues = (form) => {
        const out = {};
        form.querySelectorAll('input, select, textarea').forEach((el) => {
            if (!el.name) return;
            if ((el.type === 'radio' || el.type === 'checkbox') && !el.checked) {
                if (el.type === 'checkbox') out[el.name] = false;
                return;
            }
            if (el.type === 'checkbox') out[el.name] = true;
            else if (el.type === 'number' || el.type === 'range') out[el.name] = el.value === '' ? null : Number(el.value);
            else if (el.type === 'radio' && /^\d+$/.test(el.value)) out[el.name] = Number(el.value);
            else out[el.name] = el.value.trim();
        });
        return out;
    };

    // Ritarda una funzione finche' l'utente smette di scrivere
    PD.debounce = (fn, ms = 300) => {
        let t;
        return (...args) => { clearTimeout(t); t = setTimeout(() => fn(...args), ms); };
    };
})(window.PD);
