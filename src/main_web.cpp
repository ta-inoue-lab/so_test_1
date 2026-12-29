#include "soccer_sim.hpp"
#include <emscripten/emscripten.h>
#include <algorithm>
#include <cmath>

namespace {

struct AppState {
    SoccerSim sim;
    float move_x = 0.0f;
    float move_z = 0.0f;
    bool shoot_pressed = false;
    bool pass_pressed = false;
    bool sprint_pressed = false;
    double last_ms = 0.0;
    double acc = 0.0;
};

AppState* g_app = nullptr;

extern "C" {
EMSCRIPTEN_KEEPALIVE
void js_set_move(float mx, float mz) {
    if (!g_app) return;
    g_app->move_x = std::clamp(mx, -1.0f, 1.0f);
    g_app->move_z = std::clamp(mz, -1.0f, 1.0f);
}

EMSCRIPTEN_KEEPALIVE
void js_set_action(int code, int pressed) {
    if (!g_app) return;
    bool p = (pressed != 0);
    if (code == 0) g_app->shoot_pressed = p;
    else if (code == 1) g_app->pass_pressed = p;
    else if (code == 2) g_app->sprint_pressed = p;
}

EMSCRIPTEN_KEEPALIVE
void js_restart_match() {
    if (!g_app) return;
    g_app->sim.reset_match();
    g_app->shoot_pressed = false;
    g_app->pass_pressed = false;
    g_app->acc = 0.0;
}
}

const char kJsPart1[] = R"JS(
(function() {
    if (window._vkSoccer3DLoaded) return;
    window._vkSoccer3DLoaded = true;

    for (const el of document.querySelectorAll('body > *')) {
        el.style.display = 'none';
    }

    const style = document.createElement('style');
    style.textContent = `
        * { box-sizing: border-box; user-select: none; -webkit-user-select: none; }
        html, body { margin: 0; padding: 0; width: 100%; height: 100%; overflow: hidden; background: #070b14; font-family: "Segoe UI", system-ui, -apple-system, sans-serif; color: #fff; }
        #glCanvas { display: block; width: 100vw; height: 100vh; touch-action: none; }
        #scoreHud {
            position: fixed; top: 16px; left: 18px; display: flex; align-items: stretch;
            background: rgba(10, 15, 26, 0.84); border: 1px solid rgba(255,255,255,0.16);
            border-radius: 10px; overflow: hidden; backdrop-filter: blur(8px);
            box-shadow: 0 8px 28px rgba(0,0,0,0.45); z-index: 10; font-variant-numeric: tabular-nums;
        }
        .teamBox { display: flex; align-items: center; gap: 8px; padding: 8px 14px; font-weight: 800; font-size: 15px; letter-spacing: 0.06em; }
        .teamBlu { border-left: 5px solid #2b7fff; }
        .teamRed { border-right: 5px solid #ff3b5c; }
        .scoreNum { font-size: 20px; font-weight: 900; min-width: 18px; text-align: center; }
        #clockBox {
            display: flex; flex-direction: column; align-items: center; justify-content: center;
            padding: 4px 12px; background: rgba(255,255,255,0.08); font-weight: 700; font-size: 14px; min-width: 66px;
        }
        #ggTag { font-size: 9px; color: #ffd166; letter-spacing: 0.1em; display: none; }
        #topRight { position: fixed; top: 16px; right: 18px; display: flex; gap: 8px; z-index: 10; }
        .hudBtn {
            background: rgba(10, 15, 26, 0.82); color: #e8eefc; border: 1px solid rgba(255,255,255,0.2);
            border-radius: 8px; padding: 8px 12px; font-size: 12px; font-weight: 700; cursor: pointer;
            backdrop-filter: blur(8px); letter-spacing: 0.05em;
        }
        .hudBtn:hover { background: rgba(35, 52, 84, 0.92); }
        #staminaWrap {
            position: fixed; left: 18px; bottom: 20px; width: 150px; z-index: 10;
            background: rgba(10,15,26,0.72); padding: 7px 10px; border-radius: 8px;
            border: 1px solid rgba(255,255,255,0.14); backdrop-filter: blur(6px);
        }
        #staminaLabel { font-size: 10px; letter-spacing: 0.08em; opacity: 0.8; margin-bottom: 4px; font-weight: 700; }
        #staminaBg { width: 100%; height: 7px; background: rgba(255,255,255,0.16); border-radius: 99px; overflow: hidden; }
        #staminaFill { height: 100%; width: 100%; background: linear-gradient(90deg, #27d79d, #ffd166); border-radius: 99px; }
        #helpBar {
            position: fixed; right: 18px; bottom: 20px; z-index: 10;
            background: rgba(10,15,26,0.72); padding: 8px 12px; border-radius: 8px;
            border: 1px solid rgba(255,255,255,0.14); font-size: 12px; color: #dbe6ff;
            backdrop-filter: blur(6px); display: flex; gap: 12px; align-items: center;
        }
        .kbadge {
            display: inline-block; padding: 2px 6px; margin-right: 4px; border-radius: 4px;
            background: rgba(255,255,255,0.16); font-weight: 800; font-size: 11px; color: #fff;
        }
        #banner {
            position: fixed; inset: 0; display: none; flex-direction: column; align-items: center;
            justify-content: center; pointer-events: none; z-index: 20;
            background: radial-gradient(circle, rgba(0,0,0,0.22), rgba(0,0,0,0.58));
        }
        #bannerTitle {
            font-size: clamp(46px, 9vw, 96px); font-weight: 900; letter-spacing: 0.06em;
            text-shadow: 0 8px 34px rgba(0,0,0,0.75);
            background: linear-gradient(180deg, #ffffff 0%, #ffe08a 100%);
            -webkit-background-clip: text; background-clip: text; color: transparent;
        }
        #bannerSub { font-size: 20px; font-weight: 700; margin-top: 6px; color: #f0f4ff; text-shadow: 0 2px 12px rgba(0,0,0,0.8); }
        #playAgainBtn {
            pointer-events: auto; margin-top: 22px; padding: 12px 28px; font-size: 16px; font-weight: 800;
            border: none; border-radius: 99px; background: linear-gradient(90deg, #2b7fff, #00c6ff);
            color: #fff; cursor: pointer; box-shadow: 0 8px 24px rgba(0,140,255,0.45); display: none;
        }
        #chargeWrap {
            position: fixed; left: 50%; bottom: 26px; transform: translateX(-50%); width: 180px;
            display: none; z-index: 12; text-align: center;
        }
        #chargeLbl { font-size: 11px; font-weight: 800; letter-spacing: 0.1em; text-shadow: 0 2px 6px #000; margin-bottom: 4px; }
        #chargeBg { height: 10px; border-radius: 99px; background: rgba(0,0,0,0.65); border: 1px solid rgba(255,255,255,0.45); overflow: hidden; }
        #chargeFill { height: 100%; width: 0%; background: linear-gradient(90deg, #43e97b, #ffd166, #ff3b5c); }
        #touchPad { display: none; position: fixed; inset: auto 0 12px 0; padding: 0 14px; justify-content: space-between; z-index: 15; pointer-events: none; }
        .touchCluster { display: flex; gap: 8px; pointer-events: auto; align-items: center; }
        .tBtn {
            width: 54px; height: 54px; border-radius: 50%; border: 1px solid rgba(255,255,255,0.35);
            background: rgba(15,24,42,0.7); color: #fff; font-weight: 800; font-size: 12px; touch-action: none;
        }
        .tBtnShoot { width: 66px; height: 66px; background: rgba(255,70,90,0.75); }
        #errBox { position: fixed; inset: 20px; background: #1a0b0f; border: 2px solid #ff4767; padding: 18px; color: #ffd4dc; white-space: pre-wrap; font-family: monospace; display: none; z-index: 99; overflow: auto; }
        @media (pointer: coarse) { #touchPad { display: flex; } #helpBar { display: none; } #staminaWrap { bottom: 96px; } }
    `;
    document.head.appendChild(style);

    const canvas = document.createElement('canvas');
    canvas.id = 'glCanvas';
    document.body.appendChild(canvas);

    document.body.insertAdjacentHTML('beforeend', `
        <div id="scoreHud">
            <div class="teamBox teamBlu"><span>BLU</span><span class="scoreNum" id="sBlu">0</span></div>
            <div id="clockBox"><span id="clockTxt">02:00</span><span id="ggTag">GOLDEN</span></div>
            <div class="teamBox teamRed"><span class="scoreNum" id="sRed">0</span><span>RED</span></div>
        </div>
        <div id="topRight">
            <button class="hudBtn" id="btnCam">CAM: DYN</button>
            <button class="hudBtn" id="btnSfx">SFX: ON</button>
            <button class="hudBtn" id="btnRst">RESET</button>
        </div>
        <div id="staminaWrap">
            <div id="staminaLabel">SPRINT</div>
            <div id="staminaBg"><div id="staminaFill"></div></div>
        </div>
        <div id="chargeWrap">
            <div id="chargeLbl">SHOT POWER</div>
            <div id="chargeBg"><div id="chargeFill"></div></div>
        </div>
        <div id="helpBar">
            <span><span class="kbadge">WASD</span>Move</span>
            <span><span class="kbadge">SPACE</span>Shoot / Tackle</span>
            <span><span class="kbadge">E</span>Pass / Switch</span>
            <span><span class="kbadge">SHIFT</span>Sprint</span>
            <span><span class="kbadge">C</span>Camera</span>
        </div>
        <div id="banner">
            <div id="bannerTitle">GOAL!</div>
            <div id="bannerSub"></div>
            <button id="playAgainBtn">PLAY AGAIN</button>
        </div>
        <div id="touchPad">
            <div class="touchCluster">
                <button class="tBtn" id="tL">&larr;</button>
                <div style="display:flex;flex-direction:column;gap:6px;">
                    <button class="tBtn" id="tU">&uarr;</button>
                    <button class="tBtn" id="tD">&darr;</button>
                </div>
                <button class="tBtn" id="tR">&rarr;</button>
            </div>
            <div class="touchCluster">
                <button class="tBtn" id="tPass">PASS</button>
                <button class="tBtn tBtnShoot" id="tShoot">SHOT</button>
            </div>
        </div>
        <div id="errBox"></div>
    `);

    const errBox = document.getElementById('errBox');
    window._showErr = (msg) => { errBox.style.display = 'block'; errBox.textContent = msg; };

    // Web Audio procedural sound engine
    let audioCtx = null;
    let sfxEnabled = true;
    const ensureAudio = () => {
        if (!audioCtx) {
            const AC = window.AudioContext || window.webkitAudioContext;
            if (AC) audioCtx = new AC();
        }
        if (audioCtx && audioCtx.state === 'suspended') audioCtx.resume();
    };
    const playTone = (freqStart, freqEnd, dur, type, vol) => {
        if (!sfxEnabled || !audioCtx) return;
        const t = audioCtx.currentTime;
        const o = audioCtx.createOscillator();
        const g = audioCtx.createGain();
        o.type = type;
        o.frequency.setValueAtTime(freqStart, t);
        o.frequency.exponentialRampToValueAtTime(Math.max(20, freqEnd), t + dur);
        g.gain.setValueAtTime(vol, t);
        g.gain.exponentialRampToValueAtTime(0.001, t + dur);
        o.connect(g); g.connect(audioCtx.destination);
        o.start(t); o.stop(t + dur);
    };
    const playNoise = (dur, filterFreq, vol) => {
        if (!sfxEnabled || !audioCtx) return;
        const t = audioCtx.currentTime;
        const len = Math.floor(audioCtx.sampleRate * dur);
        const buf = audioCtx.createBuffer(1, len, audioCtx.sampleRate);
        const d = buf.getChannelData(0);
        for (let i = 0; i < len; i++) d[i] = Math.random() * 2 - 1;
        const src = audioCtx.createBufferSource();
        src.buffer = buf;
        const flt = audioCtx.createBiquadFilter();
        flt.type = 'bandpass';
        flt.frequency.setValueAtTime(filterFreq, t);
        flt.Q.setValueAtTime(0.8, t);
        const g = audioCtx.createGain();
        g.gain.setValueAtTime(0.001, t);
        g.gain.linearRampToValueAtTime(vol, t + Math.min(0.08, dur * 0.2));
        g.gain.exponentialRampToValueAtTime(0.001, t + dur);
        src.connect(flt); flt.connect(g); g.connect(audioCtx.destination);
        src.start(t); src.stop(t + dur);
    };
    window._playSfx = (mask) => {
        if (!mask || !sfxEnabled || !audioCtx) return;
        if (mask & 1) { playTone(165, 52, 0.09, 'triangle', 0.28); playNoise(0.06, 900, 0.08); }
        if (mask & 2) { playTone(210, 48, 0.14, 'triangle', 0.42); playNoise(0.09, 1300, 0.16); }
        if (mask & 4) { playTone(980, 620, 0.28, 'square', 0.16); playTone(1490, 920, 0.22, 'sine', 0.18); }
        if (mask & 8) { playNoise(1.8, 650, 0.34); playNoise(1.5, 1400, 0.18); }
        if (mask & 16) { playTone(2950, 2900, 0.22, 'sine', 0.09); playTone(3120, 3080, 0.22, 'sine', 0.06); }
        if (mask & 32) { playNoise(0.18, 700, 0.18); }
        if (mask & 64) { playTone(140, 70, 0.12, 'sawtooth', 0.16); }
    };

    // Camera modes & Input state
    const camNames = ['CAM: DYN', 'CAM: TV', 'CAM: TPS'];
    window._camMode = 0;
    const btnCam = document.getElementById('btnCam');
    btnCam.onclick = () => {
        ensureAudio();
        window._camMode = (window._camMode + 1) % 3;
        btnCam.textContent = camNames[window._camMode];
    };
    const btnSfx = document.getElementById('btnSfx');
    btnSfx.onclick = () => {
        ensureAudio();
        sfxEnabled = !sfxEnabled;
        btnSfx.textContent = sfxEnabled ? 'SFX: ON' : 'SFX: OFF';
    };
    document.getElementById('btnRst').onclick = () => {
        ensureAudio();
        if (window.Module && Module._js_restart_match) Module._js_restart_match();
    };
    document.getElementById('playAgainBtn').onclick = () => {
        ensureAudio();
        if (window.Module && Module._js_restart_match) Module._js_restart_match();
    };

    const keys = { u: 0, d: 0, l: 0, r: 0, shoot: 0, pass: 0, sprint: 0 };
    window._keys = keys;
    const sendAction = (c, v) => {
        if (window.Module && Module._js_set_action) Module._js_set_action(c, v);
    };
    const onKey = (e, down) => {
        if (down) ensureAudio();
        const k = e.key;
        const v = down ? 1 : 0;
        if (k === 'ArrowUp' || k === 'w' || k === 'W') { e.preventDefault(); keys.u = v; }
        else if (k === 'ArrowDown' || k === 's' || k === 'S') { e.preventDefault(); keys.d = v; }
        else if (k === 'ArrowLeft' || k === 'a' || k === 'A') { e.preventDefault(); keys.l = v; }
        else if (k === 'ArrowRight' || k === 'd' || k === 'D') { e.preventDefault(); keys.r = v; }
        else if (k === ' ') { e.preventDefault(); keys.shoot = v; sendAction(0, v); }
        else if (k === 'e' || k === 'E' || k === 'k' || k === 'K') { e.preventDefault(); keys.pass = v; sendAction(1, v); }
        else if (k === 'Shift') { keys.sprint = v; sendAction(2, v); }
        else if (down && (k === 'c' || k === 'C')) { btnCam.click(); }
    };
    window.addEventListener('keydown', (e) => onKey(e, true));
    window.addEventListener('keyup', (e) => onKey(e, false));

    const bindTouch = (id, fn) => {
        const el = document.getElementById(id);
        if (!el) return;
        el.addEventListener('pointerdown', (e) => { e.preventDefault(); ensureAudio(); fn(1); });
        const up = (e) => { e.preventDefault(); fn(0); };
        el.addEventListener('pointerup', up);
        el.addEventListener('pointerleave', up);
        el.addEventListener('pointercancel', up);
    };
    bindTouch('tU', (v) => keys.u = v);
    bindTouch('tD', (v) => keys.d = v);
    bindTouch('tL', (v) => keys.l = v);
    bindTouch('tR', (v) => keys.r = v);
    bindTouch('tPass', (v) => sendAction(1, v));
    bindTouch('tShoot', (v) => sendAction(0, v));
})();
)JS";

