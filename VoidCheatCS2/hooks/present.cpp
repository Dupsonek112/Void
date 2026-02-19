#include <Windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <gdiplus.h>
#include <iostream>
#include <string>
#include <vector>

#pragma comment(lib, "gdiplus.lib")

#include "../imgui/backends/imgui_impl_dx11.h"
#include "../imgui/backends/imgui_impl_win32.h"
#include "../imgui/imgui.h"
#include "../minhook/include/MinHook.h"

// Feature headers
#include "../features/aimbot.h"
#include "../features/bombtimer.h"
#include "../features/config.h"
#include "../features/esp.h"
#include "../features/misc.h"
#include "../features/skinchanger.h"
#include "../features/triggerbot.h"
#include "../sdk/offsets.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd,
                                                             UINT msg,
                                                             WPARAM wParam,
                                                             LPARAM lParam);

namespace Hooks {
typedef HRESULT(__stdcall *Present_t)(IDXGISwapChain *pSwapChain,
                                      UINT SyncInterval, UINT Flags);
Present_t oPresent = nullptr;

typedef HRESULT(__stdcall *ResizeBuffers_t)(IDXGISwapChain *pSwapChain,
                                            UINT BufferCount, UINT Width,
                                            UINT Height, DXGI_FORMAT NewFormat,
                                            UINT SwapChainFlags);
ResizeBuffers_t oResizeBuffers = nullptr;

ID3D11Device *pDevice = nullptr;
ID3D11DeviceContext *pContext = nullptr;
ID3D11RenderTargetView *pRenderTargetView = nullptr;
HWND window = nullptr;
WNDPROC oWndProc = nullptr;

bool init = false;
bool showMenu = true;

// Logo Resources
ID3D11ShaderResourceView *logoTexture = nullptr;
int logoWidth = 0;
int logoHeight = 0;
// Preview Resources
ID3D11ShaderResourceView *ctTexture = nullptr;
int ctWidth = 0;
int ctHeight = 0;
ID3D11ShaderResourceView *ttTexture = nullptr;
int ttWidth = 0;
int ttHeight = 0;
// Icon Resources
ID3D11ShaderResourceView *aimIcon = nullptr;
ID3D11ShaderResourceView *espIcon = nullptr;
ID3D11ShaderResourceView *miscIcon = nullptr;
ID3D11ShaderResourceView *playerIcon = nullptr;
ID3D11ShaderResourceView *skinsIcon = nullptr;
ID3D11ShaderResourceView *configIcon = nullptr;

std::string logoStatus = "Initializing...";
ULONG_PTR gdiplusToken = 0;

// --- Animation State ---
static int activeTab = 0;
static int prevTab = -1;
static float tabAlpha = 1.0f;     // Fade alpha for content area
static float tabFadeDir = 0.0f;   // -1 = fading out, 1 = fading in
static int pendingTab = -1;       // Tab to switch to after fade-out
static float buttonHover[6] = {}; // Per-button hover animation [0..1]

// GDI+ Texture Loader
bool LoadTextureGDI(const wchar_t *filename, ID3D11Device *device,
                    ID3D11ShaderResourceView **out_srv, int *out_width,
                    int *out_height) {
  Gdiplus::Bitmap *bitmap = Gdiplus::Bitmap::FromFile(filename);
  if (!bitmap || bitmap->GetLastStatus() != Gdiplus::Ok) {
    delete bitmap;
    return false;
  }

  int width = bitmap->GetWidth();
  int height = bitmap->GetHeight();

  Gdiplus::BitmapData data;
  Gdiplus::Rect rect(0, 0, width, height);

  if (bitmap->LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB,
                       &data) != Gdiplus::Ok) {
    delete bitmap;
    return false;
  }

  D3D11_TEXTURE2D_DESC desc;
  ZeroMemory(&desc, sizeof(desc));
  desc.Width = width;
  desc.Height = height;
  desc.MipLevels = 1;
  desc.ArraySize = 1;
  desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  desc.SampleDesc.Count = 1;
  desc.Usage = D3D11_USAGE_DEFAULT;
  desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  desc.CPUAccessFlags = 0;

  D3D11_SUBRESOURCE_DATA subResource;
  subResource.pSysMem = data.Scan0;
  subResource.SysMemPitch = data.Stride;
  subResource.SysMemSlicePitch = 0;

  ID3D11Texture2D *pTexture = nullptr;
  if (FAILED(device->CreateTexture2D(&desc, &subResource, &pTexture))) {
    bitmap->UnlockBits(&data);
    delete bitmap;
    return false;
  }

  D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc;
  ZeroMemory(&srvDesc, sizeof(srvDesc));
  srvDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
  srvDesc.Texture2D.MipLevels = 1;
  srvDesc.Texture2D.MostDetailedMip = 0;

  if (FAILED(device->CreateShaderResourceView(pTexture, &srvDesc, out_srv))) {
    pTexture->Release();
    bitmap->UnlockBits(&data);
    delete bitmap;
    return false;
  }

  pTexture->Release();
  bitmap->UnlockBits(&data);
  delete bitmap;

  *out_width = width;
  *out_height = height;

  return true;
}

LRESULT __stdcall WndProc(const HWND hWnd, UINT uMsg, WPARAM wParam,
                          LPARAM lParam) {
  if (showMenu) {
    ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam);
    return true; // EAT INPUT if menu is open
  }
  return CallWindowProc(oWndProc, hWnd, uMsg, wParam, lParam);
}

