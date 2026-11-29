// Test the actual skeleton traversal and palette rotations without game assets.
#include "common.h"
#include "../src/peds/PedIK.cpp"
#include <cassert>
#include <cmath>

int main()
{
    RpHAnimHierarchy h = {};
    rw::HAnimNodeInfo nodes[8] = {};
    h.numNodes = 8; h.nodeInfo = nodes;
    nodes[0].flags = rpHANIMPUSHPARENTMATRIX;
    nodes[2].flags = rpHANIMPUSHPARENTMATRIX;
    nodes[4].flags = rpHANIMPOPPARENTMATRIX;
    nodes[7].flags = rpHANIMPOPPARENTMATRIX;
    int parents[64]; assert(HierarchyParents(&h, parents));
    assert(parents[0] == -1 && parents[1] == 0 && parents[2] == 1);
    assert(parents[3] == 2 && parents[4] == 3);
    assert(parents[5] == 1 && parents[6] == 5 && parents[7] == 6);
    assert(Descendant(parents, 4, 2) && !Descendant(parents, 5, 2));
    RwMatrix m[8] = {};
    for (int i = 0; i < 8; ++i) {
        m[i].right.x = 1; m[i].up.y = 1; m[i].at.z = 1;
        m[i].pos.x = float(i);
    }
    assert(Unscaled(m[1]));
    m[1].right.x = 2; assert(!Unscaled(m[1])); m[1].right.x = 1;
    m[1].right.x = -1; assert(!Unscaled(m[1])); m[1].right.x = 1;
    Rotation rot;
    assert(!RotationBetween(Vec(), Vec(0,1,0), rot));
    assert(!RotationBetween(Vec(1,0,0), Vec(-1,0,0), rot));
    assert(RotationBetween(Vec(1,0,0), Vec(0,1,0), rot));
    RotateTree(m, 8, parents, 2, Vec(2,0,0), rot);
    assert(std::fabs(m[3].pos.x - 2) < 0.0001f && std::fabs(m[3].pos.y - 1) < 0.0001f);
    assert(std::fabs(m[4].pos.y - 2) < 0.0001f);
    assert(m[5].pos.x == 5 && m[5].pos.y == 0);
    assert(std::fabs(m[2].right.y - 1) < 0.0001f);

    // Exercise the same palette application used in the renderer with a
    // realistic straight standing leg on a small step/slope.
    for (int i = 0; i < 8; ++i) {
        m[i] = RwMatrix();
        m[i].right.x = 1; m[i].up.y = 1; m[i].at.z = 1;
    }
    m[2].pos.z = 1.0f; m[3].pos.z = 0.5f; m[4].pos.z = 0.0f;
    m[5].pos.x = 3.0f;
    assert(ApplyLeg(m, 8, parents, 2, 3, 4, Vec(0,0,0.1f), Vec(0,1,0)));
    assert(std::fabs(m[4].pos.z - 0.1f) < 0.0001f);
    assert(m[3].pos.y > 0 && m[5].pos.x == 3.0f);
    assert(std::fabs(Length(V(m[3].pos)-V(m[2].pos))-0.5f) < 0.0001f);
    assert(std::fabs(Length(V(m[4].pos)-V(m[3].pos))-0.5f) < 0.0001f);
    RwMatrix before[8]; memcpy(before, m, sizeof(m));
    assert(!ApplyLeg(m, 8, parents, 2, 3, 4, Vec(0,0,-2), Vec(0,1,0)));
    assert(memcmp(before, m, sizeof(m)) == 0);

    // A shifted pelvis must be rolled back if one chain cannot solve; the
    // other foot still receives its independently reachable correction.
    for (int i = 0; i < 8; ++i) {
        m[i] = RwMatrix();
        m[i].right.x = 1; m[i].up.y = 1; m[i].at.z = 1;
    }
    m[2].pos.z = 1.0f; m[3].pos.z = 0.5f;
    m[5].pos.z = 1.0f; m[6].pos.z = 1.0f; // zero-length upper leg
    FootSample feet[2] = {};
    feet[0].valid = feet[1].valid = true;
    feet[0].blend = feet[1].blend = 1.0f;
    feet[0].offset = 0.1f; feet[1].offset = -0.09f;
    feet[0].filteredNormal = feet[1].filteredNormal = Vec(0,0,1);
    const int hips[2] = {2,5}, knees[2] = {3,6}, ankles[2] = {4,7};
    memcpy(before, m, sizeof(m));
    ApplyFeet(m, before, 8, parents, 1, hips, knees, ankles, feet, Vec(0,1,0), 0.06f);
    assert(m[1].pos.z == before[1].pos.z && m[5].pos.z == before[5].pos.z);
    assert(std::fabs(m[4].pos.z - 0.1f) < 0.0001f);
    assert(memcmp(&m[5], &before[5], sizeof(RwMatrix)) == 0);
    assert(memcmp(&m[6], &before[6], sizeof(RwMatrix)) == 0);
    assert(memcmp(&m[7], &before[7], sizeof(RwMatrix)) == 0);

    // Two working legs: pelvis shift is bounded, the uphill foot reaches its
    // target, and the near-unreachable downhill foot remains unstretched.
    m[6].pos.z = 0.5f;
    feet[0].offset = 0.08f; feet[1].offset = -0.09f;
    // Start from the unmodified base pose after the failed-leg test.
    m[2] = before[2]; m[3] = before[3]; m[4] = before[4];
    memcpy(before, m, sizeof(m));
    ApplyFeet(m, before, 8, parents, 1, hips, knees, ankles, feet, Vec(0,1,0), 0.06f);
    assert(std::fabs(m[1].pos.z + 0.06f) < 0.0001f);
    assert(std::fabs(m[4].pos.z - 0.08f) < 0.0001f);
    assert(std::fabs(Length(V(m[7].pos)-V(m[6].pos))-0.5f) < 0.0001f);
    assert(m[7].pos.z > -0.09f && m[7].pos.z < -0.05f);
    memcpy(m, before, sizeof(m));
    feet[0].blend = 0.0f; // a swinging foot must not drag the pelvis down
    ApplyFeet(m, before, 8, parents, 1, hips, knees, ankles, feet, Vec(0,1,0), 0.06f);
    assert(m[1].pos.z == before[1].pos.z);

    // Regression from player diagnostics: both ground hits succeeded while
    // the downhill idle foot was incorrectly faded out at H=-0.20.
    FootSample slope[2] = {};
    Vec animatedAnkles[2] = {Vec(0,0,0), Vec(0.4f,0,0)};
    for (int i = 0; i < 2; ++i) {
        slope[i].valid = true; slope[i].sampledAt = 1000;
        slope[i].samplePos = animatedAnkles[i];
        slope[i].normal = Vec(0, 0.39191836f, 0.92f);
        slope[i].filteredNormal = Vec(0,0,1);
    }
    slope[0].ground = -0.11f; slope[1].ground = -0.20f;
    float slopeClearance[2] = {0.06f, 0.06f}; bool slopeCalibrated = false;
    for (int i = 0; i < 120; ++i) UpdateFeet(slope, animatedAnkles, animatedAnkles, 1000, 1.0f/60.0f, true, slopeClearance, slopeCalibrated);
    assert(PlantedIdle(slope, true));
    assert(slope[0].blend > 0.99f && slope[1].blend > 0.99f);
    assert(std::fabs(slope[0].offset + 0.05f) < 0.001f);
    assert(std::fabs(slope[1].offset + 0.14f) < 0.001f);
    for (int i = 0; i < 8; ++i) {
        m[i] = RwMatrix();
        m[i].right.x = 1; m[i].up.y = 1; m[i].at.z = 1;
    }
    m[2].pos.z = m[5].pos.z = 1.0f;
    m[3].pos.z = m[6].pos.z = 0.5f;
    m[5].pos.x = m[6].pos.x = m[7].pos.x = 0.4f;
    memcpy(before, m, sizeof(m));
    ApplyFeet(m, before, 8, parents, 1, hips, knees, ankles, slope, Vec(0,1,0), 0.12f);
    assert(std::fabs(m[1].pos.z + 0.12f) < 0.0001f);
    assert(std::fabs(m[4].pos.z + 0.05f) < 0.001f);
    assert(m[7].pos.z < -0.11f && m[7].pos.z > -0.14f);
    assert(std::fabs(Length(V(m[7].pos)-V(m[6].pos))-0.5f) < 0.0001f);
    assert(m[0].pos.z == before[0].pos.z); // no logical/root matrix shift

    // Missing or stale samples and walk poses never use the idle exception.
    assert(!PlantedIdle(slope, false));
    slope[1].valid = false;
    assert(!PlantedIdle(slope, true));
    slope[1].valid = true;
    UpdateFeet(slope, animatedAnkles, animatedAnkles, 1200, 1.0f/60.0f, true, slopeClearance, slopeCalibrated);
    assert(!slope[0].valid && !slope[1].valid && !PlantedIdle(slope, true));

    const int fps[] = {30, 60, 120};
    float idleOffset[3], walkOffset[3];
    for (int rate = 0; rate < 3; ++rate) {
        FootSample idle[2] = {}, walk[2] = {};
        for (int i = 0; i < 2; ++i) {
            idle[i].valid = walk[i].valid = true;
            idle[i].sampledAt = walk[i].sampledAt = 1000;
            idle[i].samplePos = walk[i].samplePos = animatedAnkles[i];
            idle[i].normal = walk[i].normal = Vec(0, 0.39191836f, 0.92f);
            idle[i].ground = walk[i].ground = i ? -0.20f : -0.11f;
        }
        float idleClearance[2] = {0.06f, 0.06f}, walkClearance[2] = {0.06f, 0.06f};
        bool idleCalibrated = false, walkCalibrated = false;
        for (int i = 0; i < fps[rate]; ++i) {
            UpdateFeet(idle, animatedAnkles, animatedAnkles, 1000, 1.0f/fps[rate], true, idleClearance, idleCalibrated);
            UpdateFeet(walk, animatedAnkles, animatedAnkles, 1000, 1.0f/fps[rate], false, walkClearance, walkCalibrated);
        }
        idleOffset[rate] = idle[1].offset;
        walkOffset[rate] = walk[1].offset;
        assert(idle[1].blend > 0.99f && std::fabs(idleOffset[rate] + 0.14f) < 0.001f);
        assert(walk[1].blend == 0 && walkOffset[rate] == 0);
    }
    assert(std::fabs(idleOffset[0] - idleOffset[2]) < 0.0001f);

    // The user's flat-ground screenshot had ankle clearances of 0.18 and 0.14.
    // Learning the base pose must leave both feet at their stock idle height.
    FootCache calibrated = {};
    ResetCache(calibrated, false, 123, &h, 7, 3, 1);
    Vec flatAnkles[2] = {Vec(0,0,0.18f), Vec(0.4f,0,0.14f)};
    for (int i = 0; i < 2; ++i) {
        calibrated.feet[i].valid = true;
        calibrated.feet[i].sampledAt = 1000;
        calibrated.feet[i].samplePos = flatAnkles[i];
        calibrated.feet[i].normal = Vec(0,0,1);
        calibrated.feet[i].filteredNormal = Vec(0,0,1);
    }
    for (int i = 0; i < 60; ++i)
        UpdateFeet(calibrated.feet, flatAnkles, flatAnkles, 1000, 1.0f/60.0f, true,
                   calibrated.clearance, calibrated.calibrated);
    assert(calibrated.calibrated);
    assert(std::fabs(calibrated.clearance[0]-0.18f) < 0.0001f);
    assert(std::fabs(calibrated.clearance[1]-0.14f) < 0.0001f);
    assert(std::fabs(calibrated.feet[0].offset) < 0.0001f && std::fabs(calibrated.feet[1].offset) < 0.0001f);
    ResetCache(calibrated, true, 123, &h, 7, 0, 2);
    assert(calibrated.calibrated && std::fabs(calibrated.clearance[0]-0.18f) < 0.0001f);
    assert(!calibrated.feet[0].valid && !calibrated.feet[1].valid);

    // Walking uphill: the forward probes see higher ground, so a planted
    // leading foot is raised, while a truly lifted foot still fades out.
    Vec walkProbes[2] = {GroundProbe(flatAnkles[0], Vec(0,1,0), true), GroundProbe(flatAnkles[1], Vec(0,1,0), true)};
    for (int i = 0; i < 2; ++i) {
        calibrated.feet[i].valid = true; calibrated.feet[i].sampledAt = 1000;
        calibrated.feet[i].samplePos = walkProbes[i];
        calibrated.feet[i].normal = Vec(0,-0.39191836f,0.92f);
        calibrated.feet[i].ground = 0.08f;
    }
    for (int i = 0; i < 60; ++i)
        UpdateFeet(calibrated.feet, flatAnkles, walkProbes, 1000, 1.0f/60.0f, false,
                   calibrated.clearance, calibrated.calibrated);
    assert(calibrated.feet[0].offset > 0.075f && calibrated.feet[1].offset > 0.075f);
    assert(ContactWeight(0.40f, 0.08f, 0.14f, false) == 0.0f);
    ResetCache(calibrated, false, 123, &h, 8, 3, 3);
    assert(!calibrated.calibrated && std::fabs(calibrated.clearance[0]-0.14f) < 0.0001f);

    // Safety invalidation keeps only calibration; destruction must forget it.
    gFeet[0] = calibrated; gFeet[0].calibrated = true; gFeet[0].feet[0].valid = true;
    Invalidate(&h);
    assert(gFeet[0].calibrated && !gFeet[0].feet[0].valid && gFeet[0].anim == -1);
    Invalidate(&h, true);
    assert(!gFeet[0].clump && !gFeet[0].calibrated);

    nodes[0].flags = rpHANIMPOPPARENTMATRIX;
    nodes[1].flags = rpHANIMPOPPARENTMATRIX;
    assert(!HierarchyParents(&h, parents));
    return 0;
}
