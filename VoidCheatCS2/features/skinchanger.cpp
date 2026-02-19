#include "skinchanger.h"
#include "../sdk/offsets.h"
#include "config.h"
#include <Windows.h>

namespace Features {

void RunSkinChanger() {
  if (!Config::Misc::SkinChanger)
    return;

  uintptr_t clientBase = (uintptr_t)GetModuleHandleA("client.dll");
  if (!clientBase)
    return;

  uintptr_t localPlayerPawn =
      *(uintptr_t *)(clientBase + Offsets::dwLocalPlayerPawn);
  if (!localPlayerPawn)
    return;

  uintptr_t weaponServices =
      *(uintptr_t *)(localPlayerPawn + Offsets::m_pWeaponServices);
  if (!weaponServices)
    return;

  // CS2 uses a vector of weapons
  // m_hMyWeapons = 0x48 (from dumper)
  uintptr_t weaponListPtr = weaponServices + 0x48;

  // For simplicity, let's just check the active weapon first
  uint32_t activeWeaponHandle =
      *(uint32_t *)(weaponServices + Offsets::m_hActiveWeapon);
  uintptr_t entityList = *(uintptr_t *)(clientBase + Offsets::dwEntityList);

  if (activeWeaponHandle != 0xFFFFFFFF) {
    uintptr_t weaponEntry =
        *(uintptr_t *)(entityList + 0x10 +
                       8 * ((activeWeaponHandle & 0x7FFF) >> 9));
    if (weaponEntry) {
      uintptr_t weapon =
          *(uintptr_t *)(weaponEntry + 0x70 * (activeWeaponHandle & 0x1FF));
      if (weapon) {
        uintptr_t attrContainer = weapon + Offsets::m_AttributeManager;
        uintptr_t item = attrContainer + Offsets::m_Item;
        uint16_t *itemID = (uint16_t *)(item + Offsets::m_iItemDefinitionIndex);

        // Change if it's a knife
        if (*itemID == 42 || *itemID == 59 ||
            (*itemID >= 500 && *itemID <= 526)) {
          if (Config::Misc::KnifeModel > 0) {
            *itemID = (uint16_t)Config::Misc::KnifeModel;
          }
        }
      }
    }
  }
}

} // namespace Features
