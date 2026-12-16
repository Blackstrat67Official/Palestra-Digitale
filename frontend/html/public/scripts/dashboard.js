// ./scripts/dashboard.js

document.addEventListener('DOMContentLoaded', async () => {
    const contentDiv = document.getElementById('dashboard-content');
    
    // 1. Controllo Autenticazione (Protezione della rotta)
    const userStr = localStorage.getItem('gym_user');
    if (!userStr) {
        // Se non è loggato, caccialo al login
        window.location.href = 'login.html';
        return;
    }

    const user = JSON.parse(userStr);
    
    // 2. Routing in base al Ruolo
    let viewFile = 'member.html'; // Default: Utente Basic
    
    // Usiamo == 1 nel caso il backend lo passi come numero, o "1" come stringa
    if (user.isAdmin == 1) {
        viewFile = 'admin.html';
    } else if (user.isProfessional == 1) {
        viewFile = 'professional.html';
    }

    // 3. Fetch (Recupero) della vista HTML
    try {
        const response = await fetch(`./dashboard_views/${viewFile}`);
        
        if (!response.ok) {
            throw new Error(`Impossibile caricare la vista: ${response.statusText}`);
        }
        
        const htmlContent = await response.text();
        
        // 4. Iniezione del codice nella Shell
        contentDiv.innerHTML = htmlContent;
        
        // Inseriamo dinamicamente il nome dell'utente se c'è un placeholder (opzionale, ma comodo)
        const namePlaceholder = document.getElementById('user-name-display');
        if (namePlaceholder) {
            namePlaceholder.innerText = user.first_name || user.username;
        }

        // Lanciamo un evento custom così che eventuali script specifici della vista sappiano che è pronta
        document.dispatchEvent(new CustomEvent('dashboardLoaded', { detail: { user } }));

    } catch (error) {
        contentDiv.innerHTML = `
            <div class="alert alert-error" style="display: block; margin-top: 50px;">
                Errore critico nel caricamento dell'interfaccia: ${error.message}
            </div>
        `;
    }
});