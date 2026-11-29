#include "common.h"

#include "Bones.h"
#include "Camera.h"
#include "PedIK.h"
#include "Ped.h"
#include "General.h"
#include "RwHelper.h"

LimbMovementInfo CPedIK::ms_torsoInfo = { DEGTORAD(50.0f), DEGTORAD(-50.0f), DEGTORAD(8.0f), DEGTORAD(45.0f), DEGTORAD(-45.0f), DEGTORAD(5.0f) };
LimbMovementInfo CPedIK::ms_headInfo = { DEGTORAD(90.0f), DEGTORAD(-90.0f), DEGTORAD(15.0f), DEGTORAD(45.0f), DEGTORAD(-45.0f), DEGTORAD(8.0f) };
LimbMovementInfo CPedIK::ms_headRestoreInfo = { DEGTORAD(90.0f), DEGTORAD(-90.0f), DEGTORAD(10.0f), DEGTORAD(45.0f), DEGTORAD(-45.0f), DEGTORAD(5.0f) };
LimbMovementInfo CPedIK::ms_upperArmInfo = { DEGTORAD(5.0f), DEGTORAD(-120.0f), DEGTORAD(20.0f), DEGTORAD(70.0f), DEGTORAD(-70.0f), DEGTORAD(20.0f) };
LimbMovementInfo CPedIK::ms_lowerArmInfo = { DEGTORAD(60.0f), DEGTORAD(0.0f), DEGTORAD(15.0f), DEGTORAD(90.0f), DEGTORAD(-90.0f), DEGTORAD(10.0f) };

const RwV3d XaxisIK = { 1.0f, 0.0f, 0.0f};
const RwV3d YaxisIK = { 0.0f, 1.0f, 0.0f};
const RwV3d ZaxisIK = { 0.0f, 0.0f, 1.0f};

CPedIK::CPedIK(CPed *ped) : m_ped(ped)
{
	assert(ped != nil);
	m_flags = 0;
	m_headOrient.yaw = 0.0f;
	m_headOrient.pitch = 0.0f;
	m_torsoOrient.yaw = 0.0f;
	m_torsoOrient.pitch = 0.0f;
	m_upperArmOrient.yaw = 0.0f;
	m_upperArmOrient.pitch = 0.0f;
	m_lowerArmOrient.yaw = 0.0f;
	m_lowerArmOrient.pitch = 0.0f;
}

inline RwMatrix*
GetBoneMatrix(CPed *ped, int32 bone)
{
	RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
	int idx = RpHAnimIDGetIndex(hier, bone);
	RwMatrix *mats = RpHAnimHierarchyGetMatrixArray(hier);
	return &mats[idx];
}
inline RwMatrix*
GetComponentMatrix(CPed *ped, int32 node)
{
	return GetBoneMatrix(ped, ped->m_pFrames[node]->nodeID);
}

void
CPedIK::RotateTorso(AnimBlendFrameData *node, LimbOrientation *limb, bool changeRoll)
{
	RtQuat *q = &node->hanimFrame->q;
	RtQuatRotate(q, &XaxisIK, RADTODEG(limb->yaw), rwCOMBINEREPLACE);
	RtQuatRotate(q, &ZaxisIK, RADTODEG(limb->pitch), rwCOMBINEPRECONCAT);
	m_ped->bDontAcceptIKLookAts = true;
}

void
CPedIK::GetComponentPosition(RwV3d &pos, uint32 node)
{
	pos = GetComponentMatrix(m_ped, node)->pos;
}

LimbMoveStatus
CPedIK::MoveLimb(LimbOrientation &limb, float targetYaw, float targetPitch, LimbMovementInfo &moveInfo)
{
	LimbMoveStatus result = ONE_ANGLE_COULDNT_BE_SET_EXACTLY;

	// yaw

	if(Abs(limb.yaw-targetYaw) < moveInfo.yawD){
		limb.yaw = targetYaw;
		result = ANGLES_SET_EXACTLY;
	}else{
		if (limb.yaw > targetYaw) {
			limb.yaw -= moveInfo.yawD;
		} else if (limb.yaw < targetYaw) {
			limb.yaw += moveInfo.yawD;
		}
	}

	if (limb.yaw > moveInfo.maxYaw || limb.yaw < moveInfo.minYaw) {
		limb.yaw = Clamp(limb.yaw, moveInfo.minYaw, moveInfo.maxYaw);
		result = ANGLES_SET_TO_MAX;
	}

	// pitch

	if (Abs(limb.pitch - targetPitch) < moveInfo.pitchD){
		limb.pitch = targetPitch;
	}else{
		if (limb.pitch > targetPitch) {
			limb.pitch -= moveInfo.pitchD;
		} else if (limb.pitch < targetPitch) {
			limb.pitch += moveInfo.pitchD;
		}
		result = ONE_ANGLE_COULDNT_BE_SET_EXACTLY;
	}

	if (limb.pitch > moveInfo.maxPitch || limb.pitch < moveInfo.minPitch) {
		limb.pitch = Clamp(limb.pitch, moveInfo.minPitch, moveInfo.maxPitch);
		result = ANGLES_SET_TO_MAX;
	}
	return result;
}

bool
CPedIK::RestoreGunPosn(void)
{
	LimbMoveStatus limbStatus = MoveLimb(m_torsoOrient, 0.0f, 0.0f, ms_torsoInfo);
	RotateTorso(m_ped->m_pFrames[PED_MID], &m_torsoOrient, false);
	return limbStatus == ANGLES_SET_EXACTLY;
}

