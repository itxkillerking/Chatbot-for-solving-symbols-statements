document.addEventListener('DOMContentLoaded', () => {
    const landingOverlay = document.getElementById('landing-page');
    const landingCard = document.querySelector('.landing-card');
    const enterBtn = document.querySelector('.enter-btn'); 

    // --- 1. SESSION CHECK ---
    if (sessionStorage.getItem('nexus_intro_seen') === 'true') {
        if (landingOverlay) landingOverlay.style.display = 'none';
        return; 
    }

    // --- 2. GLOW LIGHT EFFECT ---
    document.addEventListener('mousemove', (e) => {
        if (landingCard && landingOverlay && landingOverlay.style.display !== 'none') {
            const rect = landingCard.getBoundingClientRect();
            const x = e.clientX - rect.left;
            const y = e.clientY - rect.top;
            
            landingCard.style.setProperty('--mouse-x', `${x}px`);
            landingCard.style.setProperty('--mouse-y', `${y}px`);
        }
    });

    // --- 3. ENTER BUTTON LOGIC ---
    if (enterBtn) {
        enterBtn.onclick = (e) => {
            e.preventDefault();
            e.stopPropagation();
            
            sessionStorage.setItem('nexus_intro_seen', 'true');

            // Trigger animations defined in landing.css
            if (landingCard) landingCard.classList.add('closing');
            if (landingOverlay) {
                landingOverlay.style.transition = "opacity 0.8s ease";
                landingOverlay.style.opacity = '0';
            }

            // Clean up DOM after animation finishes
            setTimeout(() => {
                if (landingOverlay) landingOverlay.style.display = 'none';
            }, 800); 
        };
    }
});