HRESULT __stdcall hkPresent(IDXGISwapChain *pSwapChain, UINT SyncInterval,
                            UINT Flags) {
  if (!init) {
    if (SUCCEEDED(
            pSwapChain->GetDevice(__uuidof(ID3D11Device), (void **)&pDevice))) {
      pDevice->GetImmediateContext(&pContext);
      DXGI_SWAP_CHAIN_DESC sd;
      pSwapChain->GetDesc(&sd);
      window = sd.OutputWindow;
      ID3D11Texture2D *pBackBuffer;
      pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D),
                            (LPVOID *)&pBackBuffer);
      pDevice->CreateRenderTargetView(pBackBuffer, nullptr, &pRenderTargetView);
      pBackBuffer->Release();

      ImGui::CreateContext();
      ImGuiIO &io = ImGui::GetIO();
      io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

      ImGui_ImplWin32_Init(window);
      ImGui_ImplDX11_Init(pDevice, pContext);

      oWndProc =
          (WNDPROC)SetWindowLongPtr(window, GWLP_WNDPROC, (LONG_PTR)WndProc);

      Gdiplus::GdiplusStartupInput gdiplusStartupInput;
      if (Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL) ==
          Gdiplus::Ok) {
        if (LoadTextureGDI(L"C:\\VoidCheat\\Logos\\Logo.png", pDevice,
                           &logoTexture, &logoWidth, &logoHeight)) {
          logoStatus = "OK";
        } else if (LoadTextureGDI(L"C:\\VoidCheat\\Logos\\Logo.bmp", pDevice,
                                  &logoTexture, &logoWidth, &logoHeight)) {
          logoStatus = "OK";
        }

        // Preview Textures
        LoadTextureGDI(L"C:\\VoidCheat\\Resources\\ct.png", pDevice, &ctTexture,
                       &ctWidth, &ctHeight);
        LoadTextureGDI(L"C:\\VoidCheat\\Resources\\tt.png", pDevice, &ttTexture,
                       &ttWidth, &ttHeight);

        // Sidebar Icons - fixed paths
        int dummyW, dummyH;
        LoadTextureGDI(L"C:\\VoidCheat\\Logos\\aim.bmp", pDevice, &aimIcon,
                       &dummyW, &dummyH);
        LoadTextureGDI(L"C:\\VoidCheat\\Logos\\visuals.bmp", pDevice, &espIcon,
                       &dummyW, &dummyH);
        LoadTextureGDI(L"C:\\VoidCheat\\Logos\\movement.bmp", pDevice,
                       &miscIcon, &dummyW, &dummyH);
        LoadTextureGDI(L"C:\\VoidCheat\\Logos\\player.bmp", pDevice,
                       &playerIcon, &dummyW, &dummyH);
        LoadTextureGDI(L"C:\\VoidCheat\\Logos\\misc.bmp", pDevice, &skinsIcon,
                       &dummyW, &dummyH);
        LoadTextureGDI(L"C:\\VoidCheat\\Logos\\config.bmp", pDevice,
                       &configIcon, &dummyW, &dummyH);
      }

      init = true;
    } else
      return oPresent(pSwapChain, SyncInterval, Flags);
  }

  // Keybind Logic
  int menuKey = Config::Misc::MenuKey;
  if (menuKey == 0)
    menuKey = VK_INSERT;
  if (GetAsyncKeyState(menuKey) & 1)
    showMenu = !showMenu;

  ImGui_ImplDX11_NewFrame();
  ImGui_ImplWin32_NewFrame();
  ImGui::NewFrame();

  // Cursor Fix: Handle Mouse
  if (showMenu) {
    ImGui::GetIO().MouseDrawCursor = true;
  } else {
    ImGui::GetIO().MouseDrawCursor = false;
  }

  if (showMenu) {
    ImGuiStyle &style = ImGui::GetStyle();

    // --- DARK THEME (Black/White) ---
    style.WindowRounding = 12.0f;
    style.ChildRounding = 8.0f;
    style.FrameRounding = 8.0f;
    style.GrabRounding = 8.0f;
    style.PopupRounding = 8.0f;
    style.ScrollbarRounding = 8.0f;
    style.TabRounding = 8.0f;
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;

    ImVec4 *colors = style.Colors;

    // Dark theme colors
    colors[ImGuiCol_Text] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);         // White
    colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.50f, 1.00f); // Gray
    colors[ImGuiCol_WindowBg] = ImVec4(0.10f, 0.10f, 0.10f, 0.95f); // Dark gray
    colors[ImGuiCol_ChildBg] =
        ImVec4(0.12f, 0.12f, 0.12f, 1.00f); // Slightly lighter dark
    colors[ImGuiCol_PopupBg] = ImVec4(0.08f, 0.08f, 0.08f, 0.94f); // Very dark
    colors[ImGuiCol_Border] =
        ImVec4(0.20f, 0.20f, 0.20f, 1.00f); // Dark gray border
    colors[ImGuiCol_BorderShadow] =
        ImVec4(0.00f, 0.00f, 0.00f, 0.00f); // Transparent
    colors[ImGuiCol_FrameBg] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f); // Dark frame
    colors[ImGuiCol_FrameBgHovered] =
        ImVec4(0.20f, 0.20f, 0.20f, 1.00f); // Lighter on hover
    colors[ImGuiCol_FrameBgActive] =
        ImVec4(0.25f, 0.25f, 0.25f, 1.00f); // Even lighter when active
    colors[ImGuiCol_TitleBg] = ImVec4(0.08f, 0.08f, 0.08f, 1.00f); // Dark title
    colors[ImGuiCol_TitleBgActive] =
        ImVec4(0.12f, 0.12f, 0.12f, 1.00f); // Slightly lighter title
    colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.08f, 0.08f, 0.08f, 0.75f);
    colors[ImGuiCol_MenuBarBg] = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    colors[ImGuiCol_ScrollbarBg] = ImVec4(0.02f, 0.02f, 0.02f, 0.53f);
    colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.31f, 0.31f, 0.31f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.41f, 0.41f, 0.41f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.51f, 0.51f, 0.51f, 1.00f);
    colors[ImGuiCol_CheckMark] =
        ImVec4(1.00f, 1.00f, 1.00f, 1.00f); // White checkmark
    colors[ImGuiCol_SliderGrab] =
        ImVec4(0.88f, 0.88f, 0.88f, 1.00f); // Light gray
    colors[ImGuiCol_SliderGrabActive] =
        ImVec4(1.00f, 1.00f, 1.00f, 1.00f); // White when active
    colors[ImGuiCol_Button] = ImVec4(0.18f, 0.18f, 0.18f, 1.00f); // Dark button
    colors[ImGuiCol_ButtonHovered] =
        ImVec4(0.25f, 0.25f, 0.25f, 1.00f); // Lighter on hover
    colors[ImGuiCol_ButtonActive] =
        ImVec4(0.35f, 0.35f, 0.35f, 1.00f); // Even lighter when clicked
    colors[ImGuiCol_Header] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f); // Dark header
    colors[ImGuiCol_HeaderHovered] =
        ImVec4(0.28f, 0.28f, 0.28f, 1.00f); // Lighter on hover
    colors[ImGuiCol_HeaderActive] =
        ImVec4(0.35f, 0.35f, 0.35f, 1.00f); // White when active
    colors[ImGuiCol_Separator] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    colors[ImGuiCol_SeparatorHovered] = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
    colors[ImGuiCol_SeparatorActive] = ImVec4(0.40f, 0.40f, 0.40f, 1.00f);
    colors[ImGuiCol_ResizeGrip] = ImVec4(0.26f, 0.26f, 0.26f, 1.00f);
    colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
    colors[ImGuiCol_ResizeGripActive] = ImVec4(0.45f, 0.45f, 0.45f, 1.00f);
    colors[ImGuiCol_Tab] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
    colors[ImGuiCol_TabHovered] = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
    colors[ImGuiCol_TabActive] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    colors[ImGuiCol_TabUnfocused] = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.18f, 0.18f, 0.18f, 1.00f);
    colors[ImGuiCol_PlotLines] = ImVec4(0.61f, 0.61f, 0.61f, 1.00f);
    colors[ImGuiCol_PlotLinesHovered] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
    colors[ImGuiCol_PlotHistogram] = ImVec4(0.90f, 0.90f, 0.90f, 1.00f);
    colors[ImGuiCol_PlotHistogramHovered] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
    colors[ImGuiCol_TableHeaderBg] = ImVec4(0.19f, 0.19f, 0.19f, 1.00f);
    colors[ImGuiCol_TableBorderStrong] = ImVec4(0.31f, 0.31f, 0.31f, 1.00f);
    colors[ImGuiCol_TableBorderLight] = ImVec4(0.23f, 0.23f, 0.23f, 1.00f);
    colors[ImGuiCol_TableRowBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_TableRowBgAlt] = ImVec4(1.00f, 1.00f, 1.00f, 0.06f);
    colors[ImGuiCol_TextSelectedBg] = ImVec4(0.26f, 0.26f, 0.26f, 1.00f);
    colors[ImGuiCol_DragDropTarget] = ImVec4(1.00f, 1.00f, 1.00f, 0.90f);
    colors[ImGuiCol_NavHighlight] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
    colors[ImGuiCol_NavWindowingHighlight] = ImVec4(1.00f, 1.00f, 1.00f, 0.70f);
    colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.80f, 0.80f, 0.80f, 0.20f);
    colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.60f);

    ImGui::SetNextWindowSize(ImVec2(1000, 600), ImGuiCond_FirstUseEver);
    ImGui::Begin("VOID", &showMenu,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);

    // --- CUSTOM TITLE BAR ---
    ImGui::BeginGroup();
    {
      if (logoTexture) {
        ImGui::Image((void *)logoTexture, ImVec2(32, 32));
      } else {
        ImGui::GetWindowDrawList()->AddRectFilled(
            ImGui::GetCursorScreenPos(),
            ImVec2(ImGui::GetCursorScreenPos().x + 32,
                   ImGui::GetCursorScreenPos().y + 32),
            IM_COL32(30, 30, 30, 255), 8.0f);
        ImGui::Dummy(ImVec2(32, 32));
      }
      ImGui::SameLine();
      ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 4);
      ImGui::TextColored(ImVec4(1, 1, 1, 1), "VOID");

      ImGui::SameLine(ImGui::GetWindowWidth() - 40);
      if (ImGui::Button("X", ImVec2(30, 30)))
        showMenu = false;
    }
    ImGui::EndGroup();
    ImGui::Separator();
    ImGui::Spacing();

    // --- SIDEBAR ---
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 15.0f);
    ImGui::BeginChild("Sidebar", ImVec2(220, 0), true,
                      ImGuiWindowFlags_NoScrollbar);
    {
      ImGui::Spacing();

      // Category Buttons with Icons
      const char *tabs[] = {"AIM",    "VISUALS", "MOVEMENT",
                            "PLAYER", "MISC",    "CONFIG"};
      ID3D11ShaderResourceView *icons[] = {aimIcon,    espIcon,   miscIcon,
                                           playerIcon, skinsIcon, configIcon};

      float dt = ImGui::GetIO().DeltaTime;

      for (int i = 0; i < 6; i++) {
        bool isActive = (activeTab == i);
        bool isHovered = false;

        ImGui::PushID(i);

        // Animate hover value
        float targetHover = 0.0f;

        // Dark Theme Button Style - animated
        float h = buttonHover[i];
        ImVec4 btnCol = ImVec4(0.15f + h * 0.10f, 0.15f + h * 0.10f,
                               0.15f + h * 0.10f, 1.00f);
        if (isActive)
          btnCol = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);

        ImGui::PushStyleColor(ImGuiCol_Button, btnCol);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, btnCol);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, btnCol);

        // Space for Icon + Text
        ImGui::SetCursorPosX(10);
        if (ImGui::Button("##tabbtn", ImVec2(200, 55))) {
          if (activeTab != i) {
            pendingTab = i;
            tabFadeDir = -1.0f; // Start fade out
          }
        }

        // Track hover for animation
        isHovered = ImGui::IsItemHovered();
        targetHover = isHovered ? 1.0f : 0.0f;
        buttonHover[i] += (targetHover - buttonHover[i]) * dt * 10.0f;
        if (buttonHover[i] < 0.01f)
          buttonHover[i] = 0.0f;
        if (buttonHover[i] > 0.99f)
          buttonHover[i] = 1.0f;

        ImGui::SetNextItemAllowOverlap();

        // Render Icon and Text OVER the button
        ImVec2 p = ImGui::GetItemRectMin();
        ImDrawList *draw = ImGui::GetWindowDrawList();

        // Active indicator: left white bar
        if (isActive) {
          draw->AddRectFilled(ImVec2(p.x, p.y + 8), ImVec2(p.x + 3, p.y + 47),
                              IM_COL32(255, 255, 255, 220), 2.0f);
        }

        if (icons[i]) {
          draw->AddImage((void *)icons[i], ImVec2(p.x + 15, p.y + 12),
                         ImVec2(p.x + 45, p.y + 42));
        } else {
          // Placeholder: Circle
          draw->AddCircleFilled(ImVec2(p.x + 30, p.y + 30), 12.0f,
                                IM_COL32(50, 50, 50, 255));
        }

        // Draw Text
        draw->AddText(ImVec2(p.x + 60, p.y + 20),
                      isActive ? IM_COL32(255, 255, 255, 255)
                               : IM_COL32(150, 150, 150, 255),
                      tabs[i]);

        ImGui::PopStyleColor(3); // Button colors
        ImGui::Spacing();
        ImGui::PopID();
      }

      // Branding at bottom
      ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 70);
      ImGui::Separator();
      ImGui::Spacing();

      ImGui::SetCursorPosX(15);
      if (logoTexture) {
        ImGui::Image((void *)logoTexture, ImVec2(25, 25));
        ImGui::SameLine();
      }
      ImGui::TextColored(ImVec4(0.9f, 0.9f, 0.9f, 1.00f), "Void By oopa19111");
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    ImGui::SameLine();

    // --- MAIN CONTENT ---
    ImGui::BeginChild("Content", ImVec2(0, 0), true);
    {
      if (activeTab == 0) { // AIM
        ImGui::Text("AIM");
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::BeginChild("AimSettings", ImVec2(0, 0), false);
        {
          ImGui::Checkbox("Enabled", &Config::Aimbot::Enabled);
          ImGui::Checkbox("Silent Aim", &Config::Aimbot::Silent);
          ImGui::Checkbox("On Fire", &Config::Aimbot::OnFire);
          ImGui::Checkbox("Visible Check", &Config::Aimbot::VisibleCheck);

          ImGui::Spacing();
          ImGui::SliderFloat("FOV", &Config::Aimbot::Fov, 0.0f, 30.0f);
          ImGui::Checkbox("Draw FOV", &Config::Aimbot::DrawFov);
          ImGui::SliderFloat("Smooth", &Config::Aimbot::Smooth, 1.0f, 50.0f);

          ImGui::Separator();
          ImGui::Text("Bones");
          static const char *bones[] = {"Head", "Chest", "Legs"};
          static int currentBone = 0;
          if (Config::Aimbot::BoneHead)
            currentBone = 0;
          else if (Config::Aimbot::BoneChest)
            currentBone = 1;
          else if (Config::Aimbot::BoneLegs)
            currentBone = 2;

          if (ImGui::Combo("Bone", &currentBone, bones, IM_ARRAYSIZE(bones))) {
            Config::Aimbot::BoneHead = (currentBone == 0);
            Config::Aimbot::BoneChest = (currentBone == 1);
            Config::Aimbot::BoneLegs = (currentBone == 2);
          }

          ImGui::Separator();
          ImGui::Checkbox("RCS", &Config::Aimbot::RCS);
          ImGui::Checkbox("Standalone RCS", &Config::Aimbot::StandaloneRCS);
          ImGui::SliderFloat("Scale X", &Config::Aimbot::RCSScaleX, 0.0f, 2.0f);
          ImGui::SliderFloat("Scale Y", &Config::Aimbot::RCSScaleY, 0.0f, 2.0f);

          ImGui::Separator();
          ImGui::Checkbox("Triggerbot", &Config::Triggerbot::Enabled);
          ImGui::SliderInt("Delay (ms)", &Config::Triggerbot::Delay, 0, 500);
        }
        ImGui::EndChild();
      } else if (activeTab == 1) { // VISUALS
        ImGui::Columns(2, "VisualsCols", false);
        ImGui::SetColumnWidth(0, 400);

        ImGui::BeginGroup();
        float visualsStartY = ImGui::GetCursorPosY();
        ImGui::Text("ESP");
        ImGui::Separator();
        ImGui::Checkbox("Enable ESP", &Config::Visuals::Enabled);
        ImGui::Checkbox("Box", &Config::Visuals::Box);
        ImGui::Checkbox("Health", &Config::Visuals::HealthBar);
        ImGui::Checkbox("Skeleton", &Config::Visuals::Skeleton);
        ImGui::Checkbox("Names", &Config::Visuals::Name);
        ImGui::Checkbox("Snaplines", &Config::Visuals::Snaplines);
        ImGui::Checkbox("Weapon", &Config::Visuals::WeaponESP);

        ImGui::Separator();
        ImGui::ColorEdit4("Box Color", Config::Visuals::BoxColor,
                          ImGuiColorEditFlags_NoInputs);
        ImGui::ColorEdit4("Skel Color", Config::Visuals::SkeletonColor,
                          ImGuiColorEditFlags_NoInputs);
        ImGui::ColorEdit4("Visible Color", Config::Visuals::VisibleColor,
                          ImGuiColorEditFlags_NoInputs);

        ImGui::Separator();
        ImGui::Text("Chams");
        ImGui::Checkbox("Enable Chams", &Config::Visuals::Chams);
        if (Config::Visuals::Chams) {
          ImGui::ColorEdit4("Chams Color", Config::Visuals::ChamsColor,
                            ImGuiColorEditFlags_NoInputs);
        }

        ImGui::Separator();
        ImGui::Text("Glow");
        ImGui::Checkbox("Enable Glow", &Config::Visuals::Glow);
        if (Config::Visuals::Glow) {
          ImGui::ColorEdit4("Glow Color", Config::Visuals::GlowColor,
                            ImGuiColorEditFlags_NoInputs);
        }

        ImGui::EndGroup();

        ImGui::NextColumn();
        ImGui::SetCursorPosY(visualsStartY);
        if (ImGui::Button(Config::Misc::PreviewModel == 0 ? "Switch to TT"
                                                          : "Switch to CT",
                          ImVec2(-1, 35))) {
          Config::Misc::PreviewModel =
              (Config::Misc::PreviewModel == 0 ? 1 : 0);
        }

        ImGui::BeginChild("PreviewArea", ImVec2(0, 0), true);
        {
          ImVec2 pPos = ImGui::GetCursorScreenPos();
          ID3D11ShaderResourceView *currentTex =
              (Config::Misc::PreviewModel == 0 ? ctTexture : ttTexture);
          float previewScale = 0.85f;
          ImVec2 modelSize(380.0f * previewScale, 470.0f * previewScale);

          if (currentTex) {
            ImGui::Image((void *)currentTex, modelSize);
            ImDrawList *draw = ImGui::GetWindowDrawList();
            ImVec2 boxMin(pPos.x + 50 * previewScale,
                          pPos.y + 20 * previewScale);
            ImVec2 boxMax(pPos.x + 330 * previewScale,
                          pPos.y + 450 * previewScale);

            if (Config::Visuals::Box) {
              ImU32 col =
                  IM_COL32((int)(Config::Visuals::BoxColor[0] * 255),
                           (int)(Config::Visuals::BoxColor[1] * 255),
                           (int)(Config::Visuals::BoxColor[2] * 255), 255);
              draw->AddRect(boxMin, boxMax, col, 0.0f, 0, 2.0f);
            }
            if (Config::Visuals::HealthBar) {
              draw->AddRectFilled(ImVec2(boxMin.x - 6, boxMin.y),
                                  ImVec2(boxMin.x - 2, boxMax.y),
                                  IM_COL32(0, 255, 0, 255));
              draw->AddRect(ImVec2(boxMin.x - 6, boxMin.y),
                            ImVec2(boxMin.x - 2, boxMax.y),
                            IM_COL32(0, 0, 0, 255));
            }
            if (Config::Visuals::Name) {
              draw->AddText(ImVec2(boxMin.x + (boxMax.x - boxMin.x) / 2 - 10,
                                   boxMin.y - 15),
                            IM_COL32(255, 255, 255, 255), "Bot");
            }
            if (Config::Visuals::WeaponESP) {
              draw->AddText(ImVec2(boxMin.x + (boxMax.x - boxMin.x) / 2 - 15,
                                   boxMax.y + 2),
                            IM_COL32(255, 255, 255, 255), "AK-47");
            }
            if (Config::Visuals::Skeleton) {
              ImU32 col =
                  IM_COL32((int)(Config::Visuals::SkeletonColor[0] * 255),
                           (int)(Config::Visuals::SkeletonColor[1] * 255),
                           (int)(Config::Visuals::SkeletonColor[2] * 255), 255);
              float centerX = pPos.x + 190 * previewScale;
              ImVec2 head(centerX, pPos.y + 50 * previewScale);
              ImVec2 neck(centerX, pPos.y + 80 * previewScale);
              ImVec2 pelvis(centerX, pPos.y + 240 * previewScale);
              draw->AddLine(head, neck, col, 1.5f);
              draw->AddLine(neck, pelvis, col, 1.5f);
              draw->AddLine(neck,
                            ImVec2(centerX - 60 * previewScale,
                                   pPos.y + 180 * previewScale),
                            col, 1.5f);
              draw->AddLine(neck,
                            ImVec2(centerX + 60 * previewScale,
                                   pPos.y + 180 * previewScale),
                            col, 1.5f);
              draw->AddLine(pelvis,
                            ImVec2(centerX - 40 * previewScale, boxMax.y), col,
                            1.5f);
              draw->AddLine(pelvis,
                            ImVec2(centerX + 40 * previewScale, boxMax.y), col,
                            1.5f);
            }
            if (Config::Visuals::Snaplines) {
              ImU32 col =
                  IM_COL32((int)(Config::Visuals::SnaplineColor[0] * 255),
                           (int)(Config::Visuals::SnaplineColor[1] * 255),
                           (int)(Config::Visuals::SnaplineColor[2] * 255), 255);
              draw->AddLine(
                  ImVec2(ImGui::GetIO().DisplaySize.x / 2,
                         ImGui::GetIO().DisplaySize.y),
                  ImVec2(boxMin.x + (boxMax.x - boxMin.x) / 2, boxMax.y), col);
            }
          }
        }
        ImGui::EndChild();
        ImGui::Columns(1);
      } else if (activeTab == 2) { // MOVEMENT
        ImGui::Text("MOVEMENT");
        ImGui::Separator();
        ImGui::Checkbox("Bunny Hop", &Config::Misc::BunnyHop);
      } else if (activeTab == 3) { // PLAYER
        ImGui::Text("PLAYER");
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::SliderFloat("FOV", &Config::Player::FieldOfView, 60.0f, 140.0f);
        ImGui::SliderFloat("Viewmodel FOV", &Config::Player::ViewmodelFOV,
                           30.0f, 120.0f);
        ImGui::Separator();
        ImGui::Text("Environment");
        ImGui::Checkbox("Night Mode", &Config::Player::NightMode);
        ImGui::ColorEdit3("Atmosphere Color", Config::Player::AtmosphereColor,
                          ImGuiColorEditFlags_NoInputs);
        ImGui::Checkbox("Sky Color Specific",
                        &Config::Visuals::NightMode); // Re-use for sky?
        ImGui::ColorEdit3("Sky Box Color", Config::Visuals::SkyColor,
                          ImGuiColorEditFlags_NoInputs);
        ImGui::Separator();
        ImGui::Text("Viewmodel");
        ImGui::Checkbox("Enable Viewmodel Color",
                        &Config::Player::ViewmodelEnabled);
        ImGui::ColorEdit3("Color", Config::Player::ViewmodelColor,
                          ImGuiColorEditFlags_NoInputs);
      } else if (activeTab == 4) { // MISC
        ImGui::Text("MISCELLANEOUS");
        ImGui::Separator();
        ImGui::Spacing();

        // Skin Changer section
        if (ImGui::CollapsingHeader("Skin Changer",
                                    ImGuiTreeNodeFlags_DefaultOpen)) {
          ImGui::Checkbox("Enabled", &Config::Misc::SkinChanger);
          const char *knifeModels[] = {"Default",  "Bayonet", "Flip",    "Gut",
                                       "Karambit", "M9",      "Huntsman"};
          ImGui::Combo("Knife Model", &Config::Misc::KnifeModel, knifeModels,
                       IM_ARRAYSIZE(knifeModels));
        }

        ImGui::Separator();
        ImGui::Checkbox("Anti-Flash", &Config::Misc::AntiFlash);
        ImGui::Checkbox("Bomb Info", &Config::Misc::BombInfo);
        ImGui::Checkbox("Bomb Timer", &Config::Misc::BombTimer);
        ImGui::Checkbox("Grenade Timers", &Config::Misc::GrenadeTimers);
        ImGui::Checkbox("Spectator List", &Config::Misc::SpectatorList);
        ImGui::Separator();
        ImGui::Checkbox("Show FPS", &Config::Misc::ShowFPS);
        ImGui::Checkbox("Show Ping", &Config::Misc::ShowPing);
        ImGui::Separator();

        ImGui::Text("Menu Bind");
        static bool waitingForKey = false;
        char keyName[32];
        GetKeyNameTextA(MapVirtualKeyA(Config::Misc::MenuKey, MAPVK_VK_TO_VSC)
                            << 16,
                        keyName, 32);
        std::string label = waitingForKey
                                ? "PRESS ANY KEY..."
                                : "Menu: [" + std::string(keyName) + "]";
        if (ImGui::Button(label.c_str(), ImVec2(-1, 40)))
          waitingForKey = true;
        if (waitingForKey) {
          for (int k = 1; k < 255; k++) {
            if (GetAsyncKeyState(k) & 0x8000) {
              if (k != VK_LBUTTON && k != VK_RBUTTON) {
                Config::Misc::MenuKey = k;
                waitingForKey = false;
              }
            }
          }
        }
      } else if (activeTab == 5) { // CONFIG
        ImGui::Text("CONFIGURATIONS");
        ImGui::Separator();
        static char configName[32] = "user_profile";
        ImGui::InputText("Profile Name", configName, 32);
        ImGui::Spacing();
        if (ImGui::Button("SAVE", ImVec2(100, 35)))
          Config::Save(std::string(configName) + ".ini");
        ImGui::SameLine();
        if (ImGui::Button("LOAD", ImVec2(100, 35)))
          Config::Load(std::string(configName) + ".ini");
        ImGui::SameLine();
        if (ImGui::Button("DELETE", ImVec2(100, 35)))
          Config::Delete(std::string(configName) + ".ini");
        ImGui::Separator();
        ImGui::Text("Saved Profiles:");
        auto configs = Config::GetConfigs();
        for (const auto &cfg : configs) {
          if (ImGui::Selectable(cfg.c_str())) {
            strncpy_s(configName, 32, cfg.c_str(), 31);
            if (strlen(configName) > 4)
              configName[strlen(configName) - 4] = 0;
          }
        }
      }
    }
    ImGui::EndChild(); // End Content

    ImGui::End(); // End VOID Window

    // --- TAB FADE ANIMATION UPDATE ---
    {
      float dt = ImGui::GetIO().DeltaTime;
      float fadeSpeed = 6.0f;

      if (tabFadeDir < 0.0f) {
        // Fading out
        tabAlpha -= dt * fadeSpeed;
        if (tabAlpha <= 0.0f) {
          tabAlpha = 0.0f;
          tabFadeDir = 1.0f;
          if (pendingTab >= 0) {
            activeTab = pendingTab;
            pendingTab = -1;
          }
        }
      } else if (tabFadeDir > 0.0f) {
        // Fading in
        tabAlpha += dt * fadeSpeed;
        if (tabAlpha >= 1.0f) {
          tabAlpha = 1.0f;
          tabFadeDir = 0.0f;
        }
      }
    }

    // --- BETA POPUP ---
    if (Config::Misc::ShowBetaPopup) {
      ImGui::SetNextWindowSize(ImVec2(380, 0), ImGuiCond_Always);
      float sw = ImGui::GetIO().DisplaySize.x;
      float sh = ImGui::GetIO().DisplaySize.y;
      ImGui::SetNextWindowPos(ImVec2(sw / 2.0f - 190.0f, sh / 2.0f - 120.0f),
                              ImGuiCond_Always);
      ImGui::SetNextWindowBgAlpha(0.97f);

      ImGuiWindowFlags popupFlags =
          ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
          ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar;

      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24, 24));
      ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 16.0f);
      ImGui::PushStyleColor(ImGuiCol_WindowBg,
                            ImVec4(0.08f, 0.08f, 0.08f, 0.98f));
      ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.3f, 0.3f, 0.3f, 1.0f));

      if (ImGui::Begin("##BetaPopup", nullptr, popupFlags)) {
        ImDrawList *dl = ImGui::GetWindowDrawList();
        ImVec2 wPos = ImGui::GetWindowPos();
        ImVec2 wSize = ImGui::GetWindowSize();

        // Top accent line
        dl->AddRectFilled(ImVec2(wPos.x, wPos.y),
                          ImVec2(wPos.x + wSize.x, wPos.y + 3),
                          IM_COL32(255, 255, 255, 200), 16.0f);

        ImGui::Spacing();
        ImGui::Spacing();

        // Logo + Title
        if (logoTexture) {
          ImGui::Image((void *)logoTexture, ImVec2(28, 28));
          ImGui::SameLine();
          ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 3);
        }
        ImGui::SetWindowFontScale(1.25f);
        ImGui::TextColored(ImVec4(1, 1, 1, 1), "VOID CHEAT");
        ImGui::SetWindowFontScale(1.0f);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.85f, 0.85f, 1.0f));
        ImGui::TextWrapped("You are running a BETA build. Features may be "
                           "unstable or incomplete. Use at your own risk.");
        ImGui::PopStyleColor();

        ImGui::Spacing();
        ImGui::Spacing();

        // Warning bullets
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.2f, 1.0f));
        ImGui::BulletText("Some features may cause crashes.");
        ImGui::BulletText("Offsets may be outdated after CS2 updates.");
        ImGui::BulletText("Report bugs to the developer.");
        ImGui::PopStyleColor();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        static bool dontShowAgain = false;
        ImGui::Checkbox("Don't show again", &dontShowAgain);

        ImGui::Spacing();

        if (ImGui::Button("I UNDERSTAND", ImVec2(-1, 38))) {
          Config::Misc::ShowBetaPopup = false;
          if (dontShowAgain) {
            // Save to config so it persists
            Config::Save("void_settings.ini");
          }
        }
      }
      ImGui::End();
      ImGui::PopStyleColor(2);
      ImGui::PopStyleVar(2);
    }

  } // End of if (showMenu)

  // Logic & Overlay
  uintptr_t clientBase = (uintptr_t)GetModuleHandleA("client.dll");
  if (!clientBase)
    return oPresent(pSwapChain, SyncInterval, Flags);

  ImDrawList *drawList = ImGui::GetBackgroundDrawList();

  // Atmosphere Color / Night Mode Overlay
  if (Config::Player::NightMode || (Config::Player::AtmosphereColor[0] > 0 ||
                                    Config::Player::AtmosphereColor[1] > 0 ||
                                    Config::Player::AtmosphereColor[2] > 0)) {
    float alpha = Config::Player::NightMode ? 0.4f : 0.2f;
    ImU32 col = IM_COL32((int)(Config::Player::AtmosphereColor[0] * 255),
                         (int)(Config::Player::AtmosphereColor[1] * 255),
                         (int)(Config::Player::AtmosphereColor[2] * 255),
                         (int)(alpha * 255));
    drawList->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, col);
  }

  // FOV Circle
  if (Config::Aimbot::Enabled && Config::Aimbot::DrawFov) {
    // Correct FOV Calculation
    // We need the screen center.
    ImVec2 displaySize = ImGui::GetIO().DisplaySize;
    ImVec2 center = ImVec2(displaySize.x * 0.5f, displaySize.y * 0.5f);

    // FOV in pixels = tan(deg2rad(FOV)/2) / tan(deg2rad(CameraFOV)/2) *
    // ScreenHeight / 2 CS2 default FOV is 90 (horizontal) or 74 (vertical)?
    // Typically we calculate radius based on screen height for vertical FOV
    // scaling. tan(fov/2 * PI/180) / tan(90/2 * PI/180) * (ScreenWidht / 2)

    float radius = tanf(Config::Aimbot::Fov * 3.14159f / 360.0f) /
                   tanf(90.0f * 3.14159f / 360.0f) * (displaySize.x * 0.5f);

    // Check if radius is valid
    if (radius > 0.0f) {
      drawList->AddCircle(center, radius,
                          IM_COL32((int)(Config::Aimbot::FovColor[0] * 255),
                                   (int)(Config::Aimbot::FovColor[1] * 255),
                                   (int)(Config::Aimbot::FovColor[2] * 255),
                                   255),
                          64);
    }
  }

  // Logo
  if (logoTexture) {
    ImGui::GetForegroundDrawList()->AddImage(
        (void *)logoTexture, ImVec2(10, 10), ImVec2(10 + 50, 10 + 50));
  } else {
    ImGui::GetForegroundDrawList()->AddRectFilled(
        ImVec2(10, 10), ImVec2(60, 60), IM_COL32(20, 20, 20, 255));
    ImGui::GetForegroundDrawList()->AddText(
        ImVec2(15, 25), IM_COL32(255, 255, 255, 255), "LOGO");
  }

  // FPS & Ping
  if (Config::Misc::ShowFPS) {
    char fpsStr[32];
    sprintf_s(fpsStr, "FPS: %.0f", ImGui::GetIO().Framerate);
    ImGui::GetForegroundDrawList()->AddText(ImVec2(10, 70),
                                            IM_COL32(0, 255, 0, 255), fpsStr);
  }
  if (Config::Misc::ShowPing) {
    ImGui::GetForegroundDrawList()->AddText(
        ImVec2(10, 85), IM_COL32(0, 255, 0, 255), "Ping: 25ms");
  }

  if (clientBase) {
    uintptr_t localPlayerPawn =
        *(uintptr_t *)(clientBase + Offsets::dwLocalPlayerPawn);
    if (localPlayerPawn && !IsBadReadPtr((void *)localPlayerPawn, 8)) {
      Features::RunTriggerbot(localPlayerPawn, clientBase);
      Features::RunAimbot(localPlayerPawn, clientBase);
      Features::RunMisc(localPlayerPawn, clientBase); // Run Bhop
      Features::RunSkinChanger();                     // Run Skin Changer

      // V30: FOV Changer Logic - with safety checks
      uintptr_t cameraServices =
          *(uintptr_t *)(localPlayerPawn + Offsets::m_pCameraServices);
      if (cameraServices && cameraServices > 0x1000000) {
        *(uint32_t *)(cameraServices + Offsets::m_iDesiredFOV) =
            (uint32_t)Config::Player::FieldOfView;
      }

      // V31: Viewmodel FOV - with safety check
      if (localPlayerPawn > 0x1000000) {
        *(float *)(localPlayerPawn + Offsets::m_flViewmodelFOV) =
            Config::Player::ViewmodelFOV;
      }

      // Night Mode / Atmosphere Color
      if (Config::Player::NightMode) {
        // Modulate local player render color for atmosphere effect
        ImU32 atmosphereCol =
            IM_COL32((int)(Config::Player::AtmosphereColor[0] * 255),
                     (int)(Config::Player::AtmosphereColor[1] * 255),
                     (int)(Config::Player::AtmosphereColor[2] * 255), 255);

        // Apply to local player pawn
        if (localPlayerPawn > 0x1000000) {
          *(ImU32 *)(localPlayerPawn + Offsets::m_clrRender) = atmosphereCol;
        }
      }

      // V33: Bomb Timer Call
      Features::RenderBombTimer(clientBase);

      Features::RenderESP(ImGui::GetBackgroundDrawList());
    }
  }

  ImGui::Render();
  pContext->OMSetRenderTargets(1, &pRenderTargetView, nullptr);
  ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

  return oPresent(pSwapChain, SyncInterval, Flags);
}

