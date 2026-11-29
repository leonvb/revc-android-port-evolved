#include "../src/peds/ModernFootIK.h"
#include <cassert>
#include <limits>

using namespace ModernFootIK;
static bool near(float a, float b, float e = 0.0001f) { return std::fabs(a-b) < e; }

int main()
{
    Vec hip(0,0,1), knee(0.2f,0,0.5f), ankle(0,0,0), solvedKnee, solvedAnkle;
    assert(Solve(hip, knee, ankle, Vec(0,0,0.10f), solvedKnee, solvedAnkle));
    assert(near(Length(solvedKnee-hip), Length(knee-hip)));
    assert(near(Length(solvedAnkle-solvedKnee), Length(ankle-knee)));
    assert(solvedKnee.x > 0 && near(solvedAnkle.z, 0.10f));
    int solvedCount = 0;
    for (int x = -5; x <= 5; ++x) for (int y = -5; y <= 5; ++y)
        for (int z = -10; z <= 10; ++z) {
            Vec target(x*0.01f, y*0.01f, z*0.01f);
            if (!Solve(hip, knee, ankle, target, solvedKnee, solvedAnkle)) continue;
            ++solvedCount;
            assert(near(Length(solvedKnee-hip), Length(knee-hip)));
            assert(near(Length(solvedAnkle-solvedKnee), Length(ankle-knee)));
            assert(Finite(solvedKnee) && Finite(solvedAnkle));
            assert(Dot(solvedKnee-hip, knee-hip) > 0);
        }
    assert(solvedCount > 1000);
    assert(!Solve(hip, knee, ankle, Vec(0,0,-0.5f), solvedKnee, solvedAnkle));
    assert(!Solve(hip, knee, ankle, hip, solvedKnee, solvedAnkle));
    assert(!Solve(hip, Vec(0,0,0.5f), ankle, Vec(0,0,0.1f), solvedKnee, solvedAnkle));
    // Standing leg, exactly straight: the forward hint gives a stable knee.
    const Vec straightKnee(0,0,0.5f), forward(0,1,0);
    assert(Solve(hip, straightKnee, ankle, Vec(0,0,0.1f), solvedKnee, solvedAnkle, forward));
    assert(solvedKnee.y > 0 && near(Length(solvedKnee-hip), 0.5f));
    assert(near(Length(solvedAnkle-solvedKnee), 0.5f) && near(solvedAnkle.z, 0.1f));
    // A small downward correction is clamped, not discarded or stretched.
    assert(Solve(hip, straightKnee, ankle, Vec(0,0,-0.06f), solvedKnee, solvedAnkle, forward));
    assert(solvedKnee.y > 0 && near(Length(solvedKnee-hip), 0.5f));
    assert(near(Length(solvedAnkle-solvedKnee), 0.5f));
    assert(solvedAnkle.z > -0.06f && solvedAnkle.z < 0.02f);
    assert(!Solve(hip, straightKnee, ankle, Vec(0,0,0.1f), solvedKnee, solvedAnkle, Vec(0,0,1)));
    assert(!Solve(hip, hip, ankle, ankle, solvedKnee, solvedAnkle));
    float nan = std::numeric_limits<float>::quiet_NaN();
    assert(!Solve(hip, knee, ankle, Vec(nan,0,0), solvedKnee, solvedAnkle));
    assert(GroundAllowed(Vec(0,0,1), 0.1f, 0, 0, false));
    assert(!GroundAllowed(Vec(0,0,1), 0.4f, 0, 0, false));
    assert(!GroundAllowed(Vec(0,0,1), 0, 0.25f, 0, false));
    assert(!GroundAllowed(Vec(0.6f,0,0.8f), 0, 0, 0, false));
    assert(!GroundAllowed(Vec(0,0,0), 0, 0, 0, false));
    assert(!GroundAllowed(Vec(0,0,1), 0, 0, 0.1f, true));
    assert(GroundAllowed(Vec(0,0,1), 0, 0, -0.1f, true));
    assert(!GroundAllowed(Vec(nan,0,1), 0, 0, 0, false));
    assert(near(ContactWeight(0.05f, 0, 0.06f), 1));
    assert(near(ContactWeight(0.20f, 0, 0.06f), 0));
    Vec slopeNormal(0, 0.39191836f, 0.92f);
    assert(IdleSupport(true, true, true, -0.11f, -0.20f, slopeNormal, slopeNormal));
    assert(near(ContactWeight(0, -0.20f, 0.06f, true), 1));
    assert(!IdleSupport(false, true, true, -0.11f, -0.20f, slopeNormal, slopeNormal));
    assert(!IdleSupport(true, true, false, -0.11f, -0.20f, slopeNormal, slopeNormal));
    assert(!IdleSupport(true, true, true, 0, -0.19f, slopeNormal, slopeNormal));
    assert(!IdleSupport(true, true, true, 0, 0, Vec(0,0,1), Vec(0.6f,0,0.8f)));
    assert(!IdleSupport(true, true, true, nan, 0, slopeNormal, slopeNormal));
    assert(FlatClearanceSamples(true, true, true, 0, 0, Vec(0,0,1), Vec(0,0,1), 0.18f, 0.14f));
    assert(!FlatClearanceSamples(false, true, true, 0, 0, Vec(0,0,1), Vec(0,0,1), 0.18f, 0.14f));
    assert(!FlatClearanceSamples(true, true, false, 0, 0, Vec(0,0,1), Vec(0,0,1), 0.18f, 0.14f));
    assert(!FlatClearanceSamples(true, true, true, 0, 0, slopeNormal, slopeNormal, 0.18f, 0.14f));
    assert(!FlatClearanceSamples(true, true, true, 0, 0.02f, Vec(0,0,1), Vec(0,0,1), 0.18f, 0.14f));
    assert(!FlatClearanceSamples(true, true, true, 0, 0, Vec(0,0,1), Vec(0,0,1), 0.4f, 0.14f));
    Vec idleProbe = GroundProbe(Vec(1,2,3), Vec(0,2,0), false);
    Vec walkProbe = GroundProbe(Vec(1,2,3), Vec(0,2,0), true);
    assert(near(idleProbe.y, 2.0f) && near(walkProbe.y, 2.08f) && near(walkProbe.z, 3.0f));
    assert(near(GroundProbe(Vec(1,2,3), Vec(), true).y, 2.0f));
    float result[3];
    const int fps[] = {30, 60, 120};
    for (int j = 0; j < 3; ++j) {
        float value = 0;
        for (int i = 0; i < fps[j]; ++i) value = Smooth(value, 1, 1.0f/fps[j], 4);
        result[j] = value;
    }
    assert(near(result[0], result[1])); assert(near(result[1], result[2]));
    assert(near(Smooth(0, 1, 0, 10), 0));
    assert(near(Smooth(0, 1, 100, 10), 1.0f-std::exp(-1.0f)));
    return 0;
}
