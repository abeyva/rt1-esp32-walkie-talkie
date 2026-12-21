#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>

// ===================== CONFIGURATION =====================
const char* AP_SSID     = "RT1";
const char* AP_PASS     = "test1234";

const int BUTTON_PIN    = 0;     // Built-in BOOT button (active LOW)
const int LED_PIN       = 2;     // Built-in LED
const int MAX_USERS     = 5;     // Max users allowed in the room

const unsigned long BLINK_INTERVAL = 800;  // Slow blink (ms) when active
const unsigned long DEBOUNCE_DELAY = 50;   // Button debounce (ms)

// ===================== SERVER OBJECTS =====================
WebServer server(80);
WebSocketsServer webSocket(81);

// ===================== STATE VARIABLES =====================
bool serverActive = false;
bool ledState = HIGH;
unsigned long lastBlinkTime = 0;

// Button debounce state
int lastButtonReading = HIGH;
int buttonState = HIGH;
unsigned long lastDebounceTime = 0;

// Room & user management
String fruitPool[MAX_USERS] = {"MANGO", "PEACH", "KIWI", "BERRY", "CITRUS"};

struct UserSlot {
  bool active;
  uint8_t clientId;
  String name;
};

UserSlot slots[MAX_USERS];
int currentSpeaker = -1;  // Stores clientId of active speaker, -1 if channel clear

