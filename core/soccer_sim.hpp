#pragma once
#include <algorithm>
#include <cmath>

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct SoccerSim {
    float half_w = 10.0f;
    float half_l = 16.0f;
    float goal_half_w = 3.0f;

    Vec3 player_pos{0.0f, 0.5f, 8.0f};
    Vec3 player_vel{0.0f, 0.0f, 0.0f};
    float player_radius = 0.65f;

    Vec3 ball_pos{0.0f, 0.35f, 0.0f};
    Vec3 ball_vel{0.0f, 0.0f, 0.0f};
    float ball_radius = 0.35f;

    int score_player = 0;
    int score_ai = 0;

    void reset_kickoff(int last_scorer) {
        ball_pos = {0.0f, ball_radius, 0.0f};
        ball_vel = {0.0f, 0.0f, 0.0f};
        player_pos = {0.0f, player_radius, (last_scorer == 1) ? 4.0f : 8.0f};
        player_vel = {0.0f, 0.0f, 0.0f};
    }

    void step(float dt, Vec2 move_input, bool kick_pressed) {
        float mx = move_input.x;
        float mz = move_input.y;
        float mlen = std::sqrt(mx * mx + mz * mz);
        if (mlen > 1.0f) {
            mx /= mlen;
            mz /= mlen;
        }

        const float accel = 42.0f;
        const float max_speed = 11.5f;
        player_vel.x += mx * accel * dt;
        player_vel.z += mz * accel * dt;

        float damp = std::exp(-7.0f * dt);
        player_vel.x *= damp;
        player_vel.z *= damp;

        float spd = std::sqrt(player_vel.x * player_vel.x + player_vel.z * player_vel.z);
        if (spd > max_speed) {
            player_vel.x = (player_vel.x / spd) * max_speed;
            player_vel.z = (player_vel.z / spd) * max_speed;
        }

        player_pos.x = std::clamp(player_pos.x + player_vel.x * dt, -half_w + player_radius, half_w - player_radius);
        player_pos.z = std::clamp(player_pos.z + player_vel.z * dt, -half_l + player_radius, half_l - player_radius);

        const float gravity = -24.0f;
        ball_vel.y += gravity * dt;
        ball_pos.x += ball_vel.x * dt;
        ball_pos.y += ball_vel.y * dt;
        ball_pos.z += ball_vel.z * dt;

        if (ball_pos.y < ball_radius) {
            ball_pos.y = ball_radius;
            if (ball_vel.y < -1.5f) ball_vel.y = -ball_vel.y * 0.55f;
            else ball_vel.y = 0.0f;
            float bdamp = std::exp(-1.4f * dt);
            ball_vel.x *= bdamp;
            ball_vel.z *= bdamp;
        }

        float dx = ball_pos.x - player_pos.x;
        float dz = ball_pos.z - player_pos.z;
        float dist = std::sqrt(dx * dx + dz * dz);
        float min_dist = player_radius + ball_radius;
        if (dist < min_dist && dist > 1e-4f) {
            float nx = dx / dist;
            float nz = dz / dist;
            ball_pos.x = player_pos.x + nx * min_dist;
            ball_pos.z = player_pos.z + nz * min_dist;

            float kick_power = kick_pressed ? 24.0f : 9.5f;
            ball_vel.x = nx * kick_power + player_vel.x * 0.4f;
            ball_vel.z = nz * kick_power + player_vel.z * 0.4f;
            if (kick_pressed) ball_vel.y = 6.5f;
        }

        bool in_goal_x = std::abs(ball_pos.x) <= goal_half_w;
        if (in_goal_x && ball_pos.z < -half_l) {
            score_player++;
            reset_kickoff(1);
            return;
        }
        if (in_goal_x && ball_pos.z > half_l) {
            score_ai++;
            reset_kickoff(2);
            return;
        }

        if (std::abs(ball_pos.x) > half_w - ball_radius) {
            ball_pos.x = std::copysign(half_w - ball_radius, ball_pos.x);
            ball_vel.x *= -0.75f;
        }
        if (std::abs(ball_pos.z) > half_l - ball_radius) {
            ball_pos.z = std::copysign(half_l - ball_radius, ball_pos.z);
            ball_vel.z *= -0.75f;
        }
    }
};
