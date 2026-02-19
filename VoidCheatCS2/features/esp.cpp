#include "esp.h"
#include "../imgui/imgui.h"
#include "../sdk/offsets.h"
#include "../sdk/structs.h" // Added structs.h
#include "config.h"
#include <iostream>
#include <string>
#include <vector>

namespace Features {

const char *GetWeaponName(uint16_t id) {
  switch (id) {
  case 1:
    return "Deagle";
  case 2:
    return "Dualies";
  case 3:
    return "Five-Seven";
  case 4:
    return "Glock";
  case 7:
    return "AK-47";
  case 8:
    return "AUG";
  case 9:
    return "AWP";
  case 10:
    return "FAMAS";
  case 11:
    return "G3SG1";
  case 13:
    return "Galil AR";
  case 14:
    return "M249";
  case 16:
    return "M4A4";
  case 17:
    return "Mac-10";
  case 19:
    return "P90";
  case 23:
    return "MP5-SD";
  case 24:
    return "UMP-45";
  case 25:
    return "XM1014";
  case 26:
    return "Bizon";
  case 27:
    return "Mag-7";
  case 28:
    return "Negev";
  case 29:
    return "Sawed-Off";
  case 30:
    return "Tec-9";
  case 31:
    return "Zeus";
  case 32:
    return "P2000";
  case 33:
    return "MP7";
  case 34:
    return "MP9";
  case 35:
    return "Nova";
  case 36:
    return "P250";
  case 38:
    return "SCAR-20";
  case 39:
    return "SG 553";
  case 40:
    return "SSG 08";
  case 60:
    return "M4A1-S";
  case 61:
    return "USP-S";
  case 63:
    return "CZ75-Auto";
  case 64:
    return "R8 Revolver";
  case 500:
    return "Bayonet";
  case 503:
    return "Classic Knife";
  case 505:
    return "Flip Knife";
  case 506:
    return "Gut Knife";
  case 507:
    return "Karambit";
  case 508:
    return "M9 Bayonet";
  case 509:
    return "Huntsman Knife";
  case 512:
    return "Falchion Knife";
  case 514:
    return "Bowie Knife";
  case 515:
    return "Butterfly Knife";
  case 516:
    return "Shadow Daggers";
  case 517:
    return "Paracord Knife";
  case 518:
    return "Survival Knife";
  case 519:
    return "Ursus Knife";
  case 520:
    return "Navaja Knife";
  case 521:
    return "Nomad Knife";
  case 522:
    return "Stiletto Knife";
  case 523:
    return "Talon Knife";
  case 525:
    return "Skeleton Knife";
  case 526:
    return "Kukri Knife";
  default:
    return "Knife";
  }
}

void RenderESP(ImDrawList *drawList) {
  if (!Config::Visuals::Enabled)
    return;

  uintptr_t clientBase = (uintptr_t)GetModuleHandleA("client.dll");
  if (!clientBase)
    return;

  uintptr_t localPlayerPawn =
      *(uintptr_t *)(clientBase + Offsets::dwLocalPlayerPawn);
  if (!localPlayerPawn || IsBadReadPtr((void *)localPlayerPawn, 8))
    return;

  // Get Local Player Controller for proper name check if needed, but for
  // Spectators we need to know OUR handle. m_hPawn in Controller -> Wait,
  // m_hObserverTarget points to the PAWN. So we need our LocalPlayerPawn
  // Handle. We can get it from the EntityList if we search for our pointer? Or
  // easier: Just compare the address of the target pawn with `localPlayerPawn`.
  // Wait, `m_hObserverTarget` is a HANDLE (Index + Serial), not a pointer.
  // We need to convert the handle to pointer OR convert our pointer to handle.
  // Converting pointer to handle is hard without helper.
  // Converting handle to pointer is what we do in the loop!
  // So: Loop all players -> Get their ObserverTarget Handle -> Convert to
  // Pointer -> Compare with localPlayerPawn.

  // GlobalVars Helper
  struct GlobalVarsBase {
    float realTime;
    int frameCount;
    float absoluteFrameTime;
    float absoluteFrameStartTime;
    float curtime;
    float frameTime;
    int maxClients;
    int tickCount;
    float interval_per_tick;
    float interpolation_amount;
    int simTicksThisFrame;
    int network_protocol;
  };

  // --- Anti-Flash ---
  if (Config::Misc::AntiFlash) {
    if (localPlayerPawn) {
      *(float *)(localPlayerPawn + Offsets::m_flFlashMaxAlpha) = 0.0f;
      *(float *)(localPlayerPawn + Offsets::m_flFlashDuration) = 0.0f;
    }
  }

  uintptr_t entityList = *(uintptr_t *)(clientBase + Offsets::dwEntityList);
  view_matrix_t viewMatrix =
      *(view_matrix_t *)(clientBase + Offsets::dwViewMatrix);
  int localTeam = *(int *)(localPlayerPawn + Offsets::m_iTeamNum);

  // Read GlobalVars
  uintptr_t globalVarsPtr = *(uintptr_t *)(clientBase + Offsets::dwGlobalVars);
  float curtime = 0.0f;
  if (globalVarsPtr > 0x1000000) {
    GlobalVars *gv = (GlobalVars *)globalVarsPtr;
    curtime = gv->CurTime;
  }

  // --- Notifications (Chat Style) ---
  static struct Notification {
    std::string text;
    float time;
  } lastNotification;

  if (lastNotification.time > 0 && (curtime - lastNotification.time) < 5.0f) {
    ImGui::SetNextWindowPos(ImVec2(10, 300));
    ImGui::Begin(
        "##Notify", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::TextColored(ImVec4(0.6f, 0.4f, 1.0f, 1.0f), "[VoidCheat]");
    ImGui::SameLine();
    ImGui::Text("%s", lastNotification.text.c_str());
    ImGui::End();
  } else {
    lastNotification.time = 0;
  }

  // --- Spectator List ---
  if (Config::Misc::SpectatorList) {
    ImGui::SetNextWindowBgAlpha(0.3f);
    if (ImGui::Begin("Spectators", nullptr,
                     ImGuiWindowFlags_NoDecoration |
                         ImGuiWindowFlags_AlwaysAutoResize)) {
      ImGui::Text("Spectating You:");

      for (int i = 1; i <= 64; i++) {
        uintptr_t listEntry = *(uintptr_t *)(entityList + 0x10 + 8 * (i >> 9));
        if (!listEntry)
          continue;
        uintptr_t controller = *(uintptr_t *)(listEntry + 0x70 * (i & 0x1FF));
        if (!controller)
          continue;

        uint32_t pawnHandle =
            *(uint32_t *)(controller + Offsets::m_hPlayerPawn);

        bool isDead = false;

        if (pawnHandle) {
          uintptr_t pawnEntry =
              *(uintptr_t *)(entityList + 0x10 +
                             8 * ((pawnHandle & 0x7FFF) >> 9));
          if (pawnEntry) {
            uintptr_t pawn =
                *(uintptr_t *)(pawnEntry + 0x70 * (pawnHandle & 0x1FF));
            if (pawn) {
              if (pawn == localPlayerPawn)
                continue;
              int hp = *(int *)(pawn + Offsets::m_iHealth);
              if (hp <= 0)
                isDead = true;
            } else {
              isDead = true;
            }
          } else {
            isDead = true;
          }
        } else {
          isDead = true;
        }

        if (isDead) {
          char *pName = (char *)(controller + Offsets::m_iszPlayerName);
          if (pName && strlen(pName) > 0 && !IsBadReadPtr(pName, 1)) {
            ImGui::Text("%s", pName);
          }
        }
      }
      ImGui::End();
    }
  }

  // --- Grenade & Bomb Info ---
  if (Config::Misc::BombInfo) {
    // Standard Bomb Info logic using dwPlantedC4
    uintptr_t plantedC4Ptr = *(uintptr_t *)(clientBase + Offsets::dwPlantedC4);
    if (plantedC4Ptr > 0x1000000) {
      bool isTicking = *(bool *)(plantedC4Ptr + Offsets::m_bBombTicking);
      if (isTicking) {
        float blowTime = *(float *)(plantedC4Ptr + Offsets::m_flC4Blow);
        float remaining = blowTime - curtime;

        Vector3 origin = *(Vector3 *)(plantedC4Ptr + Offsets::m_vOldOrigin);
        Vector2 screenPos;
        int screenWidth = (int)ImGui::GetIO().DisplaySize.x;
        int screenHeight = (int)ImGui::GetIO().DisplaySize.y;

        if (viewMatrix.WorldToScreen(origin, screenPos, screenWidth,
                                     screenHeight)) {
          char buf[64];
          sprintf_s(buf, "BOMB [%.1fs]", remaining > 0 ? remaining : 0.0f);
          drawList->AddText(ImVec2(screenPos.x - 30, screenPos.y + 10),
                            IM_COL32(255, 0, 0, 255), buf);
        }
      }
    }
  }

  int screenWidth = (int)ImGui::GetIO().DisplaySize.x;
  int screenHeight = (int)ImGui::GetIO().DisplaySize.y;

  // --- Main ESP Loop ---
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

    // Position
    Vector3 origin = *(Vector3 *)(pawn + Offsets::m_vOldOrigin);
    Vector3 headPos = {origin.x, origin.y, origin.z + 75.f};

    // --- CHAMS: Override render color to see through walls ---
    if (Config::Visuals::Chams) {
      ImU32 chamsCol =
          IM_COL32((int)(Config::Visuals::ChamsColor[0] * 255),
                   (int)(Config::Visuals::ChamsColor[1] * 255),
                   (int)(Config::Visuals::ChamsColor[2] * 255), 255);
      *(ImU32 *)(pawn + Offsets::m_clrRender) = chamsCol;
    } else {
      // Reset to default white when chams is off
      *(ImU32 *)(pawn + Offsets::m_clrRender) = IM_COL32(255, 255, 255, 255);
    }

    Vector2 screenPos, screenHead;
    if (viewMatrix.WorldToScreen(origin, screenPos, screenWidth,
                                 screenHeight) &&
        viewMatrix.WorldToScreen(headPos, screenHead, screenWidth,
                                 screenHeight)) {

      float height = screenPos.y - screenHead.y;
      float width = height / 2.4f;

      // --- GLOW: Draw a thick colored outline around the player box ---
      if (Config::Visuals::Glow) {
        ImU32 glowCol =
            IM_COL32((int)(Config::Visuals::GlowColor[0] * 255),
                     (int)(Config::Visuals::GlowColor[1] * 255),
                     (int)(Config::Visuals::GlowColor[2] * 255), 180);
        // Draw 3 concentric rects for glow effect
        for (int g = 1; g <= 4; g++) {
          float expand = (float)g * 1.5f;
          drawList->AddRect(
              ImVec2(screenHead.x - width / 2 - expand, screenHead.y - expand),
              ImVec2(screenHead.x + width / 2 + expand, screenPos.y + expand),
              IM_COL32((int)(Config::Visuals::GlowColor[0] * 255),
                       (int)(Config::Visuals::GlowColor[1] * 255),
                       (int)(Config::Visuals::GlowColor[2] * 255),
                       (int)(180.0f / g) // Fade out with each layer
                       ),
              0.0f, 0, 1.0f);
        }
      }

      // Box
      if (Config::Visuals::Box) {
        drawList->AddRect(ImVec2(screenHead.x - width / 2, screenHead.y),
                          ImVec2(screenHead.x + width / 2, screenPos.y),
                          IM_COL32((int)(Config::Visuals::BoxColor[0] * 255),
                                   (int)(Config::Visuals::BoxColor[1] * 255),
                                   (int)(Config::Visuals::BoxColor[2] * 255),
                                   255));
      }

      // Health Bar
      if (Config::Visuals::HealthBar) {
        float barHeight = height * (health / 100.0f);
        drawList->AddRectFilled(
            ImVec2(screenHead.x - width / 2 - 6, screenPos.y - barHeight),
            ImVec2(screenHead.x - width / 2 - 2, screenPos.y),
            IM_COL32(0, 255, 0, 255));
        drawList->AddRect(ImVec2(screenHead.x - width / 2 - 6, screenHead.y),
                          ImVec2(screenHead.x - width / 2 - 2, screenPos.y),
                          IM_COL32(0, 0, 0, 255));
      }

      // Snaplines
      if (Config::Visuals::Snaplines) {
        drawList->AddLine(
            ImVec2((float)screenWidth / 2.0f, (float)screenHeight),
            ImVec2(screenPos.x, screenPos.y),
            IM_COL32((int)(Config::Visuals::SnaplineColor[0] * 255),
                     (int)(Config::Visuals::SnaplineColor[1] * 255),
                     (int)(Config::Visuals::SnaplineColor[2] * 255), 255));
      }

      // Skeleton
      if (Config::Visuals::Skeleton) {
        uintptr_t gameSceneNode =
            *(uintptr_t *)(pawn + Offsets::m_pGameSceneNode);
        uintptr_t boneMatrix =
            *(uintptr_t *)(gameSceneNode + Offsets::m_modelState + 0x80);

        auto GetBonePos = [&](int boneId) -> Vector3 {
          Vector3 pos;
          pos.x = *(float *)(boneMatrix + boneId * 32);
          pos.y = *(float *)(boneMatrix + boneId * 32 + 4);
          pos.z = *(float *)(boneMatrix + boneId * 32 + 8);
          return pos;
        };

        // Bone Pairs: Head->Neck, Neck->Spine, Spine->Pelvis
        // Left Arm: Neck->L_Shoulder->L_Elbow->L_Hand
        // Right Arm: Neck->R_Shoulder->R_Elbow->R_Hand
        // Left Leg: Pelvis->L_Hip->L_Knee->L_Feet
        // Right Leg: Pelvis->R_Hip->R_Knee->R_Feet
        // IDs (CS2 Standard?): Head=6, Neck=5, Spine=4, Pelvis=0
        // Arms: L_Shoulder=8, L_Elbow=9, L_Hand=10?
        // Legs: L_Hip=22, L_Knee=23, L_Feet=24?
        // NOTE: Exact IDs might vary, using simplified spine for safety if
        // unknown. Actually, let's use the ones checked in aimbot (Head 6,
        // Chest 4, Legs 0) and connect them.

        std::vector<std::pair<int, int>> bones = {
            {6, 5},  {5, 4},   {4, 0},   // Spine
            {5, 8},  {8, 9},   {9, 10},  // Left Arm (Approx)
            {5, 13}, {13, 14}, {14, 15}, // Right Arm (Approx)
            {0, 22}, {22, 23}, {23, 24}, // Left Leg (Approx)
            {0, 25}, {25, 26}, {26, 27}  // Right Leg (Approx)
        };

        for (const auto &pair : bones) {
          Vector3 p1 = GetBonePos(pair.first);
          Vector3 p2 = GetBonePos(pair.second);

          Vector2 s1, s2;
          if (viewMatrix.WorldToScreen(p1, s1, screenWidth, screenHeight) &&
              viewMatrix.WorldToScreen(p2, s2, screenWidth, screenHeight)) {
            drawList->AddLine(
                ImVec2(s1.x, s1.y), ImVec2(s2.x, s2.y),
                IM_COL32((int)(Config::Visuals::SkeletonColor[0] * 255),
                         (int)(Config::Visuals::SkeletonColor[1] * 255),
                         (int)(Config::Visuals::SkeletonColor[2] * 255), 255));
          }
        }
      }

      // Name
      if (Config::Visuals::Name) {
        char *pName = (char *)(controller + Offsets::m_iszPlayerName);
        if (pName && strlen(pName) > 0 && !IsBadReadPtr(pName, 1)) {
          drawList->AddText(ImVec2(screenHead.x - 20, screenHead.y - 15),
                            IM_COL32(255, 255, 255, 255), pName);
        }
      }

      // Weapon ESP
      if (Config::Visuals::WeaponESP) {
        uintptr_t weaponServices =
            *(uintptr_t *)(pawn + Offsets::m_pWeaponServices);
        if (weaponServices) {
          uint32_t weaponHandle =
              *(uint32_t *)(weaponServices + Offsets::m_hActiveWeapon);
          uintptr_t weaponEntry =
              *(uintptr_t *)(entityList + 0x10 +
                             8 * ((weaponHandle & 0x7FFF) >> 9));
          if (weaponEntry) {
            uintptr_t weapon =
                *(uintptr_t *)(weaponEntry + 0x70 * (weaponHandle & 0x1FF));
            if (weapon) {
              uintptr_t attrContainer = weapon + Offsets::m_AttributeManager;
              uintptr_t item = attrContainer + Offsets::m_Item;
              uint16_t weaponID =
                  *(uint16_t *)(item + Offsets::m_iItemDefinitionIndex);

              const char *weaponName = GetWeaponName(weaponID);
              drawList->AddText(ImVec2(screenPos.x - 20, screenPos.y + 5),
                                IM_COL32(255, 255, 255, 255), weaponName);
            }
          }
        }
      }
    }
  }
}

} // namespace Features