bool
CPedIK::LookInDirection(float targetYaw, float targetPitch)
{
	bool success = true;
	float yaw, pitch;
	if (!(m_ped->m_pFrames[PED_HEAD]->flag & AnimBlendFrameData::IGNORE_ROTATION)) {
		m_ped->m_pFrames[PED_HEAD]->flag |= AnimBlendFrameData::IGNORE_ROTATION;
		RwMatrix *m = GetComponentMatrix(m_ped, PED_NECK);
		m_headOrient.yaw = Atan2(-m->at.y, -m->at.x);
		m_headOrient.yaw -= m_ped->m_fRotationCur;
		m_headOrient.yaw = CGeneral::LimitRadianAngle(m_headOrient.yaw);
		float up = Clamp(m->up.z, -1.0f, 1.0f);
		m_headOrient.pitch = Atan2(-up, Sqrt(1.0f - SQR(-up)));
	}

	// parent of head is neck
	RwMatrix *m = GetComponentMatrix(m_ped, PED_NECK);
	yaw = CGeneral::LimitRadianAngle(Atan2(-m->at.y, -m->at.x));
	float up = Clamp(m->up.z, -1.0f, 1.0f);
	pitch = Atan2(-up, Sqrt(1.0f - SQR(-up)));
	float headYaw = CGeneral::LimitRadianAngle(targetYaw - (yaw + m_torsoOrient.yaw));
	float headPitch = CGeneral::LimitRadianAngle(targetPitch - pitch) * Cos(Min(Abs(headYaw), HALFPI));

	LimbMoveStatus headStatus = MoveLimb(m_headOrient, headYaw, headPitch, ms_headInfo);
	if (headStatus == ANGLES_SET_TO_MAX)
		success = false;

	if (headStatus != ANGLES_SET_EXACTLY && !(m_flags & LOOKAROUND_HEAD_ONLY))
		if (MoveLimb(m_torsoOrient, CGeneral::LimitRadianAngle(targetYaw-m_ped->m_fRotationCur), targetPitch, ms_torsoInfo))
			success = true;

	// This was RotateHead
	RtQuat *q = &m_ped->m_pFrames[PED_HEAD]->hanimFrame->q;
	RtQuatRotate(q, &ZaxisIK, RADTODEG(m_headOrient.pitch), rwCOMBINEREPLACE);
	RtQuatRotate(q, &XaxisIK, RADTODEG(m_headOrient.yaw), rwCOMBINEPRECONCAT);
	m_ped->bDontAcceptIKLookAts = true;

	if (!(m_flags & LOOKAROUND_HEAD_ONLY))
		RotateTorso(m_ped->m_pFrames[PED_MID], &m_torsoOrient, false);
	return success;
}

bool
CPedIK::LookAtPosition(CVector const &pos)
{
	RwV3d *pedpos = &GetComponentMatrix(m_ped, PED_MID)->pos;
	float yawToFace = CGeneral::GetRadianAngleBetweenPoints(
		pos.x, pos.y,
		pedpos->x, pedpos->y);

	float pitchToFace = CGeneral::GetRadianAngleBetweenPoints(
		// BUG? not using pedpos here
		pos.z, (m_ped->GetPosition() - pos).Magnitude2D(),
		pedpos->z, 0.0f);

	return LookInDirection(yawToFace, pitchToFace);
}

bool
CPedIK::PointGunInDirection(float targetYaw, float targetPitch)
{
	bool result = true;
	bool armPointedToGun = false;
	targetYaw = CGeneral::LimitRadianAngle(targetYaw - m_ped->GetForward().Heading());
	m_flags &= ~GUN_POINTED_SUCCESSFULLY;
	m_flags |= LOOKAROUND_HEAD_ONLY;
	if (m_flags & AIMS_WITH_ARM) {
		armPointedToGun = PointGunInDirectionUsingArm(targetYaw, targetPitch);
		targetYaw = CGeneral::LimitRadianAngle(targetYaw - (m_upperArmOrient.yaw + m_lowerArmOrient.yaw));
	}
	if (armPointedToGun) {
		if (m_flags & AIMS_WITH_ARM && m_torsoOrient.yaw * m_upperArmOrient.yaw < 0.0f)
			MoveLimb(m_torsoOrient, 0.0f, m_torsoOrient.pitch, ms_torsoInfo);
	} else {
		// Unused code
		RwMatrix *matrix;
		float yaw, pitch;
		matrix = RwMatrixCreate();
		*matrix = *GetComponentMatrix(m_ped, PED_CLAVICLER);
		ExtractYawAndPitchWorld(matrix, &yaw, &pitch);
		RwMatrixDestroy(matrix);

		if(m_flags & AIMS_WITH_ARM){
			if(targetPitch > 0.0f)
				targetPitch = Max(targetPitch - Abs(targetYaw), 0.0f);
			else
				targetPitch = Min(targetPitch + Abs(targetYaw), 0.0f);
		}
		LimbMoveStatus status = MoveLimb(m_torsoOrient, targetYaw, targetPitch, ms_torsoInfo);
		if (status == ANGLES_SET_TO_MAX)
			result = false;
		else if (status == ANGLES_SET_EXACTLY)
			m_flags |= GUN_POINTED_SUCCESSFULLY;
	}

	// Game uses index 2 directly, which happens to be identical to BONE_spine
#ifdef FIX_BUGS
	RwMatrix *m = GetBoneMatrix(m_ped, BONE_spine);
#else
	RpHAnimHierarchy* hier = GetAnimHierarchyFromSkinClump(m_ped->GetClump());
	RwMatrix *mats = RpHAnimHierarchyGetMatrixArray(hier);
	RwMatrix *m = &mats[2];
#endif
	RwV3d axis = { 0.0f, 0.0f, 0.0f };
	float axisangle = -CGeneral::LimitRadianAngle(Atan2(-m->at.y, -m->at.x) - m_ped->m_fRotationCur);
	axis.y = -Sin(axisangle);
	axis.z = Cos(axisangle);

	// this was RotateTorso
	RtQuat *q = &m_ped->m_pFrames[PED_MID]->hanimFrame->q;
	RtQuatRotate(q, &axis, RADTODEG(m_torsoOrient.pitch), rwCOMBINEPOSTCONCAT);
	RtQuatRotate(q, &XaxisIK, RADTODEG(m_torsoOrient.yaw), rwCOMBINEPOSTCONCAT);
	m_ped->bDontAcceptIKLookAts = true;

	return result;
}

