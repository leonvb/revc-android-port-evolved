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

// Solve in the animated knee plane. A nearly straight animated leg has no
// reliable bend plane, so use a supplied forward hint; never guess if it is
// absent or parallel to the leg. Clamp small unreachable corrections to a
// slightly bent reachable pose, while rejecting genuinely distant targets.
inline bool Solve(Vec hip, Vec knee, Vec ankle, Vec target, Vec &outKnee, Vec &outAnkle,
                  Vec bendHint = Vec()) {
    if (!Finite(hip) || !Finite(knee) || !Finite(ankle) || !Finite(target)) return false;
    const float upper = Length(knee-hip), lower = Length(ankle-knee);
    if (upper < 0.05f || lower < 0.05f || upper > 1.2f || lower > 1.2f) return false;
    Vec direction = target-hip;
    float distance = Length(direction);
    if (!Normalize(direction)) return false;
    const float minReach = std::fabs(upper-lower) + 0.005f;
    const float maxReach = upper+lower - 0.001f;
    if (distance < minReach - 0.20f || distance > maxReach + 0.20f) return false;
    distance = Bound(distance, minReach, maxReach);
    Vec baseDirection = ankle-hip;
    if (!Normalize(baseDirection)) return false;
    Vec baseBend = knee-hip - baseDirection*Dot(knee-hip, baseDirection);
    Vec reference = Length(baseBend) < 0.015f ? bendHint : knee-hip;
    Vec bend = reference - direction*Dot(reference, direction);
    if (!Normalize(bend)) return false;
    const float along = (upper*upper - lower*lower + distance*distance)/(2.0f*distance);
    const float height2 = upper*upper-along*along;
    if (height2 < 0.0f) return false;
    outKnee = hip + direction*along + bend*std::sqrt(height2);
    outAnkle = hip + direction*distance;
    return Finite(outKnee) && Finite(outAnkle);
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
// Stable idle has no swing phase. Treat both feet as planted only when both
// independently validated samples are close in height and surface direction.
// Two rays alone cannot prove there is no gap between them.
inline bool IdleSupport(bool idle, bool leftValid, bool rightValid,
                        float leftGround, float rightGround, Vec leftNormal, Vec rightNormal) {
    return idle && leftValid && rightValid && std::isfinite(leftGround) && std::isfinite(rightGround) &&
        Finite(leftNormal) && Finite(rightNormal) &&
        std::fabs(leftGround-rightGround) <= 0.18f && Dot(leftNormal, rightNormal) >= 0.90f;
}
inline float ContactWeight(float ankleZ, float groundZ, float clearance, bool plantedIdle = false) {
    // Compare against the estimated ankle-to-ground clearance, not an assumed
    // shoe size. A genuinely lifted walking foot still fades out.
    return plantedIdle ? 1.0f : Bound((groundZ + clearance + 0.14f - ankleZ)/0.12f, 0.0f, 1.0f);
}
inline bool FlatClearanceSamples(bool idle, bool leftValid, bool rightValid,
                                 float leftGround, float rightGround, Vec leftNormal, Vec rightNormal,
                                 float leftAnkle, float rightAnkle) {
    const float left = leftAnkle-leftGround, right = rightAnkle-rightGround;
    return idle && leftValid && rightValid && Finite(leftNormal) && Finite(rightNormal) &&
        std::isfinite(left) && std::isfinite(right) && std::isfinite(leftGround) && std::isfinite(rightGround) &&
        leftNormal.z >= 0.998f && rightNormal.z >= 0.998f &&
        std::fabs(leftGround-rightGround) <= 0.01f &&
        left >= 0.07f && left <= 0.25f && right >= 0.07f && right <= 0.25f;
}
inline Vec GroundProbe(Vec ankle, Vec forward, bool walking) {
    // A modest forward probe better anticipates uphill ground under the toe.
    // It is still only an approximation of the actual animated sole shape.
    forward.z = 0.0f;
    if (!walking || !Normalize(forward)) return ankle;
    return ankle + forward*0.08f;
}
inline float Smooth(float value, float target, float dt, float rate) {
    if (!std::isfinite(value) || !std::isfinite(target) || !std::isfinite(dt) || dt <= 0.0f) return value;
    dt = Bound(dt, 0.0f, 0.1f);
    return value + (target-value)*(1.0f - std::exp(-rate*dt));
}
}
#endif
