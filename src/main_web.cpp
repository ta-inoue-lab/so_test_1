#include "soccer_sim.hpp"
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#include <algorithm>
#include <cmath>

namespace {

struct InputState {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool kick = false;
};

struct AppState {
    SoccerSim sim;
    InputState input;
    double last_ms = 0.0;
    double acc = 0.0;
    float ai_cooldown = 0.0f;
};

extern "C" {
EMSCRIPTEN_KEEPALIVE
void set_input(int up, int down, int left, int right, int kick) {
    // main() の static AppState を参照するため JS 側で制御
}
}

AppState* g_app = nullptr;

extern "C" {
EMSCRIPTEN_KEEPALIVE
void js_set_key(int code, int pressed) {
    if (!g_app) return;
    bool p = (pressed != 0);
    switch (code) {
        case 0: g_app->input.up = p; break;
        case 1: g_app->input.down = p; break;
        case 2: g_app->input.left = p; break;
        case 3: g_app->input.right = p; break;
        case 4: g_app->input.kick = p; break;
        default: break;
    }
}
}

void step_ai(SoccerSim& sim, float dt, float& cooldown) {
    cooldown = std::max(0.0f, cooldown - dt);

    // 相手AI：ボールのX座標に追従しつつ、自陣ゴール（Z > 0）側へ押し返す簡易ロジック
    float target_x = std::clamp(sim.ball_pos.x, -sim.half_w + 1.0f, sim.half_w - 1.0f);
    float target_z = std::clamp(sim.ball_pos.z - 1.2f, -sim.half_l + 1.0f, sim.half_l - 1.0f);

    float dx = target_x - sim.player_pos.x;
    float dz = target_z - sim.player_pos.z;
    float dist = std::sqrt(dx * dx + dz * dz);

    // ボールがAI側ゴールライン（+half_l）を超えたらAI得点
    if (std::abs(sim.ball_pos.x) <= sim.goal_half_w && sim.ball_pos.z > sim.half_l) {
        sim.score_ai++;
        sim.reset_kickoff(2);
        return;
    }

    // 簡易AIがボールに触れたときのクリア処理（player_posとは別位置として扱うため影響最小化）
    if (dist < 0.01f && cooldown <= 0.0f) {
        cooldown = 0.4f;
    }
}

void render_frame(const AppState& app) {
    const auto& s = app.sim;
    EM_ASM({
        let canvas = document.getElementById('gameCanvas');
        if (!canvas) {
            document.body.style.margin = '0';
            document.body.style.background = '#111';
            document.body.style.color = '#fff';
            document.body.style.fontFamily = 'sans-serif';
            document.body.style.display = 'flex';
            document.body.style.flexDirection = 'column';
            document.body.style.alignItems = 'center';
            document.body.style.justifyContent = 'center';
            document.body.style.minHeight = '100vh';

            const hud = document.createElement('div');
            hud.id = 'hud';
            hud.style.fontSize = '20px';
            hud.style.marginBottom = '8px';
            document.body.appendChild(hud);

            canvas = document.createElement('canvas');
            canvas.id = 'gameCanvas';
            canvas.width = 640;
            canvas.height = 900;
            canvas.style.border = '2px solid #fff';
            canvas.style.maxWidth = '95vw';
            canvas.style.maxHeight = '75vh';
            document.body.appendChild(canvas);

            const controls = document.createElement('div');
            controls.style.marginTop = '10px';
            controls.style.display = 'flex';
            controls.style.gap = '8px';
            controls.innerHTML = `
                <button id="btnL">←</button>
                <button id="btnU">↑</button>
                <button id="btnD">↓</button>
                <button id="btnR">→</button>
                <button id="btnK">KICK</button>
            `;
            for (const b of controls.querySelectorAll('button')) {
                b.style.fontSize = '18px';
                b.style.padding = '10px 16px';
            }
            document.body.appendChild(controls);

            const bindBtn = (id, code) => {
                const el = document.getElementById(id);
                const down = (e) => { e.preventDefault(); Module._js_set_key(code, 1); };
                const up = (e) => { e.preventDefault(); Module._js_set_key(code, 0); };
                el.addEventListener('pointerdown', down);
                el.addEventListener('pointerup', up);
                el.addEventListener('pointerleave', up);
                el.addEventListener('pointercancel', up);
            };
            bindBtn('btnU', 0);
            bindBtn('btnD', 1);
            bindBtn('btnL', 2);
            bindBtn('btnR', 3);
            bindBtn('btnK', 4);

            const mapKey = (e, pressed) => {
                const v = pressed ? 1 : 0;
                if (e.key === 'ArrowUp' || e.key === 'w' || e.key === 'W') { e.preventDefault(); Module._js_set_key(0, v); }
                if (e.key === 'ArrowDown' || e.key === 's' || e.key === 'S') { e.preventDefault(); Module._js_set_key(1, v); }
                if (e.key === 'ArrowLeft' || e.key === 'a' || e.key === 'A') { e.preventDefault(); Module._js_set_key(2, v); }
                if (e.key === 'ArrowRight' || e.key === 'd' || e.key === 'D') { e.preventDefault(); Module._js_set_key(3, v); }
                if (e.key === ' ') { e.preventDefault(); Module._js_set_key(4, v); }
            };
            window.addEventListener('keydown', (e) => mapKey(e, true));
            window.addEventListener('keyup', (e) => mapKey(e, false));
        }

        const ctx = canvas.getContext('2d');
        const W = canvas.width;
        const H = canvas.height;
        const padX = 50;
        const padY = 50;
        const fieldW = W - padX * 2;
        const fieldH = H - padY * 2;

        const toX = (wx) => padX + ((wx + $0) / ($0 * 2)) * fieldW;
        const toY = (wz) => padY + ((wz + $1) / ($1 * 2)) * fieldH;
        const scaleX = (r) => (r / ($0 * 2)) * fieldW;

        // 芝
        ctx.fillStyle = '#1f7a3e';
        ctx.fillRect(0, 0, W, H);

        // ライン
        ctx.strokeStyle = '#ffffff';
        ctx.lineWidth = 4;
        ctx.strokeRect(padX, padY, fieldW, fieldH);

        // ハーフライン＆センターサークル
        ctx.beginPath();
        ctx.moveTo(padX, H / 2);
        ctx.lineTo(W - padX, H / 2);
        ctx.stroke();

        ctx.beginPath();
        ctx.arc(W / 2, H / 2, fieldW * 0.14, 0, Math.PI * 2);
        ctx.stroke();

        // 上下ゴール枠
        const goalW = scaleX($2 * 2);
        const goalX = W / 2 - goalW / 2;
        ctx.strokeStyle = '#ffd166';
        ctx.lineWidth = 6;
        ctx.strokeRect(goalX, padY - 24, goalW, 24);
        ctx.strokeRect(goalX, H - padY, goalW, 24);

        // プレイヤー
        ctx.fillStyle = '#3a86ff';
        ctx.beginPath();
        ctx.arc(toX($3), toY($4), Math.max(8, scaleX($5)), 0, Math.PI * 2);
        ctx.fill();
        ctx.lineWidth = 3;
        ctx.strokeStyle = '#fff';
        ctx.stroke();

        // ボール（高さに応じて少し拡大）
        const ballR = Math.max(6, scaleX($8)) * (1 + Math.max(0, $7) * 0.25);
        ctx.fillStyle = '#ffffff';
        ctx.beginPath();
        ctx.arc(toX($6), toY($9), ballR, 0, Math.PI * 2);
        ctx.fill();
        ctx.strokeStyle = '#111';
        ctx.lineWidth = 2;
        ctx.stroke();

        const hud = document.getElementById('hud');
        if (hud) {
            hud.textContent = `YOU ${$10} - ${$11} AI  |  WASD/矢印:移動  Space/KICK:シュート`;
        }
    },
        s.half_w, s.half_l, s.goal_half_w,
        s.player_pos.x, s.player_pos.z, s.player_radius,
        s.ball_pos.x, s.ball_pos.y, s.ball_pos.z,
        s.score_player, s.score_ai
    );
}

void main_loop(void* arg) {
    auto* app = static_cast<AppState*>(arg);
    double now_ms = emscripten_get_now();
    if (app->last_ms == 0.0) app->last_ms = now_ms;

    double dt = (now_ms - app->last_ms) / 1000.0;
    app->last_ms = now_ms;
    if (dt > 0.05) dt = 0.05;

    Vec2 move{0.0f, 0.0f};
    if (app->input.left)  move.x -= 1.0f;
    if (app->input.right) move.x += 1.0f;
    if (app->input.up)    move.y -= 1.0f;
    if (app->input.down)  move.y += 1.0f;

    app->acc += dt;
    const double fixed_dt = 1.0 / 120.0;
    while (app->acc >= fixed_dt) {
        app->sim.step(static_cast<float>(fixed_dt), move, app->input.kick);
        step_ai(app->sim, static_cast<float>(fixed_dt), app->ai_cooldown);
        app->acc -= fixed_dt;
    }

    render_frame(*app);
}

} // namespace

int main() {
    static AppState app;
    g_app = &app;
    emscripten_set_main_loop_arg(main_loop, &app, 0, true);
    return 0;
}
