#include "triggerbot.h"
#include "../features/config.h"
#include "../sdk/offsets.h"
#include <Windows.h>
#include <thread>

namespace Features {

void RunTriggerbot(uintptr_t localPlayerPawn, uintptr_t clientBase) {
  if (!Config::Triggerbot::Enabled)
    return;
  if (!localPlayerPawn || !clientBase)
    return;

  int crosshairId = *(int *)(localPlayerPawn + Offsets::m_iIDEntIndex);

  if (crosshairId > 0) {
    uintptr_t entityList = *(uintptr_t *)(clientBase + Offsets::dwEntityList);

    uintptr_t listEntry =
        *(uintptr_t *)(entityList + 0x10 + 8 * (crosshairId >> 9));
    if (!listEntry)
      return;

    uintptr_t pawn = *(uintptr_t *)(listEntry + 0x70 * (crosshairId & 0x1FF));
    if (!pawn)
      return;

    int localTeam = *(int *)(localPlayerPawn + Offsets::m_iTeamNum);
    int targetTeam = *(int *)(pawn + Offsets::m_iTeamNum);
    int health = *(int *)(pawn + Offsets::m_iHealth);

    if (targetTeam != localTeam && health > 0) {
      if (Config::Triggerbot::Delay > 0)
        std::this_thread::sleep_for(
            std::chrono::milliseconds(Config::Triggerbot::Delay));

      *(int *)(clientBase + Offsets::dwForceAttack) = 65537; // +attack
      std::this_thread::sleep_for(std::chrono::milliseconds(15));
      *(int *)(clientBase + Offsets::dwForceAttack) = 256; // -attack
    }
  }
}
} // namespace Features
