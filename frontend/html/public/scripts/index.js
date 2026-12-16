// ./scripts/index.js

document.addEventListener('DOMContentLoaded', () => {
    // Animazione apparizione degli elementi
    const reveals = document.querySelectorAll('.reveal');
    const revealOptions = {
        threshold: 0.15,
        rootMargin: "0px 0px -50px 0px"
    };

    const revealOnScroll = new IntersectionObserver(function(entries, observer) {
        entries.forEach(entry => {
            if (entry.isIntersecting) {
                entry.target.classList.add('active');
                observer.unobserve(entry.target);
            }
        });
    }, revealOptions);

    reveals.forEach(reveal => {
        revealOnScroll.observe(reveal);
    });

    // GESTIONE DEGLI SFONDI DINAMICI
    const heroSection = document.getElementById('hero-section');
    const featuresSection = document.getElementById('features-section');
    const bgHero = document.getElementById('bg-hero');
    const bgFeatures = document.getElementById('bg-features');

    const bgObserver = new IntersectionObserver((entries) => {
        entries.forEach(entry => {
            if (entry.isIntersecting) {
                if (entry.target.id === 'hero-section') {
                    bgHero.classList.add('active');
                } else if (entry.target.id === 'features-section') {
                    bgFeatures.classList.add('active');
                }
            } else {
                if (entry.target.id === 'hero-section') {
                    bgHero.classList.remove('active');
                } else if (entry.target.id === 'features-section') {
                    bgFeatures.classList.remove('active');
                }
            }
        });
    }, { threshold: 0.3 }); 

    bgObserver.observe(heroSection);
    bgObserver.observe(featuresSection);
});