const char kJsPart2[] = R"JS(
(function() {
    const canvas = document.getElementById('glCanvas');
    const gl = canvas.getContext('webgl2', { antialias: true, powerPreference: 'high-performance' });
    if (!gl) {
        window._showErr('WebGL2 is not supported on this browser or device.');
        return;
    }

    const compileShader = (type, src, label) => {
        const s = gl.createShader(type);
        gl.shaderSource(s, src);
        gl.compileShader(s);
        if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) {
            throw new Error(label + ':\n' + gl.getShaderInfoLog(s));
        }
        return s;
    };
    const makeProg = (vsSrc, fsSrc, label) => {
        const p = gl.createProgram();
        gl.attachShader(p, compileShader(gl.VERTEX_SHADER, vsSrc, label + ' VS'));
        gl.attachShader(p, compileShader(gl.FRAGMENT_SHADER, fsSrc, label + ' FS'));
        gl.linkProgram(p);
        if (!gl.getProgramParameter(p, gl.LINK_STATUS)) {
            throw new Error(label + ' link:\n' + gl.getProgramInfoLog(p));
        }
        return p;
    };

    // Math helpers (column-major)
    const m4Id = () => new Float32Array([1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1]);
    const m4Mul = (a, b) => {
        const o = new Float32Array(16);
        for (let c = 0; c < 4; c++) {
            for (let r = 0; r < 4; r++) {
                o[c*4+r] = a[r]*b[c*4] + a[4+r]*b[c*4+1] + a[8+r]*b[c*4+2] + a[12+r]*b[c*4+3];
            }
        }
        return o;
    };
    const m4TRS = (tx, ty, tz, rx, ry, rz, sx, sy, sz) => {
        const cy = Math.cos(ry), sy0 = Math.sin(ry);
        const cx = Math.cos(rx), sx0 = Math.sin(rx);
        const cz = Math.cos(rz), sz0 = Math.sin(rz);
        // R = Ry * Rx * Rz * S
        const r00 = cy*cz + sy0*sx0*sz0;
        const r10 = cx*sz0;
        const r20 = -sy0*cz + cy*sx0*sz0;
        const r01 = -cy*sz0 + sy0*sx0*cz;
        const r11 = cx*cz;
        const r21 = sy0*sz0 + cy*sx0*cz;
        const r02 = sy0*cx;
        const r12 = -sx0;
        const r22 = cy*cx;
        return new Float32Array([
            r00*sx, r10*sx, r20*sx, 0,
            r01*sy, r11*sy, r21*sy, 0,
            r02*sz, r12*sz, r22*sz, 0,
            tx, ty, tz, 1
        ]);
    };
    const m4Persp = (fov, aspect, n, f) => {
        const t = 1.0 / Math.tan(fov * 0.5);
        const nf = 1.0 / (n - f);
        return new Float32Array([
            t/aspect, 0, 0, 0,
            0, t, 0, 0,
            0, 0, (f+n)*nf, -1,
            0, 0, 2*f*n*nf, 0
        ]);
    };
    const v3Norm = (v) => {
        const l = Math.hypot(v[0], v[1], v[2]) || 1;
        return [v[0]/l, v[1]/l, v[2]/l];
    };
    const v3Cross = (a, b) => [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]];
    const v3Dot = (a, b) => a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
    const m4LookAt = (eye, tgt, up) => {
        const z = v3Norm([eye[0]-tgt[0], eye[1]-tgt[1], eye[2]-tgt[2]]);
        const x = v3Norm(v3Cross(up, z));
        const y = v3Cross(z, x);
        return new Float32Array([
            x[0], y[0], z[0], 0,
            x[1], y[1], z[1], 0,
            x[2], y[2], z[2], 0,
            -v3Dot(x, eye), -v3Dot(y, eye), -v3Dot(z, eye), 1
        ]);
    };

    // Shaders
    const skyVS = `#version 300 es
    out vec2 vNdc;
    void main() {
        vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
        vNdc = p;
        gl_Position = vec4(p, 0.9999, 1.0);
    }`;

    const skyFS = `#version 300 es
    precision highp float;
    in vec2 vNdc;
    uniform vec3 uCamFwd, uCamRight, uCamUp;
    uniform float uTanHalfFov, uAspect, uTime;
    out vec4 fragColor;

    float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
    float noise(vec2 p) {
        vec2 i = floor(p), f = fract(p);
        f = f*f*(3.0-2.0*f);
        return mix(mix(hash(i), hash(i+vec2(1,0)), f.x), mix(hash(i+vec2(0,1)), hash(i+vec2(1,1)), f.x), f.y);
    }

    void main() {
        vec3 dir = normalize(uCamFwd + uCamRight * (vNdc.x * uAspect * uTanHalfFov) + uCamUp * (vNdc.y * uTanHalfFov));
        float h = clamp(dir.y, -0.1, 1.0);
        vec3 horizon = vec3(0.95, 0.42, 0.22);
        vec3 midSky  = vec3(0.20, 0.26, 0.52);
        vec3 zenith  = vec3(0.05, 0.08, 0.19);
        vec3 col = mix(horizon, midSky, smoothstep(0.0, 0.26, h));
        col = mix(col, zenith, smoothstep(0.22, 0.85, h));

        vec3 sunDir = normalize(vec3(-0.55, 0.16, -0.82));
        float sunAmt = max(dot(dir, sunDir), 0.0);
        col += vec3(1.0, 0.58, 0.28) * pow(sunAmt, 10.0) * 0.65;
        col += vec3(1.0, 0.92, 0.72) * pow(sunAmt, 220.0) * 1.4;

        if (dir.y > 0.02) {
            vec2 cuv = dir.xz / (dir.y + 0.18) * 1.4 + vec2(uTime * 0.015, 0.0);
            float cl = noise(cuv) * 0.65 + noise(cuv * 2.4) * 0.35;
            float cloudMask = smoothstep(0.52, 0.82, cl) * smoothstep(0.02, 0.18, dir.y);
            vec3 cCol = mix(vec3(0.26, 0.28, 0.42), vec3(1.0, 0.62, 0.42), pow(sunAmt, 2.0) * 0.7 + 0.2);
            col = mix(col, cCol, cloudMask * 0.55);

            // Subtle night stars high up
            vec2 st = floor(dir.xz / max(0.2, dir.y) * 90.0);
            float sr = hash(st);
            if (sr > 0.9965) col += vec3(0.9, 0.94, 1.0) * smoothstep(0.25, 0.65, dir.y) * (0.6 + 0.4 * sin(uTime * 2.5 + sr * 100.0));
        }

        col = mix(vec3(0.06, 0.09, 0.14), col, smoothstep(-0.08, 0.02, dir.y));
        fragColor = vec4(pow(col, vec3(1.0 / 2.2)), 1.0);
    }`;

    const pitchVS = `#version 300 es
    layout(location=0) in vec3 aPos;
    uniform mat4 uVP;
    out vec3 vWPos;
    void main() {
        vWPos = aPos;
        gl_Position = uVP * vec4(aPos, 1.0);
    }`;

    const pitchFS = `#version 300 es
    precision highp float;
    in vec3 vWPos;
    uniform vec3 uCamPos, uLightDir, uFogColor;
    uniform vec3 uBallPos;
    uniform vec4 uShad[6]; // x, z, radius, stretch
    uniform vec3 uSelInfo; // x, z, charge
    uniform float uTime, uHalfW, uHalfL, uGoalHW;
    out vec4 fragColor;

    float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
    float vnoise(vec2 p) {
        vec2 i = floor(p), f = fract(p);
        f = f * f * (3.0 - 2.0 * f);
        return mix(mix(hash(i), hash(i+vec2(1,0)), f.x), mix(hash(i+vec2(0,1)), hash(i+vec2(1,1)), f.x), f.y);
    }
    vec3 aces(vec3 x) {
        return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
    }
    float lineSeg(float d, float w) { return 1.0 - smoothstep(w * 0.4, w, abs(d)); }

    void main() {
        vec2 p = vWPos.xz;
        float inField = step(abs(p.x), uHalfW + 0.06) * step(abs(p.y), uHalfL + 0.06);
        float inApron = step(abs(p.x), uHalfW + 3.2) * step(abs(p.y), uHalfL + 3.6);

        // Grass mowing stripes
        float stripe = mod(floor((p.y + uHalfL) / 3.0), 2.0);
        float crossStripe = mod(floor((p.x + uHalfW) / 6.0), 2.0);
        vec3 grassA = vec3(0.065, 0.31, 0.095);
        vec3 grassB = vec3(0.095, 0.39, 0.125);
        vec3 base = mix(grassA, grassB, stripe * 0.8 + crossStripe * 0.12);

        // Fine grass blade texture noise (faded by distance to avoid shimmer)
        float dist = length(uCamPos - vWPos);
        float texFade = 1.0 - smoothstep(14.0, 58.0, dist);
        float n = vnoise(p * 3.8) * 0.6 + vnoise(p * 11.5) * 0.4;
        base *= (0.90 + 0.22 * n * texFade + 0.11 * (1.0 - texFade));

        // Darker apron turf and concrete outer track
        vec3 apron = vec3(0.04, 0.19, 0.07) * (0.92 + 0.15 * n * texFade);
        vec3 concrete = vec3(0.11, 0.13, 0.17);
        vec3 col = mix(concrete, apron, inApron);
        col = mix(col, base, inField);

        // Crisp SDF pitch markings
        float lw = 0.13;
        float line = 0.0;
        if (abs(p.x) <= uHalfW + 0.15 && abs(p.y) <= uHalfL + 0.15) {
            line = max(line, lineSeg(abs(p.x) - uHalfW, lw));
            line = max(line, lineSeg(abs(p.y) - uHalfL, lw));
            line = max(line, lineSeg(p.y, lw));
            line = max(line, lineSeg(length(p) - 4.0, lw));
            line = max(line, 1.0 - smoothstep(0.16, 0.24, length(p)));

            // Penalty areas (both ends)
            float ay = abs(p.y);
            float paW = 6.6, paD = 5.4;
            if (abs(p.x) <= paW + 0.1 && ay >= uHalfL - paD - 0.1 && ay <= uHalfL + 0.1) {
                line = max(line, lineSeg(ay - (uHalfL - paD), lw));
                line = max(line, lineSeg(abs(p.x) - paW, lw) * step(uHalfL - paD - 0.05, ay));
            }
            // Goal boxes
            float gaW = 3.9, gaD = 2.1;
            if (abs(p.x) <= gaW + 0.1 && ay >= uHalfL - gaD - 0.1 && ay <= uHalfL + 0.1) {
                line = max(line, lineSeg(ay - (uHalfL - gaD), lw));
                line = max(line, lineSeg(abs(p.x) - gaW, lw) * step(uHalfL - gaD - 0.05, ay));
            }
            // Penalty spots & arcs
            vec2 pk = vec2(p.x, ay - (uHalfL - 3.8));
            line = max(line, 1.0 - smoothstep(0.13, 0.20, length(pk)));
            float arc = lineSeg(length(pk) - 3.0, lw) * step(ay, uHalfL - paD);
            line = max(line, arc);

            // Corner arcs
            vec2 cp = abs(p) - vec2(uHalfW, uHalfL);
            line = max(line, lineSeg(length(cp) - 0.9, lw) * step(abs(p.x), uHalfW) * step(ay, uHalfL));
        }
        col = mix(col, vec3(0.92, 0.94, 0.92), line * 0.95);

        // Controlled player ground ring & shot charge arc
        vec2 dpSel = p - uSelInfo.xy;
        float rSel = length(dpSel);
        float ring = 1.0 - smoothstep(0.06, 0.14, abs(rSel - (0.85 + sin(uTime * 6.0) * 0.05)));
        vec3 ringCol = mix(vec3(0.22, 0.78, 1.0), vec3(1.0, 0.85, 0.2), uSelInfo.z);
        col = mix(col, ringCol, ring * 0.88);
        if (uSelInfo.z > 0.02) {
            float ang = atan(dpSel.x, -dpSel.y);
            float normA = abs(ang) / 3.14159265;
            float arcBar = (1.0 - smoothstep(0.09, 0.16, abs(rSel - 1.25))) * step(normA, uSelInfo.z);
            vec3 cCol = mix(vec3(0.2, 0.95, 0.4), vec3(1.0, 0.25, 0.2), uSelInfo.z);
            col = mix(col, cCol, arcBar * 0.95);
        }

        // Stadium floodlight illumination
        float lightPool = 1.0;
        vec2 c1 = vec2(-uHalfW - 4.0, -uHalfL - 4.0);
        vec2 c2 = vec2( uHalfW + 4.0, -uHalfL - 4.0);
        vec2 c3 = vec2(-uHalfW - 4.0,  uHalfL + 4.0);
        vec2 c4 = vec2( uHalfW + 4.0,  uHalfL + 4.0);
        float flood = 0.28 +
            0.28 * exp(-length(p - c1 * 0.45) * 0.045) +
            0.28 * exp(-length(p - c2 * 0.45) * 0.045) +
            0.28 * exp(-length(p - c3 * 0.45) * 0.045) +
            0.28 * exp(-length(p - c4 * 0.45) * 0.045);
        lightPool = flood * 1.15;

        // Soft directional shadows for all 6 players
        float shadow = 1.0;
        vec2 shOff = normalize(uLightDir.xz) * -0.55;
        for (int i = 0; i < 6; i++) {
            vec2 sp = uShad[i].xy + shOff * uShad[i].w;
            vec2 dd = p - sp;
            float e = length(vec2(dd.x * 0.9, dd.y * 0.72));
            shadow *= mix(0.42, 1.0, smoothstep(uShad[i].z * 0.25, uShad[i].z * 1.45, e));
        }
        // Goalpost soft shadows
        vec2 gPosts[4];
        gPosts[0] = vec2(-uGoalHW, -uHalfL);
        gPosts[1] = vec2( uGoalHW, -uHalfL);
        gPosts[2] = vec2(-uGoalHW,  uHalfL);
        gPosts[3] = vec2( uGoalHW,  uHalfL);
        for (int i = 0; i < 4; i++) {
            vec2 dp = p - (gPosts[i] + shOff * 0.65);
            shadow *= mix(0.72, 1.0, smoothstep(0.08, 0.7, length(dp)));
        }
        // Ball soft shadow + aerial landing marker ring
        float bh = max(0.0, uBallPos.y - 0.24);
        vec2 bp = p - (uBallPos.xz + shOff * (bh * 0.65));
        float br = 0.34 + bh * 0.14;
        float bStr = mix(0.32, 0.78, clamp(bh * 0.28, 0.0, 1.0));
        shadow *= mix(bStr, 1.0, smoothstep(br * 0.2, br * 1.5, length(bp)));

        // Aerial landing target ring
        if (bh > 0.6) {
            float lRing = 1.0 - smoothstep(0.04, 0.10, abs(length(p - uBallPos.xz) - 0.65));
            col = mix(col, vec3(1.0, 0.92, 0.35), lRing * clamp((bh - 0.6) * 0.5, 0.0, 0.85));
        }

        vec3 lit = col * lightPool * shadow;
        // Subtle specular sheen across grass
        vec3 V = normalize(uCamPos - vWPos);
        vec3 H = normalize(uLightDir + V);
        lit += vec3(0.18, 0.22, 0.15) * pow(max(dot(vec3(0,1,0), H), 0.0), 32.0) * inField * shadow * 0.55;

        float fog = 1.0 - exp(-pow(max(0.0, dist - 28.0) * 0.0155, 2.0));
        lit = mix(lit, uFogColor, clamp(fog, 0.0, 0.88));
        lit = aces(lit);
        fragColor = vec4(pow(lit, vec3(1.0 / 2.2)), 1.0);
    }`;

    const meshVS = `#version 300 es
    layout(location=0) in vec3 aPos;
    layout(location=1) in vec3 aNorm;
    uniform mat4 uVP, uModel;
    uniform int uMode;
    uniform float uTime, uRipple;
    uniform vec3 uHitPos;
    out vec3 vWPos, vWNorm, vLPos;
    void main() {
        vec3 pos = aPos;
        vec4 wp = uModel * vec4(pos, 1.0);
        if (uMode == 2 && uRipple > 0.01) {
            float d = length(wp.xyz - uHitPos);
            float w = exp(-d * 0.55) * uRipple * sin(uTime * 34.0 - d * 4.0) * 0.28;
            wp.z += sign(wp.z) * w;
            wp.x += w * 0.35;
        }
        vWPos = wp.xyz;
        vWNorm = mat3(uModel) * aNorm;
        vLPos = aPos;
        gl_Position = uVP * wp;
    }`;

    const meshFS = `#version 300 es
    precision highp float;
    precision highp int;
    in vec3 vWPos, vWNorm, vLPos;
    uniform vec3 uColor, uColor2, uEmissive, uLightDir, uCamPos, uFogColor;
    uniform float uAlpha, uTime, uSpec;
    uniform int uMode;
    out vec4 fragColor;

    vec3 aces(vec3 x) {
        return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
    }

    void main() {
        vec3 N = normalize(vWNorm);
        vec3 V = normalize(uCamPos - vWPos);
        vec3 L = normalize(uLightDir);
        vec3 base = uColor;
        vec3 emit = uEmissive;
        float alpha = uAlpha;

        if (uMode == 1) {
            // Animated stadium LED ad boards
            float u = (vWPos.x + vWPos.z) * 0.22 - uTime * 1.4;
            float seg = mod(floor(u), 3.0);
            vec3 cA = vec3(0.06, 0.42, 1.0);
            vec3 cB = vec3(1.0, 0.16, 0.36);
            vec3 cC = vec3(1.0, 0.78, 0.12);
            vec3 bc = (seg < 0.5) ? cA : ((seg < 1.5) ? cB : cC);
            float scan = 0.8 + 0.2 * sin(vWPos.y * 42.0);
            float bar = smoothstep(0.08, 0.15, fract(u));
            base = bc * scan * (0.65 + 0.35 * bar);
            emit = base * 1.05;
        } else if (uMode == 2) {
            // Crisp diamond goal net
            float gx = abs(fract((vWPos.x + vWPos.y) * 2.7) - 0.5);
            float gy = abs(fract((vWPos.x - vWPos.y + vWPos.z) * 2.7) - 0.5);
            float cord = max(1.0 - smoothstep(0.05, 0.11, gx), 1.0 - smoothstep(0.05, 0.11, gy));
            if (cord < 0.15) discard;
            base = vec3(0.92, 0.94, 0.96);
            alpha = cord * 0.78;
        } else if (uMode == 4) {
            // Jersey vertical stripes
            float st = step(0.5, fract((vLPos.x + 0.5) * 3.0));
            base = mix(uColor, uColor2, st * 0.85);
        } else if (uMode == 5) {
            // Spectator block variation
            float id = fract(sin(dot(floor(vWPos.xz * 0.95), vec2(12.9898, 78.233))) * 43758.5453);
            base = mix(uColor, uColor2, id);
            if (id > 0.78) base = vec3(0.95, 0.88, 0.74);
            else if (id < 0.16) base = vec3(0.18, 0.22, 0.3);
        }

        // Hemisphere ambient + diffuse + rim + specular
        float hemi = N.y * 0.5 + 0.5;
        vec3 amb = mix(vec3(0.10, 0.19, 0.11), vec3(0.26, 0.34, 0.56), hemi);
        float ndl = max(dot(N, L), 0.0);
        float ndl2 = max(dot(N, normalize(vec3(0.55, 0.5, 0.65))), 0.0);
        vec3 diff = vec3(1.0, 0.90, 0.78) * ndl * 0.95 + vec3(0.55, 0.72, 1.0) * ndl2 * 0.42;

        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), 36.0) * uSpec;
        float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0) * 0.42;

        vec3 lit = base * (amb + diff) + vec3(1.0, 0.95, 0.85) * spec + vec3(0.55, 0.72, 1.0) * rim * base + emit;

        float dist = length(uCamPos - vWPos);
        float fog = 1.0 - exp(-pow(max(0.0, dist - 28.0) * 0.0155, 2.0));
        lit = mix(lit, uFogColor, clamp(fog, 0.0, 0.88));
        lit = aces(lit);
        fragColor = vec4(pow(lit, vec3(1.0 / 2.2)), alpha);
    }`;

    const ballVS = `#version 300 es
    layout(location=0) in vec3 aPos;
    layout(location=1) in vec3 aNorm;
    uniform mat4 uVP, uModel;
    out vec3 vWPos, vWNorm, vLNorm;
    void main() {
        vec4 wp = uModel * vec4(aPos, 1.0);
        vWPos = wp.xyz;
        vWNorm = normalize(mat3(uModel) * aNorm);
        vLNorm = normalize(aNorm);
        gl_Position = uVP * wp;
    }`;

    const ballFS = `#version 300 es
    precision highp float;
    in vec3 vWPos, vWNorm, vLNorm;
    uniform vec3 uLightDir, uCamPos, uFogColor;
    out vec4 fragColor;

    vec3 aces(vec3 x) {
        return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
    }

    void main() {
        vec3 p = normalize(vLNorm);
        // Exact truncated icosahedron dual normals
        const float A = 0.5257311;
        const float B = 0.8506508;
        const float C = 0.5773503;
        const float D = 0.3568221;
        const float E = 0.9341724;

        float dp = -1.0;
        dp = max(dp, abs(dot(p, vec3(0.0,  A,  B))));
        dp = max(dp, abs(dot(p, vec3(0.0, -A,  B))));
        dp = max(dp, abs(dot(p, vec3( B, 0.0,  A))));
        dp = max(dp, abs(dot(p, vec3(-B, 0.0,  A))));
        dp = max(dp, abs(dot(p, vec3( A,  B, 0.0))));
        dp = max(dp, abs(dot(p, vec3(-A,  B, 0.0))));

        // Find top 2 hexagon face dots
        float h1 = -1.0, h2 = -1.0;
        vec3 H[10];
        H[0]=vec3( C, C, C); H[1]=vec3(-C, C, C); H[2]=vec3( C,-C, C); H[3]=vec3( C, C,-C);
        H[4]=vec3( D,0.0, E); H[5]=vec3(-D,0.0, E);
        H[6]=vec3(0.0, E, D); H[7]=vec3(0.0, E,-D);
        H[8]=vec3( E, D,0.0); H[9]=vec3( E,-D,0.0);
        for (int i = 0; i < 10; i++) {
            float d = abs(dot(p, H[i]));
            if (d > h1) { h2 = h1; h1 = d; }
            else if (d > h2) { h2 = d; }
        }

        float pent = dp - h1;
        float blackMask = smoothstep(0.015, 0.025, pent);
        float pSeam = 1.0 - smoothstep(0.003, 0.012, abs(pent - 0.020));
        float hSeam = (1.0 - smoothstep(0.004, 0.016, h1 - h2)) * (1.0 - blackMask);

        vec3 base = mix(vec3(0.95, 0.96, 0.97), vec3(0.08, 0.09, 0.11), blackMask);
        base = mix(base, vec3(0.24, 0.25, 0.28), max(pSeam * 0.85, hSeam * 0.65));

        vec3 N = normalize(vWNorm);
        vec3 V = normalize(uCamPos - vWPos);
        vec3 L = normalize(uLightDir);
        float ndl = max(dot(N, L), 0.0);
        vec3 amb = mix(vec3(0.18, 0.26, 0.18), vec3(0.38, 0.44, 0.62), N.y * 0.5 + 0.5);
        vec3 Hvec = normalize(L + V);
        float spec = pow(max(dot(N, Hvec), 0.0), 48.0) * (blackMask > 0.5 ? 0.55 : 0.72);
        vec3 lit = base * (amb + vec3(1.0, 0.94, 0.84) * ndl * 1.15) + vec3(1.0) * spec;
        float rim = pow(1.0 - max(dot(N, V), 0.0), 2.5) * 0.3;
        lit += vec3(0.7, 0.82, 1.0) * rim;
        lit = aces(lit);
        fragColor = vec4(pow(lit, vec3(1.0 / 2.2)), 1.0);
    }`;

    // Geometry builders (pos3 + norm3 = 6 floats per vert)
    const uploadMesh = (data) => {
        const vao = gl.createVertexArray();
        gl.bindVertexArray(vao);
        const vbo = gl.createBuffer();
        gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
        gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(data), gl.STATIC_DRAW);
        gl.enableVertexAttribArray(0);
        gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 24, 0);
        gl.enableVertexAttribArray(1);
        gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 24, 12);
        gl.bindVertexArray(null);
        return { vao, count: data.length / 6 };
    };

    const makeBox = () => {
        const v = [];
        const face = (n, a, b, c, d) => {
            v.push(...a,...n, ...b,...n, ...c,...n, ...a,...n, ...c,...n, ...d,...n);
        };
        const s = 0.5;
        face([ 0, 0, 1], [-s,-s, s],[ s,-s, s],[ s, s, s],[-s, s, s]);
        face([ 0, 0,-1], [ s,-s,-s],[-s,-s,-s],[-s, s,-s],[ s, s,-s]);
        face([ 1, 0, 0], [ s,-s, s],[ s,-s,-s],[ s, s,-s],[ s, s, s]);
        face([-1, 0, 0], [-s,-s,-s],[-s,-s, s],[-s, s, s],[-s, s,-s]);
        face([ 0, 1, 0], [-s, s, s],[ s, s, s],[ s, s,-s],[-s, s,-s]);
        face([ 0,-1, 0], [-s,-s,-s],[ s,-s,-s],[ s,-s, s],[-s,-s, s]);
        return uploadMesh(v);
    };

    const makeSphere = (lat, lon) => {
        const v = [];
        const pt = (i, j) => {
            const th = (i / lat) * Math.PI;
            const ph = (j / lon) * Math.PI * 2;
            const x = Math.sin(th) * Math.cos(ph);
            const y = Math.cos(th);
            const z = Math.sin(th) * Math.sin(ph);
            return [x, y, z];
        };
        for (let i = 0; i < lat; i++) {
            for (let j = 0; j < lon; j++) {
                const a = pt(i, j), b = pt(i+1, j), c = pt(i+1, j+1), d = pt(i, j+1);
                v.push(...a,...a, ...b,...b, ...c,...c, ...a,...a, ...c,...c, ...d,...d);
            }
        }
        return uploadMesh(v);
    };

    const makeCyl = (seg) => {
        const v = [];
        for (let i = 0; i < seg; i++) {
            const a0 = (i / seg) * Math.PI * 2, a1 = ((i+1) / seg) * Math.PI * 2;
            const x0 = Math.cos(a0)*0.5, z0 = Math.sin(a0)*0.5;
            const x1 = Math.cos(a1)*0.5, z1 = Math.sin(a1)*0.5;
            const n0 = [Math.cos(a0), 0, Math.sin(a0)];
            const n1 = [Math.cos(a1), 0, Math.sin(a1)];
            v.push(x0,-0.5,z0,...n0, x1,-0.5,z1,...n1, x1,0.5,z1,...n1);
            v.push(x0,-0.5,z0,...n0, x1,0.5,z1,...n1, x0,0.5,z0,...n0);
            v.push(0,0.5,0, 0,1,0, x0,0.5,z0, 0,1,0, x1,0.5,z1, 0,1,0);
            v.push(0,-0.5,0, 0,-1,0, x1,-0.5,z1, 0,-1,0, x0,-0.5,z0, 0,-1,0);
        }
        return uploadMesh(v);
    };

    const makePitchQuad = () => {
        const vao = gl.createVertexArray();
        gl.bindVertexArray(vao);
        const W = 45, L = 52;
        const vbo = gl.createBuffer();
        gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
        gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([
            -W,0,-L,  W,0,-L,  W,0, L,
            -W,0,-L,  W,0, L, -W,0, L
        ]), gl.STATIC_DRAW);
        gl.enableVertexAttribArray(0);
        gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0);
        gl.bindVertexArray(null);
        return { vao, count: 6 };
    };

    try {
        const skyProg = makeProg(skyVS, skyFS, 'Sky');
        const pitchProg = makeProg(pitchVS, pitchFS, 'Pitch');
        const meshProg = makeProg(meshVS, meshFS, 'Mesh');
        const ballProg = makeProg(ballVS, ballFS, 'Ball');

        const skyVao = gl.createVertexArray();
        const pitchMesh = makePitchQuad();
        const boxMesh = makeBox();
        const sphereMesh = makeSphere(20, 28);
        const cylMesh = makeCyl(14);

        window._gfx = {
            gl, skyProg, pitchProg, meshProg, ballProg,
            skyVao, pitchMesh, boxMesh, sphereMesh, cylMesh,
            m4Id, m4Mul, m4TRS, m4Persp, m4LookAt, v3Norm, v3Cross,
            u: (p, n) => gl.getUniformLocation(p, n),
            // Uniform caches
            skyU: {
                fwd: gl.getUniformLocation(skyProg, 'uCamFwd'),
                right: gl.getUniformLocation(skyProg, 'uCamRight'),
                up: gl.getUniformLocation(skyProg, 'uCamUp'),
                thf: gl.getUniformLocation(skyProg, 'uTanHalfFov'),
                asp: gl.getUniformLocation(skyProg, 'uAspect'),
                time: gl.getUniformLocation(skyProg, 'uTime')
            },
            pitchU: {
                vp: gl.getUniformLocation(pitchProg, 'uVP'),
                cam: gl.getUniformLocation(pitchProg, 'uCamPos'),
                ld: gl.getUniformLocation(pitchProg, 'uLightDir'),
                fog: gl.getUniformLocation(pitchProg, 'uFogColor'),
                ball: gl.getUniformLocation(pitchProg, 'uBallPos'),
                shad: gl.getUniformLocation(pitchProg, 'uShad'),
                sel: gl.getUniformLocation(pitchProg, 'uSelInfo'),
                time: gl.getUniformLocation(pitchProg, 'uTime'),
                hw: gl.getUniformLocation(pitchProg, 'uHalfW'),
                hl: gl.getUniformLocation(pitchProg, 'uHalfL'),
                ghw: gl.getUniformLocation(pitchProg, 'uGoalHW')
            },
            meshU: {
                vp: gl.getUniformLocation(meshProg, 'uVP'),
                mod: gl.getUniformLocation(meshProg, 'uModel'),
                col: gl.getUniformLocation(meshProg, 'uColor'),
                col2: gl.getUniformLocation(meshProg, 'uColor2'),
                emi: gl.getUniformLocation(meshProg, 'uEmissive'),
                ld: gl.getUniformLocation(meshProg, 'uLightDir'),
                cam: gl.getUniformLocation(meshProg, 'uCamPos'),
                fog: gl.getUniformLocation(meshProg, 'uFogColor'),
                alp: gl.getUniformLocation(meshProg, 'uAlpha'),
                time: gl.getUniformLocation(meshProg, 'uTime'),
                spec: gl.getUniformLocation(meshProg, 'uSpec'),
                mode: gl.getUniformLocation(meshProg, 'uMode'),
                rip: gl.getUniformLocation(meshProg, 'uRipple'),
                hit: gl.getUniformLocation(meshProg, 'uHitPos')
            },
            ballU: {
                vp: gl.getUniformLocation(ballProg, 'uVP'),
                mod: gl.getUniformLocation(ballProg, 'uModel'),
                ld: gl.getUniformLocation(ballProg, 'uLightDir'),
                cam: gl.getUniformLocation(ballProg, 'uCamPos'),
                fog: gl.getUniformLocation(ballProg, 'uFogColor')
            }
        };
    } catch (e) {
        window._showErr('Shader init error:\n' + e.message);
    }
})();
)JS";

