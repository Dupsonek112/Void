#pragma once
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace Config {
namespace Aimbot {
inline bool Enabled = false;
inline bool OnFire = true; // Aim only when firing/holding key
inline bool Silent = false;
inline float Fov = 5.0f;
inline bool DrawFov = false;
inline float FovColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
inline float Smooth = 2.0f;

// Bones
inline bool BoneHead = true;
inline bool BoneChest = false;
inline bool BoneLegs = false;
inline int BonePreference = 6; // Default to head if multiple

inline bool RCS = false;
inline bool StandaloneRCS = false;
inline float RCSScaleX = 0.5f;
inline float RCSScaleY = 0.5f;

inline bool VisibleCheck = true;
} // namespace Aimbot

namespace Visuals {
inline bool Enabled = true;
inline bool Box = true;
inline bool HealthBar = true;
inline bool Name = true;
inline bool Skeleton = true;
inline bool Snaplines = false;
inline bool WeaponESP = false; // Dodane
inline bool TeamCheck = true;
inline bool VisibleCheck = false;

inline bool NightMode = false;
inline float SkyColor[3] = {0.1f, 0.1f, 0.1f};

inline float BoxColor[4] = {1.0f, 0.0f, 0.0f, 1.0f};
inline float SnaplineColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
inline float VisibleColor[4] = {0.0f, 1.0f, 0.0f, 1.0f}; // Green for visible
inline float SkeletonColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};

// Chams
inline bool Chams = false;
inline float ChamsColor[4] = {0.0f, 1.0f, 0.0f, 1.0f}; // Default green

// Glow
inline bool Glow = false;
inline float GlowColor[4] = {0.0f, 0.5f, 1.0f, 1.0f}; // Default blue
} // namespace Visuals

namespace Triggerbot {
inline bool Enabled = false;
inline int Delay = 0;
} // namespace Triggerbot

namespace Misc {
inline bool ShowFPS = false;
inline bool ShowPing = false;
inline bool BunnyHop = false;
inline int MenuKey = VK_INSERT;
inline bool KeybindOpen = false; // For detecting key press in GUI

// V7 Features
inline bool AntiFlash = false;
inline bool GrenadeTimers = false;
inline bool BombInfo = false;
inline bool SpectatorList = false;

// V8 Features
inline int PreviewModel = 0;     // 0 = CT, 1 = TT
inline bool SkinChanger = false; // Dodane
inline int KnifeModel = 0;       // Dodane
inline bool BombTimer = true;
inline bool ShowBetaPopup = true; // Show beta popup on first injection
} // namespace Misc

namespace Player {
inline float FieldOfView = 60.0f;
inline float ViewmodelFOV = 68.0f;
inline bool ViewmodelEnabled = false;
inline float ViewmodelColor[3] = {1.0f, 1.0f, 1.0f};
inline bool NightMode = false;
inline float AtmosphereColor[3] = {0.0f, 0.0f, 0.0f};
} // namespace Player

inline std::vector<std::string> GetConfigs() {
  std::vector<std::string> configs;
  std::string path = "C:\\VoidCheat\\Configs";
  if (!std::filesystem::exists(path))
    return configs;

  for (const auto &entry : std::filesystem::directory_iterator(path)) {
    if (entry.path().extension() == ".ini") {
      configs.push_back(entry.path().filename().string());
    }
  }
  return configs;
}

