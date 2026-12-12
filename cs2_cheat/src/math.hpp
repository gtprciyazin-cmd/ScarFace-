#pragma once
#include <cmath>
#include <algorithm>
#include <numbers>

struct Vec2 {
    float x{}, y{};
    Vec2 operator+(const Vec2& o) const { return {x+o.x, y+o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x-o.x, y-o.y}; }
    Vec2 operator*(float s)       const { return {x*s,   y*s};   }
    float length() const { return std::sqrt(x*x + y*y); }
};

struct Vec3 {
    float x{}, y{}, z{};
    Vec3 operator+(const Vec3& o) const { return {x+o.x, y+o.y, z+o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x-o.x, y-o.y, z-o.z}; }
    Vec3 operator*(float s)       const { return {x*s,   y*s,   z*s};   }
    Vec3& operator+=(const Vec3& o) { x+=o.x; y+=o.y; z+=o.z; return *this; }
    float length() const { return std::sqrt(x*x + y*y + z*z); }
    float length2d() const { return std::sqrt(x*x + y*y); }
    bool is_zero() const { return x==0.f && y==0.f && z==0.f; }
    bool is_finite() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(z); }
};

struct QAngle {
    float pitch{}, yaw{}, roll{};
};

// Row-major 4x4 view-projection matrix as CS2 stores it.
// Element [row][col] or flat index [row*4 + col].
struct Matrix4x4 {
    float m[4][4]{};
};

static constexpr float kDeg2Rad = std::numbers::pi_v<float> / 180.f;
static constexpr float kRad2Deg = 180.f / std::numbers::pi_v<float>;

inline float normalize_angle(float a) {
    while (a >  180.f) a -= 360.f;
    while (a < -180.f) a += 360.f;
    return a;
}

inline QAngle normalize_angles(QAngle a) {
    a.pitch = normalize_angle(a.pitch);
    a.yaw   = normalize_angle(a.yaw);
    a.roll  = 0.f;
    return a;
}

// Returns {pitch, yaw, 0} to look from `from` toward `to`.
inline QAngle calc_angle(const Vec3& from, const Vec3& to) {
    Vec3 delta = to - from;
    float yaw   = std::atan2(delta.y, delta.x) * kRad2Deg;
    float pitch = std::atan2(-delta.z, delta.length2d()) * kRad2Deg;
    return normalize_angles({pitch, yaw, 0.f});
}

inline float angle_distance(const QAngle& a, const QAngle& b) {
    float dp = normalize_angle(a.pitch - b.pitch);
    float dy = normalize_angle(a.yaw   - b.yaw);
    return std::sqrt(dp*dp + dy*dy);
}

// Linear-interpolate `from` toward `to` with per-frame smooth factor.
// smooth: how many frames to reach target (higher = slower).
inline QAngle smooth_angle(const QAngle& from, const QAngle& to, float smooth) {
    float t = 1.f / std::max(smooth, 1.f);
    return {
        from.pitch + normalize_angle(to.pitch - from.pitch) * t,
        from.yaw   + normalize_angle(to.yaw   - from.yaw)   * t,
        0.f
    };
}

// Projects a 3D world point to 2D screen coordinates using the VP matrix.
// screen_w and screen_h are the render target dimensions.
// Returns false if the point is behind the camera.
inline bool world_to_screen(const Vec3& world, const Matrix4x4& vp,
                             float screen_w, float screen_h,
                             Vec2& out) {
    float w =   vp.m[3][0]*world.x + vp.m[3][1]*world.y + vp.m[3][2]*world.z + vp.m[3][3];
    if (w < 0.001f) return false; // behind camera

    float x_ = vp.m[0][0]*world.x + vp.m[0][1]*world.y + vp.m[0][2]*world.z + vp.m[0][3];
    float y_ = vp.m[1][0]*world.x + vp.m[1][1]*world.y + vp.m[1][2]*world.z + vp.m[1][3];

    out.x = (screen_w * 0.5f) + (x_ / w) * (screen_w  * 0.5f);
    out.y = (screen_h * 0.5f) - (y_ / w) * (screen_h  * 0.5f);
    return true;
}

inline float vec3_distance(const Vec3& a, const Vec3& b) {
    return (a - b).length();
}
