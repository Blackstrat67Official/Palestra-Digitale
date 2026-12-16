// ./scripts/navbar.js — menu utente della navbar pubblica
// Costruito con elementi DOM e textContent: un nome con codice HTML non viene mai eseguito.

document.addEventListener('DOMContentLoaded', () => {
    const wrapper = document.getElementById('user-menu-wrapper');
    if (!wrapper) return;

    const user = PD.session.user;
    const iconBtn = document.getElementById('user-icon-btn');
    if (!user) return; // non loggato: l'icona porta semplicemente al login

    const menu = document.createElement('div');
    menu.className = 'dropdown-menu';
    menu.setAttribute('role', 'menu');

    const info = document.createElement('div');
    info.className = 'user-info';
    info.append('Accesso effettuato come');
    const name = document.createElement('b');
    name.textContent = user.first_name || user.username;
    info.appendChild(name);

    const link = (text, href, extra = '') => {
        const a = document.createElement('a');
        a.className = 'dropdown-item ' + extra;
        a.href = href;
        a.textContent = text;
        a.setAttribute('role', 'menuitem');
        return a;
    };
    const divider = document.createElement('div');
    divider.className = 'dropdown-divider';
    const logout = link('Esci', '#', 'danger');

    menu.append(info, link('La tua area', 'dashboard.html'), link('Profilo', 'dashboard.html#/profilo'), divider, logout);
    wrapper.appendChild(menu);

    iconBtn.setAttribute('aria-haspopup', 'true');
    iconBtn.setAttribute('aria-expanded', 'false');
    iconBtn.addEventListener('click', (e) => {
        e.preventDefault();
        const open = menu.classList.toggle('show');
        iconBtn.setAttribute('aria-expanded', String(open));
    });
    document.addEventListener('click', (e) => {
        if (!wrapper.contains(e.target)) {
            menu.classList.remove('show');
            iconBtn.setAttribute('aria-expanded', 'false');
        }
    });
    document.addEventListener('keydown', (e) => {
        if (e.key === 'Escape') menu.classList.remove('show');
    });
    logout.addEventListener('click', (e) => {
        e.preventDefault();
        PD.logout();
    });
});