bool
CPedIK::PointGunInDirectionUsingArm(float targetYaw, float targetPitch)
{
	bool result = false;
	RwMatrix *matrix;
	float yaw, pitch;

	float uaRoll = 45.0f;
	float handRoll = 30.0f;

	matrix = GetComponentMatrix(m_ped, PED_CLAVICLER);
	yaw = CGeneral::LimitRadianAngle(Atan2(matrix->right.y, matrix->right.x) - m_ped->m_fRotationCur);
	pitch = Atan2(matrix->up.z, Sqrt(1.0f - SQR(matrix->up.z)));

	float uaYaw, uaPitch;
	uaYaw = CGeneral::LimitRadianAngle(targetYaw - yaw - DEGTORAD(15.0f));
	uaPitch = CGeneral::LimitRadianAngle(targetPitch - pitch + DEGTORAD(10.0f));
	LimbMoveStatus uaStatus = MoveLimb(m_upperArmOrient, uaYaw, uaPitch, ms_upperArmInfo);
	if (uaStatus == ANGLES_SET_EXACTLY) {
		m_flags |= GUN_POINTED_SUCCESSFULLY;
		result = true;
	}

	if (uaStatus == ANGLES_SET_TO_MAX) {
		float laYaw = uaYaw - m_upperArmOrient.yaw;

		LimbMoveStatus laStatus;
		if (laYaw > 0.0f){
			float rollReduce = laYaw/DEGTORAD(30.0f);
			uaRoll *= 1.0f - Min(rollReduce, 1.0f);
			handRoll *= 1.0f - Min(rollReduce, 1.0f);

			laYaw *= 1.9f;
			laStatus = MoveLimb(m_lowerArmOrient, laYaw, 0.0f, ms_lowerArmInfo);

			// some unused statics here
			float uaPitchAmount = 1.0f - (m_lowerArmOrient.yaw + m_upperArmOrient.yaw) * 0.34f;
			float f1 = ms_upperArmInfo.maxPitch * Max(uaPitchAmount, 0.0f);
			float f2 = 0.2f*m_lowerArmOrient.yaw + m_upperArmOrient.pitch;
			m_upperArmOrient.pitch = Min(f1, f2);
		}else
			laStatus = MoveLimb(m_lowerArmOrient, laYaw, 0.0f, ms_lowerArmInfo);

		if (laStatus == ANGLES_SET_EXACTLY) {
			m_flags |= GUN_POINTED_SUCCESSFULLY;
			result = true;
		}

		// game does this stupidly by going through the clump extension...
		RtQuat *q = &m_ped->m_pFrames[PED_FOREARMR]->hanimFrame->q;
		RtQuatRotate(q, &ZaxisIK, -RADTODEG(m_lowerArmOrient.yaw), rwCOMBINEREPLACE);
		RtQuatRotate(q, &XaxisIK, -RADTODEG(m_lowerArmOrient.pitch), rwCOMBINEPOSTCONCAT);
		m_ped->bDontAcceptIKLookAts = true;
	}

	RtQuat *q = &m_ped->m_pFrames[PED_UPPERARMR]->hanimFrame->q;
	RtQuatRotate(q, &XaxisIK, uaRoll, rwCOMBINEREPLACE);
	RtQuatRotate(q, &YaxisIK, -RADTODEG(m_upperArmOrient.pitch), rwCOMBINEPOSTCONCAT);
	RtQuatRotate(q, &ZaxisIK, -RADTODEG(m_upperArmOrient.yaw+HALFPI), rwCOMBINEPOSTCONCAT);
	m_ped->bDontAcceptIKLookAts = true;

	q = &m_ped->m_pFrames[PED_HANDR]->hanimFrame->q;
	RtQuatRotate(q, &XaxisIK, handRoll, rwCOMBINEPRECONCAT);

	return result;
}

bool
CPedIK::PointGunAtPosition(CVector const& position)
{
	CVector startPoint;
	if (m_ped->GetWeapon()->m_eWeaponType == WEAPONTYPE_SPAS12_SHOTGUN || m_ped->GetWeapon()->m_eWeaponType == WEAPONTYPE_STUBBY_SHOTGUN)
		startPoint = m_ped->GetPosition();
	else {
		RwV3d armPos;
		GetComponentPosition(armPos, PED_UPPERARMR);
		startPoint.x = m_ped->GetPosition().x;
		startPoint.y = m_ped->GetPosition().y;
		startPoint.z = armPos.z;
	}

	return PointGunInDirection(
		CGeneral::GetRadianAngleBetweenPoints(position.x, position.y, startPoint.x, startPoint.y),
		CGeneral::GetRadianAngleBetweenPoints(position.z, Distance2D(m_ped->GetPosition(), position.x, position.y), startPoint.z, 0.0f));
}

bool
CPedIK::RestoreLookAt(void)
{
	bool result = false;
	float yaw, pitch;

	if (m_ped->m_pFrames[PED_HEAD]->flag & AnimBlendFrameData::IGNORE_ROTATION) {
		m_ped->m_pFrames[PED_HEAD]->flag &= (~AnimBlendFrameData::IGNORE_ROTATION);
	} else {
		ExtractYawAndPitchLocalSkinned(m_ped->m_pFrames[PED_HEAD], &yaw, &pitch);
		if (MoveLimb(m_headOrient, yaw, pitch, ms_headRestoreInfo) == ANGLES_SET_EXACTLY)
			result = true;
	}

	// This was RotateHead
	RtQuat *q = &m_ped->m_pFrames[PED_HEAD]->hanimFrame->q;
	RtQuatRotate(q, &XaxisIK, RADTODEG(m_headOrient.yaw), rwCOMBINEREPLACE);
	RtQuatRotate(q, &ZaxisIK, RADTODEG(m_headOrient.pitch), rwCOMBINEPRECONCAT);
	m_ped->bDontAcceptIKLookAts = true;

	if (!(m_flags & LOOKAROUND_HEAD_ONLY))
		MoveLimb(m_torsoOrient, 0.0f, 0.0f, ms_torsoInfo);
	if (!(m_flags & LOOKAROUND_HEAD_ONLY))
		RotateTorso(m_ped->m_pFrames[PED_MID], &m_torsoOrient, false);
	return result;
}

