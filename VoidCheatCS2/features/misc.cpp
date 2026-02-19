#include "misc.h"
#include "../features/config.h"
#include "../sdk/offsets.h"
#include <Windows.h>
#include <iostream>

namespace Features {

void RunMisc(uintptr_t localPlayerPawn, uintptr_t clientBase) {
  if (Config::Misc::BunnyHop) {
    if (GetAsyncKeyState(VK_SPACE) & 0x8000) {
      uint32_t flags = *(uint32_t *)(localPlayerPawn + Offsets::m_fFlags);
      bool onGround = (flags & (1 << 0));

      if (onGround) {
        *(int *)(clientBase + Offsets::dwForceJump) = 65537; // +jump
      } else {
        *(int *)(clientBase + Offsets::dwForceJump) = 256; // -jump
      }
    } else {
      *(int *)(clientBase + Offsets::dwForceJump) = 256;
    }
  }
}

} // namespace Features
