#!/usr/bin/env python3
"""Integration guards; geometry/hierarchy tests exercise code, not device behavior."""
from pathlib import Path
r = Path(__file__).resolve().parents[1]
read = lambda p: (r / p).read_text(encoding='utf-8')
ped = read('src/peds/Ped.cpp')
ik = read('src/peds/PedIK.cpp')
config = read('src/core/ModernConfig.cpp')
ini = read('src/core/re3.cpp')
menu = read('src/core/MenuScreensCustom.cpp')
header = read('src/peds/PedIK.h')
render = ped.split('CPed::Render(void)', 1)[1].split('CPed::CheckAroundForPossibleCollisions', 1)[0]
assert render.index('CFootIKRenderScope footIK(this);') < render.index('CEntity::Render();')
assert 'CFootIKRenderScope::Forget(this);' in ped
assert 'memcpy(m_matrices, m_saved, m_count * sizeof(RwMatrix))' in ik
assert 'VALIDATE_SIZE(CPedIK, 0x28)' in header
assert 'int8 CModernConfig::m_bFootIK = 0;' in config
assert 'modernFps.has("FootIK")' in ini and 'StoreIni("Modern", "FootIK"' in ini
assert 'FOOT_IK_SELECTOR' in menu and 'FootIKAfterChange' in menu
assert '"FFI_DBG"' in menu and 'footIKValue <= 2' in ini
assert 'CFootIKRenderScope::DrawDiagnostics();' in read('src/core/main.cpp')
assert 'gDiagnosticFrame != CTimer::GetFrameCounter()' in ik
assert 'm_bFootIK != 2' in ik
for guard in ('GetIsPaused', 'IsPlayingBack', 'IsCutsceneProcessing', 'bInVehicle',
              'bIsInWater', 'bIsInTheAir', 'bIsStanding', 'm_attachedTo',
              'm_pCurrentPhysSurface', 'IsClumpSkinned', 'rpHANIMHIERARCHYLOCALSPACEMATRICES',
              'ANIM_STD_IDLE', 'ANIM_STD_WALK', 'HierarchyParents', 'GroundAllowed',
              'gNpcQueries < 8', 'gPlayerQueried', 'GetTimeInMillisecondsPauseMode'):
    assert guard in ik, guard
print('Foot IK render-only scope, config and safety guards present')
