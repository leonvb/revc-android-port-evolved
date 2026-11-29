#include "common.h"
#include "ModernConfig.h"
#include "ModernFrameRate.h"
#include <chrono>

#ifdef MODERN_FEATURES

static_assert((int)MODERN_FPS_30 == (int)ModernFrameRate::FPS30 &&
	(int)MODERN_FPS_60 == (int)ModernFrameRate::FPS60 &&
	(int)MODERN_FPS_90 == (int)ModernFrameRate::FPS90 &&
	(int)MODERN_FPS_120 == (int)ModernFrameRate::FPS120 &&
	(int)MODERN_FPS_NATIVE == (int)ModernFrameRate::UNCAPPED &&
	(int)MODERN_FPS_COUNT == (int)ModernFrameRate::COUNT, "Frame rate save indices must remain stable");

#include "Frontend.h"
#include "Camera.h"
#include "PlayerPed.h"
#include "Pad.h"
#include "Replay.h"
#include "Record.h"
#include "CutsceneMgr.h"
#include "Timer.h"
#include "skeleton.h"

#if defined ANDROID
#include "JavaWrapper.h"
#endif

bool
CModernConfig::IsModernAimActive()
{
#ifdef PC_PLAYER_CONTROLS
	if (!m_bMasterEnable || m_nAimMode == MODERN_AIM_CLASSIC ||
	    CTimer::GetIsPaused() || CReplay::IsPlayingBack() || CRecordDataForGame::IsPlayingBack() || CCutsceneMgr::IsCutsceneProcessing() ||
	    TheCamera.WhoIsInControlOfTheCamera != CAMCONTROL_GAME || TheCamera.m_WideScreenOn)
		return false;
	CPlayerPed *player = FindPlayerPed();
	CPad *pad = CPad::GetPad(0);
	if (!player || TheCamera.pTargetEntity != player || player->bInVehicle || player->m_attachedTo || !player->IsPedInControl() ||
	    pad->ArePlayerControlsDisabled() || !pad->GetTarget() || pad->GetLookBehindForPed() ||
	    TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_FOLLOWPED)
		return false;
	eWeaponType weapon = player->GetWeapon()->m_eWeaponType;
	return (weapon >= WEAPONTYPE_COLT45 && weapon <= WEAPONTYPE_RUGER) ||
		weapon == WEAPONTYPE_M60 || weapon == WEAPONTYPE_MINIGUN || weapon == WEAPONTYPE_FLAMETHROWER;
#else
	return false;
#endif
}

int8 CModernConfig::m_nPreset = MODERN_PRESET_CLASSIC;
int8 CModernConfig::m_bMasterEnable = 0;

int8 CModernConfig::m_nFrameRate = MODERN_FPS_30;

int8 CModernConfig::m_bHighFpsPhysicsFix = 0;
int8 CModernConfig::m_nDrivingStyle = MODERN_DRIVING_CLASSIC;
int8 CModernConfig::m_bMidAirControl = 0;

int8 CModernConfig::m_nGpsRouteMode = MODERN_GPS_OFF;
int8 CModernConfig::m_bAutosave = 0;
int8 CModernConfig::m_bFastInteriorFades = 0;

int8 CModernConfig::m_bModernVehicleCam = 0;
int8 CModernConfig::m_nAimMode = MODERN_AIM_CLASSIC;
int8 CModernConfig::m_nAimMagnetism = MODERN_MAGNETISM_OFF;
int8 CModernConfig::m_bRightShoulder = 1;
int8 CModernConfig::m_bWeaponRadioWheels = 0;
float CModernConfig::m_fVehCamAutoCenterDelay = 1.75f;

int8 CModernConfig::m_nHapticsIntensity = MODERN_HAPTICS_OFF;
int8 CModernConfig::m_nGyroAimMode = MODERN_GYRO_OFF;
float CModernConfig::m_fGyroSensitivity = 1.0f;

int8 CModernConfig::m_bFootIK = 0;

int8
CModernConfig::ParseFootIKSetting(const char *text)
{
	int value;
	return ModernFrameRate::ParseInteger(text, value) ? NormalizeFootIKSetting(value) : 0;
}

