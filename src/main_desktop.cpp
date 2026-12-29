#include "soccer_sim.hpp"
#include <cstdio>

int main() {
    SoccerSim sim;
    for (int i = 0; i < 120; ++i) {
        sim.step(1.0f / 120.0f, Vec2{0.0f, -0.5f}, (i == 30));
    }
    std::printf("vk_soccer_desktop stub: score=%d-%d ball=(%.2f, %.2f)\n",
                sim.score_player, sim.score_ai, sim.ball_pos.x, sim.ball_pos.z);
    return 0;
}
