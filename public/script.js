document.addEventListener('DOMContentLoaded', () => {

    // ============================================================
    // 1. MOUSE EFFECTS (Light + Spotlight Border)
    // ============================================================
    const light = document.getElementById('mouse-light');

    document.addEventListener('mousemove', (e) => {
        // A. Background Flashlight (The big blue glow)
        if (light) {
            light.style.opacity = '1';
            light.animate({
                left: `${e.clientX}px`,
                top: `${e.clientY}px`
            }, { duration: 1200, fill: "forwards" });
        }

        // B. Spotlight Border Logic (The Thin Glowing Line)
        document.querySelectorAll('.glass-panel').forEach(card => {
            const rect = card.getBoundingClientRect();
            const x = e.clientX - rect.left;
            const y = e.clientY - rect.top;
            
            // Send coordinates to CSS for the masking effect
            card.style.setProperty('--mouse-x', `${x}px`);
            card.style.setProperty('--mouse-y', `${y}px`);
        });
    });

    // Hide light when mouse leaves window
    document.addEventListener('mouseleave', () => { 
        if (light) light.style.opacity = '0'; 
    });

    // ============================================================
    // 2. CHAT & SESSION MANAGER
    // ============================================================
    const input = document.getElementById("userInput");
    const sendBtn = document.getElementById("sendBtn");
    const chatBox = document.getElementById("chat-box");
    const historyList = document.getElementById("history-list");
    const welcomeScreen = document.getElementById("welcome-screen");

    let sessions = JSON.parse(localStorage.getItem("autobot_sessions")) || [];
    let activeSessionId = null; 

    // Initial Render
    renderHistoryList();

    // --- SESSION FUNCTIONS ---
    window.startNewChat = function() {
        activeSessionId = null;
        chatBox.innerHTML = ""; 
        if(welcomeScreen) {
            chatBox.appendChild(welcomeScreen); 
            welcomeScreen.style.display = "flex"; 
        }
        input.value = "";
        document.querySelectorAll(".history-item").forEach(el => el.classList.remove("active-chat"));
    }

    function loadSession(id) {
        const session = sessions.find(s => s.id === id);
        if (!session) return;

        activeSessionId = id;
        chatBox.innerHTML = ""; 
        if(welcomeScreen) welcomeScreen.style.display = "none"; 

        session.messages.forEach(msg => addMessageToUI(msg.html, msg.role));
        renderHistoryList();
    }

    function renderHistoryList() {
        if (!historyList) return;
        historyList.innerHTML = "";
        
        sessions.slice().reverse().forEach(session => {
            const div = document.createElement("div");
            div.className = `history-item ${session.id === activeSessionId ? 'active-chat' : ''}`;
            div.innerText = session.title;
            div.onclick = () => loadSession(session.id);
            
            const del = document.createElement("span");
            del.innerHTML = "&times;";
            del.className = "delete-btn";
            del.style.float = "right"; 
            del.style.opacity = "0.5";
            del.style.fontSize = "16px";
            del.onclick = (e) => { 
                e.stopPropagation(); 
                deleteSession(session.id); 
            };
            
            div.appendChild(del);
            historyList.appendChild(div);
        });
    }

    function deleteSession(id) {
        sessions = sessions.filter(s => s.id !== id);
        localStorage.setItem("autobot_sessions", JSON.stringify(sessions));
        if (activeSessionId === id) startNewChat(); 
        else renderHistoryList();
    }

    // --- UI HELPERS ---
    window.autoResize = function(textarea) {
        textarea.style.height = 'auto';
        textarea.style.height = Math.min(textarea.scrollHeight, 120) + 'px'; 
        if (textarea.value === '') textarea.style.height = 'auto';
    }

    function addMessageToUI(html, role) {
        const div = document.createElement("div");
        div.className = `message ${role}`;
        
        const icon = role === 'user' ? 'fa-user' : 'fa-robot';
        const avatar = `<div class="avatar ${role}"><i class="fa-solid ${icon}"></i></div>`;
        
        if (role === 'user') {
            div.innerHTML = `<div class="text">${html}</div>${avatar}`;
        } else {
            div.innerHTML = `${avatar}<div class="text">${html}</div>`;
        }
        
        chatBox.appendChild(div);
        chatBox.scrollTop = chatBox.scrollHeight;
        return div; 
    }

    // --- SEND MESSAGE LOGIC ---
    async function sendMessage() {
        const text = input.value.trim();
        if (!text) return;

        input.value = "";
        input.style.height = 'auto';
        input.focus();
        
        if(welcomeScreen) welcomeScreen.style.display = "none";
        
        if (!activeSessionId) {
            activeSessionId = Date.now();
            const title = text.substring(0, 20) + (text.length > 20 ? "..." : "");
            sessions.push({ id: activeSessionId, title: title, messages: [] });
        }
        const currentSession = sessions.find(s => s.id === activeSessionId);

        const safeText = text.replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/\n/g, "<br>");
        addMessageToUI(safeText, 'user');
        currentSession.messages.push({ role: 'user', html: safeText });
        localStorage.setItem("autobot_sessions", JSON.stringify(sessions));
        renderHistoryList();

        // Check for Logic Keywords
        const lower = text.toLowerCase();
        const keywords = ["implies", "prove", "therefore", "hence", "thus", "and", "or", "not", "iff", "equivalent", "then"];
        const hasKeyword = keywords.some(k => lower.includes(k));
        const hasSymbol = /[->v^~|<]/.test(text) || text.includes("v "); 
        const isLogic = hasSymbol || hasKeyword;
        
        const endpoint = isLogic ? "/api/prove" : "/api/chat";
        const payload = isLogic ? { prompt: text } : { message: text, sessionId: activeSessionId };

        const loadingDiv = addMessageToUI('<i class="fa-solid fa-circle-notch fa-spin"></i> Thinking...', 'bot');

        try {
            const response = await fetch(endpoint, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify(payload)
            });

            if (!response.ok) throw new Error("Server Error");
            const data = await response.json();
            
            loadingDiv.querySelector(".text").innerHTML = data.reply;
            currentSession.messages.push({ role: 'bot', html: data.reply });
            localStorage.setItem("autobot_sessions", JSON.stringify(sessions));

        } catch (error) {
            loadingDiv.querySelector(".text").innerHTML = "<span style='color:#ff4444'>System Offline. Check Node Console.</span>";
        }
    }

    if(sendBtn) sendBtn.onclick = sendMessage;
    if(input) {
        input.addEventListener("keydown", (e) => {
            if (e.key === "Enter" && !e.shiftKey) { 
                e.preventDefault(); 
                sendMessage(); 
            }
        });
    }

    // ============================================================
    // 3. IMAGE UPLOAD & OCR
    // ============================================================
    window.handleFileUpload = async function(fileInput) {
        const file = fileInput.files[0];
        if (!file) return;

        if(welcomeScreen) welcomeScreen.style.display = "none";
        
        if (!activeSessionId) {
            activeSessionId = Date.now();
            sessions.push({ id: activeSessionId, title: "Image Scan", messages: [] });
        }
        const currentSession = sessions.find(s => s.id === activeSessionId);

        if (file.type.startsWith("image/")) {
            const reader = new FileReader();
            reader.onload = (e) => {
                const imgHtml = `<img src="${e.target.result}" class="file-preview" style="max-width:100%; border-radius:10px;">`;
                addMessageToUI(imgHtml, 'user');
                currentSession.messages.push({ role: 'user', html: imgHtml });
                localStorage.setItem("autobot_sessions", JSON.stringify(sessions));
            };
            reader.readAsDataURL(file);
        }

        const loadingDiv = addMessageToUI('<i class="fa-solid fa-eye"></i> Scanning image...', 'bot');

        try {
            const worker = await Tesseract.createWorker();
            await worker.loadLanguage('eng');
            await worker.initialize('eng');
            
            const { data: { text } } = await worker.recognize(file);
            await worker.terminate();

            let rawLines = text.split('\n');
            let cleanList = [];
            let displayHtml = "<b>I found these formulas:</b><div style='background:rgba(255,255,255,0.4); padding:10px; border-radius:8px; margin-top:5px; font-family:monospace;'>";

            rawLines.forEach(line => {
                let s = line.trim();
                s = s.replace(/^[0-9LIl\.]+\s*/, ""); 
                s = s.replace(/—/g, "->").replace(/_/g, "->").replace(/>/g, "->");
                s = s.replace(/⊃/g, "->").replace(/·/g, "^").replace(/∨/g, "v").replace(/¬/g, "~");

                if (s.length > 2) {
                    cleanList.push(s);
                    displayHtml += `<div style='margin-bottom:8px; border-bottom:1px solid rgba(0,0,0,0.1); padding-bottom:4px;'>
                        <span style='color:#0072ff; margin-right:5px; font-weight:bold;'>${cleanList.length}.</span> 
                        <span style='cursor:pointer; color:#333;' onclick="document.getElementById('userInput').value = this.innerText; autoResize(document.getElementById('userInput')); sendMessage();" title="Click to Solve">${s}</span>
                    </div>`;
                }
            });
            displayHtml += "</div>";

            const finalHtml = cleanList.length > 0 ? displayHtml : "<i>No logic symbols found in this image.</i>";
            
            loadingDiv.querySelector(".text").innerHTML = finalHtml;
            currentSession.messages.push({ role: 'bot', html: finalHtml });
            localStorage.setItem("autobot_sessions", JSON.stringify(sessions));
            renderHistoryList();

        } catch (error) {
            console.error(error);
            loadingDiv.querySelector(".text").innerHTML = "Error reading image.";
        } finally {
            fileInput.value = '';
        }
    }
});