inline void Save(const std::string &name) {
  std::string path = "C:\\VoidCheat\\Configs\\" + name;
  std::ofstream file(path);
  if (file.is_open()) {
    file << "Aim_Enabled=" << Aimbot::Enabled << "\n";
    file << "Aim_OnFire=" << Aimbot::OnFire << "\n";
    file << "Aim_Silent=" << Aimbot::Silent << "\n";
    file << "Aim_Fov=" << Aimbot::Fov << "\n";
    file << "Aim_DrawFov=" << Aimbot::DrawFov << "\n";
    file << "Aim_Smooth=" << Aimbot::Smooth << "\n";
    file << "Aim_Head=" << Aimbot::BoneHead << "\n";
    file << "Aim_Chest=" << Aimbot::BoneChest << "\n";
    file << "Aim_Legs=" << Aimbot::BoneLegs << "\n";
    file << "Aim_RCS=" << Aimbot::RCS << "\n";
    file << "Aim_StandaloneRCS=" << Aimbot::StandaloneRCS << "\n";
    file << "Aim_RCSX=" << Aimbot::RCSScaleX << "\n";
    file << "Aim_RCSY=" << Aimbot::RCSScaleY << "\n";
    file << "Aim_Vis=" << Aimbot::VisibleCheck << "\n";

    file << "Vis_Enabled=" << Visuals::Enabled << "\n";
    file << "Vis_Box=" << Visuals::Box << "\n";
    file << "Vis_Health=" << Visuals::HealthBar << "\n";
    file << "Vis_Name=" << Visuals::Name << "\n";
    file << "Vis_Skel=" << Visuals::Skeleton << "\n";
    file << "Vis_Snap=" << Visuals::Snaplines << "\n";
    file << "Vis_Team=" << Visuals::TeamCheck << "\n";
    file << "Vis_VisCh=" << Visuals::VisibleCheck << "\n";
    file << "Vis_Night=" << Visuals::NightMode << "\n";
    file << "Vis_SkyR=" << Visuals::SkyColor[0] << "\n";
    file << "Vis_SkyG=" << Visuals::SkyColor[1] << "\n";
    file << "Vis_SkyB=" << Visuals::SkyColor[2] << "\n";

    file << "Player_FOV=" << Player::FieldOfView << "\n";
    file << "Player_VMFOV=" << Player::ViewmodelFOV << "\n";
    file << "Player_VMEnabled=" << Player::ViewmodelEnabled << "\n";
    file << "Player_VMR=" << Player::ViewmodelColor[0] << "\n";
    file << "Player_VMG=" << Player::ViewmodelColor[1] << "\n";
    file << "Player_VMB=" << Player::ViewmodelColor[2] << "\n";
    file << "Player_Night=" << Player::NightMode << "\n";
    file << "Player_AtmR=" << Player::AtmosphereColor[0] << "\n";
    file << "Player_AtmG=" << Player::AtmosphereColor[1] << "\n";
    file << "Player_AtmB=" << Player::AtmosphereColor[2] << "\n";

    file << "Col_BoxR=" << Visuals::BoxColor[0] << "\n";
    file << "Col_BoxG=" << Visuals::BoxColor[1] << "\n";
    file << "Col_BoxB=" << Visuals::BoxColor[2] << "\n";
    file << "Col_SkelR=" << Visuals::SkeletonColor[0] << "\n";
    file << "Col_SkelG=" << Visuals::SkeletonColor[1] << "\n";
    file << "Col_SkelB=" << Visuals::SkeletonColor[2] << "\n";

    file << "Trig_Enabled=" << Triggerbot::Enabled << "\n";
    file << "Trig_Delay=" << Triggerbot::Delay << "\n";

    file << "Misc_FPS=" << Misc::ShowFPS << "\n";
    file << "Misc_Ping=" << Misc::ShowPing << "\n";
    file << "Misc_Bhop=" << Misc::BunnyHop << "\n";
    file << "Misc_MenuKey=" << Misc::MenuKey << "\n";

    // V7 (Misc)
    file << "Misc_AntiFlash=" << Misc::AntiFlash << "\n";
    file << "Misc_Grenade=" << Misc::GrenadeTimers << "\n";
    file << "Misc_Bomb=" << Misc::BombInfo << "\n";
    file << "Misc_Spec=" << Misc::SpectatorList << "\n";
    file << "Misc_BombTimer=" << Misc::BombTimer << "\n";

    file.close();
  }
}