void
CPedIK::ExtractYawAndPitchWorld(RwMatrix *mat, float *yaw, float *pitch)
{
	float f = Clamp(DotProduct(mat->up, CVector(0.0f, 1.0f, 0.0f)), -1.0f, 1.0f);
	*yaw = Acos(f);
	if (mat->up.x > 0.0f) *yaw = -*yaw;

	f = Clamp(DotProduct(mat->right, CVector(0.0f, 0.0f, 1.0f)), -1.0f, 1.0f);
	*pitch = Acos(f);
	if (mat->up.z > 0.0f) *pitch = -*pitch;
}

void
CPedIK::ExtractYawAndPitchLocal(RwMatrix *mat, float *yaw, float *pitch)
{
	float f = Clamp(DotProduct(mat->at, CVector(0.0f, 0.0f, 1.0f)), -1.0f, 1.0f);
	*yaw = Acos(f);
	if (mat->at.y > 0.0f) *yaw = -*yaw;

	f = Clamp(DotProduct(mat->right, CVector(1.0f, 0.0f, 0.0f)), -1.0f, 1.0f);
	*pitch = Acos(f);
	if (mat->up.x > 0.0f) *pitch = -*pitch;
}

void
CPedIK::ExtractYawAndPitchLocalSkinned(AnimBlendFrameData *node, float *yaw, float *pitch)
{
	RwMatrix *mat = RwMatrixCreate();
	RtQuatConvertToMatrix(&node->hanimFrame->q, mat);
	ExtractYawAndPitchLocal(mat, yaw, pitch);
	RwMatrixDestroy(mat);
}

#ifdef MODERN_FEATURES
#include "ModernFootIK.h"
#include "ModernConfig.h"
#include "World.h"
#include "ColPoint.h"
#include "WaterLevel.h"
#include "Game.h"
#include "Timer.h"
#include "Pools.h"
#include "CutsceneMgr.h"
#include "Replay.h"
#include "Record.h"
#include "RpAnimBlend.h"
#include "AnimBlendAssociation.h"
#include "AnimationId.h"
#include "Font.h"
#include "Text.h"
#include "main.h"
#include <cstdio>

