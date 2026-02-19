#include "bombtimer.h"
#include "../imgui/imgui.h"
#include "../sdk/offsets.h"
#include "../sdk/structs.h"
#include "config.h"

namespace Features {

void RenderBombTimer(uintptr_t clientBase) {
  if (!Config::Misc::BombTimer)
    return;

  // CS2 dwPlantedC4 is a pointer to the PlantedC4 entity
  uintptr_t plantedC4Ptr = *(uintptr_t *)(clientBase + Offsets::dwPlantedC4);
  if (plantedC4Ptr < 0x1000000)
    return;

  // Check if bomb is ticking
  bool isTicking = *(bool *)(plantedC4Ptr + Offsets::m_bBombTicking);
  if (!isTicking)
    return;

  // Get blow time and current time
  float blowTime = *(float *)(plantedC4Ptr + Offsets::m_flC4Blow);

  uintptr_t globalVarsPtr = *(uintptr_t *)(clientBase + Offsets::dwGlobalVars);
  if (globalVarsPtr < 0x1000000)
    return;

  GlobalVars *gv = (GlobalVars *)globalVarsPtr;
  if (!gv || (uintptr_t)gv < 0x1000000)
    return;

  float currentTime = gv->CurTime;
  float remaining = blowTime - currentTime;

  if (remaining < 0)
    return;

  // Bomb Site
  int site = *(int *)(plantedC4Ptr + Offsets::m_nBombSite);
  const char *siteName = (site == 0) ? "A" : "B";

  // Defuse check
  bool beingDefused = *(bool *)(plantedC4Ptr + Offsets::m_bBeingDefused);
  float defuseCountdown =
      *(float *)(plantedC4Ptr + Offsets::m_flDefuseCountDown);
  float defuseRemaining = defuseCountdown - currentTime;

  // GUI Style - Modern centered design
  ImGui::SetNextWindowSize(ImVec2(280.0f, 0.0f), ImGuiCond_Always);
  ImGuiWindowFlags flags =
      ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar |
      ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoBackground;

  // Position at top-center of screen
  float screenWidth = ImGui::GetIO().DisplaySize.x;
  ImGui::SetNextWindowPos(ImVec2(screenWidth / 2.0f - 140.0f, 100.0f),
                          ImGuiCond_Always);

  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(15, 15));
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 8));

  if (ImGui::Begin("##BombTimer", nullptr, flags)) {
    // Draw glassmorphic background
    ImDrawList *drawList = ImGui::GetWindowDrawList();
    ImVec2 windowPos = ImGui::GetWindowPos();
    ImVec2 windowSize = ImGui::GetWindowSize();

    // Background with rounded corners
    drawList->AddRectFilled(
        windowPos,
        ImVec2(windowPos.x + windowSize.x, windowPos.y + windowSize.y),
        IM_COL32(20, 20, 20, 220), 12.0f);

    // Border
    drawList->AddRect(
        windowPos,
        ImVec2(windowPos.x + windowSize.x, windowPos.y + windowSize.y),
        IM_COL32(255, 255, 255, 60), 12.0f, 0, 2.0f);

    // Header
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
    ImGui::SetWindowFontScale(1.3f);
    ImGui::Text("BOMB PLANTED");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::PopStyleColor();

    ImGui::Spacing();

    // Site info
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 0.9f));
    ImGui::Text("Site: %s", siteName);
    ImGui::PopStyleColor();

    // Timer bar
    char timerBuf[32];
    sprintf_s(timerBuf, "%.1f s", remaining);

    ImVec4 barColor = ImVec4(1.0f, 0.3f, 0.3f, 1.0f); // Red
    if (beingDefused) {
      barColor = ImVec4(0.3f, 0.8f, 1.0f, 1.0f); // Blue for defusing
    } else if (remaining > 20.0f) {
      barColor = ImVec4(0.3f, 1.0f, 0.3f, 1.0f); // Green for safe
    } else if (remaining > 10.0f) {
      barColor = ImVec4(1.0f, 0.8f, 0.0f, 1.0f); // Yellow for warning
    }

    float progress = remaining / 40.0f;
    if (progress > 1.0f)
      progress = 1.0f;
    if (progress < 0.0f)
      progress = 0.0f;

    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, barColor);
    ImGui::ProgressBar(progress, ImVec2(-1, 20.0f), timerBuf);
    ImGui::PopStyleColor();

    // Defuse info
    if (beingDefused && defuseRemaining > 0) {
      ImGui::Spacing();
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.3f, 0.8f, 1.0f, 1.0f));
      ImGui::Text("Defusing: %.1f s", defuseRemaining);
      ImGui::PopStyleColor();

      if (defuseRemaining > remaining) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
        ImGui::Text("TOO LATE!");
        ImGui::PopStyleColor();
      }
    }
  }
  ImGui::End();

  ImGui::PopStyleVar(2);
}

} // namespace Features
