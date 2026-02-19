#include "aimbot.h"
#include "../features/config.h"
#include "../sdk/offsets.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>

namespace Features {

void RunAimbot(uintptr_t localPlayerPawn, uintptr_t clientBase) {
  if (!Config::Aimbot::Enabled)
    return;
  if (!localPlayerPawn || !clientBase)
    return;

  // On Fire Check
  if (Config::Aimbot::OnFire) {
    // Check if Mouse 1 is held.
    // 0x1 is VK_LBUTTON. Or we can check dwForceAttack (but that might be set
    // by triggerbot). User asked for "when you shoot", usually meaning holding
    // the button.
    if (!(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) {
      // If not firing, return.
      // UNLESS Standalone RCS is on and we are firing?
      // Actually, if OnFire is true, aimbot only works when firing.
      return;
    }
  }

  // Determine Bone ID based on preference
  int boneId = 6; // Head default
  if (Config::Aimbot::BoneHead)
    boneId = 6;
  else if (Config::Aimbot::BoneChest)
    boneId = 4; // Chest/Spine
  else if (Config::Aimbot::BoneLegs)
    boneId = 0; // Pelvis/Legs approx

  float fov = Config::Aimbot::Fov;
  float smooth = Config::Aimbot::Smooth;

  uintptr_t entityList = *(uintptr_t *)(clientBase + Offsets::dwEntityList);
  int localTeam = *(int *)(localPlayerPawn + Offsets::m_iTeamNum);

  Vector3 localEyePos =
      *(Vector3 *)(localPlayerPawn + Offsets::m_vOldOrigin) +
      *(Vector3 *)(localPlayerPawn + Offsets::m_vecViewOffset);
  Vector3 viewAngles = *(Vector3 *)(clientBase + Offsets::dwViewAngles);

  Vector3 aimPunch = {0, 0, 0};
  // Always read aim punch for RCS
  aimPunch = *(Vector3 *)(localPlayerPawn + Offsets::m_aimPunchAngle);

  float bestFov = fov;
  Vector3 bestAngle = {0, 0, 0};
  bool targetFound = false;

  for (int i = 1; i <= 64; i++) {
    uintptr_t listEntry = *(uintptr_t *)(entityList + 0x10 + 8 * (i >> 9));
    if (!listEntry)
      continue;
    uintptr_t controller = *(uintptr_t *)(listEntry + 0x70 * (i & 0x1FF));
    if (!controller)
      continue;
    uint32_t pawnHandle = *(uint32_t *)(controller + Offsets::m_hPlayerPawn);
    if (!pawnHandle)
      continue;
    uintptr_t pawnEntry =
        *(uintptr_t *)(entityList + 0x10 + 8 * ((pawnHandle & 0x7FFF) >> 9));
    if (!pawnEntry)
      continue;
    uintptr_t pawn = *(uintptr_t *)(pawnEntry + 0x70 * (pawnHandle & 0x1FF));
    if (!pawn || pawn == localPlayerPawn)
      continue;

    int health = *(int *)(pawn + Offsets::m_iHealth);
    if (health <= 0)
      continue;
    int team = *(int *)(pawn + Offsets::m_iTeamNum);
    if (Config::Visuals::TeamCheck && team == localTeam)
      continue;

    if (Config::Aimbot::VisibleCheck) {
      uintptr_t spottedState = pawn + Offsets::m_entitySpottedState;
      bool isSpotted = *(bool *)(spottedState + 0x8);
      if (!isSpotted)
        continue;
    }

    uintptr_t gameSceneNode = *(uintptr_t *)(pawn + Offsets::m_pGameSceneNode);
    uintptr_t boneMatrix =
        *(uintptr_t *)(gameSceneNode + Offsets::m_modelState + 0x80);

    Vector3 enemyPos;
    enemyPos.x = *(float *)(boneMatrix + boneId * 32);
    enemyPos.y = *(float *)(boneMatrix + boneId * 32 + 4);
    enemyPos.z = *(float *)(boneMatrix + boneId * 32 + 8);

    Vector3 angleToEnemy = Math::CalcAngle(localEyePos, enemyPos);

    Vector3 targetAngle = angleToEnemy;
    // Apply sway/recoil compensation to the target calculation so we aim at the
    // point where bullets actully go
    if (Config::Aimbot::RCS) {
      targetAngle.x -= aimPunch.x * Config::Aimbot::RCSScaleX;
      targetAngle.y -= aimPunch.y * Config::Aimbot::RCSScaleY;
    }

    Vector3 delta = targetAngle - viewAngles;
    Math::NormalizeAngles(delta);

    float currentFov = delta.Length2D();

    if (currentFov < bestFov) {
      bestFov = currentFov;
      bestAngle = targetAngle;
      targetFound = true;
    }
  }

  if (targetFound) {
    if (bestFov < fov) {
      Vector3 delta = bestAngle - viewAngles;
      Math::NormalizeAngles(delta);

      if (smooth < 1.0f)
        smooth = 1.0f;

      Vector3 finalAngle = viewAngles;

      if (Config::Aimbot::Silent) {
        // If firing, snap to target instantly.
        // For "true silent", we'd need CreateMove hook.
        // Here we just ensure we hit the target when pressing LMB.
        if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) {
          *(Vector3 *)(clientBase + Offsets::dwViewAngles) = bestAngle;
        }
      } else {
        // Normal smoothed aim
        finalAngle = viewAngles + delta / smooth;
        Math::NormalizeAngles(finalAngle);
        *(Vector3 *)(clientBase + Offsets::dwViewAngles) = finalAngle;
      }
    }
  } else {
    // Standalone RCS
    if (Config::Aimbot::StandaloneRCS && Config::Aimbot::RCS) {
      Vector3 rcsDelta = {0, 0, 0};
      rcsDelta.x = (aimPunch.x * Config::Aimbot::RCSScaleX);
      rcsDelta.y = (aimPunch.y * Config::Aimbot::RCSScaleY);

      static Vector3 oldPunch = {0, 0, 0};
      Vector3 punchDelta = aimPunch - oldPunch;
      oldPunch = aimPunch;

      int shotsFired = *(int *)(localPlayerPawn + Offsets::m_iShotsFired);
      if (shotsFired > 1) {
        Vector3 newAngles = viewAngles;
        newAngles.x -= punchDelta.x * Config::Aimbot::RCSScaleX;
        newAngles.y -= punchDelta.y * Config::Aimbot::RCSScaleY;

        Math::NormalizeAngles(newAngles);
        *(Vector3 *)(clientBase + Offsets::dwViewAngles) = newAngles;
      }
    }
  }
}
} // namespace Features
