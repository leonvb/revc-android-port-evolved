#include "common.h"
#include <cassert>

int main()
{
    RpHAnimHierarchy hierarchy = {};
    hierarchy.flags = rpHANIMHIERARCHYLOCALSPACEMATRICES;
    assert(RpHAnimHierarchyGetFlags(&hierarchy) & rpHANIMHIERARCHYLOCALSPACEMATRICES);
    hierarchy.flags = 0;
    assert(!(RpHAnimHierarchyGetFlags(&hierarchy) & rpHANIMHIERARCHYLOCALSPACEMATRICES));
}