const char kJsPart3[] = R"JS(
(function() {
    const gfx = window._gfx;
    if (!gfx) return;
    const { gl, meshU, pitchU, skyU, ballU, m4Mul, m4TRS, m4Persp, m4LookAt, v3Norm, v3Cross } = gfx;
    const canvas = document.getElementById('glCanvas');

    // Pre-generate crowd spots on stadium stands
    const crowd = [];
    const addCrowdRow = (isSide, sign, tier, count) => {
        for (let i = 0; i < count; i++) {
            const frac = (i + 0.5) / count - 0.5;
            const jx = Math.sin(i * 12.7 + tier * 3.1) * 0.25;
            const h = 1.45 + tier * 1.15;
            const off = 15.8 + tier * 1.55;
            const x = isSide ? sign * off : frac * 26.0 + jx;
            const z = isSide ? frac * 37.5 + jx : sign * (22.0 + tier * 1.55);
            const ph = (i * 1.73 + tier * 2.31) % 6.28;
            crowd.push([x, h, z, ph]);
        }
    };
    for (let t = 0; t < 4; t++) {
        addCrowdRow(true, -1, t, 28);
        addCrowdRow(true,  1, t, 28);
        addCrowdRow(false, -1, t, 20);
        addCrowdRow(false,  1, t, 20);
    }

    const particles = [];
    let lastKickFx = 0;
    let lastGoalFx = 0;
    const spawnBurst = (x, y, z, count, isGoal) => {
        for (let i = 0; i < count; i++) {
            const ang = Math.random() * Math.PI * 2;
            const spd = isGoal ? (3.5 + Math.random() * 10.0) : (1.5 + Math.random() * 4.2);
            const vy = isGoal ? (4.0 + Math.random() * 9.0) : (1.2 + Math.random() * 3.5);
            const col = isGoal
                ? [[0.2,0.75,1],[1,0.28,0.42],[1,0.86,0.2],[1,1,1]][i % 4]
                : [0.35, 0.72, 0.22];
            particles.push({
                x, y, z, vx: Math.cos(ang)*spd, vy, vz: Math.sin(ang)*spd,
                life: isGoal ? (1.2 + Math.random() * 1.2) : (0.35 + Math.random() * 0.25),
                maxLife: isGoal ? 2.4 : 0.6,
                sz: isGoal ? (0.14 + Math.random() * 0.14) : 0.08,
                col
            });
        }
    };

    const st = {
        ballPos: [0, 0.24, 0],
        ballRot: [1,0,0, 0,1,0, 0,0,1],
        halfW: 12, halfL: 18, goalHW: 3.2, goalH: 2.6, goalD: 2.1,
        scoreB: 0, scoreR: 0, time: 120, phase: 0, ctrl: 2, lastScorer: 0,
        charge: 0, stamina: 1, gg: 0, ripT: 0, ripB: 0, hitPos: [0, 1, -18],
        shake: 0, simTime: 0, kickCnt: 0, kickPos: [0,0,0], goalCnt: 0,
        players: []
    };

    let camEye = [0, 9.5, 22.0];
    let camTgt = [0, 1.0, 0];
    let curFwd = [0, 0, -1];
    let curRight = [1, 0, 0];
    let prevWall = performance.now();

    const sBlu = document.getElementById('sBlu');
    const sRed = document.getElementById('sRed');
    const clockTxt = document.getElementById('clockTxt');
    const ggTag = document.getElementById('ggTag');
    const stamFill = document.getElementById('staminaFill');
    const chWrap = document.getElementById('chargeWrap');
    const chFill = document.getElementById('chargeFill');
    const banner = document.getElementById('banner');
    const bTitle = document.getElementById('bannerTitle');
    const bSub = document.getElementById('bannerSub');
    const playBtn = document.getElementById('playAgainBtn');

    window.simBegin = (
        bx, by, bz, r0, r1, r2, r3, r4, r5, r6, r7, r8,
        sb, sr, mt, ph, ctrl, lsc, chg, stam, gg, rT, rB, hx, hy, hz, shk, simT, kc, kx, ky, kz, gc, sfx
    ) => {
        st.ballPos = [bx, by, bz];
        st.ballRot = [r0,r1,r2, r3,r4,r5, r6,r7,r8];
        st.scoreB = sb; st.scoreR = sr; st.time = mt; st.phase = ph; st.ctrl = ctrl; st.lastScorer = lsc;
        st.charge = chg; st.stamina = stam; st.gg = gg; st.ripT = rT; st.ripB = rB;
        st.hitPos = [hx, hy, hz]; st.shake = shk; st.simTime = simT;
        st.kickCnt = kc; st.kickPos = [kx, ky, kz]; st.goalCnt = gc;
        st.players.length = 0;
        if (sfx) window._playSfx(sfx);
    };

    window.simPlayer = (x, z, yaw, rph, kick, tkl, dive, ddir, stun, team, role) => {
        st.players.push({ x, z, yaw, rph, kick, tkl, dive, ddir, stun, team, role });
    };

    const drawPart = (mesh, mod, col, col2, emi, mode, alpha, spec) => {
        gl.uniformMatrix4fv(meshU.mod, false, mod);
        gl.uniform3fv(meshU.col, col);
        gl.uniform3fv(meshU.col2, col2 || col);
        gl.uniform3fv(meshU.emi, emi || [0,0,0]);
        gl.uniform1i(meshU.mode, mode || 0);
        gl.uniform1f(meshU.alp, alpha === undefined ? 1.0 : alpha);
        gl.uniform1f(meshU.spec, spec === undefined ? 0.28 : spec);
        gl.bindVertexArray(mesh.vao);
        gl.drawArrays(gl.TRIANGLES, 0, mesh.count);
    };

    const drawPlayerModel = (p) => {
        const isBlu = p.team === 0;
        const isGk = p.role === 0;
        const jersey = isGk ? (isBlu ? [0.18, 0.88, 0.36] : [1.0, 0.56, 0.08]) : (isBlu ? [0.09, 0.40, 0.96] : [0.88, 0.14, 0.24]);
        const jersey2 = isGk ? [0.06, 0.25, 0.12] : (isBlu ? [0.92, 0.95, 1.0] : [0.46, 0.04, 0.08]);
        const shorts = isBlu ? [0.94, 0.95, 0.98] : [0.12, 0.12, 0.15];
        const socks = isBlu ? [0.12, 0.42, 0.96] : [0.86, 0.14, 0.24];
        const skin = [0.88, 0.68, 0.52];
        const hair = (p.team * 2 + p.role) % 2 === 0 ? [0.14, 0.10, 0.08] : [0.42, 0.28, 0.12];
        const boot = isBlu ? [1.0, 0.42, 0.12] : [0.98, 0.86, 0.14];
        const glove = isGk ? [0.96, 0.98, 1.0] : skin;

        const swing = Math.sin(p.rph);
        const legL = p.tkl > 0.1 ? -1.15 : (p.kick > 0.05 ? 0.45 * p.kick : swing * 0.65);
        const legR = p.tkl > 0.1 ?  0.35 : (p.kick > 0.05 ? -1.25 * Math.sin(p.kick * Math.PI) : -swing * 0.65);
        const armL = -legL * 0.72;
        const armR = -legR * 0.72;
        const lean = p.tkl > 0.1 ? 1.15 * p.tkl : 0.14;
        const diveZ = p.dive > 0.05 ? -p.ddir * 1.18 * Math.sin(p.dive * Math.PI) : 0;
        const baseY = p.tkl > 0.1 ? 0.25 : (p.dive > 0.05 ? 0.48 : Math.abs(Math.sin(p.rph)) * 0.07);

        const root = m4TRS(p.x, baseY, p.z, lean, p.yaw, diveZ, 1, 1, 1);
        const child = (tx, ty, tz, rx, ry, rz, sx, sy, sz) => m4Mul(root, m4TRS(tx, ty, tz, rx, ry, rz, sx, sy, sz));

        // Torso & shorts
        drawPart(gfx.boxMesh, child(0, 1.18, 0, 0, 0, 0, 0.56, 0.64, 0.30), jersey, jersey2, null, 4, 1, 0.18);
        drawPart(gfx.boxMesh, child(0, 0.78, 0, 0, 0, 0, 0.52, 0.26, 0.28), shorts, shorts, null, 0, 1, 0.12);

        // Head & Hair
        drawPart(gfx.sphereMesh, child(0, 1.72, 0, 0, 0, 0, 0.20, 0.22, 0.20), skin, skin, null, 0, 1, 0.22);
        drawPart(gfx.sphereMesh, child(0, 1.80, 0.03, 0, 0, 0, 0.205, 0.14, 0.205), hair, hair, null, 0, 1, 0.12);

        // Arms (shoulders -> hands)
        const armPos = (sx, ang) => {
            const pivot = m4Mul(root, m4TRS(sx * 0.36, 1.44, 0, ang, 0, 0, 1, 1, 1));
            drawPart(gfx.boxMesh, m4Mul(pivot, m4TRS(0, -0.24, 0, 0, 0, 0, 0.17, 0.48, 0.17)), jersey, jersey2, null, 0, 1, 0.15);
            drawPart(gfx.sphereMesh, m4Mul(pivot, m4TRS(0, -0.52, 0, 0, 0, 0, isGk ? 0.11 : 0.08, isGk ? 0.11 : 0.08, isGk ? 0.11 : 0.08)), glove, glove, null, 0, 1, 0.18);
        };
        armPos(-1, armL);
        armPos( 1, armR);

        // Legs + boots
        const legPos = (sx, ang) => {
            const pivot = m4Mul(root, m4TRS(sx * 0.16, 0.72, 0, ang, 0, 0, 1, 1, 1));
            drawPart(gfx.boxMesh, m4Mul(pivot, m4TRS(0, -0.20, 0, 0, 0, 0, 0.20, 0.38, 0.20)), skin, skin, null, 0, 1, 0.15);
            drawPart(gfx.boxMesh, m4Mul(pivot, m4TRS(0, -0.50, 0, 0, 0, 0, 0.18, 0.30, 0.18)), socks, socks, null, 0, 1, 0.15);
            drawPart(gfx.boxMesh, m4Mul(pivot, m4TRS(0, -0.66, -0.08, 0, 0, 0, 0.19, 0.11, 0.34)), boot, boot, null, 0, 1, 0.55);
        };
        legPos(-1, legL);
        legPos( 1, legR);
    };

    const drawGoal = (sign) => {
        const z = sign * st.halfL;
        const hw = st.goalHW, h = st.goalH, d = st.goalD;
        const white = [0.95, 0.96, 0.98];
        const postR = 0.15;
        // Front posts & crossbar
        drawPart(gfx.cylMesh, m4TRS(-hw, h*0.5, z, 0, 0, 0, postR, h, postR), white, white, null, 0, 1, 0.65);
        drawPart(gfx.cylMesh, m4TRS( hw, h*0.5, z, 0, 0, 0, postR, h, postR), white, white, null, 0, 1, 0.65);
        drawPart(gfx.cylMesh, m4TRS(0, h, z, 0, 0, Math.PI*0.5, postR, hw*2 + postR, postR), white, white, null, 0, 1, 0.65);
        // Back frame
        const bz = z + sign * d;
        drawPart(gfx.cylMesh, m4TRS(-hw, h*0.5, bz, 0, 0, 0, 0.11, h, 0.11), white, white, null, 0, 1, 0.4);
        drawPart(gfx.cylMesh, m4TRS( hw, h*0.5, bz, 0, 0, 0, 0.11, h, 0.11), white, white, null, 0, 1, 0.4);
        drawPart(gfx.cylMesh, m4TRS(0, h, bz, 0, 0, Math.PI*0.5, 0.11, hw*2, 0.11), white, white, null, 0, 1, 0.4);
        drawPart(gfx.cylMesh, m4TRS(-hw, h, z + sign*d*0.5, Math.PI*0.5, 0, 0, 0.11, d, 0.11), white, white, null, 0, 1, 0.4);
        drawPart(gfx.cylMesh, m4TRS( hw, h, z + sign*d*0.5, Math.PI*0.5, 0, 0, 0.11, d, 0.11), white, white, null, 0, 1, 0.4);
    };

    const drawGoalNets = () => {
        gl.enable(gl.BLEND);
        gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
        gl.depthMask(false);
        const drawNet = (sign, rip) => {
            gl.uniform1f(meshU.rip, rip);
            gl.uniform3fv(meshU.hit, st.hitPos);
            const z = sign * st.halfL;
            const hw = st.goalHW, h = st.goalH, d = st.goalD;
            const bz = z + sign * d;
            drawPart(gfx.boxMesh, m4TRS(0, h*0.5, bz, 0, 0, 0, hw*2, h, 0.04), [1,1,1], [1,1,1], null, 2, 0.78, 0.1);
            drawPart(gfx.boxMesh, m4TRS(-hw, h*0.5, z + sign*d*0.5, 0, 0, 0, 0.04, h, d), [1,1,1], [1,1,1], null, 2, 0.78, 0.1);
            drawPart(gfx.boxMesh, m4TRS( hw, h*0.5, z + sign*d*0.5, 0, 0, 0, 0.04, h, d), [1,1,1], [1,1,1], null, 2, 0.78, 0.1);
            drawPart(gfx.boxMesh, m4TRS(0, h, z + sign*d*0.5, 0, 0, 0, hw*2, 0.04, d), [1,1,1], [1,1,1], null, 2, 0.78, 0.1);
        };
        drawNet(-1, st.ripT);
        drawNet( 1, st.ripB);
        gl.uniform1f(meshU.rip, 0.0);
        gl.depthMask(true);
        gl.disable(gl.BLEND);
    };

    const drawStadium = (t) => {
        // Animated LED ad boards around pitch
        drawPart(gfx.boxMesh, m4TRS(0, 0.55, -20.8, 0, 0, 0, 29.0, 1.1, 0.4), [1,1,1], [1,1,1], null, 1, 1, 0.1);
        drawPart(gfx.boxMesh, m4TRS(0, 0.55,  20.8, 0, 0, 0, 29.0, 1.1, 0.4), [1,1,1], [1,1,1], null, 1, 1, 0.1);
        drawPart(gfx.boxMesh, m4TRS(-14.6, 0.55, 0, 0, 0, 0, 0.4, 1.1, 41.6), [1,1,1], [1,1,1], null, 1, 1, 0.1);
        drawPart(gfx.boxMesh, m4TRS( 14.6, 0.55, 0, 0, 0, 0, 0.4, 1.1, 41.6), [1,1,1], [1,1,1], null, 1, 1, 0.1);

        // Two-tier dark concrete stands
        const conc = [0.16, 0.19, 0.25];
        const concDark = [0.10, 0.12, 0.17];
        for (let tier = 0; tier < 4; tier++) {
            const h = 1.0 + tier * 1.15;
            const sx = 15.8 + tier * 1.55;
            const sz = 22.0 + tier * 1.55;
            drawPart(gfx.boxMesh, m4TRS(-sx, h*0.5, 0, 0, 0, 0, 1.6, h, 42.0 + tier*2.2), tier%2?conc:concDark, conc, null, 0, 1, 0.1);
            drawPart(gfx.boxMesh, m4TRS( sx, h*0.5, 0, 0, 0, 0, 1.6, h, 42.0 + tier*2.2), tier%2?conc:concDark, conc, null, 0, 1, 0.1);
            drawPart(gfx.boxMesh, m4TRS(0, h*0.5, -sz, 0, 0, 0, 32.0 + tier*2.2, h, 1.6), tier%2?conc:concDark, conc, null, 0, 1, 0.1);
            drawPart(gfx.boxMesh, m4TRS(0, h*0.5,  sz, 0, 0, 0, 32.0 + tier*2.2, h, 1.6), tier%2?conc:concDark, conc, null, 0, 1, 0.1);
        }

        // Stadium upper canopy roof trusses on left/right/far ends
        const roofCol = [0.22, 0.26, 0.34];
        drawPart(gfx.boxMesh, m4TRS(-19.5, 9.2, 0, 0, 0, 0.12, 7.6, 0.45, 50.0), roofCol, roofCol, null, 0, 1, 0.25);
        drawPart(gfx.boxMesh, m4TRS( 19.5, 9.2, 0, 0, 0,-0.12, 7.6, 0.45, 50.0), roofCol, roofCol, null, 0, 1, 0.25);
        drawPart(gfx.boxMesh, m4TRS(0, 9.2, -25.8, -0.12, 0, 0, 42.0, 0.45, 7.6), roofCol, roofCol, null, 0, 1, 0.25);

        // 4 massive floodlight towers
        const corners = [[-19.5, -24.5], [19.5, -24.5], [-19.5, 24.5], [19.5, 24.5]];
        for (const [cx, cz] of corners) {
            drawPart(gfx.cylMesh, m4TRS(cx, 10.5, cz, 0, 0, 0, 0.72, 21.0, 0.72), [0.35,0.38,0.44], [0.3,0.3,0.3], null, 0, 1, 0.45);
            const yaw = Math.atan2(-cx, -cz);
            const head = m4TRS(cx, 20.5, cz, 0.35, yaw, 0, 4.4, 2.2, 0.7);
            drawPart(gfx.boxMesh, head, [0.22,0.25,0.30], [0.2,0.2,0.2], null, 0, 1, 0.3);
            const glow = m4TRS(cx, 20.5, cz, 0.35, yaw, 0, 4.0, 1.8, 0.76);
            drawPart(gfx.boxMesh, glow, [1,0.96,0.88], [1,1,1], [2.4, 2.15, 1.75], 0, 1, 0.0);
        }

        // Animated crowd spectators (jump on goal!)
        const cheer = st.phase === 1 ? 0.55 : 0.06;
        for (let i = 0; i < crowd.length; i++) {
            const [x, h, z, ph] = crowd[i];
            const bob = Math.abs(Math.sin(t * (st.phase === 1 ? 9.5 : 2.2) + ph)) * cheer;
            drawPart(gfx.boxMesh, m4TRS(x, h + bob, z, 0, 0, 0, 0.72, 0.85, 0.72), [0.16, 0.42, 0.92], [0.90, 0.18, 0.28], null, 5, 1, 0.05);
        }

        // Corner flags
        const fl = [[-12, -18], [12, -18], [-12, 18], [12, 18]];
        for (let i = 0; i < 4; i++) {
            const [fx, fz] = fl[i];
            drawPart(gfx.cylMesh, m4TRS(fx, 0.65, fz, 0, 0, 0, 0.06, 1.3, 0.06), [0.98, 0.85, 0.18], [1,1,1], null, 0, 1, 0.4);
            const wave = Math.sin(t * 7.0 + i) * 0.22;
            drawPart(gfx.boxMesh, m4TRS(fx + 0.25, 1.18, fz, 0, wave, 0, 0.48, 0.30, 0.04), [1.0, 0.24, 0.24], [1,0.3,0.3], null, 0, 1, 0.1);
        }
    };

    window.simRender = () => {
        const now = performance.now();
        const wallDt = Math.min(0.05, Math.max(0.001, (now - prevWall) / 1000));
        prevWall = now;

        // Resize canvas smoothly with DPR
        const dpr = Math.min(window.devicePixelRatio || 1, 2);
        const w = Math.max(1, Math.floor(window.innerWidth * dpr));
        const h = Math.max(1, Math.floor(window.innerHeight * dpr));
        if (canvas.width !== w || canvas.height !== h) {
            canvas.width = w; canvas.height = h;
        }
        gl.viewport(0, 0, w, h);

        // Compute camera target/eye based on camMode
        const me = st.players[st.ctrl] || { x: 0, z: 4, yaw: 0 };
        const bx = st.ballPos[0], by = st.ballPos[1], bz = st.ballPos[2];
        let desiredEye, desiredTgt, fov = 50 * Math.PI / 180;

        if (st.phase === 1) {
            const gz = st.lastScorer === 0 ? -18.0 : 18.0;
            const side = st.lastScorer === 0 ? 1 : -1;
            desiredEye = [bx * 0.6 + Math.sin(now * 0.001) * 5.2, 4.2, gz + side * 8.5];
            desiredTgt = [bx * 0.8, 1.1, gz - side * 0.5];
            fov = 44 * Math.PI / 180;
        } else if (window._camMode === 1) {
            // TV Broadcast side view
            desiredEye = [23.5, 11.2, bz * 0.58];
            desiredTgt = [0.0, 0.6, bz * 0.72];
            fov = 42 * Math.PI / 180;
        } else if (window._camMode === 2) {
            // Low action TPS behind controlled player
            desiredEye = [me.x * 0.78 + bx * 0.22, 4.6, me.z + 8.6];
            desiredTgt = [bx * 0.65 + me.x * 0.35, 1.0, Math.min(me.z - 5.0, bz - 1.5)];
            fov = 56 * Math.PI / 180;
        } else {
            // Dynamic stadium view (default)
            desiredEye = [bx * 0.52 + me.x * 0.25, 10.6, Math.max(me.z, bz) * 0.55 + 14.8];
            desiredTgt = [bx * 0.68 + me.x * 0.22, 0.8, bz * 0.68 + me.z * 0.16 - 2.2];
            fov = 48 * Math.PI / 180;
        }

        const kCam = 1.0 - Math.exp(-5.5 * wallDt);
        for (let i = 0; i < 3; i++) {
            camEye[i] += (desiredEye[i] - camEye[i]) * kCam;
            camTgt[i] += (desiredTgt[i] - camTgt[i]) * kCam;
        }

        const shx = (Math.random() - 0.5) * st.shake * 0.55;
        const shy = (Math.random() - 0.5) * st.shake * 0.42;
        const eyeSh = [camEye[0] + shx, camEye[1] + shy, camEye[2]];

        // Update camera-relative controls sent to C++
        curFwd = v3Norm([camTgt[0] - camEye[0], 0, camTgt[2] - camEye[2]]);
        curRight = v3Norm([-curFwd[2], 0, curFwd[0]]);
        const keys = window._keys;
        let ix = keys.r - keys.l;
        let iy = keys.u - keys.d;
        const il = Math.hypot(ix, iy);
        if (il > 1) { ix /= il; iy /= il; }
        const wx = curRight[0] * ix + curFwd[0] * iy;
        const wz = curRight[2] * ix + curFwd[2] * iy;
        if (window.Module && Module._js_set_move) Module._js_set_move(wx, wz);

        // Spawn particles
        if (st.kickCnt !== lastKickFx) {
            lastKickFx = st.kickCnt;
            spawnBurst(st.kickPos[0], st.kickPos[1], st.kickPos[2], 12, false);
        }
        if (st.goalCnt !== lastGoalFx) {
            lastGoalFx = st.goalCnt;
            const gz = st.lastScorer === 0 ? -17.5 : 17.5;
            spawnBurst(0, 2.2, gz, 90, true);
        }

        const aspect = w / h;
        const proj = m4Persp(fov, aspect, 0.25, 160.0);
        const view = m4LookAt(eyeSh, camTgt, [0, 1, 0]);
        const vp = m4Mul(proj, view);
        const camFwd3 = v3Norm([camTgt[0]-eyeSh[0], camTgt[1]-eyeSh[1], camTgt[2]-eyeSh[2]]);
        const camRight3 = v3Norm(v3Cross(camFwd3, [0, 1, 0]));
        const camUp3 = v3Cross(camRight3, camFwd3);
        const lightDir = v3Norm([-0.55, 0.62, -0.56]);
        const fogCol = [0.30, 0.24, 0.34];

        gl.disable(gl.CULL_FACE);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

        // 1. Sky atmosphere
        gl.disable(gl.DEPTH_TEST);
        gl.useProgram(gfx.skyProg);
        gl.uniform3fv(skyU.fwd, camFwd3);
        gl.uniform3fv(skyU.right, camRight3);
        gl.uniform3fv(skyU.up, camUp3);
        gl.uniform1f(skyU.thf, Math.tan(fov * 0.5));
        gl.uniform1f(skyU.asp, aspect);
        gl.uniform1f(skyU.time, now * 0.001);
        gl.bindVertexArray(gfx.skyVao);
        gl.drawArrays(gl.TRIANGLES, 0, 3);

        // 2. Pitch + crisp markings + soft shadows
        gl.enable(gl.DEPTH_TEST);
        gl.useProgram(gfx.pitchProg);
        gl.uniformMatrix4fv(pitchU.vp, false, vp);
        gl.uniform3fv(pitchU.cam, eyeSh);
        gl.uniform3fv(pitchU.ld, lightDir);
        gl.uniform3fv(pitchU.fog, fogCol);
        gl.uniform3fv(pitchU.ball, st.ballPos);
        gl.uniform3fv(pitchU.sel, [me.x, me.z, st.charge]);
        gl.uniform1f(pitchU.time, now * 0.001);
        gl.uniform1f(pitchU.hw, st.halfW);
        gl.uniform1f(pitchU.hl, st.halfL);
        gl.uniform1f(pitchU.ghw, st.goalHW);
        const shArr = new Float32Array(24);
        for (let i = 0; i < 6; i++) {
            const p = st.players[i] || { x: 0, z: 0, tkl: 0, dive: 0 };
            shArr[i*4+0] = p.x;
            shArr[i*4+1] = p.z;
            shArr[i*4+2] = (p.tkl > 0.1 || p.dive > 0.1) ? 1.05 : 0.72;
            shArr[i*4+3] = (p.tkl > 0.1 || p.dive > 0.1) ? 0.35 : 0.9;
        }
        gl.uniform4fv(pitchU.shad, shArr);
        gl.bindVertexArray(gfx.pitchMesh.vao);
        gl.drawArrays(gl.TRIANGLES, 0, gfx.pitchMesh.count);

        // 3. Stadium, goals, players, particles
        gl.useProgram(gfx.meshProg);
        gl.uniformMatrix4fv(meshU.vp, false, vp);
        gl.uniform3fv(meshU.ld, lightDir);
        gl.uniform3fv(meshU.cam, eyeSh);
        gl.uniform3fv(meshU.fog, fogCol);
        gl.uniform1f(meshU.time, now * 0.001);
        gl.uniform1f(meshU.rip, 0.0);

        drawStadium(now * 0.001);
        drawGoal(-1);
        drawGoal( 1);
        for (const p of st.players) drawPlayerModel(p);

        // Particles update & draw
        for (let i = particles.length - 1; i >= 0; i--) {
            const pt = particles[i];
            pt.life -= wallDt;
            if (pt.life <= 0) { particles.splice(i, 1); continue; }
            pt.vy -= 9.5 * wallDt;
            pt.x += pt.vx * wallDt; pt.y += pt.vy * wallDt; pt.z += pt.vz * wallDt;
            if (pt.y < 0.05) { pt.y = 0.05; pt.vy *= -0.3; pt.vx *= 0.6; pt.vz *= 0.6; }
            const s = pt.sz * Math.max(0.2, pt.life / pt.maxLife);
            drawPart(gfx.boxMesh, m4TRS(pt.x, pt.y, pt.z, pt.life*8, pt.life*5, 0, s, s*0.6, s), pt.col, pt.col, pt.col, 0, 1, 0.1);
        }

        // 4. Soccer ball with rotating truncated-icosahedron shader
        gl.useProgram(gfx.ballProg);
        gl.uniformMatrix4fv(ballU.vp, false, vp);
        gl.uniform3fv(ballU.ld, lightDir);
        gl.uniform3fv(ballU.cam, eyeSh);
        gl.uniform3fv(ballU.fog, fogCol);
        const r = st.ballRot;
        const br = 0.28;
        const bMod = new Float32Array([
            r[0]*br, r[1]*br, r[2]*br, 0,
            r[3]*br, r[4]*br, r[5]*br, 0,
            r[6]*br, r[7]*br, r[8]*br, 0,
            bx, by, bz, 1
        ]);
        gl.uniformMatrix4fv(ballU.mod, false, bMod);
        gl.bindVertexArray(gfx.sphereMesh.vao);
        gl.drawArrays(gl.TRIANGLES, 0, gfx.sphereMesh.count);

        // 5. Semi-transparent dynamic goal nets
        gl.useProgram(gfx.meshProg);
        drawGoalNets();

        // HUD DOM updates
        sBlu.textContent = String(st.scoreB);
        sRed.textContent = String(st.scoreR);
        const sec = Math.max(0, Math.ceil(st.time));
        clockTxt.textContent = `${String(Math.floor(sec/60)).padStart(2,'0')}:${String(sec%60).padStart(2,'0')}`;
        ggTag.style.display = st.gg ? 'block' : 'none';
        stamFill.style.width = `${Math.round(st.stamina * 100)}%`;

        if (st.charge > 0.02) {
            chWrap.style.display = 'block';
            chFill.style.width = `${Math.round(st.charge * 100)}%`;
        } else {
            chWrap.style.display = 'none';
        }

        if (st.phase === 1) {
            banner.style.display = 'flex';
            bTitle.textContent = 'GOAL!';
            bSub.textContent = st.lastScorer === 0 ? 'BLUE TEAM SCORES' : 'RED TEAM SCORES';
            playBtn.style.display = 'none';
        } else if (st.phase === 2) {
            banner.style.display = 'flex';
            bTitle.textContent = st.scoreB > st.scoreR ? 'YOU WIN!' : (st.scoreB < st.scoreR ? 'DEFEAT' : 'FULL TIME');
            bSub.textContent = `FINAL  BLU ${st.scoreB} - ${st.scoreR} RED`;
            playBtn.style.display = 'inline-block';
        } else {
            banner.style.display = 'none';
        }
    };
})();
)JS";

