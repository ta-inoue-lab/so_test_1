#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(const Vec3& a, float s) { return {a.x * s, a.y * s, a.z * s}; }

inline float dot3(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len_xz(const Vec3& v) { return std::sqrt(v.x * v.x + v.z * v.z); }
inline float len3(const Vec3& v) { return std::sqrt(dot3(v, v)); }

inline Vec3 cross3(const Vec3& a, const Vec3& b) {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

inline Vec3 norm_xz(const Vec3& v) {
    float l = len_xz(v);
    if (l < 1e-5f) return {0.0f, 0.0f, 0.0f};
    return {v.x / l, 0.0f, v.z / l};
}

inline float wrap_angle(float a) {
    while (a > 3.14159265f) a -= 6.2831853f;
    while (a < -3.14159265f) a += 6.2831853f;
    return a;
}

inline float lerp_angle(float cur, float target, float t) {
    float d = wrap_angle(target - cur);
    return wrap_angle(cur + d * std::clamp(t, 0.0f, 1.0f));
}

struct Player {
    Vec3 pos{0.0f, 0.0f, 0.0f};
    Vec3 vel{0.0f, 0.0f, 0.0f};
    Vec3 home{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;          // 0 faces -Z (toward RED goal)
    float radius = 0.55f;
    float run_phase = 0.0f;
    float kick_anim = 0.0f;    // 0..1
    float tackle_anim = 0.0f;  // 0..1
    float dive_anim = 0.0f;    // 0..1
    float dive_dir = 0.0f;     // -1 left, +1 right
    float stun_timer = 0.0f;
    float stamina = 1.0f;
    int team = 0;              // 0 = BLU (human), 1 = RED (AI)
    int role = 0;              // 0 = GK, 1 = DEF/SUP, 2 = FWD
};

enum MatchPhase : int {
    PHASE_PLAYING = 0,
    PHASE_GOAL = 1,
    PHASE_FULLTIME = 2
};

enum SoundEvent : int {
    SFX_NONE = 0,
    SFX_KICK = 1,
    SFX_SHOOT = 2,
    SFX_POST = 4,
    SFX_GOAL = 8,
    SFX_WHISTLE = 16,
    SFX_TACKLE = 32,
    SFX_SAVE = 64
};

struct SoccerSim {
    // Pitch dimensions (meters)
    float half_w = 12.0f;
    float half_l = 18.0f;
    float goal_half_w = 3.2f;
    float goal_height = 2.6f;
    float goal_depth = 2.1f;
    float post_radius = 0.12f;

    // 6 players: 0..2 BLU, 3..5 RED
    std::array<Player, 6> players{};
    int controlled_idx = 2;
    int owner_idx = -1;
    int last_touch_idx = -1;
    float pickup_cooldown = 0.0f;

    // Ball state
    Vec3 ball_pos{0.0f, 0.24f, 0.0f};
    Vec3 ball_vel{0.0f, 0.0f, 0.0f};
    Vec3 ball_ang_vel{0.0f, 0.0f, 0.0f};
    float ball_radius = 0.24f;
    // Column-major 3x3 rotation matrix
    std::array<float, 9> ball_rot{
        1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 1.0f
    };

    // Match state
    int score_blu = 0;
    int score_red = 0;
    float match_time = 120.0f;
    int phase = PHASE_PLAYING;
    float phase_timer = 0.0f;
    int last_scorer = 0;
    bool golden_goal = false;
    float time_scale = 1.0f;

    // Controls / Juice
    float shoot_charge = 0.0f;
    bool was_shoot_pressed = false;
    bool was_pass_pressed = false;
    float net_ripple_top = 0.0f;     // -Z goal (RED goal)
    float net_ripple_bot = 0.0f;     // +Z goal (BLU goal)
    Vec3 net_hit_pos{0.0f, 1.0f, -18.0f};
    float cam_shake = 0.0f;
    int sfx_mask = 0;
    Vec3 fx_kick_pos{0.0f, 0.0f, 0.0f};
    int fx_kick_count = 0;
    int fx_goal_count = 0;
    float sim_time = 0.0f;
    float ai_kick_cd[6]{0, 0, 0, 0, 0, 0};

    SoccerSim() { reset_match(); }

    void reset_match() {
        score_blu = 0;
        score_red = 0;
        match_time = 120.0f;
        golden_goal = false;
        last_scorer = 0;
        phase = PHASE_PLAYING;
        phase_timer = 0.0f;
        time_scale = 1.0f;
        sfx_mask = SFX_WHISTLE;
        cam_shake = 0.0f;
        net_ripple_top = 0.0f;
        net_ripple_bot = 0.0f;
        ball_rot = {1, 0, 0, 0, 1, 0, 0, 0, 1};
        reset_kickoff(-1);
    }

    void reset_kickoff(int conceded_team) {
        ball_pos = {0.0f, ball_radius, 0.0f};
        ball_vel = {0.0f, 0.0f, 0.0f};
        ball_ang_vel = {0.0f, 0.0f, 0.0f};
        owner_idx = -1;
        last_touch_idx = -1;
        pickup_cooldown = 0.0f;
        shoot_charge = 0.0f;
        time_scale = 1.0f;

        auto setup = [&](int idx, int team, int role, float x, float z, float yaw) {
            Player& p = players[idx];
            p.team = team;
            p.role = role;
            p.pos = {x, 0.0f, z};
            p.home = {x, 0.0f, z};
            p.vel = {0.0f, 0.0f, 0.0f};
            p.yaw = yaw;
            p.radius = (role == 0) ? 0.58f : 0.55f;
            p.run_phase = 0.0f;
            p.kick_anim = 0.0f;
            p.tackle_anim = 0.0f;
            p.dive_anim = 0.0f;
            p.stun_timer = 0.0f;
            p.stamina = 1.0f;
            ai_kick_cd[idx] = 0.25f;
        };

        float blu_fw_z = (conceded_team == 1) ? 4.8f : 2.1f;
        float red_fw_z = (conceded_team == 0) ? -2.1f : -4.8f;

        // BLU attacks -Z (top)
        setup(0, 0, 0, 0.0f, half_l - 1.15f, 0.0f);
        setup(1, 0, 1, -4.6f, 8.8f, 0.0f);
        setup(2, 0, 2, 0.0f, blu_fw_z, 0.0f);

        // RED attacks +Z (bottom)
        setup(3, 1, 0, 0.0f, -half_l + 1.15f, 3.14159265f);
        setup(4, 1, 1, 4.6f, -8.8f, 3.14159265f);
        setup(5, 1, 2, 0.0f, red_fw_z, 3.14159265f);

        controlled_idx = 2;
        if (conceded_team == 0 || conceded_team == 1 || conceded_team == -1) {
            phase = PHASE_PLAYING;
            phase_timer = 0.0f;
        }
    }

    int consume_sfx() {
        int m = sfx_mask;
        sfx_mask = 0;
        return m;
    }

    void trigger_kick_fx(const Vec3& p) {
        fx_kick_pos = p;
        fx_kick_count++;
    }

    void rotate_ball_matrix(const Vec3& w, float dt) {
        float speed = len3(w);
        if (speed < 1e-4f) return;
        float angle = speed * dt;
        float ax = w.x / speed;
        float ay = w.y / speed;
        float az = w.z / speed;
        float c = std::cos(angle);
        float s = std::sin(angle);
        float t = 1.0f - c;

        // Incremental rotation matrix dR (column-major)
        float dR[9] = {
            t * ax * ax + c,      t * ax * ay + s * az, t * ax * az - s * ay,
            t * ax * ay - s * az, t * ay * ay + c,      t * ay * az + s * ax,
            t * ax * az + s * ay, t * ay * az - s * ax, t * az * az + c
        };

        std::array<float, 9> out{};
        for (int col = 0; col < 3; ++col) {
            for (int row = 0; row < 3; ++row) {
                out[col * 3 + row] =
                    dR[0 * 3 + row] * ball_rot[col * 3 + 0] +
                    dR[1 * 3 + row] * ball_rot[col * 3 + 1] +
                    dR[2 * 3 + row] * ball_rot[col * 3 + 2];
            }
        }
        // Re-orthonormalize columns
        Vec3 c0{out[0], out[1], out[2]};
        Vec3 c1{out[3], out[4], out[5]};
        float l0 = len3(c0);
        if (l0 > 1e-5f) c0 = c0 * (1.0f / l0);
        float d01 = dot3(c0, c1);
        c1 = c1 - c0 * d01;
        float l1 = len3(c1);
        if (l1 > 1e-5f) c1 = c1 * (1.0f / l1);
        Vec3 c2 = cross3(c0, c1);
        ball_rot = {c0.x, c0.y, c0.z, c1.x, c1.y, c1.z, c2.x, c2.y, c2.z};
    }

    void kick_ball(int idx, const Vec3& dir_xz, float power, float loft, float spin_y) {
        Player& p = players[idx];
        Vec3 d = norm_xz(dir_xz);
        if (len_xz(d) < 0.01f) {
            d = {-std::sin(p.yaw), 0.0f, -std::cos(p.yaw)};
        }
        ball_vel.x = d.x * power;
        ball_vel.z = d.z * power;
        ball_vel.y = loft;
        ball_ang_vel.y = spin_y;
        ball_ang_vel.x = d.z * (power / ball_radius) * 0.55f;
        ball_ang_vel.z = -d.x * (power / ball_radius) * 0.55f;

        p.yaw = std::atan2(-d.x, -d.z);
        p.kick_anim = 1.0f;
        owner_idx = -1;
        last_touch_idx = idx;
        pickup_cooldown = 0.24f;
        trigger_kick_fx({ball_pos.x, 0.08f, ball_pos.z});
        if (power > 19.0f) {
            sfx_mask |= SFX_SHOOT;
            cam_shake = std::max(cam_shake, 0.35f);
        } else {
            sfx_mask |= SFX_KICK;
            cam_shake = std::max(cam_shake, 0.14f);
        }
    }

    void switch_to_nearest_blu() {
        int best = controlled_idx;
        float best_d = 1e9f;
        for (int i = 1; i <= 2; ++i) {
            if (i == controlled_idx && owner_idx != i) continue;
            float d = len_xz(players[i].pos - ball_pos);
            if (d < best_d) {
                best_d = d;
                best = i;
            }
        }
        controlled_idx = best;
    }

    void move_player_with_accel(Player& p, const Vec3& target_vel, float dt, float accel) {
        p.vel.x += (target_vel.x - p.vel.x) * std::clamp(accel * dt, 0.0f, 1.0f);
        p.vel.z += (target_vel.z - p.vel.z) * std::clamp(accel * dt, 0.0f, 1.0f);
        float sp = len_xz(p.vel);
        if (sp > 0.4f && p.tackle_anim <= 0.0f && p.dive_anim <= 0.0f) {
            float target_yaw = std::atan2(-p.vel.x, -p.vel.z);
            p.yaw = lerp_angle(p.yaw, target_yaw, 12.0f * dt);
            p.run_phase += sp * dt * 2.15f;
        }
        p.pos.x += p.vel.x * dt;
        p.pos.z += p.vel.z * dt;
        float limit_x = half_w + 0.6f;
        float limit_z = half_l + 0.6f;
        p.pos.x = std::clamp(p.pos.x, -limit_x, limit_x);
        p.pos.z = std::clamp(p.pos.z, -limit_z, limit_z);
    }

    void collide_cylinder_post(float px, float pz) {
        if (ball_pos.y > goal_height + ball_radius) return;
        float dx = ball_pos.x - px;
        float dz = ball_pos.z - pz;
        float d = std::sqrt(dx * dx + dz * dz);
        float min_d = ball_radius + post_radius;
        if (d < min_d && d > 1e-4f) {
            float nx = dx / d;
            float nz = dz / d;
            ball_pos.x = px + nx * min_d;
            ball_pos.z = pz + nz * min_d;
            float vn = ball_vel.x * nx + ball_vel.z * nz;
            if (vn < 0.0f) {
                ball_vel.x -= 1.82f * vn * nx;
                ball_vel.z -= 1.82f * vn * nz;
                if (std::abs(vn) > 4.0f) {
                    sfx_mask |= SFX_POST;
                    cam_shake = std::max(cam_shake, 0.42f);
                }
            }
        }
    }

    void collide_crossbar(float pz) {
        if (std::abs(ball_pos.x) > goal_half_w + ball_radius) return;
        float dy = ball_pos.y - goal_height;
        float dz = ball_pos.z - pz;
        float d = std::sqrt(dy * dy + dz * dz);
        float min_d = ball_radius + post_radius;
        if (d < min_d && d > 1e-4f) {
            float ny = dy / d;
            float nz = dz / d;
            ball_pos.y = goal_height + ny * min_d;
            ball_pos.z = pz + nz * min_d;
            float vn = ball_vel.y * ny + ball_vel.z * nz;
            if (vn < 0.0f) {
                ball_vel.y -= 1.82f * vn * ny;
                ball_vel.z -= 1.82f * vn * nz;
                if (std::abs(vn) > 4.0f) {
                    sfx_mask |= SFX_POST;
                    cam_shake = std::max(cam_shake, 0.42f);
                }
            }
        }
    }

    void step(float real_dt, float move_x, float move_z, bool shoot_pressed, bool pass_pressed, bool sprint_pressed) {
        net_ripple_top = std::max(0.0f, net_ripple_top - real_dt * 1.4f);
        net_ripple_bot = std::max(0.0f, net_ripple_bot - real_dt * 1.4f);
        cam_shake = std::max(0.0f, cam_shake - real_dt * 2.2f);

        if (phase == PHASE_FULLTIME) {
            time_scale = 0.0f;
            return;
        }

        if (phase == PHASE_GOAL) {
            phase_timer += real_dt;
            time_scale = (phase_timer < 0.75f) ? 0.28f : 0.7f;
            if (phase_timer > 2.6f) {
                if (golden_goal) {
                    phase = PHASE_FULLTIME;
                    sfx_mask |= SFX_WHISTLE;
                    return;
                }
                int conceded = (last_scorer == 0) ? 1 : 0;
                reset_kickoff(conceded);
                sfx_mask |= SFX_WHISTLE;
                return;
            }
        } else {
            time_scale = 1.0f;
            if (!golden_goal) {
                match_time -= real_dt;
                if (match_time <= 0.0f) {
                    match_time = 0.0f;
                    if (score_blu == score_red) {
                        golden_goal = true;
                    } else {
                        phase = PHASE_FULLTIME;
                        sfx_mask |= SFX_WHISTLE;
                        return;
                    }
                }
            }
        }

        float dt = real_dt * time_scale;
        sim_time += dt;
        pickup_cooldown = std::max(0.0f, pickup_cooldown - dt);

        for (int i = 0; i < 6; ++i) {
            Player& p = players[i];
            p.kick_anim = std::max(0.0f, p.kick_anim - dt * 4.5f);
            p.tackle_anim = std::max(0.0f, p.tackle_anim - dt * 2.4f);
            p.dive_anim = std::max(0.0f, p.dive_anim - dt * 1.8f);
            p.stun_timer = std::max(0.0f, p.stun_timer - dt);
            ai_kick_cd[i] = std::max(0.0f, ai_kick_cd[i] - dt);
        }

        bool pass_edge = pass_pressed && !was_pass_pressed;
        bool shoot_down_edge = shoot_pressed && !was_shoot_pressed;
        bool shoot_up_edge = !shoot_pressed && was_shoot_pressed;

        // 1. Human player control (only during PHASE_PLAYING)
        if (phase == PHASE_PLAYING) {
            // Auto switch gently if ball becomes free and much closer to teammate
            if (owner_idx == -1 && !shoot_pressed) {
                float d_cur = len_xz(players[controlled_idx].pos - ball_pos);
                int other = (controlled_idx == 2) ? 1 : 2;
                float d_oth = len_xz(players[other].pos - ball_pos);
                if (d_oth + 2.8f < d_cur) {
                    controlled_idx = other;
                }
            } else if (owner_idx == 1 || owner_idx == 2) {
                controlled_idx = owner_idx;
            }

            Player& me = players[controlled_idx];
            if (pass_edge) {
                if (owner_idx == controlled_idx) {
                    int mate = (controlled_idx == 2) ? 1 : 2;
                    Vec3 lead = players[mate].pos + players[mate].vel * 0.25f;
                    Vec3 to_mate = lead - me.pos;
                    float dist = len_xz(to_mate);
                    float pwr = std::clamp(11.5f + dist * 0.85f, 12.0f, 22.0f);
                    kick_ball(controlled_idx, to_mate, pwr, 0.9f, 0.0f);
                } else {
                    switch_to_nearest_blu();
                }
            }

            // Shooting / tackling
            if (owner_idx == controlled_idx) {
                if (shoot_pressed) {
                    shoot_charge = std::min(1.0f, shoot_charge + dt * 1.55f);
                    if (shoot_charge >= 1.0f) {
                        Vec3 aim = (std::hypot(move_x, move_z) > 0.15f)
                            ? norm_xz({move_x, 0.0f, move_z})
                            : norm_xz({-me.pos.x * 0.15f, 0.0f, -half_l - me.pos.z});
                        float side_spin = -move_x * 9.0f;
                        kick_ball(controlled_idx, aim, 28.0f, 5.2f, side_spin);
                        shoot_charge = 0.0f;
                    }
                } else if (shoot_up_edge && shoot_charge > 0.01f) {
                    float c = shoot_charge;
                    Vec3 aim = (std::hypot(move_x, move_z) > 0.15f)
                        ? norm_xz({move_x, 0.0f, move_z})
                        : norm_xz({-std::sin(me.yaw), 0.0f, -std::cos(me.yaw)});
                    float pwr = 17.5f + c * 11.5f;
                    float loft = 1.6f + c * 4.4f;
                    float side_spin = -move_x * (4.0f + c * 7.0f);
                    kick_ball(controlled_idx, aim, pwr, loft, side_spin);
                    shoot_charge = 0.0f;
                }
            } else {
                shoot_charge = 0.0f;
                if (shoot_down_edge && me.stun_timer <= 0.0f && me.tackle_anim <= 0.0f) {
                    // Sliding tackle toward ball or move direction
                    Vec3 tdir = (len_xz(ball_pos - me.pos) < 5.5f)
                        ? norm_xz(ball_pos - me.pos)
                        : (std::hypot(move_x, move_z) > 0.1f
                            ? norm_xz({move_x, 0.0f, move_z})
                            : Vec3{-std::sin(me.yaw), 0.0f, -std::cos(me.yaw)});
                    me.yaw = std::atan2(-tdir.x, -tdir.z);
                    me.vel = tdir * 13.0f;
                    me.tackle_anim = 1.0f;
                    sfx_mask |= SFX_TACKLE;
                }
            }

            if (me.stun_timer <= 0.0f && me.tackle_anim <= 0.15f) {
                Vec3 in_dir = norm_xz({move_x, 0.0f, move_z});
                bool has_in = len_xz(in_dir) > 0.05f;
                bool sprinting = sprint_pressed && has_in && me.stamina > 0.08f;
                if (sprinting) me.stamina = std::max(0.0f, me.stamina - dt * 0.34f);
                else me.stamina = std::min(1.0f, me.stamina + dt * 0.22f);
                float max_spd = (owner_idx == controlled_idx ? 7.6f : 8.5f) * (sprinting ? 1.28f : 1.0f);
                move_player_with_accel(me, in_dir * max_spd, dt, 10.5f);
            } else {
                move_player_with_accel(me, {0.0f, 0.0f, 0.0f}, dt, 3.2f);
            }
        }
        was_shoot_pressed = shoot_pressed;
        was_pass_pressed = pass_pressed;

        // 2. AI players
        for (int i = 0; i < 6; ++i) {
            if (phase == PHASE_PLAYING && i == controlled_idx) continue;
            Player& p = players[i];
            if (phase == PHASE_GOAL) {
                // Celebration jog or standing
                if (p.team == last_scorer) {
                    Vec3 to_cam = {0.0f - p.pos.x, 0.0f, (last_scorer == 0 ? -12.0f : 12.0f) - p.pos.z};
                    move_player_with_accel(p, norm_xz(to_cam) * 3.5f, dt, 4.0f);
                } else {
                    move_player_with_accel(p, {0.0f, 0.0f, 0.0f}, dt, 5.0f);
                }
                continue;
            }
            if (p.stun_timer > 0.0f || p.tackle_anim > 0.15f) {
                move_player_with_accel(p, {0.0f, 0.0f, 0.0f}, dt, 3.0f);
                continue;
            }

            if (p.role == 0) {
                // Goalkeeper AI
                float goal_z = (p.team == 0) ? (half_l - 1.1f) : (-half_l + 1.1f);
                float target_x = std::clamp(ball_pos.x * 0.85f, -goal_half_w + 0.6f, goal_half_w - 0.6f);
                float target_z = goal_z;
                if (owner_idx == i) {
                    // Kick clear upfield
                    if (ai_kick_cd[i] <= 0.0f) {
                        float fwd = (p.team == 0) ? -1.0f : 1.0f;
                        Vec3 clear_dir = {((p.pos.x > 0) ? -0.35f : 0.35f), 0.0f, fwd};
                        kick_ball(i, clear_dir, 20.0f, 5.5f, 0.0f);
                        ai_kick_cd[i] = 0.8f;
                    }
                    move_player_with_accel(p, {0, 0, 0}, dt, 8.0f);
                } else {
                    // Dive check on fast incoming shot
                    float threat_vz = (p.team == 0) ? ball_vel.z : -ball_vel.z;
                    float dz_to_gk = std::abs(ball_pos.z - goal_z);
                    if (dz_to_gk < 5.2f && threat_vz > 10.5f && p.dive_anim <= 0.0f &&
                        std::abs(ball_pos.x - p.pos.x) > 0.9f && std::abs(ball_pos.x) < goal_half_w + 0.8f) {
                        p.dive_dir = (ball_pos.x > p.pos.x) ? 1.0f : -1.0f;
                        p.dive_anim = 1.0f;
                        p.vel.x = p.dive_dir * 7.8f;
                    }
                    if (p.dive_anim > 0.25f) {
                        move_player_with_accel(p, {p.dive_dir * 5.0f, 0.0f, 0.0f}, dt, 4.0f);
                    } else {
                        Vec3 to_t = {target_x - p.pos.x, 0.0f, target_z - p.pos.z};
                        float d = len_xz(to_t);
                        float sp = std::min(6.4f, d * 5.2f);
                        move_player_with_accel(p, norm_xz(to_t) * sp, dt, 9.0f);
                        p.yaw = lerp_angle(p.yaw, std::atan2(-(ball_pos.x - p.pos.x), -(ball_pos.z - p.pos.z)), 8.0f * dt);
                    }
                }
            } else {
                // Outfield AI (BLU teammate or RED opponents)
                float atk_z = (p.team == 0) ? -half_l : half_l;
                float fwd_dir = (p.team == 0) ? -1.0f : 1.0f;
                if (owner_idx == i) {
                    // Has ball: dribble toward goal and shoot or pass
                    Vec3 to_goal = {((i % 2 == 0) ? -1.6f : 1.6f) - p.pos.x, 0.0f, atk_z - p.pos.z};
                    float goal_dist = len_xz(to_goal);
                    if (p.team == 1 && goal_dist < 13.5f && ai_kick_cd[i] <= 0.0f) {
                        float aim_x = (players[0].pos.x > 0.0f ? -goal_half_w * 0.62f : goal_half_w * 0.62f);
                        kick_ball(i, {aim_x - p.pos.x, 0.0f, atk_z - p.pos.z}, 20.5f, 3.2f, 2.5f);
                        ai_kick_cd[i] = 0.85f;
                    } else if (p.team == 0 && ai_kick_cd[i] <= 0.0f) {
                        // BLU teammate passes quickly back to human if human is ahead or open
                        Vec3 to_me = players[controlled_idx].pos - p.pos;
                        if (goal_dist > 11.0f && len_xz(to_me) > 4.0f) {
                            kick_ball(i, to_me, 14.5f, 0.8f, 0.0f);
                            ai_kick_cd[i] = 0.7f;
                        }
                    }
                    move_player_with_accel(p, norm_xz(to_goal) * 5.9f, dt, 7.5f);
                } else {
                    // Decide whether to chase ball or hold tactical position
                    bool team_has_ball = (owner_idx >= 0 && players[owner_idx].team == p.team);
                    bool should_chase = false;
                    if (p.team == 1) {
                        // Closest RED outfield chases
                        int other_red = (i == 4) ? 5 : 4;
                        float d_me = len_xz(p.pos - ball_pos);
                        float d_oth = len_xz(players[other_red].pos - ball_pos);
                        should_chase = !team_has_ball && (d_me <= d_oth + 0.6f);
                    } else {
                        // BLU teammate supports attack or drops back
                        should_chase = false;
                    }

                    Vec3 target = p.home;
                    if (should_chase) {
                        target = ball_pos + ball_vel * 0.14f;
                        float d_ball = len_xz(p.pos - ball_pos);
                        if (p.team == 1 && d_ball < 1.9f && owner_idx != -1 && players[owner_idx].team == 0 &&
                            ai_kick_cd[i] <= 0.0f && d_ball > 0.75f) {
                            // Light tackle chance
                            ai_kick_cd[i] = 2.6f;
                            p.vel = norm_xz(ball_pos - p.pos) * 9.5f;
                            p.tackle_anim = 0.85f;
                        }
                    } else if (p.team == 0) {
                        // BLU teammate makes attacking runs
                        target.x = (ball_pos.x > 0.0f) ? -5.0f : 5.0f;
                        target.z = std::clamp(ball_pos.z + fwd_dir * 7.2f, -half_l + 3.0f, half_l - 5.5f);
                    } else {
                        // RED non-chaser guards goal side
                        if (team_has_ball) {
                            target.x = (ball_pos.x > 0.0f) ? -4.5f : 4.5f;
                            target.z = std::clamp(ball_pos.z + fwd_dir * 6.5f, -half_l + 4.5f, half_l - 3.5f);
                        } else {
                            target.x = std::clamp(ball_pos.x * 0.45f, -6.0f, 6.0f);
                            target.z = std::clamp((ball_pos.z - half_l) * 0.55f, -half_l + 3.5f, 3.0f);
                        }
                    }

                    Vec3 to_t = target - p.pos;
                    float d = len_xz(to_t);
                    float max_sp = (p.team == 1) ? (should_chase ? 6.2f : 5.5f) : 6.7f;
                    move_player_with_accel(p, norm_xz(to_t) * std::min(max_sp, d * 3.5f), dt, 7.5f);
                }
            }
        }

        // 3. Player-player separation
        for (int i = 0; i < 6; ++i) {
            for (int j = i + 1; j < 6; ++j) {
                Vec3 d = players[j].pos - players[i].pos;
                d.y = 0.0f;
                float dist = len_xz(d);
                float min_d = players[i].radius + players[j].radius;
                if (dist < min_d && dist > 1e-4f) {
                    Vec3 n = d * (1.0f / dist);
                    float push = (min_d - dist) * 0.5f;
                    players[i].pos = players[i].pos - n * push;
                    players[j].pos = players[j].pos + n * push;
                }
            }
        }

        // 4. Ball-player interaction (dribble, tackle steal, GK save)
        if (phase == PHASE_PLAYING) {
            // Sliding tackle steals
            for (int i = 0; i < 6; ++i) {
                Player& p = players[i];
                if (p.tackle_anim > 0.35f) {
                    float d = len_xz(ball_pos - p.pos);
                    if (d < p.radius + ball_radius + 0.55f && ball_pos.y < 1.1f) {
                        if (owner_idx >= 0 && owner_idx != i && players[owner_idx].team != p.team) {
                            players[owner_idx].stun_timer = 0.55f;
                        }
                        Vec3 push = norm_xz(p.vel);
                        if (len_xz(push) < 0.1f) push = {-std::sin(p.yaw), 0.0f, -std::cos(p.yaw)};
                        ball_vel = push * 10.5f + Vec3{0.0f, 1.4f, 0.0f};
                        owner_idx = -1;
                        pickup_cooldown = 0.2f;
                        last_touch_idx = i;
                        trigger_kick_fx({ball_pos.x, 0.1f, ball_pos.z});
                    }
                }
            }

            if (pickup_cooldown <= 0.0f) {
                int best_p = -1;
                float best_d = 1e9f;
                for (int i = 0; i < 6; ++i) {
                    Player& p = players[i];
                    if (p.stun_timer > 0.0f) continue;
                    float reach = (p.role == 0)
                        ? (p.dive_anim > 0.1f ? 1.55f : 1.05f)
                        : (p.radius + ball_radius + 0.38f);
                    float max_h = (p.role == 0) ? (p.dive_anim > 0.1f ? 2.15f : 1.85f) : 1.25f;
                    float d = len_xz(ball_pos - p.pos);
                    if (d < reach && ball_pos.y < max_h) {
                        if (p.role == 0 && len3(ball_vel) > 10.0f && owner_idx != i) {
                            // Deflect / Save shot!
                            Vec3 n = norm_xz(ball_pos - p.pos);
                            if (len_xz(n) < 0.1f) n = {0, 0, p.team == 0 ? -1.0f : 1.0f};
                            ball_vel.x = n.x * 9.5f + (p.pos.x > 0 ? 4.0f : -4.0f);
                            ball_vel.z = n.z * 8.5f;
                            ball_vel.y = 3.2f;
                            owner_idx = -1;
                            pickup_cooldown = 0.32f;
                            last_touch_idx = i;
                            sfx_mask |= SFX_SAVE;
                            cam_shake = std::max(cam_shake, 0.3f);
                            trigger_kick_fx(ball_pos);
                            best_p = -1;
                            break;
                        }
                        if (d < best_d) {
                            best_d = d;
                            best_p = i;
                        }
                    }
                }
                if (best_p >= 0 && (owner_idx == -1 || players[best_p].team != players[owner_idx].team)) {
                    owner_idx = best_p;
                    last_touch_idx = best_p;
                    if (players[best_p].team == 0 && players[best_p].role != 0) {
                        controlled_idx = best_p;
                    }
                }
            }
        }

        // 5. Ball physics
        if (owner_idx >= 0 && phase == PHASE_PLAYING) {
            Player& p = players[owner_idx];
            Vec3 fwd{-std::sin(p.yaw), 0.0f, -std::cos(p.yaw)};
            float dribble_bob = std::abs(std::sin(p.run_phase)) * 0.12f;
            Vec3 target = p.pos + fwd * (p.radius + ball_radius + 0.14f + dribble_bob);
            target.y = ball_radius;
            ball_pos.x += (target.x - ball_pos.x) * std::clamp(22.0f * dt, 0.0f, 1.0f);
            ball_pos.z += (target.z - ball_pos.z) * std::clamp(22.0f * dt, 0.0f, 1.0f);
            ball_pos.y += (ball_radius - ball_pos.y) * std::clamp(18.0f * dt, 0.0f, 1.0f);
            ball_vel = p.vel;
            ball_ang_vel = {p.vel.z / ball_radius, 0.0f, -p.vel.x / ball_radius};
            rotate_ball_matrix(ball_ang_vel, dt);
        } else {
            // Free flight with gravity, air drag, and Magnus curve
            Vec3 magnus = cross3(ball_ang_vel, ball_vel) * 0.045f;
            ball_vel.x += magnus.x * dt;
            ball_vel.z += magnus.z * dt;
            ball_vel.y += -19.5f * dt;

            float air_drag = std::exp(-0.28f * dt);
            ball_vel.x *= air_drag;
            ball_vel.z *= air_drag;

            ball_pos = ball_pos + ball_vel * dt;

            if (ball_pos.y < ball_radius) {
                ball_pos.y = ball_radius;
                if (ball_vel.y < -1.2f) {
                    ball_vel.y = -ball_vel.y * 0.62f;
                    ball_vel.x *= 0.88f;
                    ball_vel.z *= 0.88f;
                } else {
                    ball_vel.y = 0.0f;
                    float gdrag = std::exp(-1.55f * dt);
                    ball_vel.x *= gdrag;
                    ball_vel.z *= gdrag;
                    ball_ang_vel.x = ball_vel.z / ball_radius;
                    ball_ang_vel.z = -ball_vel.x / ball_radius;
                    ball_ang_vel.y *= std::exp(-2.8f * dt);
                }
            } else {
                ball_ang_vel = ball_ang_vel * std::exp(-0.35f * dt);
            }
            rotate_ball_matrix(ball_ang_vel, dt);

            // Goalposts and crossbars (both goals)
            collide_cylinder_post(-goal_half_w, -half_l);
            collide_cylinder_post( goal_half_w, -half_l);
            collide_cylinder_post(-goal_half_w,  half_l);
            collide_cylinder_post( goal_half_w,  half_l);
            collide_crossbar(-half_l);
            collide_crossbar( half_l);

            // Goal detection
            bool in_goal_mouth_x = std::abs(ball_pos.x) < (goal_half_w - ball_radius * 0.25f);
            bool under_bar = ball_pos.y < (goal_height - ball_radius * 0.1f);

            if (phase == PHASE_PLAYING && in_goal_mouth_x && under_bar) {
                if (ball_pos.z < -half_l - ball_radius * 0.35f) {
                    score_blu++;
                    last_scorer = 0;
                    phase = PHASE_GOAL;
                    phase_timer = 0.0f;
                    net_ripple_top = 1.0f;
                    net_hit_pos = ball_pos;
                    sfx_mask |= (SFX_GOAL | SFX_WHISTLE);
                    cam_shake = 0.65f;
                    fx_goal_count++;
                } else if (ball_pos.z > half_l + ball_radius * 0.35f) {
                    score_red++;
                    last_scorer = 1;
                    phase = PHASE_GOAL;
                    phase_timer = 0.0f;
                    net_ripple_bot = 1.0f;
                    net_hit_pos = ball_pos;
                    sfx_mask |= (SFX_GOAL | SFX_WHISTLE);
                    cam_shake = 0.65f;
                    fx_goal_count++;
                }
            }

            // Inside goal net bounds
            bool in_top_net = (ball_pos.z < -half_l && in_goal_mouth_x && ball_pos.y < goal_height);
            bool in_bot_net = (ball_pos.z >  half_l && in_goal_mouth_x && ball_pos.y < goal_height);
            if (in_top_net || in_bot_net) {
                float back_z = in_top_net ? (-half_l - goal_depth + ball_radius) : (half_l + goal_depth - ball_radius);
                if (in_top_net && ball_pos.z < back_z) {
                    ball_pos.z = back_z;
                    ball_vel.z *= -0.18f;
                    ball_vel.x *= 0.45f;
                    net_ripple_top = std::max(net_ripple_top, 0.85f);
                }
                if (in_bot_net && ball_pos.z > back_z) {
                    ball_pos.z = back_z;
                    ball_vel.z *= -0.18f;
                    ball_vel.x *= 0.45f;
                    net_ripple_bot = std::max(net_ripple_bot, 0.85f);
                }
                if (std::abs(ball_pos.x) > goal_half_w - ball_radius) {
                    ball_pos.x = std::copysign(goal_half_w - ball_radius, ball_pos.x);
                    ball_vel.x *= -0.2f;
                }
                if (ball_pos.y > goal_height - ball_radius) {
                    ball_pos.y = goal_height - ball_radius;
                    ball_vel.y *= -0.2f;
                }
            } else {
                // Touchline / endline boards (keep fast arcade flow)
                if (std::abs(ball_pos.x) > half_w - ball_radius) {
                    ball_pos.x = std::copysign(half_w - ball_radius, ball_pos.x);
                    ball_vel.x *= -0.72f;
                }
                if (std::abs(ball_pos.z) > half_l - ball_radius && (!in_goal_mouth_x || !under_bar)) {
                    ball_pos.z = std::copysign(half_l - ball_radius, ball_pos.z);
                    ball_vel.z *= -0.72f;
                }
            }
        }
    }
};
