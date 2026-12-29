#include "soccer_sim.hpp"
#include <emscripten/emscripten.h>
#include <cstdio>

namespace {
struct AppState {
    SoccerSim sim;
    double last_ms = 0.0;
    double acc = 0.0;
    int frame = 0;
};

void main_loop(void* arg) {
    auto* app = static_cast<AppState*>(arg);
    double now_ms = emscripten_get_now();
    if (app->last_ms == 0.0) app->last_ms = now_ms;

    double dt = (now_ms - app->last_ms) / 1000.0;
    app->last_ms = now_ms;
    if (dt > 0.05) dt = 0.05;

    app->acc += dt;
    const double fixed_dt = 1.0 / 120.0;
    while (app->acc >= fixed_dt) {
        app->sim.step(static_cast<float>(fixed_dt), Vec2{0.0f, -0.2f}, false);
        app->acc -= fixed_dt;
    }

    if ((app->frame++ % 240) == 0) {
        std::printf("frame=%d score=%d-%d ball=(%.2f, %.2f)\n",
                    app->frame, app->sim.score_player, app->sim.score_ai,
                    app->sim.ball_pos.x, app->sim.ball_pos.z);
    }
}
} // namespace

int main() {
    static AppState app;
    emscripten_set_main_loop_arg(main_loop, &app, 0, true);
    return 0;
}
