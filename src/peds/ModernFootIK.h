#ifndef REVC_MODERN_FOOT_IK_H
#define REVC_MODERN_FOOT_IK_H

#include <cmath>

// Allocation-free, engine-independent geometry for the render-only foot IK.
namespace ModernFootIK {
struct Vec {
    float x, y, z;
    Vec() : x(0), y(0), z(0) {}
    Vec(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    Vec operator+(const Vec &v) const { return Vec(x + v.x, y + v.y, z + v.z); }
    Vec operator-(const Vec &v) const { return Vec(x - v.x, y - v.y, z - v.z); }
    Vec operator*(float s) const { return Vec(x*s, y*s, z*s); }
};
inline float Dot(Vec a, Vec b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Vec Cross(Vec a, Vec b) { return Vec(a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x); }
inline float Length(Vec a) { return std::sqrt(Dot(a, a)); }
inline bool Finite(Vec v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
inline float Bound(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
inline bool Normalize(Vec &v) {
    const float n = Length(v);
    if (!std::isfinite(n) || n < 1.0e-5f) return false;
    v = v*(1.0f/n); return true;
}

// Solves a two-link chain in the plane of the animated knee. Reject ambiguous
// bend planes rather than flipping the knee. Joint positions retain their
// original lengths and a small bend even at maximum reach.
inline bool Solve(Vec hip, Vec knee, Vec ankle, Vec target, Vec &outKnee, Vec &outAnkle) {
    if (!Finite(hip) || !Finite(knee) || !Finite(ankle) || !Finite(target)) return false;
    const float upper = Length(knee-hip), lower = Length(ankle-knee);
    if (upper < 0.05f || lower < 0.05f || upper > 1.2f || lower > 1.2f) return false;
    Vec direction = target-hip;
    float distance = Length(direction);
    if (!Normalize(direction)) return false;
    const float minReach = std::fabs(upper-lower) + 0.005f;
    const float maxReach = upper+lower - 0.005f;
    if (distance < minReach || distance > maxReach) return false;
    Vec bend = knee-hip - direction*Dot(knee-hip, direction);
    if (!Normalize(bend)) return false;
    const float along = (upper*upper - lower*lower + distance*distance)/(2.0f*distance);
    const float height2 = upper*upper-along*along;
    if (height2 < 0.0f) return false;
    outKnee = hip + direction*along + bend*std::sqrt(height2);
    outAnkle = target;
    return Finite(outKnee);
}

// The normal must be unit length, upward and walkable; reject bad collision.
inline bool GroundAllowed(Vec normal, float ankleZ, float groundZ, float waterZ, bool hasWater) {
    if (!Finite(normal) || !std::isfinite(ankleZ) || !std::isfinite(groundZ) ||
        (hasWater && !std::isfinite(waterZ))) return false;
    const float n = Length(normal);
    if (n < 0.98f || n > 1.02f || normal.z < 0.8660254f) return false;
    if (groundZ-ankleZ > 0.20f || ankleZ-groundZ > 0.32f) return false;
    return !hasWater || waterZ < groundZ - 0.02f;
}
inline float ContactWeight(float ankleZ, float groundZ) {
    // Fade out as the animated foot lifts. Do not lock a swinging foot.
    return Bound((groundZ + 0.20f - ankleZ)/0.12f, 0.0f, 1.0f);
}
inline float Smooth(float value, float target, float dt, float rate) {
    if (!std::isfinite(value) || !std::isfinite(target) || !std::isfinite(dt) || dt <= 0.0f) return value;
    dt = Bound(dt, 0.0f, 0.1f);
    return value + (target-value)*(1.0f - std::exp(-rate*dt));
}
}
#endif