HRESULT __stdcall hkResizeBuffers(IDXGISwapChain *pSwapChain, UINT BufferCount,
                                  UINT Width, UINT Height,
                                  DXGI_FORMAT NewFormat, UINT SwapChainFlags) {
  if (pRenderTargetView) {
    pContext->OMSetRenderTargets(0, 0, 0);
    pRenderTargetView->Release();
  }
  HRESULT hr = oResizeBuffers(pSwapChain, BufferCount, Width, Height, NewFormat,
                              SwapChainFlags);
  ID3D11Texture2D *pBuffer;
  pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)&pBuffer);
  if (SUCCEEDED(pDevice->CreateRenderTargetView(pBuffer, nullptr,
                                                &pRenderTargetView))) {
    pBuffer->Release();
  }
  ImGui_ImplDX11_InvalidateDeviceObjects();
  ImGui_ImplDX11_CreateDeviceObjects();
  return hr;
}

void Initialize() {
  D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
  D3D_FEATURE_LEVEL level;
  DXGI_SWAP_CHAIN_DESC scd = {};
  scd.BufferCount = 1;
  scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  scd.OutputWindow = GetForegroundWindow();
  scd.SampleDesc.Count = 1;
  scd.Windowed = TRUE;
  scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

  ID3D11Device *d3dDevice = nullptr;
  ID3D11DeviceContext *d3dContext = nullptr;
  IDXGISwapChain *swapChain = nullptr;

  typedef HRESULT(WINAPI * tD3D11CreateDeviceAndSwapChain)(
      IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL *,
      UINT, UINT, const DXGI_SWAP_CHAIN_DESC *, IDXGISwapChain **,
      ID3D11Device **, D3D_FEATURE_LEVEL *, ID3D11DeviceContext **);

  tD3D11CreateDeviceAndSwapChain pD3D11CreateDeviceAndSwapChain = nullptr;
  HMODULE hD3D11 = LoadLibraryA("d3d11.dll");
  if (hD3D11) {
    pD3D11CreateDeviceAndSwapChain =
        (tD3D11CreateDeviceAndSwapChain)GetProcAddress(
            hD3D11, "D3D11CreateDeviceAndSwapChain");
  } else {
    return; // Failed to load d3d11.dll
  }

  if (!pD3D11CreateDeviceAndSwapChain) {
    FreeLibrary(hD3D11);
    return;
  }

  HRESULT hr = pD3D11CreateDeviceAndSwapChain(
      nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2,
      D3D11_SDK_VERSION, &scd, &swapChain, &d3dDevice, &level, &d3dContext);
  if (FAILED(hr)) {
    hr = pD3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION,
        &scd, &swapChain, &d3dDevice, &level, &d3dContext);
  }
  if (SUCCEEDED(hr) && swapChain) {
    void **pVMT = *(void ***)swapChain;
    MH_Initialize();
    MH_CreateHook(pVMT[8], &hkPresent, (LPVOID *)&oPresent);
    MH_CreateHook(pVMT[13], &hkResizeBuffers, (LPVOID *)&oResizeBuffers);
    MH_EnableHook(MH_ALL_HOOKS);
    swapChain->Release();
    d3dDevice->Release();
    d3dContext->Release();
  }
  // We can free d3d11 here since we only used it to get the swapchain vtable
  // addresses checking if freeing it causes issues with the hook... usually
  // it's fine as the game loaded d3d11 already.
  FreeLibrary(hD3D11);
}

void Cleanup() {
  if (gdiplusToken)
    Gdiplus::GdiplusShutdown(gdiplusToken);
  MH_DisableHook(MH_ALL_HOOKS);
  MH_Uninitialize();
  if (window && oWndProc)
    SetWindowLongPtr(window, GWLP_WNDPROC, (LONG_PTR)oWndProc);
}
} // namespace Hooks