// ===================== WEB UI (RABBIT R1 / TEENAGE ENGINEERING STYLE) =====================
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
<title>RT1 // WALKIE</title>
<style>
  :root {
    --bg: #0c0c0c;
    --chassis: #161616;
    --panel: #0a0a0a;
    --border: #2b2b2b;
    --orange: #ff4d00;
    --orange-hi: #ff6a26;
    --text: #f3f3ee;
    --muted: #7e7e78;
    --green: #00e676;
    --red: #ff2e2e;
  }

  * {
    box-sizing: border-box;
    -webkit-tap-highlight-color: transparent;
    user-select: none;
    -webkit-user-select: none;
  }

  body {
    margin: 0;
    min-height: 100vh;
    background-color: var(--bg);
    background-image: radial-gradient(#242424 1px, transparent 1px);
    background-size: 16px 16px;
    color: var(--text);
    font-family: ui-monospace, "SF Mono", "JetBrains Mono", Menlo, Consolas, monospace;
    display: flex;
    align-items: center;
    justify-content: center;
    padding: 16px;
  }

  .device {
    width: 100%;
    max-width: 390px;
    background: var(--chassis);
    border: 2px solid var(--border);
    border-radius: 26px;
    padding: 18px;
    box-shadow: 0 24px 60px rgba(0, 0, 0, 0.7), inset 0 1px 0 rgba(255, 255, 255, 0.06);
    position: relative;
    overflow: hidden;
  }

  /* Top Hardware Bar */
  .topbar {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 14px;
  }

  .brand {
    display: flex;
    align-items: center;
    gap: 8px;
  }

  .brand-badge {
    background: var(--orange);
    color: #0b0b0b;
    font-weight: 800;
    font-size: 13px;
    letter-spacing: 1px;
    padding: 4px 9px;
    border-radius: 6px;
  }

  .brand-sub {
    font-size: 11px;
    color: var(--muted);
    letter-spacing: 1px;
  }

  .status-pill {
    display: flex;
    align-items: center;
    gap: 6px;
    background: #101010;
    border: 1px solid var(--border);
    padding: 5px 10px;
    border-radius: 999px;
    font-size: 11px;
    letter-spacing: 0.8px;
  }

  .dot {
    width: 8px;
    height: 8px;
    border-radius: 50%;
    background: var(--muted);
  }
  .dot.online { background: var(--green); box-shadow: 0 0 8px var(--green); }
  .dot.tx     { background: var(--orange); box-shadow: 0 0 10px var(--orange); }
  .dot.off    { background: var(--red); box-shadow: 0 0 8px var(--red); }

  /* Recessed OLED Screen */
  .screen {
    background: var(--panel);
    border: 1.5px solid #262626;
    border-radius: 16px;
    padding: 16px;
    margin-bottom: 14px;
    box-shadow: inset 0 4px 14px rgba(0, 0, 0, 0.85);
  }

  .screen-row {
    display: flex;
    justify-content: space-between;
    align-items: center;
    font-size: 11px;
    color: var(--muted);
    margin-bottom: 10px;
  }

  .unit-label {
    font-size: 10px;
    letter-spacing: 1.5px;
    color: var(--orange);
    margin-bottom: 4px;
  }

  .unit-name {
    font-size: 28px;
    font-weight: 800;
    letter-spacing: 2px;
    color: var(--text);
    line-height: 1.1;
  }

  .channel-banner {
    margin-top: 12px;
    padding: 10px 12px;
    border-radius: 10px;
    background: #141414;
    border: 1px solid #252525;
    display: flex;
    justify-content: space-between;
    align-items: center;
    font-size: 12px;
    letter-spacing: 0.6px;
  }

  .channel-banner.busy {
    border-color: var(--orange);
    color: var(--orange-hi);
    background: rgba(255, 77, 0, 0.08);
  }

  .channel-banner.speaking {
    border-color: var(--green);
    color: var(--green);
    background: rgba(0, 230, 118, 0.08);
  }

  /* Segmented VU / Activity Meter */
  .meter {
    display: grid;
    grid-template-columns: repeat(12, 1fr);
    gap: 4px;
    margin-top: 12px;
  }

  .seg {
    height: 6px;
    border-radius: 2px;
    background: #1f1f1f;
    transition: background 0.08s;
  }
  .seg.on { background: var(--orange); }

  /* Room Roster (5 Slots) */
  .roster-title {
    font-size: 10px;
    letter-spacing: 1.5px;
    color: var(--muted);
    margin: 0 0 8px 2px;
    display: flex;
    justify-content: space-between;
  }

  .roster {
    display: grid;
    grid-template-columns: repeat(5, 1fr);
    gap: 6px;
    margin-bottom: 18px;
  }

  .slot {
    background: #101010;
    border: 1px solid #252525;
    border-radius: 10px;
    padding: 8px 4px;
    text-align: center;
    font-size: 9px;
    font-weight: 700;
    letter-spacing: 0.4px;
    color: #444;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .slot.active {
    color: var(--text);
    border-color: #3a3a3a;
    background: #181818;
  }

  .slot.me {
    border-color: #666;
  }

  .slot.talking {
    background: var(--orange);
    color: #0b0b0b;
    border-color: var(--orange-hi);
  }

  /* Tactile Hardware PTT Button */
  .ptt-housing {
    background: #0e0e0e;
    border: 1.5px solid #262626;
    border-radius: 22px;
    padding: 14px;
    display: flex;
    flex-direction: column;
    align-items: center;
  }

  .ptt-btn {
    width: 100%;
    height: 112px;
    border: none;
    border-radius: 16px;
    background: linear-gradient(180deg, var(--orange-hi) 0%, var(--orange) 100%);
    color: #0d0d0d;
    font-family: inherit;
    font-size: 16px;
    font-weight: 900;
    letter-spacing: 2px;
    cursor: pointer;
    box-shadow: 0 8px 0 #a33100, 0 12px 24px rgba(255, 77, 0, 0.25);
    transition: transform 0.06s, box-shadow 0.06s, filter 0.15s;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 6px;
  }

  .ptt-btn small {
    font-size: 10px;
    font-weight: 700;
    letter-spacing: 1.2px;
    opacity: 0.75;
  }

  .ptt-btn.pressed {
    transform: translateY(6px);
    box-shadow: 0 2px 0 #a33100, 0 4px 12px rgba(255, 77, 0, 0.4);
  }

  .ptt-btn:disabled {
    background: #232323;
    color: #5c5c58;
    box-shadow: 0 4px 0 #141414;
    cursor: not-allowed;
    transform: translateY(4px);
  }

  .mic-note {
    margin-top: 12px;
    font-size: 10px;
    color: var(--muted);
    text-align: center;
    line-height: 1.4;
  }

  /* Overlay for Room Full or Disconnected */
  .overlay {
    position: absolute;
    inset: 0;
    background: rgba(12, 12, 12, 0.96);
    display: none;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    text-align: center;
    padding: 28px;
    z-index: 10;
  }

  .overlay.show { display: flex; }

  .overlay-code {
    background: var(--orange);
    color: #0c0c0c;
    font-size: 11px;
    font-weight: 900;
    letter-spacing: 1.5px;
    padding: 5px 10px;
    border-radius: 6px;
    margin-bottom: 14px;
  }

  .overlay h2 {
    margin: 0 0 8px;
    font-size: 22px;
    letter-spacing: 1.5px;
  }

  .overlay p {
    margin: 0 0 20px;
    font-size: 12px;
    color: var(--muted);
    line-height: 1.6;
  }

  .retry-btn {
    background: #202020;
    color: var(--text);
    border: 1px solid #3c3c3c;
    border-radius: 10px;
    padding: 10px 18px;
    font-family: inherit;
    font-size: 12px;
    font-weight: 700;
    letter-spacing: 1px;
    cursor: pointer;
  }
</style>
</head>
<body>
  <div class="device">
    <div class="topbar">
      <div class="brand">
        <span class="brand-badge">RT1</span>
        <span class="brand-sub">CH-01 // 2.4G</span>
      </div>
      <div class="status-pill">
        <span id="statusDot" class="dot"></span>
        <span id="statusText">LINKING</span>
      </div>
    </div>

    <div class="screen">
      <div class="screen-row">
        <span>FREQ 192.168.4.1</span>
        <span id="userCount">0 / 5 ACTIVE</span>
      </div>
      <div class="unit-label">ASSIGNED CALLSIGN</div>
      <div id="myName" class="unit-name">------</div>

      <div id="channelBanner" class="channel-banner">
        <span id="channelMsg">CONNECTING TO RT1...</span>
        <span id="channelMode">IDLE</span>
      </div>

      <div class="meter" id="meter">
        <div class="seg"></div><div class="seg"></div><div class="seg"></div><div class="seg"></div>
        <div class="seg"></div><div class="seg"></div><div class="seg"></div><div class="seg"></div>
        <div class="seg"></div><div class="seg"></div><div class="seg"></div><div class="seg"></div>
      </div>
    </div>

    <div class="roster-title">
      <span>ACTIVE UNITS</span>
      <span>SIMPLEX FLOOR</span>
    </div>
    <div class="roster" id="roster">
      <div class="slot">---</div>
      <div class="slot">---</div>
      <div class="slot">---</div>
      <div class="slot">---</div>
      <div class="slot">---</div>
    </div>

    <div class="ptt-housing">
      <button id="pttBtn" class="ptt-btn" disabled>
        <span id="pttLabel">HOLD TO SPEAK</span>
        <small id="pttSub">PUSH-TO-TALK</small>
      </button>
      <div id="micNote" class="mic-note">TAP OR HOLD TO REQUEST CHANNEL</div>
    </div>

    <div id="overlay" class="overlay">
      <div id="overlayCode" class="overlay-code">ERR // 00</div>
      <h2 id="overlayTitle">DISCONNECTED</h2>
      <p id="overlayDesc">RT1 server is offline or out of range.</p>
      <button class="retry-btn" onclick="location.reload()">RECONNECT</button>
    </div>
  </div>

<script>
  const SAMPLE_RATE = 8000;
  let ws = null;
  let myName = "";
  let isFull = false;
  let isTransmitting = false;
  let speakerName = "";

  // Web Audio API
  let audioCtx = null;
  let micStream = null;
  let processor = null;
  let micReady = false;
  let nextPlayTime = 0;

  const statusDot = document.getElementById("statusDot");
  const statusText = document.getElementById("statusText");
  const userCount = document.getElementById("userCount");
  const myNameEl = document.getElementById("myName");
  const channelBanner = document.getElementById("channelBanner");
  const channelMsg = document.getElementById("channelMsg");
  const channelMode = document.getElementById("channelMode");
  const rosterEl = document.getElementById("roster");
  const pttBtn = document.getElementById("pttBtn");
  const pttLabel = document.getElementById("pttLabel");
  const pttSub = document.getElementById("pttSub");
  const micNote = document.getElementById("micNote");
  const segs = document.querySelectorAll(".seg");

  const overlay = document.getElementById("overlay");
  const overlayCode = document.getElementById("overlayCode");
  const overlayTitle = document.getElementById("overlayTitle");
  const overlayDesc = document.getElementById("overlayDesc");

  function showOverlay(code, title, desc) {
    overlayCode.textContent = code;
    overlayTitle.textContent = title;
    overlayDesc.textContent = desc;
    overlay.classList.add("show");
  }

  function updateMeter(level) {
    const lit = Math.min(segs.length, Math.floor(level * segs.length));
    segs.forEach((s, idx) => s.classList.toggle("on", idx < lit));
  }

  function playBeep(freq, duration) {
    if (!audioCtx) return;
    try {
      const osc = audioCtx.createOscillator();
      const gain = audioCtx.createGain();
      osc.type = "triangle";
      osc.frequency.value = freq;
      gain.gain.value = 0.08;
      osc.connect(gain);
      gain.connect(audioCtx.destination);
      osc.start();
      osc.stop(audioCtx.currentTime + duration);
    } catch (e) {}
  }

  async function initAudio() {
    if (!audioCtx) {
      const AudioContextClass = window.AudioContext || window.webkitAudioContext;
      audioCtx = new AudioContextClass();
    }
    if (audioCtx.state === "suspended") {
      await audioCtx.resume();
    }
    if (micReady) return true;

    if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) {
      micNote.textContent = "MIC BLOCKED ON HTTP — FLOOR LOCK ACTIVE (ENABLE CHROME INSECURE-ORIGIN FLAG FOR AUDIO)";
      return false;
    }

    try {
      micStream = await navigator.mediaDevices.getUserMedia({ audio: true });
      const source = audioCtx.createMediaStreamSource(micStream);
      processor = audioCtx.createScriptProcessor(1024, 1, 1);

      const ratio = audioCtx.sampleRate / SAMPLE_RATE;

      processor.onaudioprocess = (e) => {
        if (!isTransmitting || !ws || ws.readyState !== WebSocket.OPEN) return;
        const input = e.inputBuffer.getChannelData(0);
        const outLen = Math.floor(input.length / ratio);
        const pcm = new Uint8Array(outLen);
        let sum = 0;

        for (let i = 0; i < outLen; i++) {
          const sample = Math.max(-1, Math.min(1, input[Math.floor(i * ratio)]));
          sum += Math.abs(sample);
          pcm[i] = Math.floor((sample * 127) + 128);
        }

        updateMeter((sum / outLen) * 4.5);
        ws.send(pcm.buffer);
      };

      source.connect(processor);
      processor.connect(audioCtx.destination);
      micReady = true;
      micNote.textContent = "AUDIO READY // 8KHZ PCM STREAM";
      return true;
    } catch (err) {
      micNote.textContent = "MIC PERMISSION DENIED — FLOOR CONTROL ONLY";
      return false;
    }
  }

  function playIncomingAudio(buffer) {
    if (!audioCtx) {
      const AudioContextClass = window.AudioContext || window.webkitAudioContext;
      audioCtx = new AudioContextClass();
    }
    if (audioCtx.state === "suspended") audioCtx.resume();

    const pcm = new Uint8Array(buffer);
    const audioBuffer = audioCtx.createBuffer(1, pcm.length, SAMPLE_RATE);
    const channel = audioBuffer.getChannelData(0);
    let sum = 0;

    for (let i = 0; i < pcm.length; i++) {
      const val = (pcm[i] - 128) / 128.0;
      channel[i] = val;
      sum += Math.abs(val);
    }

    updateMeter((sum / pcm.length) * 4.5);

    const src = audioCtx.createBufferSource();
    src.buffer = audioBuffer;
    src.connect(audioCtx.destination);

    const now = audioCtx.currentTime;
    if (nextPlayTime < now) nextPlayTime = now + 0.04;
    src.start(nextPlayTime);
    nextPlayTime += audioBuffer.duration;
  }

  function renderState(data) {
    userCount.textContent = `${data.users.length} / 5 ACTIVE`;
    speakerName = data.speaker || "";

    // Update 5-slot roster
    let html = "";
    for (let i = 0; i < 5; i++) {
      const name = data.users[i] || "";
      if (name) {
        const cls = ["slot", "active"];
        if (name === myName) cls.push("me");
        if (name === speakerName) cls.push("talking");
        html += `<div class="${cls.join(" ")}">${name}</div>`;
      } else {
        html += `<div class="slot">---</div>`;
      }
    }
    rosterEl.innerHTML = html;

    // Update floor control UI
    channelBanner.classList.remove("busy", "speaking");

    if (!speakerName) {
      isTransmitting = false;
      updateMeter(0);
      statusDot.className = "dot online";
      statusText.textContent = "ONLINE";
      channelMsg.textContent = "CHANNEL CLEAR";
      channelMode.textContent = "READY";
      pttBtn.disabled = false;
      pttBtn.classList.remove("pressed");
      pttLabel.textContent = "HOLD TO SPEAK";
      pttSub.textContent = "PUSH-TO-TALK";
    } else if (speakerName === myName) {
      isTransmitting = true;
      statusDot.className = "dot tx";
      statusText.textContent = "TX LIVE";
      channelBanner.classList.add("speaking");
      channelMsg.textContent = "YOU ARE TRANSMITTING";
      channelMode.textContent = "TX";
      pttBtn.disabled = false;
      pttBtn.classList.add("pressed");
      pttLabel.textContent = "TRANSMITTING...";
      pttSub.textContent = "RELEASE TO END";
    } else {
      isTransmitting = false;
      statusDot.className = "dot tx";
      statusText.textContent = "RX LIVE";
      channelBanner.classList.add("busy");
      channelMsg.textContent = `${speakerName} SPEAKING`;
      channelMode.textContent = "RX";
      pttBtn.disabled = true;
      pttBtn.classList.remove("pressed");
      pttLabel.textContent = "MIC MUTED";
      pttSub.textContent = `${speakerName} HAS FLOOR`;
    }
  }

  function connectWS() {
    ws = new WebSocket(`ws://${location.hostname}:81/`);
    ws.binaryType = "arraybuffer";

    ws.onopen = () => {
      statusDot.className = "dot online";
      statusText.textContent = "ONLINE";
    };

    ws.onmessage = (evt) => {
      if (evt.data instanceof ArrayBuffer) {
        playIncomingAudio(evt.data);
        return;
      }

      const data = JSON.parse(evt.data);
      if (data.type === "full") {
        isFull = true;
        showOverlay("ROOM // FULL", "ROOM IS FULL", "Maximum 5 units are connected to RT1. Please wait for a slot to open.");
        ws.close();
      } else if (data.type === "welcome") {
        myName = data.name;
        myNameEl.textContent = myName;
      } else if (data.type === "state") {
        renderState(data);
      }
    };

    ws.onclose = () => {
      isTransmitting = false;
      pttBtn.disabled = true;
      statusDot.className = "dot off";
      statusText.textContent = "OFFLINE";
      if (!isFull) {
        showOverlay("SERVER // OFF", "RT1 DISCONNECTED", "The ESP32 server was turned off or lost power.");
      }
    };
  }

  async function startTalk(e) {
    e.preventDefault();
    if (pttBtn.disabled || !ws || ws.readyState !== WebSocket.OPEN) return;
    await initAudio();
    playBeep(880, 0.06);
    ws.send("PTT_START");
  }

  function stopTalk(e) {
    e.preventDefault();
    if (!ws || ws.readyState !== WebSocket.OPEN) return;
    if (isTransmitting) {
      playBeep(520, 0.06);
      ws.send("PTT_STOP");
    }
    isTransmitting = false;
    updateMeter(0);
    pttBtn.classList.remove("pressed");
  }

  pttBtn.addEventListener("mousedown", startTalk);
  pttBtn.addEventListener("mouseup", stopTalk);
  pttBtn.addEventListener("mouseleave", stopTalk);
  pttBtn.addEventListener("touchstart", startTalk, { passive: false });
  pttBtn.addEventListener("touchend", stopTalk, { passive: false });
  pttBtn.addEventListener("touchcancel", stopTalk, { passive: false });

  connectWS();
