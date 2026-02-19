#pragma once
#include <cstdint>

// Include the dump files from the user's specified location
#include "C:/Users/filip/Desktop/output/buttons.hpp"
#include "C:/Users/filip/Desktop/output/client_dll.hpp"
#include "C:/Users/filip/Desktop/output/offsets.hpp"

namespace Offsets {
// Global offsets
using namespace cs2_dumper::offsets::client_dll;
using namespace cs2_dumper::offsets;
constexpr std::ptrdiff_t dwGlobalVars =
    0x20595D0; // Correct offset for map load crash

// Schema offsets aliases
using namespace cs2_dumper::schemas::client_dll::C_BaseEntity;
using namespace cs2_dumper::schemas::client_dll::C_BasePlayerPawn;
using namespace cs2_dumper::schemas::client_dll::CCSPlayerController;
using namespace cs2_dumper::schemas::client_dll::C_BaseModelEntity;
using namespace cs2_dumper::schemas::client_dll::CSkeletonInstance;
using namespace cs2_dumper::schemas::client_dll::C_CSPlayerPawn;

// m_entitySpottedState offset needs to be accurate
// Based on dump analysis:
constexpr std::ptrdiff_t m_entitySpottedState = 0x26E0; // From client_dll.hpp
constexpr std::ptrdiff_t m_bSpottedByMask = 0xC;
constexpr std::ptrdiff_t m_iIDEntIndex = 0x3EAC;
constexpr std::ptrdiff_t m_fFlags = 0x400;        // Corrected to 0x400
constexpr std::ptrdiff_t m_iTeamNum = 0x3F3;      // Corrected to 0x3F3
constexpr std::ptrdiff_t m_vecViewOffset = 0xD58; // Corrected to 0xD58
constexpr std::ptrdiff_t m_vOldOrigin = 0x1588;   // Corrected to 0x1588

// V10 Offsets
constexpr std::ptrdiff_t m_iszPlayerName =
    0x6F8; // Correct name for players/bots
constexpr std::ptrdiff_t m_pWeaponServices = 0x13D8;
constexpr std::ptrdiff_t m_hActiveWeapon = 0x60;

// Skin Changer Offsets
constexpr std::ptrdiff_t m_AttributeManager = 0x1378;
constexpr std::ptrdiff_t m_Item = 0x50;
constexpr std::ptrdiff_t m_iItemDefinitionIndex = 0x1BA;

// Button aliases
constexpr std::ptrdiff_t dwForceAttack = cs2_dumper::buttons::attack;
constexpr std::ptrdiff_t dwForceJump = cs2_dumper::buttons::jump;

// V7 Fixes
constexpr std::ptrdiff_t m_flFlashDuration = 0x1358;
constexpr std::ptrdiff_t m_flFlashMaxAlpha = 0x15F4;

// Grenade offsets
constexpr std::ptrdiff_t m_nSmokeEffectTickBegin = 0x1450;
constexpr std::ptrdiff_t m_nFireEffectTickBegin = 0x184C;

// V30/V31 New Offsets
constexpr std::ptrdiff_t m_pCameraServices = 0x1410;
constexpr std::ptrdiff_t m_iDesiredFOV = 0x78C;
constexpr std::ptrdiff_t m_flViewmodelFOV = 0x2424;
constexpr std::ptrdiff_t m_clrRender = 0xB80;
constexpr std::ptrdiff_t m_iShotsFired = 0x270C;

// V33 New Offsets
constexpr std::ptrdiff_t dwPlantedC4 = 0x23120B0;
constexpr std::ptrdiff_t m_bBombTicking = 0x1170;
constexpr std::ptrdiff_t m_nBombSite = 0x1174;
constexpr std::ptrdiff_t m_flC4Blow = 0x11A0;
constexpr std::ptrdiff_t m_bBeingDefused = 0x11AC;
constexpr std::ptrdiff_t m_flDefuseCountDown = 0x11C0;
constexpr std::ptrdiff_t m_hEnvSky = 0x4BC;
} // namespace Offsets