int8 CModernConfig::m_bHoldToSprint = 0;
int8 CModernConfig::m_bSwimming = 0;
int8 CModernConfig::m_bLedgeMantling = 0;
float CModernConfig::m_fMaxMantleHeight = 2.15f;

void
CModernConfig::ResetToClassicDefaults()
{
	m_nPreset = MODERN_PRESET_CLASSIC;
	m_bMasterEnable = 0;

	m_bHighFpsPhysicsFix = 0;
	m_nDrivingStyle = MODERN_DRIVING_CLASSIC;
	m_bMidAirControl = 0;

	m_nGpsRouteMode = MODERN_GPS_OFF;
	m_bAutosave = 0;
	m_bFastInteriorFades = 0;

	m_bModernVehicleCam = 0;
	m_nAimMode = MODERN_AIM_CLASSIC;
	m_nAimMagnetism = MODERN_MAGNETISM_OFF;
	m_bRightShoulder = 1;
	m_bWeaponRadioWheels = 0;
	m_fVehCamAutoCenterDelay = 1.75f;

	m_nHapticsIntensity = MODERN_HAPTICS_OFF;
	m_nGyroAimMode = MODERN_GYRO_OFF;
	m_fGyroSensitivity = 1.0f;

	m_bHoldToSprint = 0;
	m_bSwimming = 0;
	m_bLedgeMantling = 0;
	m_fMaxMantleHeight = 2.15f;

	ApplyFrameRateSettings();
}

void
CModernConfig::ApplyPreset(int8 preset)
{
	if (preset == MODERN_PRESET_CLASSIC) {
		ResetToClassicDefaults();
		return;
	}

	if (preset == MODERN_PRESET_MODERN) {
		m_nPreset = MODERN_PRESET_MODERN;
		m_bMasterEnable = 1;

		m_bHighFpsPhysicsFix = 1;
		m_nDrivingStyle = MODERN_DRIVING_MODERN;
		m_bMidAirControl = 1;

		m_nGpsRouteMode = MODERN_GPS_IN_VEHICLE;
		m_bAutosave = 1;
		m_bFastInteriorFades = 1;

		m_bModernVehicleCam = 1;
#if defined(ANDROID) || defined(GTA_HANDHELD)
		m_nAimMode = MODERN_AIM_ASSISTED;
#else
		m_nAimMode = MODERN_AIM_FREE;
#endif
		m_nAimMagnetism = MODERN_MAGNETISM_MEDIUM;
		m_bRightShoulder = 1;
		m_bWeaponRadioWheels = 1;
		m_fVehCamAutoCenterDelay = 1.75f;

		m_nHapticsIntensity = MODERN_HAPTICS_FULL;
		m_nGyroAimMode = MODERN_GYRO_ADS_ONLY;
		m_fGyroSensitivity = 1.0f;

		m_bHoldToSprint = 1;
		m_bSwimming = 1;
		m_bLedgeMantling = 1;
		m_fMaxMantleHeight = 2.15f;

		ApplyFrameRateSettings();
	} else {
		m_nPreset = MODERN_PRESET_CUSTOM;
		ApplyFrameRateSettings();
	}
}

void
CModernConfig::MarkCustomPresetIfNeeded()
{
	m_nPreset = MODERN_PRESET_CUSTOM;
}