void main_loop(void* arg) {
    auto* app = static_cast<AppState*>(arg);
    double now_ms = emscripten_get_now();
    if (app->last_ms == 0.0) app->last_ms = now_ms;
    double dt = std::min(0.05, (now_ms - app->last_ms) / 1000.0);
    app->last_ms = now_ms;

    app->acc += dt;
    const double fixed_dt = 1.0 / 120.0;
    while (app->acc >= fixed_dt) {
        app->sim.step(static_cast<float>(fixed_dt), app->move_x, app->move_z,
                      app->shoot_pressed, app->pass_pressed, app->sprint_pressed);
        app->acc -= fixed_dt;
    }

    const auto& s = app->sim;
    int sfx = app->sim.consume_sfx();
    EM_ASM({
        if (window.simBegin) {
            window.simBegin(
                $0, $1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11,
                $12, $13, $14, $15, $16, $17, $18, $19, $20, $21, $22,
                $23, $24, $25, $26, $27, $28, $29, $30, $31, $32, $33
            );
        }
    },
        s.ball_pos.x, s.ball_pos.y, s.ball_pos.z,
        s.ball_rot[0], s.ball_rot[1], s.ball_rot[2],
        s.ball_rot[3], s.ball_rot[4], s.ball_rot[5],
        s.ball_rot[6], s.ball_rot[7], s.ball_rot[8],
        s.score_blu, s.score_red, s.match_time, s.phase, s.controlled_idx, s.last_scorer,
        s.shoot_charge, s.players[s.controlled_idx].stamina, s.golden_goal ? 1 : 0,
        s.net_ripple_top, s.net_ripple_bot, s.net_hit_pos.x, s.net_hit_pos.y, s.net_hit_pos.z,
        s.cam_shake, s.sim_time, s.fx_kick_count, s.fx_kick_pos.x, s.fx_kick_pos.y, s.fx_kick_pos.z,
        s.fx_goal_count, sfx
    );

    for (int i = 0; i < 6; ++i) {
        const auto& p = s.players[i];
        EM_ASM({
            if (window.simPlayer) {
                window.simPlayer($0, $1, $2, $3, $4, $5, $6, $7, $8, $9, $10);
            }
        },
            p.pos.x, p.pos.z, p.yaw, p.run_phase, p.kick_anim, p.tackle_anim,
            p.dive_anim, p.dive_dir, p.stun_timer, p.team, p.role
        );
    }

    EM_ASM({
        if (window.simRender) window.simRender();
    });
}

} // namespace

int main() {
    static AppState app;
    g_app = &app;
    emscripten_run_script(kJsPart1);
    emscripten_run_script(kJsPart2);
    emscripten_run_script(kJsPart3);
    emscripten_set_main_loop_arg(main_loop, &app, 0, true);
    return 0;
}