namespace {
using namespace ModernFootIK;

// Fixed storage and hard query budget: two queries reserved for the player,
// and up to four NPCs (eight queries) per rendered frame. NPCs are staggered.
// No references to entities are retained or dereferenced by the cache.
struct FootSample {
    bool valid;
    float ground;
    Vec normal, samplePos, filteredNormal;
    float offset, blend;
    uint32 sampledAt;
    // Debug information for the most recent query (no entity pointers retained).
    int sampleStatus;
    float sampleHeight, sampleNormalZ;
};
struct FootCache {
    int32 handle;
    int model;
    const void *clump;
    uint32 seenFrame, seenTime;
    int anim;
    Vec position;
    float pelvisLimit;
    float clearance[2];
    bool calibrated;
    FootSample feet[2];
};
static FootCache gFeet[32];
static uint32 gBudgetFrame = 0;
static int gNpcQueries = 0;
static bool gPlayerQueried = false;
static bool gWasEnabled = false;
static uint32 gDiagnosticFrame = UINT32_MAX;
static char gDiagnostic[5][160];

static void Invalidate(const void *clump, bool forget = false) {
    if (!clump) return;
    for (int i = 0; i < 32; ++i) if (gFeet[i].clump == clump) {
        if (forget) gFeet[i] = FootCache();
        else {
            // Safety gates discard contact state, but retain the model's
            // estimated flat-ground clearance across animation transitions.
            gFeet[i].anim = -1;
            gFeet[i].feet[0] = gFeet[i].feet[1] = FootSample();
        }
    }
}

static Vec V(const RwV3d &v) { return Vec(v.x, v.y, v.z); }
static RwV3d R(Vec v) { RwV3d out = {v.x, v.y, v.z}; return out; }
static bool Descendant(const int *parents, int index, int ancestor) {
    for (int i = index; i >= 0; i = parents[i]) if (i == ancestor) return true;
    return false;
}

static bool HierarchyParents(RpHAnimHierarchy *h, int *parents) {
    int stack[64], top = 0, parent = -1;
    stack[top++] = -1;
    for (int i = 0; i < h->numNodes; ++i) {
        parents[i] = parent;
        int flags = HIERNODEINFO(h)[i].flags;
        if (flags & rpHANIMPUSHPARENTMATRIX) {
            if (top >= 64) return false;
            stack[top++] = parent;
        }
        parent = i;
        if (flags & rpHANIMPOPPARENTMATRIX) {
            if (top <= 0) return false;
            parent = stack[--top];
        }
    }
    return true;
}

static bool Unscaled(const RwMatrix &m) {
    const Vec a = V(m.right), b = V(m.up), c = V(m.at);
    return Finite(a) && Finite(b) && Finite(c) && Finite(V(m.pos)) &&
        std::fabs(Dot(a,a)-1.0f) < 0.08f && std::fabs(Dot(b,b)-1.0f) < 0.08f &&
        std::fabs(Dot(c,c)-1.0f) < 0.08f && std::fabs(Dot(a,b)) < 0.08f &&
        std::fabs(Dot(a,c)) < 0.08f && std::fabs(Dot(b,c)) < 0.08f &&
        Dot(Cross(a,b),c) > 0.92f;
}

struct Rotation { Vec axis; float cosine, sine; };
static bool RotationBetween(Vec from, Vec to, Rotation &r) {
    if (!Normalize(from) || !Normalize(to)) return false;
    r.cosine = Clamp(Dot(from,to), -1.0f, 1.0f);
    Vec cross = Cross(from,to);
    r.sine = Length(cross);
    if (r.cosine < 0.0f) return false; // no sudden 90+ degree joint flips
    if (r.sine < 1.0e-5f) { r.axis = Vec(0,0,1); r.cosine = 1; r.sine = 0; return true; }
    r.axis = cross*(1.0f/r.sine);
    return true;
}
static Vec Rotate(Vec v, const Rotation &r) {
    return v*r.cosine + Cross(r.axis,v)*r.sine + r.axis*(Dot(r.axis,v)*(1.0f-r.cosine));
}
static void RotateTree(RwMatrix *m, int count, const int *parents, int root, Vec pivot, const Rotation &r) {
    for (int i = 0; i < count; ++i) if (Descendant(parents, i, root)) {
        m[i].right = R(Rotate(V(m[i].right), r));
        m[i].up = R(Rotate(V(m[i].up), r));
        m[i].at = R(Rotate(V(m[i].at), r));
        m[i].pos = R(pivot + Rotate(V(m[i].pos)-pivot, r));
    }
}
// Preflight both rotations before changing any matrices. A failed leg leaves
// its palette untouched; an unreachable target may be clamped by Solve.
static bool ApplyLeg(RwMatrix *m, int count, const int *parents, int hip, int knee,
                     int foot, Vec target, Vec bendHint) {
    Vec hp = V(m[hip].pos), kp = V(m[knee].pos), ap = V(m[foot].pos);
    Vec solvedKnee, solvedAnkle;
    if (!Solve(hp, kp, ap, target, solvedKnee, solvedAnkle, bendHint)) return false;
    Rotation upper, lower;
    if (!RotationBetween(kp-hp, solvedKnee-hp, upper)) return false;
    Vec rotatedKnee = hp + Rotate(kp-hp, upper);
    Vec rotatedAnkle = hp + Rotate(ap-hp, upper);
    if (!RotationBetween(rotatedAnkle-rotatedKnee, solvedAnkle-rotatedKnee, lower)) return false;
    RotateTree(m, count, parents, hip, hp, upper);
    RotateTree(m, count, parents, knee, rotatedKnee, lower);
    return true;
}
// If either leg cannot support a pelvis shift, retry from the original pose
// without moving the pelvis so a bad leg cannot suppress the other one.
static void ApplyFeet(RwMatrix *m, const RwMatrix *saved, int count, const int *parents,
                      int pelvis, const int *hip, const int *knee, const int *foot,
                      const FootSample *feet, Vec bendHint, float pelvisLimit) {
    // The higher idle allowance is eased in and out by the cache. Even if the
    // limit is corrupt, never shift the visual pelvis by more than 0.12.
    pelvisLimit = std::isfinite(pelvisLimit) ? Clamp(pelvisLimit, 0.06f, 0.12f) : 0.06f;
    float shift = feet[0].valid && feet[1].valid ?
        Clamp(Min(feet[0].offset, feet[1].offset), -pelvisLimit, 0.0f) : 0.0f;
    // Do not let a swinging or fading-out foot pull the entire body down.
    shift *= Bound((Min(feet[0].blend, feet[1].blend)-0.2f)/0.6f, 0.0f, 1.0f);
    for (int attempt = 0; attempt < 2; ++attempt) {
        if (attempt) { memcpy(m, saved, count*sizeof(RwMatrix)); shift = 0.0f; }
        for (int n = 0; n < count; ++n) if (Descendant(parents, n, pelvis)) m[n].pos.z += shift;
        bool retry = false;
        for (int i = 0; i < 2; ++i) {
            const FootSample &f = feet[i];
            if (!f.valid) continue;
            Vec ap = V(m[foot[i]].pos);
            Vec target = ap + Vec(0,0,f.offset-shift);
            if (std::fabs(f.offset-shift) >= 0.001f &&
                !ApplyLeg(m, count, parents, hip[i], knee[i], foot[i], target, bendHint)) {
                if (shift != 0.0f) { retry = true; break; }
                continue;
            }
            Vec normal = Vec(0,0,1)*(1.0f-f.blend) + f.filteredNormal*f.blend;
            Rotation tilt;
            if (RotationBetween(Vec(0,0,1), normal, tilt))
                RotateTree(m, count, parents, foot[i], V(m[foot[i]].pos), tilt);
        }
        if (!retry) break;
    }
}
static void ResetCache(FootCache &c, bool sameModel, int32 handle, const void *clump,
                       int model, int anim, uint32 frame) {
    const bool calibrated = sameModel && c.calibrated;
    const float left = calibrated ? c.clearance[0] : 0.14f;
    const float right = calibrated ? c.clearance[1] : 0.14f;
    c = FootCache(); c.handle = handle; c.clump = clump;
    c.model = model; c.anim = anim;
    c.calibrated = calibrated; c.clearance[0] = left; c.clearance[1] = right;
    c.pelvisLimit = 0.06f; c.seenFrame = frame - 1;
    c.feet[0].filteredNormal = c.feet[1].filteredNormal = Vec(0,0,1);
}
static FootCache &CacheFor(CPed *ped, int anim, uint32 frame, uint32 now) {
    int32 handle = CPools::GetPedRef(ped);
    int slot = -1, oldest = 0;
    uint32 age = 0;
    for (int i = 0; i < 32; ++i) {
        if (gFeet[i].clump && gFeet[i].handle == handle && gFeet[i].clump == ped->GetClump()) { slot = i; break; }
        uint32 elapsed = frame - gFeet[i].seenFrame;
        if (!gFeet[i].clump) { oldest = i; age = UINT32_MAX; }
        else if (elapsed > age) { oldest = i; age = elapsed; }
    }
    if (slot < 0) slot = oldest;
    FootCache &c = gFeet[slot];
    Vec position = V(ped->GetPosition());
    const bool sameModel = c.handle == handle && c.clump == ped->GetClump() && c.model == ped->GetModelIndex();
    if (!sameModel || c.anim != anim || frame - c.seenFrame > 4 || now - c.seenTime > 200 ||
        Length(position-c.position) > 1.0f) {
        ResetCache(c, sameModel, handle, ped->GetClump(), ped->GetModelIndex(), anim, frame);
    }
    c.position = position; c.seenTime = now;
    return c;
}
static void SampleGround(FootSample &f, Vec ankle, uint32 now) {
    f.valid = false; f.sampleStatus = 1; f.sampleHeight = f.sampleNormalZ = 0.0f;
    CVector from(ankle.x, ankle.y, ankle.z + 0.25f);
    CColPoint hit; CEntity *entity = nil;
    if (!CWorld::ProcessVerticalLine(from, ankle.z-0.35f, hit, entity,
            true, false, false, false, false, false, nil) || !entity) return;
    f.sampleHeight = hit.point.z - ankle.z; f.sampleNormalZ = hit.normal.z;
    if (!IsAreaVisible(entity->m_area)) { f.sampleStatus = 2; return; }
    float water = 0.0f;
    bool hasWater = CWaterLevel::GetWaterLevel(hit.point.x, hit.point.y, hit.point.z + 1.0f, &water, false);
    Vec normal = V(hit.normal);
    if (!GroundAllowed(normal, ankle.z, hit.point.z, water, hasWater)) {
        f.sampleStatus = hasWater && water >= hit.point.z - 0.02f ? 4 : 3;
        return;
    }
    f.sampleStatus = 5;
    f.valid = true; f.ground = hit.point.z; f.normal = normal;
    f.samplePos = ankle; f.sampledAt = now;
}
static bool PlantedIdle(const FootSample *feet, bool idle) {
    return IdleSupport(idle, feet[0].valid, feet[1].valid, feet[0].ground, feet[1].ground,
                       feet[0].normal, feet[1].normal);
}
static void UpdateFeet(FootSample *feet, const Vec *ankles, const Vec *probes, uint32 now, float dt,
                       bool idle, float *clearance, bool &calibrated) {
    // Validate both samples before deciding whether they support a planted idle.
    for (int i = 0; i < 2; ++i)
        if (now-feet[i].sampledAt > 150 || Length(probes[i]-feet[i].samplePos) > 0.25f) feet[i].valid = false;
    if (FlatClearanceSamples(idle, feet[0].valid, feet[1].valid, feet[0].ground, feet[1].ground,
                             feet[0].normal, feet[1].normal, ankles[0].z, ankles[1].z)) {
        for (int i = 0; i < 2; ++i) {
            float measured = ankles[i].z-feet[i].ground;
            clearance[i] = calibrated ? Smooth(clearance[i], measured, dt, 1.0f) : measured;
        }
        calibrated = true;
    }
    bool plantedIdle = PlantedIdle(feet, idle);
    for (int i = 0; i < 2; ++i) {
        FootSample &f = feet[i];
        float weight = f.valid ? ContactWeight(ankles[i].z, f.ground, clearance[i], plantedIdle) : 0.0f;
        f.blend = Smooth(f.blend, weight, dt, 12.0f);
        float goal = f.valid ? Clamp(f.ground + clearance[i] - ankles[i].z, -0.18f, 0.18f) * f.blend : 0.0f;
        f.offset = Smooth(f.offset, goal, dt, 12.0f);
        Vec normal = f.valid ? f.normal : Vec(0,0,1);
        f.filteredNormal.x = Smooth(f.filteredNormal.x, normal.x, dt, 12.0f);
        f.filteredNormal.y = Smooth(f.filteredNormal.y, normal.y, dt, 12.0f);
        f.filteredNormal.z = Smooth(f.filteredNormal.z, normal.z, dt, 12.0f);
    }
}
}

