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
    nodes[0].flags = rpHANIMPOPPARENTMATRIX;
    nodes[1].flags = rpHANIMPOPPARENTMATRIX;
    assert(!HierarchyParents(&h, parents));
    return 0;
}