</script>
</body>
</html>
)rawliteral";

// ===================== HELPER FUNCTIONS =====================
void shuffleFruits() {
  for (int i = MAX_USERS - 1; i > 0; i--) {
    int j = esp_random() % (i + 1);
    String tmp = fruitPool[i];
    fruitPool[i] = fruitPool[j];
    fruitPool[j] = tmp;
  }
}

void resetSlots() {
  for (int i = 0; i < MAX_USERS; i++) {
    slots[i].active = false;
    slots[i].clientId = 255;
    slots[i].name = "";
  }
  currentSpeaker = -1;
}

int findSlotByClient(uint8_t num) {
  for (int i = 0; i < MAX_USERS; i++) {
    if (slots[i].active && slots[i].clientId == num) return i;
  }
  return -1;
}

void broadcastState() {
  String speakerName = "";
  if (currentSpeaker != -1) {
    int spSlot = findSlotByClient((uint8_t)currentSpeaker);
    if (spSlot != -1) speakerName = slots[spSlot].name;
    else currentSpeaker = -1;
  }

  String json = "{\"type\":\"state\",\"speaker\":\"" + speakerName + "\",\"users\":[";
  bool first = true;
  for (int i = 0; i < MAX_USERS; i++) {
    if (slots[i].active) {
      if (!first) json += ",";
      json += "\"" + slots[i].name + "\"";
      first = false;
    }
  }
  json += "]}";

  for (int i = 0; i < MAX_USERS; i++) {
    if (slots[i].active) {
      webSocket.sendTXT(slots[i].clientId, json);
    }
  }
}