CFootIKRenderScope::CFootIKRenderScope(CPed *ped) : m_matrices(nil), m_count(0)
{
    if (!CModernConfig::m_bFootIK) {
        if (gWasEnabled) {
            for (int i = 0; i < 32; ++i) gFeet[i] = FootCache();
            gWasEnabled = false;
        }
        return;
    }
    gWasEnabled = true;
    if (!ped) return;
    const bool debugPlayer = CModernConfig::m_bFootIK == 2 && ped->IsPlayer();
    if (debugPlayer) {
        gDiagnosticFrame = CTimer::GetFrameCounter();
        memset(gDiagnostic, 0, sizeof(gDiagnostic));
        std::snprintf(gDiagnostic[0], sizeof(gDiagnostic[0]), "FOOT IK: CHECKING");
    }
    if (!ped->m_rwObject || RwObjectGetType(ped->m_rwObject) != rpCLUMP || !ped->bIsVisible ||
        CTimer::GetIsPaused() || CReplay::IsPlayingBack() || CRecordDataForGame::IsPlayingBack() ||
        CCutsceneMgr::IsRunning() || CCutsceneMgr::IsCutsceneProcessing() ||
        ped->bInVehicle || ped->bIsInWater || ped->bIsDrowning || ped->bIsInTheAir ||
        !ped->bIsStanding || ped->m_attachedTo || ped->m_pCurrentPhysSurface ||
        !ped->IsPedInControl() || !CPools::GetPedPool() || !IsClumpSkinned(ped->GetClump())) {
        if (debugPlayer) {
            std::snprintf(gDiagnostic[0], sizeof(gDiagnostic[0]), "FOOT IK: STATE GUARD");
            std::snprintf(gDiagnostic[1], sizeof(gDiagnostic[1]), "STAND %d AIR %d WATER %d VEH %d CONTROL %d",
                int(ped->bIsStanding), int(ped->bIsInTheAir), int(ped->bIsInWater), int(ped->bInVehicle), int(ped->IsPedInControl()));
            std::snprintf(gDiagnostic[2], sizeof(gDiagnostic[2]), "SURFACE %d ATTACH %d VISIBLE %d PAUSED %d",
                int(ped->m_pCurrentPhysSurface != nil), int(ped->m_attachedTo != nil), int(ped->bIsVisible), int(CTimer::GetIsPaused()));
            std::snprintf(gDiagnostic[3], sizeof(gDiagnostic[3]), "SKIN %d CLUMP %d REPLAY %d CUTSCENE %d",
                int(ped->m_rwObject && RwObjectGetType(ped->m_rwObject) == rpCLUMP && IsClumpSkinned(ped->GetClump())),
                int(ped->m_rwObject && RwObjectGetType(ped->m_rwObject) == rpCLUMP),
                int(CReplay::IsPlayingBack() || CRecordDataForGame::IsPlayingBack()),
                int(CCutsceneMgr::IsRunning() || CCutsceneMgr::IsCutsceneProcessing()));
            std::snprintf(gDiagnostic[4], sizeof(gDiagnostic[4]), "DROWNING %d PED POOL %d", int(ped->bIsDrowning), int(CPools::GetPedPool() != nil));
        }
        Invalidate(ped->m_rwObject); return;
    }
    if ((TheCamera.GetPosition()-ped->GetPosition()).MagnitudeSqr() > 18.0f*18.0f) {
        if (debugPlayer) std::snprintf(gDiagnostic[0], sizeof(gDiagnostic[0]), "FOOT IK: CAMERA DISTANCE GUARD");
        Invalidate(ped->m_rwObject); return;
    }
    CAnimBlendAssociation *second = nil;
    float secondBlend = 0.0f;
    CAnimBlendAssociation *anim = RpAnimBlendClumpGetMainAssociation(ped->GetClump(), &second, &secondBlend);
    CAnimBlendAssociation *partial = RpAnimBlendClumpGetMainPartialAssociation(ped->GetClump());
    if (debugPlayer) std::snprintf(gDiagnostic[1], sizeof(gDiagnostic[1]),
        "ANIM %d BLEND %.2f OTHER %.2f PARTIAL %d %.2f",
        anim ? int(anim->animId) : -1, anim ? anim->blendAmount : 0.0f, secondBlend,
        partial ? int(partial->animId) : -1, partial ? partial->blendAmount : 0.0f);
    if (!anim || anim->blendAmount < 0.85f || secondBlend > 0.15f ||
        (partial && partial->blendAmount > 0.15f) ||
        (anim->animId != ANIM_STD_IDLE && anim->animId != ANIM_STD_WALK)) {
        if (debugPlayer) std::snprintf(gDiagnostic[0], sizeof(gDiagnostic[0]), "FOOT IK: ANIMATION GUARD");
        Invalidate(ped->m_rwObject); return;
    }
    RpHAnimHierarchy *h = GetAnimHierarchyFromSkinClump(ped->GetClump());
    if (!h || h->numNodes <= 0 || h->numNodes > 64 || !HIERNODEINFO(h) ||
        (RpHAnimHierarchyGetFlags(h) & rpHANIMHIERARCHYLOCALSPACEMATRICES)) {
        if (debugPlayer) std::snprintf(gDiagnostic[0], sizeof(gDiagnostic[0]), "FOOT IK: HIERARCHY %d NODES %d FLAGS %d",
            int(h != nil), h ? int(h->numNodes) : -1, h ? int(RpHAnimHierarchyGetFlags(h)) : -1);
        Invalidate(ped->m_rwObject); return;
    }
    RwMatrix *m = RpHAnimHierarchyGetMatrixArray(h);
    if (!m) { if (debugPlayer) std::snprintf(gDiagnostic[0], sizeof(gDiagnostic[0]), "FOOT IK: NO MATRICES"); Invalidate(ped->m_rwObject); return; }
    int parent[64]; if (!HierarchyParents(h, parent)) { if (debugPlayer) std::snprintf(gDiagnostic[0], sizeof(gDiagnostic[0]), "FOOT IK: HIERARCHY ORDER"); Invalidate(ped->m_rwObject); return; }
    int pelvis = RpHAnimIDGetIndex(h, BONE_pelvis);
    int hip[2] = { RpHAnimIDGetIndex(h, BONE_l_thigh), RpHAnimIDGetIndex(h, BONE_r_thigh) };
    int knee[2] = { RpHAnimIDGetIndex(h, BONE_l_calf), RpHAnimIDGetIndex(h, BONE_r_calf) };
    int foot[2] = { RpHAnimIDGetIndex(h, BONE_l_foot), RpHAnimIDGetIndex(h, BONE_r_foot) };
    if (pelvis < 0 || pelvis >= h->numNodes) { if (debugPlayer) std::snprintf(gDiagnostic[0], sizeof(gDiagnostic[0]), "FOOT IK: NO PELVIS %d", pelvis); Invalidate(ped->m_rwObject); return; }
    for (int i = 0; i < 2; ++i) {
        if (hip[i] < 0 || hip[i] >= h->numNodes || knee[i] < 0 || knee[i] >= h->numNodes ||
            foot[i] < 0 || foot[i] >= h->numNodes || parent[knee[i]] != hip[i] || parent[foot[i]] != knee[i] ||
            !Descendant(parent, hip[i], pelvis) || !Unscaled(m[hip[i]]) || !Unscaled(m[knee[i]]) || !Unscaled(m[foot[i]])) {
            if (debugPlayer) {
                std::snprintf(gDiagnostic[0], sizeof(gDiagnostic[0]), "FOOT IK: LEG %d SKELETON GUARD", i);
                std::snprintf(gDiagnostic[2], sizeof(gDiagnostic[2]), "NODES %d PELVIS %d HIP %d KNEE %d FOOT %d", h->numNodes, pelvis, hip[i], knee[i], foot[i]);
                if (hip[i] >= 0 && hip[i] < h->numNodes && knee[i] >= 0 && knee[i] < h->numNodes && foot[i] >= 0 && foot[i] < h->numNodes)
                    std::snprintf(gDiagnostic[3], sizeof(gDiagnostic[3]), "PARENTS %d %d DESC %d UNSCALED %d %d %d",
                        parent[knee[i]], parent[foot[i]], int(Descendant(parent, hip[i], pelvis)),
                        int(Unscaled(m[hip[i]])), int(Unscaled(m[knee[i]])), int(Unscaled(m[foot[i]])));
            }
            Invalidate(ped->m_rwObject); return;
        }
    }
    const uint32 frame = CTimer::GetFrameCounter(), now = CTimer::GetTimeInMillisecondsPauseMode();
    if (frame != gBudgetFrame) { gBudgetFrame = frame; gNpcQueries = 0; gPlayerQueried = false; }
    FootCache &cache = CacheFor(ped, anim->animId, frame, now);
    bool update = cache.seenFrame != frame;
    bool query = update && (ped->IsPlayer() ? !gPlayerQueried :
        ((uint32(cache.handle) + frame) % 4 == 0 && gNpcQueries < 8));
    const bool walking = anim->animId == ANIM_STD_WALK;
    Vec ankles[2] = { V(m[foot[0]].pos), V(m[foot[1]].pos) };
    Vec probes[2] = { GroundProbe(ankles[0], V(ped->GetForward()), walking),
                      GroundProbe(ankles[1], V(ped->GetForward()), walking) };
    if (query) {
        if (ped->IsPlayer()) gPlayerQueried = true; else gNpcQueries += 2;
        for (int i = 0; i < 2; ++i) SampleGround(cache.feet[i], probes[i], now);
    }
    if (update) {
        const float dt = CTimer::GetTimeStepInSeconds();
        UpdateFeet(cache.feet, ankles, probes, now, dt, anim->animId == ANIM_STD_IDLE,
                   cache.clearance, cache.calibrated);
        const bool idleSupport = PlantedIdle(cache.feet, anim->animId == ANIM_STD_IDLE);
        cache.pelvisLimit = Smooth(cache.pelvisLimit, idleSupport ? 0.12f : 0.06f, dt, 12.0f);
        cache.seenFrame = frame;
    }
    const bool plantedIdle = PlantedIdle(cache.feet, anim->animId == ANIM_STD_IDLE);
    if (debugPlayer) {
        std::snprintf(gDiagnostic[0], sizeof(gDiagnostic[0]), "FOOT IK: %s IDLE PAIR %d CAL %d", cache.feet[0].valid || cache.feet[1].valid ? "APPLYING" : "NO VALID GROUND", int(plantedIdle), int(cache.calibrated));
        for (int i = 0; i < 2; ++i) {
            const FootSample &f = cache.feet[i];
            std::snprintf(gDiagnostic[2+i], sizeof(gDiagnostic[2+i]), "%c HIT %d VALID %d H %.2f NZ %.2f BASE %.2f OFF %.2f BLEND %.2f",
                i ? 'R' : 'L', f.sampleStatus, int(f.valid), f.sampleHeight, f.sampleNormalZ, cache.clearance[i], f.offset, f.blend);
        }
        std::snprintf(gDiagnostic[4], sizeof(gDiagnostic[4]), "QUERIED %d FRAME %u", int(query), frame);
    }
    if (!cache.feet[0].valid && !cache.feet[1].valid) return;
    // Save the entire palette before modifying any matrix. Restore immediately
    // after the clump draw so hit boxes and gameplay queries see the base pose.
    memcpy(m_saved, m, h->numNodes * sizeof(RwMatrix));
    m_matrices = m; m_count = h->numNodes;
    ApplyFeet(m, m_saved, m_count, parent, pelvis, hip, knee, foot, cache.feet, V(ped->GetForward()), cache.pelvisLimit);
    if (debugPlayer) std::snprintf(gDiagnostic[4], sizeof(gDiagnostic[4]), "MOVED L %.3f R %.3f PELVIS %.3f",
        Length(V(m[foot[0]].pos)-V(m_saved[foot[0]].pos)), Length(V(m[foot[1]].pos)-V(m_saved[foot[1]].pos)),
        m[pelvis].pos.z-m_saved[pelvis].pos.z);
    for (int n = 0; n < m_count; ++n) RwMatrixUpdate(&m[n]);
}