void
CModernConfig::ClampValues()
{
	if (m_nPreset < MODERN_PRESET_CLASSIC || m_nPreset > MODERN_PRESET_CUSTOM)
		m_nPreset = MODERN_PRESET_CLASSIC;
	m_bMasterEnable = m_bMasterEnable ? 1 : 0;

	if (m_nFrameRate < MODERN_FPS_30 || m_nFrameRate >= MODERN_FPS_COUNT)
		m_nFrameRate = MODERN_FPS_30;

	m_bHighFpsPhysicsFix = m_bHighFpsPhysicsFix ? 1 : 0;
	if (m_nDrivingStyle < MODERN_DRIVING_CLASSIC || m_nDrivingStyle > MODERN_DRIVING_MODERN)
		m_nDrivingStyle = MODERN_DRIVING_CLASSIC;
	m_bMidAirControl = m_bMidAirControl ? 1 : 0;

	if (m_nGpsRouteMode < MODERN_GPS_OFF || m_nGpsRouteMode > MODERN_GPS_ALWAYS)
		m_nGpsRouteMode = MODERN_GPS_OFF;
	m_bAutosave = m_bAutosave ? 1 : 0;
	m_bFastInteriorFades = m_bFastInteriorFades ? 1 : 0;

	m_bModernVehicleCam = m_bModernVehicleCam ? 1 : 0;
	if (m_nAimMode < MODERN_AIM_CLASSIC || m_nAimMode > MODERN_AIM_ASSISTED)
		m_nAimMode = MODERN_AIM_CLASSIC;
	if (m_nAimMagnetism < MODERN_MAGNETISM_OFF || m_nAimMagnetism > MODERN_MAGNETISM_HIGH)
		m_nAimMagnetism = MODERN_MAGNETISM_OFF;
	m_bRightShoulder = m_bRightShoulder ? 1 : 0;
	m_bWeaponRadioWheels = m_bWeaponRadioWheels ? 1 : 0;
	if (m_fVehCamAutoCenterDelay < 0.25f) m_fVehCamAutoCenterDelay = 0.25f;
	if (m_fVehCamAutoCenterDelay > 10.0f) m_fVehCamAutoCenterDelay = 10.0f;

	if (m_nHapticsIntensity < MODERN_HAPTICS_OFF || m_nHapticsIntensity > MODERN_HAPTICS_FULL)
		m_nHapticsIntensity = MODERN_HAPTICS_OFF;
	if (m_nGyroAimMode < MODERN_GYRO_OFF || m_nGyroAimMode > MODERN_GYRO_ALWAYS)
		m_nGyroAimMode = MODERN_GYRO_OFF;
	if (m_fGyroSensitivity < 0.1f) m_fGyroSensitivity = 0.1f;
	if (m_fGyroSensitivity > 5.0f) m_fGyroSensitivity = 5.0f;

	m_bHoldToSprint = m_bHoldToSprint ? 1 : 0;
	m_bFootIK = NormalizeFootIKSetting(m_bFootIK);
	m_bSwimming = m_bSwimming ? 1 : 0;
	m_bLedgeMantling = m_bLedgeMantling ? 1 : 0;
	if (m_fMaxMantleHeight < 0.6f) m_fMaxMantleHeight = 0.6f;
	if (m_fMaxMantleHeight > 4.0f) m_fMaxMantleHeight = 4.0f;
}

int32
CModernConfig::GetTargetFpsValue()
{
	return ModernFrameRate::Hertz(m_nFrameRate);
}

bool
CModernConfig::ShouldFrameLimitGameplay()
{
	return GetTargetFpsValue() > 0;
}

static bool
ModernFrameReady(int hz)
{
	static ModernFrameRate::Pacer pacer;
	const int64_t now = std::chrono::duration_cast<std::chrono::nanoseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count();
	return pacer.Ready(now, hz);
}

bool
CModernConfig::ShouldRenderFrame()
{
	return ModernFrameReady(ModernFrameRate::EffectiveHertz(m_nFrameRate, FrontEndMenuManager.m_bMenuActive));
}

bool
CModernConfig::ShouldRenderMenuFrame()
{
	return ModernFrameReady(30);
}

bool
CModernConfig::ShouldWaitVSyncInGameplay()
{
#ifdef LEGACY_MENU_OPTIONS
	return FrontEndMenuManager.m_PrefsVsync != 0;
#else
	// On backends without a VSync setting retain their established behavior.
	return GetTargetFpsValue() > 0;
#endif
}

void
CModernConfig::ApplyFrameRateSettings()
{
	ClampValues();
	int32 targetFps = GetTargetFpsValue();
	// Compatibility projection for old code/settings; never used as the
	// authoritative gameplay limit in Modern builds.
	FrontEndMenuManager.m_PrefsFrameLimiter = targetFps > 0;
	RsGlobal.maxFPS = targetFps > 0 ? targetFps : 240;
#if defined ANDROID
	// A display mode request is only a hint, not a promise or software cap.
	CJavaWrapper::SetTargetRefreshRate(targetFps);
#endif
}

#endif // MODERN_FEATURES
