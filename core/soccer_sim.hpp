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
    float ai_kick_