void CFootIKRenderScope::DrawDiagnostics()
{
    if (CModernConfig::m_bFootIK != 2 || CTimer::GetIsPaused()) return;
    CFont::SetPropOn();
    CFont::SetBackgroundOff();
    CFont::SetCentreOff();
    CFont::SetRightJustifyOff();
    CFont::SetJustifyOff();
    CFont::SetWrapx(SCREEN_WIDTH - SCREEN_SCALE_X(10.0f));
    CFont::SetFontStyle(FONT_STANDARD);
    CFont::SetSlant(0.0f);
    CFont::SetAlphaFade(255.0f);
    CFont::SetScale(SCREEN_SCALE_X(0.45f), SCREEN_SCALE_Y(0.8f));
    CFont::SetColor(CRGBA(255, 255, 255, 255));
    CFont::SetDropShadowPosition(2);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    wchar line[160];
    if (gDiagnosticFrame != CTimer::GetFrameCounter()) {
        AsciiToUnicode("FOOT IK: PLAYER NOT RENDERED", line);
        CFont::PrintString(SCREEN_SCALE_X(12.0f), SCREEN_SCALE_Y(22.0f), line);
    } else {
        for (int i = 0; i < 5; ++i) if (gDiagnostic[i][0]) {
            AsciiToUnicode(gDiagnostic[i], line);
            CFont::PrintString(SCREEN_SCALE_X(12.0f), SCREEN_SCALE_Y(22.0f + 15.0f*i), line);
        }
    }
    CFont::SetDropShadowPosition(0);
}

void CFootIKRenderScope::Forget(CPed *ped)
{
    if (ped) Invalidate(ped->m_rwObject, true);
}

void CFootIKRenderScope::Reset()
{
    for (int i = 0; i < 32; ++i) gFeet[i] = FootCache();
    gWasEnabled = false;
    gDiagnosticFrame = UINT32_MAX;
}

CFootIKRenderScope::~CFootIKRenderScope()
{
    if (m_matrices) memcpy(m_matrices, m_saved, m_count * sizeof(RwMatrix));
}
#endif // MODERN_FEATURES
