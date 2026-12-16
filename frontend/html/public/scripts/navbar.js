document.addEventListener('DOMContentLoaded', () => {
    const userMenuWrapper = document.getElementById('user-menu-wrapper');
    if (!userMenuWrapper) return;

    // Controllo stato di login dal LocalStorage
    const userStr = localStorage.getItem('gym_user');
    const user = userStr ? JSON.parse(userStr) : null;

    // Costruiamo il menu a tendina dinamicamente
    let dropdownHTML = `<div class="dropdown-menu" id="dropdown-menu">`;
    
    if (user) {
        // Menu per utente LOGGATO
        dropdownHTML += `
            <div class="user-info">Loggato come<br><b>${user.first_name || user.username}</b></div>
            <a href="index.html" class="dropdown-item">Homepage</a>
            <div class="dropdown-divider"></div>
            <a href="#" class="dropdown-item" id="logout-btn" style="color: #ef4444;">Esci</a>
        `;
    } else {
        // Menu per utente NON LOGGATO
        dropdownHTML += `
            <a href="login.html" class="dropdown-item">Accedi o Registrati</a>
        `;
    }
    
    dropdownHTML += `</div>`;
    
    // Inseriamo il menu nel DOM
    userMenuWrapper.insertAdjacentHTML('beforeend', dropdownHTML);

    // Logica di apertura/chiusura (Toggle)
    const iconBtn = document.getElementById('user-icon-btn');
    const dropdownMenu = document.getElementById('dropdown-menu');

    iconBtn.addEventListener('click', (e) => {
        e.preventDefault();
        dropdownMenu.classList.toggle('show');
    });

    // Chiudi il menu se si clicca fuori
    document.addEventListener('click', (e) => {
        if (!userMenuWrapper.contains(e.target)) {
            dropdownMenu.classList.remove('show');
        }
    });

    // Logica per il tasto "Esci" (Logout)
    if (user) {
        document.getElementById('logout-btn').addEventListener('click', (e) => {
            e.preventDefault();
            localStorage.removeItem('gym_user'); // Rimuove la sessione
            window.location.href = 'login.html'; // Reindirizza
        });
    }
});