inline void Load(const std::string &name) {
  std::string path = "C:\\VoidCheat\\Configs\\" + name;
  std::ifstream file(path);
  if (file.is_open()) {
    std::string line;
    while (std::getline(file, line)) {
      size_t delimiterPos = line.find("=");
      if (delimiterPos == std::string::npos)
        continue;

      std::string key = line.substr(0, delimiterPos);
      float val = 0.0f;
      try {
        val = std::stof(line.substr(delimiterPos + 1));
      } catch (...) {
        continue;
      }

      if (key == "Aim_Enabled")
        Aimbot::Enabled = (bool)val;
      else if (key == "Aim_OnFire")
        Aimbot::OnFire = (bool)val;
      else if (key == "Aim_Silent")
        Aimbot::Silent = (bool)val;
      else if (key == "Aim_Fov")
        Aimbot::Fov = val;
      else if (key == "Aim_DrawFov")
        Aimbot::DrawFov = (bool)val;
      else if (key == "Aim_Smooth")
        Aimbot::Smooth = val;
      else if (key == "Aim_Head")
        Aimbot::BoneHead = (bool)val;
      else if (key == "Aim_Chest")
        Aimbot::BoneChest = (bool)val;
      else if (key == "Aim_Legs")
        Aimbot::BoneLegs = (bool)val;
      else if (key == "Aim_RCS")
        Aimbot::RCS = (bool)val;
      else if (key == "Aim_StandaloneRCS")
        Aimbot::StandaloneRCS = (bool)val;
      else if (key == "Aim_RCSX")
        Aimbot::RCSScaleX = val;
      else if (key == "Aim_RCSY")
        Aimbot::RCSScaleY = val;
      else if (key == "Aim_Vis")
        Aimbot::VisibleCheck = (bool)val;

      else if (key == "Vis_Enabled")
        Visuals::Enabled = (bool)val;
      else if (key == "Vis_Box")
        Visuals::Box = (bool)val;
      else if (key == "Vis_Health")
        Visuals::HealthBar = (bool)val;
      else if (key == "Vis_Name")
        Visuals::Name = (bool)val;
      else if (key == "Vis_Skel")
        Visuals::Skeleton = (bool)val;
      else if (key == "Vis_Snap")
        Visuals::Snaplines = (bool)val;
      else if (key == "Vis_Team")
        Visuals::TeamCheck = (bool)val;
      else if (key == "Vis_VisCh")
        Visuals::VisibleCheck = (bool)val;
      else if (key == "Vis_Night")
        Visuals::NightMode = (bool)val;
      else if (key == "Vis_SkyR")
        Visuals::SkyColor[0] = val;
      else if (key == "Vis_SkyG")
        Visuals::SkyColor[1] = val;
      else if (key == "Vis_SkyB")
        Visuals::SkyColor[2] = val;

      else if (key == "Col_BoxR")
        Visuals::BoxColor[0] = val;
      else if (key == "Col_BoxG")
        Visuals::BoxColor[1] = val;
      else if (key == "Col_BoxB")
        Visuals::BoxColor[2] = val;
      else if (key == "Col_SkelR")
        Visuals::SkeletonColor[0] = val;
      else if (key == "Col_SkelG")
        Visuals::SkeletonColor[1] = val;
      else if (key == "Col_SkelB")
        Visuals::SkeletonColor[2] = val;

      else if (key == "Trig_Enabled")
        Triggerbot::Enabled = (bool)val;
      else if (key == "Trig_Delay")
        Triggerbot::Delay = (int)val;

      else if (key == "Misc_FPS")
        Misc::ShowFPS = (bool)val;
      else if (key == "Misc_Ping")
        Misc::ShowPing = (bool)val;
      else if (key == "Misc_Bhop")
        Misc::BunnyHop = (bool)val;
      else if (key == "Misc_MenuKey")
        Misc::MenuKey = (int)val;

      // V7
      else if (key == "Misc_AntiFlash" || key == "Vis_AntiFlash")
        Misc::AntiFlash = (bool)val;
      else if (key == "Misc_Grenade" || key == "Vis_Grenade")
        Misc::GrenadeTimers = (bool)val;
      else if (key == "Misc_Bomb" || key == "Vis_Bomb")
        Misc::BombInfo = (bool)val;
      else if (key == "Misc_Spec" || key == "Vis_Spec")
        Misc::SpectatorList = (bool)val;
      else if (key == "Misc_BombTimer")
        Misc::BombTimer = (bool)val;
      else if (key == "Player_FOV")
        Player::FieldOfView = val;
      else if (key == "Player_VMFOV")
        Player::ViewmodelFOV = val;
      else if (key == "Player_VMEnabled")
        Player::ViewmodelEnabled = (bool)val;
      else if (key == "Player_VMR")
        Player::ViewmodelColor[0] = val;
      else if (key == "Player_VMG")
        Player::ViewmodelColor[1] = val;
      else if (key == "Player_VMB")
        Player::ViewmodelColor[2] = val;
      else if (key == "Player_Night")
        Player::NightMode = (bool)val;
      else if (key == "Player_AtmR")
        Player::AtmosphereColor[0] = val;
      else if (key == "Player_AtmG")
        Player::AtmosphereColor[1] = val;
      else if (key == "Player_AtmB")
        Player::AtmosphereColor[2] = val;
    }
    file.close();
  }
}

inline void Delete(const std::string &name) {
  std::string path = "C:\\VoidCheat\\Configs\\" + name;
  std::filesystem::remove(path);
}
} // namespace Config
