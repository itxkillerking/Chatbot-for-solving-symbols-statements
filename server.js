const express = require('express');
const { spawn } = require('child_process');
const path = require('path');
const app = express();
const PORT = 5000;

// --- MEMORY STORAGE ---
const userMemory = {};
const BOT_NAME = "Nexus";

// Middleware to parse JSON and serve static files
app.use(express.json());
app.use(express.static('public'));

// --- 1. CHAT ENDPOINT (Personality & Memory) ---
app.post('/api/chat', (req, res) => {
    const msg = (req.body.message || "").trim();
    const sessionId = req.body.sessionId || 'default';

    if (!userMemory[sessionId]) {
        userMemory[sessionId] = { name: null };
    }

    const userName = userMemory[sessionId].name;
    const lowerMsg = msg.toLowerCase();

    // 1. Name Learning
    const nameMatch = lowerMsg.match(/(?:my name is|i am) ([a-z]+)/i);
    if (nameMatch) {
        const name = nameMatch[1].charAt(0).toUpperCase() + nameMatch[1].slice(1);
        userMemory[sessionId].name = name;
        return res.json({ reply: `Nice to meet you, <b>${name}</b>. I've updated my memory banks.` });
    }

    // 2. Name Recall
    if (lowerMsg.includes("what is my name") || lowerMsg.includes("who am i")) {
        if (userName) return res.json({ reply: `You are <b>${userName}</b>.` });
        return res.json({ reply: "I don't know your name yet. Tell me 'My name is...'" });
    }

    // 3. Identity
    if (lowerMsg.includes("who are you") || lowerMsg.includes("your name")) {
        return res.json({ reply: `I am <b>${BOT_NAME}</b>, your logic analysis engine.` });
    }

    // 4. Greetings
    if (lowerMsg.includes("hi") || lowerMsg.includes("hello")) {
        if (userName) return res.json({ reply: `Hello again, ${userName}. Ready for some logic?` });
        return res.json({ reply: "Greetings. System online and ready." });
    }

    return res.json({ reply: "I am listening. Give me a logic problem or tell me more about yourself." });
});

// --- 2. LOGIC ENDPOINT (Calls C++ Brain) ---
app.post('/api/prove', (req, res) => {
    const prompt = req.body.prompt || "";
    
    // Spawn the C++ executable
    const child = spawn('./build/bot.exe');

    let output = "";
    let errorOutput = "";

    child.stdin.write(prompt + "\n");
    child.stdin.end();

    child.stdout.on('data', (data) => { output += data.toString(); });
    child.stderr.on('data', (data) => { errorOutput += data.toString(); });

    child.on('close', (code) => {
        if (code !== 0) {
            return res.json({ reply: `<span style='color:red'>Logic Core Error: ${errorOutput}</span>` });
        }
        res.json({ reply: output });
    });
});

app.listen(PORT, () => {
    console.log(`NEXUS SYSTEM ONLINE at http://localhost:${PORT}`);
});