// ===================== HTTP & WEBSOCKET HANDLERS =====================
void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void webSocketEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED: {
      int freeIdx = -1;
      for (int i = 0; i < MAX_USERS; i++) {
        if (!slots[i].active) {
          freeIdx = i;
          break;
        }
      }

      if (freeIdx == -1) {
        // 6th+ user: inform them the room is full
        webSocket.sendTXT(num, "{\"type\":\"full\"}");
        Serial.printf("[RT1] Rejected client %u: Room full\n", num);
        return;
      }

      slots[freeIdx].active = true;
      slots[freeIdx].clientId = num;
      slots[freeIdx].name = fruitPool[freeIdx];

      String welcome = "{\"type\":\"welcome\",\"name\":\"" + slots[freeIdx].name + "\"}";
      webSocket.sendTXT(num, welcome);
      Serial.printf("[RT1] Client %u joined as %s\n", num, slots[freeIdx].name.c_str());
      broadcastState();
      break;
    }

    case WStype_DISCONNECTED: {
      int idx = findSlotByClient(num);
      if (idx != -1) {
        Serial.printf("[RT1] %s disconnected\n", slots[idx].name.c_str());
        slots[idx].active = false;
        slots[idx].clientId = 255;
        if (currentSpeaker == (int)num) {
          currentSpeaker = -1;
        }
        broadcastState();
      }
      break;
    }

    case WStype_TEXT: {
      int idx = findSlotByClient(num);
      if (idx == -1) return;  // Ignore rejected clients

      String msg = String((char*)payload);
      if (msg == "PTT_START" && currentSpeaker == -1) {
        currentSpeaker = num;
        Serial.printf("[RT1] %s started talking\n", slots[idx].name.c_str());
        broadcastState();
      } else if (msg == "PTT_STOP" && currentSpeaker == (int)num) {
        currentSpeaker = -1;
        Serial.printf("[RT1] %s stopped talking\n", slots[idx].name.c_str());
        broadcastState();
      }
      break;
    }

    case WStype_BIN: {
      // Relay audio only if sender currently holds the floor
      if (currentSpeaker != (int)num) return;
      for (int i = 0; i < MAX_USERS; i++) {
        if (slots[i].active && slots[i].clientId != num) {
          webSocket.sendBIN(slots[i].clientId, payload, length);
        }
      }
      break;
    }

    default:
      break;
  }
}

