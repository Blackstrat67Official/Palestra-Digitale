// ./scripts/index.js — animazioni della landing

document.addEventListener('DOMContentLoaded', () => {
    // Sequenza di apertura: la striscia di luce attraversa l'hero, poi sale il titolo
    requestAnimationFrame(() => document.body.classList.add('is-loaded'));

    // Se sei gia' loggato, il pulsante principale porta all'area personale
    if (PD.session.user) {
        const actions = document.getElementById('hero-actions');
        if (actions) {
            actions.innerHTML = '';
            const a = document.createElement('a');
            a.href = 'dashboard.html';
            a.className = 'btn btn-primary btn-lg';
            a.textContent = 'Vai alla tua area';
            actions.appendChild(a);
        }
    }

    // Navbar: diventa opaca quando si scorre
    const navbar = document.getElementById('navbar');
    const onScroll = () => navbar.classList.toggle('scrolled', window.scrollY > 40);
    onScroll();
    window.addEventListener('scroll', onScroll, { passive: true });

    // Comparsa degli elementi durante lo scroll
    const revealObserver = new IntersectionObserver((entries, obs) => {
        entries.forEach((entry) => {
            if (entry.isIntersecting) {
                entry.target.classList.add('active');
                obs.unobserve(entry.target);
            }
        });
    }, { threshold: 0.15, rootMargin: '0px 0px -60px 0px' });
    document.querySelectorAll('.reveal').forEach((el, i) => {
        el.style.transitionDelay = `${(i % 4) * 70}ms`;
        revealObserver.observe(el);
    });

    // Sfondi dinamici: la foto della palestra resta sull'hero, poi si passa al nero
    const bgHero = document.getElementById('bg-hero');
    const bgFeatures = document.getElementById('bg-features');
    const bgObserver = new IntersectionObserver((entries) => {
        entries.forEach((entry) => {
            const layer = entry.target.id === 'hero-section' ? bgHero : bgFeatures;
            layer.classList.toggle('active', entry.isIntersecting);
        });
    }, { threshold: 0.3 });
    bgObserver.observe(document.getElementById('hero-section'));
    bgObserver.observe(document.getElementById('features-section'));
});
