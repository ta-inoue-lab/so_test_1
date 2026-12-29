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

    const icon = document.createElement('link');
    icon.rel = 'icon';
    icon.href = 'data:image/svg+xml,<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><circle cx="8" cy="8" r="7" fill="%23fff" stroke="%23000" stroke-width="1.5"/></svg>';
    document.head.appendChild(icon);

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
    const doRestart = () => {
        ensureAudio();
        if (typeof Module !== 'undefined' && Module._js_restart_match) Module._js_restart_match();
    };
    document.getElementById('btnRst').onclick = doRestart;
    document.getElementById('playAgainBtn').onclick = doRestart;

    const keys = { u: 0, d: 0, l: 0, r: 0, shoot: 0, pass: 0, sprint: 0 };
    window._keys = keys;
    const sendAction = (c, v) => {
        if (typeof Module !== 'undefined' && Module._js_set_action) Module._js_set_action(c, v);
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

    gl.clearColor(0.05, 0.08, 0.14, 1.0);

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
        float sunAmt = max(dot(dir, sunDir), 0.0001);
        col += vec3(1.0, 0.58, 0.28) * pow(sunAmt, 10.0) * 0.65;
        col += vec3(1.0, 0.92, 0.72) * pow(sunAmt, 220.0) * 1.4;

        if (dir.y > 0.02) {
            vec2 cuv = dir.xz / (dir.y + 0.18) * 1.4 + vec2(uTime * 0.015, 0.0);
            float cl = noise(cuv) * 0.65 + noise(cuv * 2.4) * 0.35;
            float cloudMask = smoothstep(0.52, 0.82, cl) * smoothstep(0.02, 0.18, dir.y);
            vec3 cCol = mix(vec3(0.26, 0.28, 0.42), vec3(1.0, 0.62, 0.42), pow(sunAmt, 2.0) * 0.7 + 0.2);
            col = mix(col, cCol, cloudMask * 0.55);

            vec2 st = floor(dir.xz / max(0.2, dir.y) * 90.0);
            float sr = hash(st);
            if (sr > 0.9965) col += vec3(0.9, 0.94, 1.0) * smoothstep(0.25, 0.65, dir.y) * (0.6 + 0.4 * sin(uTime * 2.5 + sr * 100.0));
        }

        col = mix(vec3(0.06, 0.09, 0.14), col, smoothstep(-0.08, 0.02, dir.y));
        fragColor = vec4(pow(max(col, vec3(0.0)), vec3(1.0 / 2.2)), 1.0);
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
    uniform vec4 uShad[6];
    uniform vec3 uSelInfo;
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

        float stripe = mod(floor((p.y + uHalfL) / 3.0), 2.0);
        float crossStripe = mod(floor((p.x + uHalfW) / 6.0), 2.0);
        vec3 grassA = vec3(0.065, 0.31, 0.095);
        vec3 grassB = vec3(0.095, 0.39, 0.125);
        vec3 base = mix(grassA, grassB, stripe * 0.8 + crossStripe * 0.12);

        float dist = length(uCamPos - vWPos);
        float texFade = 1.0 - smoothstep(14.0, 58.0, dist);
        float n = vnoise(p * 3.8) * 0.6 + vnoise(p * 11.5) * 0.4;
        base *= (0.90 + 0.22 * n * texFade + 0.11 * (1.0 - texFade));

        vec3 apron = vec3(0.04, 0.19, 0.07) * (0.92 + 0.15 * n * texFade);
        vec3 concrete = vec3(0.11, 0.13, 0.17);
        vec3 col = mix(concrete, apron, inApron);
        col = mix(col, base, inField);

        float lw = 0.13;
        float line = 0.0;
        if (abs(p.x) <= uHalfW + 0.15 && abs(p.y) <= uHalfL + 0.15) {
            line = max(line, lineSeg(abs(p.x) - uHalfW, lw));
            line = max(line, lineSeg(abs(p.y) - uHalfL, lw));
            line = max(line, lineSeg(p.y, lw));
            line = max(line, lineSeg(length(p) - 4.0, lw));
            line = max(line, 1.0 - smoothstep(0.16, 0.24, length(p)));

            float ay = abs(p.y);
            float paW = 6.6, paD = 5.4;
            if (abs(p.x) <= paW + 0.1 && ay >= uHalfL - paD - 0.1 && ay <= uHalfL + 0.1) {
                line = max(line, lineSeg(ay - (uHalfL - paD), lw));
                line = max(line, lineSeg(abs(p.x) - paW, lw) * step(uHalfL - paD - 0.05, ay));
            }
            float gaW = 3.9, gaD = 2.1;
            if (abs(p.x) <= gaW + 0.1 && ay >= uHalfL - gaD - 0.1 && ay <= uHalfL + 0.1) {
                line = max(line, lineSeg(ay - (uHalfL - gaD), lw));
                line = max(line, lineSeg(abs(p.x) - gaW, lw) * step(uHalfL - gaD - 0.05, ay));
            }
            vec2 pk = vec2(p.x, ay - (uHalfL - 3.8));
            line = max(line, 1.0 - smoothstep(0.13, 0.20, length(pk)));
            float arc = lineSeg(length(pk) - 3.0, lw) * step(ay, uHalfL - paD);
            line = max(line, arc);

            vec2 cp = abs(p) - vec2(uHalfW, uHalfL);
            line = max(line, lineSeg(length(cp) - 0.9, lw) * step(abs(p.x), uHalfW) * step(ay, uHalfL));
        }
        col = mix(col, vec3(0.92, 0.94, 0.92), line * 0.95);

        vec2 dpSel = p - uSelInfo.xy;
        float rSel = length(dpSel);
        float ring = 1.0 - smoothstep(0.06, 0.14, abs(rSel - (0.85 + sin(uTime * 6.0) * 0.05)));
        vec3 ringCol = mix(vec3(0.22, 0.78, 1.0), vec3(1.0, 0.85, 0.2), uSelInfo.z);
        col = mix(col, ringCol, ring * 0.88);
        if (uSelInfo.z > 0.02 && rSel > 0.01) {
            float ang = atan(dpSel.x, -dpSel.y);
            float normA = abs(ang) / 3.14159265;
            float arcBar = (1.0 - smoothstep(0.09, 0.16, abs(rSel - 1.25))) * step(normA, uSelInfo.z);
            vec3 cCol = mix(vec3(0.2, 0.95, 0.4), vec3(1.0, 0.25, 0.2), uSelInfo.z);
            col = mix(col, cCol, arcBar * 0.95);
        }

        vec2 c1 = vec2(-uHalfW - 4.0, -uHalfL - 4.0);
        vec2 c2 = vec2( uHalfW + 4.0, -uHalfL - 4.0);
        vec2 c3 = vec2(-uHalfW - 4.0,  uHalfL + 4.0);
        vec2 c4 = vec2( uHalfW + 4.0,  uHalfL + 4.0);
        float flood = 0.28 +
            0.28 * exp(-length(p - c1 * 0.45) * 0.045) +
            0.28 * exp(-length(p - c2 * 0.45) * 0.045) +
            0.28 * exp(-length(p - c3 * 0.45) * 0.045) +
            0.28 * exp(-length(p - c4 * 0.45) * 0.045);
        float lightPool = flood * 1.15;

        float shadow = 1.0;
        vec2 shOff = normalize(uLightDir.xz) * -0.55;
        for (int i = 0; i < 6; i++) {
            vec2 sp = uShad[i].xy + shOff * uShad[i].w;
            vec2 dd = p - sp;
            float e = length(vec2(dd.x * 0.9, dd.y * 0.72));
            shadow *= mix(0.42, 1.0, smoothstep(uShad[i].z * 0.25, uShad[i].z * 1.45, e));
        }
        vec2 gPosts[4];
        gPosts[0] = vec2(-uGoalHW, -uHalfL);
        gPosts[1] = vec2( uGoalHW, -uHalfL);
        gPosts[2] = vec2(-uGoalHW,  uHalfL);
        gPosts[3] = vec2( uGoalHW,  uHalfL);
        for (int i = 0; i < 4; i++) {
            vec2 dp = p - (gPosts[i] + shOff * 0.65);
            shadow *= mix(0.72, 1.0, smoothstep(0.08, 0.7, length(dp)));
        }
        float bh = max(0.0, uBallPos.y - 0.24);
        vec2 bp = p - (uBallPos.xz + shOff * (bh * 0.65));
        float br = 0.34 + bh * 0.14;
        float bStr = mix(0.32, 0.78, clamp(bh * 0.28, 0.0, 1.0));
        shadow *= mix(bStr, 1.0, smoothstep(br * 0.2, br * 1.5, length(bp)));

        if (bh > 0.6) {
            float lRing = 1.0 - smoothstep(0.04, 0.10, abs(length(p - uBallPos.xz) - 0.65));
            col = mix(col, vec3(1.0, 0.92, 0.35), lRing * clamp((bh - 0.6) * 0.5, 0.0, 0.85));
        }

        vec3 lit = col * lightPool * shadow;
        vec3 V = normalize(uCamPos - vWPos);
        vec3 H = normalize(uLightDir + V);
        lit += vec3(0.18, 0.22, 0.15) * pow(max(dot(vec3(0,1,0), H), 0.0001), 32.0) * inField * shadow * 0.55;

        float fd = max(0.0, dist - 28.0) * 0.0155;
        float fog = 1.0 - exp(-fd * fd);
        lit = mix(lit, uFogColor, clamp(fog, 0.0, 0.88));
        lit = aces(lit);
        fragColor = vec4(pow(max(lit, vec3(0.0)), vec3(1.0 / 2.2)), 1.0);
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
        vec4 wp = uModel * vec4(aPos, 1.0);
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
            float gx = abs(fract((vWPos.x + vWPos.y) * 2.7) - 0.5);
            float gy = abs(fract((vWPos.x - vWPos.y + vWPos.z) * 2.7) - 0.5);
            float cord = max(1.0 - smoothstep(0.05, 0.11, gx), 1.0 - smoothstep(0.05, 0.11, gy));
            if (cord < 0.15) discard;
            base = vec3(0.92, 0.94, 0.96);
            alpha = cord * 0.78;
        } else if (uMode == 4) {
            float st = step(0.5, fract((vLPos.x + 0.5) * 3.0));
            base = mix(uColor, uColor2, st * 0.85);
        } else if (uMode == 5) {
            float id = fract(sin(dot(floor(vWPos.xz * 0.95), vec2(12.9898, 78.233))) * 43758.5453);
            base = mix(uColor, uColor2, id);
            if (id > 0.78) base = vec3(0.95, 0.88, 0.74);
            else if (id < 0.16) base = vec3(0.18, 0.22, 0.3);
        }

        float hemi = N.y * 0.5 + 0.5;
        vec3 amb = mix(vec3(0.10, 0.19, 0.11), vec3(0.26, 0.34, 0.56), hemi);
        float ndl = max(dot(N, L), 0.0);
        float ndl2 = max(dot(N, normalize(vec3(0.55, 0.5, 0.65))), 0.0);
        vec3 diff = vec3(1.0, 0.90, 0.78) * ndl * 0.95 + vec3(0.55, 0.72, 1.0) * ndl2 * 0.42;

        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0001), 36.0) * uSpec;
        float rim = pow(max(1.0 - max(dot(N, V), 0.0), 0.0001), 3.0) * 0.42;

        vec3 lit = base * (amb + diff) + vec3(1.0, 0.95, 0.85) * spec + vec3(0.55, 0.72, 1.0) * rim * base
