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
    feet[0].offset = 0.1f; feet[1].offset = -0.09f;
    feet[0].filteredNormal = feet[1].filteredNormal = Vec(0,0,1);
    const int hips[2] = {2,5}, knees[2] = {3,6}, ankles[2] = {4,7};
    memcpy(before, m, sizeof(m));
    ApplyFeet(m, before, 8, parents, 1, hips, knees, ankles, feet, Vec(0,1,0));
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
    ApplyFeet(m, before, 8, parents, 1, hips, knees, ankles, feet, Vec(0,1,0));
    assert(std::fabs(m[1].pos.z + 0.06f) < 0.0001f);
    assert(std::fabs(m[4].pos.z - 0.08f) < 0.0001f);
    assert(std::fabs(Length(V(m[7].pos)-V(m[6].pos))-0.5f) < 0.0001f);
    assert(m[7].pos.z > -0.09f && m[7].pos.z < -0.05f);

    nodes[0].flags = rpHANIMPOPPARENTMATRIX;
    nodes[1].flags = rpHANIMPOPPARENTMATRIX;
    assert(!HierarchyParents(&h, parents));
    return 0;
}