// ===================== SERVER POWER CONTROL =====================
void startServer() {
  resetSlots();
  shuffleFruits();  // Randomizes fruit order for this session

  WiFi.mode(WIFI_AP);
  // Allow 8 Wi-Fi associations so the 6th user can load the "Room is Full" page
  WiFi.softAP(AP_SSID, AP_PASS, 1, 0, 8);

  server.begin();
  webSocket.begin();

  serverActive = true;
  lastBlinkTime = millis();
  Serial.println("[RT1] Server ACTIVE");
  Serial.print("[RT1] AP SSID: "); Serial.println(AP_SSID);
  Serial.print("[RT1] IP: "); Serial.println(WiFi.softAPIP());
}

void stopServer() {
  webSocket.disconnect();
  webSocket.close();
  server.stop();

  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);

  resetSlots();
  serverActive = false;

  // Still/solid LED indicates standby/idle mode
  ledState = HIGH;
  digitalWrite(LED_PIN, HIGH);
  Serial.println("[RT1] Server STOPPED (Standby Mode)");
}

// ===================== SETUP & LOOP =====================
void setup() {
  Serial.begin(115200);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);

  // Register handlers once
  server.on("/", handleRoot);
  webSocket.onEvent(webSocketEvent);

  // Start in Standby / Idle mode (LED solid, Wi-Fi OFF)
  WiFi.mode(WIFI_OFF);
  serverActive = false;
  ledState = HIGH;
  digitalWrite(LED_PIN, HIGH);

  Serial.println("[RT1] Booted in STANDBY mode. Press button to start server.");
}

void loop() {
  // 1. Handle button press with debounce
  int reading = digitalRead(BUTTON_PIN);
  if (reading != lastButtonReading) {
    lastDebounceTime = millis();
  }

  if ((millis() - lastDebounceTime) > DEBOUNCE_DELAY) {
    if (reading != buttonState) {
      buttonState = reading;
      if (buttonState == LOW) {
        if (serverActive) {
          stopServer();
        } else {
          startServer();
        }
      }
    }
  }
  lastButtonReading = reading;

  // 2. Run server & slow LED blink when active
  if (serverActive) {
    server.handleClient();
    webSocket.loop();

    if (millis() - lastBlinkTime >= BLINK_INTERVAL) {
      lastBlinkTime = millis();
      ledState = !ledState;
      digitalWrite(LED_PIN, ledState);
    }
  }
}