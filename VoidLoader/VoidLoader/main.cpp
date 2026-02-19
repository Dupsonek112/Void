#include <Windows.h>
// ─── Windows.h must be first to define types for TlHelp32.h ───
#include <TlHelp32.h>

#include <chrono>
#include <commctrl.h>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <shellapi.h>
#include <string>
#include <thread>

/*
 * VoidLoader - Self-Contained CS2 Injector
 * Embeds VoidCheatCS2.dll, extracts to C:\Users\Public\, launches CS2 with
 * -insecure -allow_third_party_software, then injects.
 */

// ─── Config
// ───────────────────────────────────────────────────────────────────
static const wchar_t *CS2_EXE = L"cs2.exe";
static const wchar_t *STEAM_URL =
    L"steam://rungameid/730//-allow_third_party_software";
static const wchar_t *DLL_FNAME = L"VoidCheatCS2.dll";
static const int WIN_W = 500;
static const int WIN_H = 320;
#define BTN_INJECT 1001
#define BTN_EXIT 1002

// ─── State
// ────────────────────────────────────────────────────────────────────
enum class State {
  IDLE,
  EXTRACTING,
  LAUNCHING,
  WAITING,
  INJECTING,
  SUCCESS,
  ERR
};
static State g_state = State::IDLE;
static HWND g_hwnd = nullptr;
static HWND g_btnInject = nullptr;
static HWND g_btnExit = nullptr;
static std::wstring g_status = L"Ready. Click INJECT to launch CS2 and inject.";
static std::wstring g_errDetail = L"";
static HFONT g_fontTitle = nullptr;
static HFONT g_fontNorm = nullptr;
static HFONT g_fontBtn = nullptr;

// ─── Helpers
// ──────────────────────────────────────────────────────────────────
static std::wstring GetTempDllPath() {
  std::wstring dir = L"C:\\Users\\Public\\";
  // No need to create C:\Users\Public, it always exists.

  // Use timestamp to generate unique filename
  // This prevents ERROR_SHARING_VIOLATION if the DLL is still loaded in CS2
  auto now = std::chrono::system_clock::now();
  auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                now.time_since_epoch())
                .count();
  return dir + L"VoidCheatCS2_" + std::to_wstring(ms) + L".dll";
}

static bool ExtractEmbeddedDll(const std::wstring &outPath) {
  HMODULE hSelf = GetModuleHandleW(nullptr);

  // Try numeric ID 101 with RT_RCDATA
  HRSRC hRes = FindResourceW(hSelf, MAKEINTRESOURCEW(101), RT_RCDATA);
  if (!hRes) {
    g_errDetail = L"FindResource err=" + std::to_wstring(GetLastError());
    return false;
  }
  HGLOBAL hGlob = LoadResource(hSelf, hRes);
  if (!hGlob) {
    g_errDetail = L"LoadResource err=" + std::to_wstring(GetLastError());
    return false;
  }
  LPVOID pData = LockResource(hGlob);
  DWORD size = SizeofResource(hSelf, hRes);
  if (!pData || size == 0) {
    g_errDetail = L"LockResource/Size=0 err=" + std::to_wstring(GetLastError());
    return false;
  }

  HANDLE hFile = CreateFileW(outPath.c_str(), GENERIC_WRITE, 0, nullptr,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (hFile == INVALID_HANDLE_VALUE) {
    g_errDetail = L"CreateFile err=" + std::to_wstring(GetLastError());
    return false;
  }
  DWORD written = 0;
  WriteFile(hFile, pData, size, &written, nullptr);
  CloseHandle(hFile);
  if (written != size) {
    g_errDetail = L"Write mismatch " + std::to_wstring(written) + L"/" +
                  std::to_wstring(size);
    return false;
  }
  return true;
}

// ─── Logging
// ────────────────────────────────────────────────────────────
static void Log(const std::wstring &msg) {
  std::ofstream out("C:\\Users\\Public\\void_loader_debug.txt", std::ios::app);
  if (out.good()) {
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    // Convert time_t to tm struct for formatting
    std::tm tm_buf;
    localtime_s(&tm_buf, &t); // Use localtime_s for thread safety
    char time_str[100];
    std::strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", &tm_buf);
    out << "[" << time_str << "] " << std::string(msg.begin(), msg.end())
        << std::endl;
  }
}

static DWORD FindProcessId(const wchar_t *name); // Forward decl

static bool InjectDLL(DWORD pid, const std::wstring &dllPath) {
  Log(L"Injecting into PID: " + std::to_wstring(pid));
  HANDLE hProc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
  if (!hProc) {
    g_errDetail = L"OpenProcess err=" + std::to_wstring(GetLastError());
    Log(L"FAIL: " + g_errDetail);
    return false;
  }

  SIZE_T sz = (dllPath.size() + 1) * sizeof(wchar_t);
  LPVOID mem = VirtualAllocEx(hProc, nullptr, sz, MEM_COMMIT | MEM_RESERVE,
                              PAGE_READWRITE);
  if (!mem) {
    g_errDetail = L"VirtualAllocEx err=" + std::to_wstring(GetLastError());
    Log(L"FAIL: " + g_errDetail);
    CloseHandle(hProc);
    return false;
  }

  if (!WriteProcessMemory(hProc, mem, dllPath.c_str(), sz, nullptr)) {
    g_errDetail = L"WriteProcessMemory err=" + std::to_wstring(GetLastError());
    Log(L"FAIL: " + g_errDetail);
    VirtualFreeEx(hProc, mem, 0, MEM_RELEASE);
    CloseHandle(hProc);
    return false;
  }

  LPTHREAD_START_ROUTINE loadLib = reinterpret_cast<LPTHREAD_START_ROUTINE>(
      GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));

  HANDLE hThread =
      CreateRemoteThread(hProc, nullptr, 0, loadLib, mem, 0, nullptr);
  if (!hThread) {
    g_errDetail = L"CreateRemoteThread err=" + std::to_wstring(GetLastError());
    Log(L"FAIL: " + g_errDetail);
    VirtualFreeEx(hProc, mem, 0, MEM_RELEASE);
    CloseHandle(hProc);
    return false;
  }

  Log(L"Waiting for remote thread...");
  WaitForSingleObject(hThread, 15000);

  DWORD exitCode = 0;
  GetExitCodeThread(hThread, &exitCode);
  Log(L"Remote thread exit code: " + std::to_wstring(exitCode) + L" (0x" +
      std::to_wstring(exitCode) + L")");
  if (exitCode == 0) {
    Log(L"LoadLibraryW failed (returned NULL). Possible causes: Missing "
        L"dependencies, Arch mismatch, or Anti-Cheat block.");
  } else {
    Log(L"LoadLibraryW succeeded (returned HMODULE).");
  }

  CloseHandle(hThread);
  VirtualFreeEx(hProc, mem, 0, MEM_RELEASE);
  CloseHandle(hProc);

  // Verification
  Log(L"Verifying module presence...");
  bool loaded = false;
  for (int i = 0; i < 20; i++) {
    HANDLE hSnap =
        CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (hSnap != INVALID_HANDLE_VALUE) {
      MODULEENTRY32W me;
      me.dwSize = sizeof(me);
      if (Module32FirstW(hSnap, &me)) {
        do {
          if (wcsstr(me.szModule, L"VoidCheatCS2") != nullptr) {
            loaded = true;
            break;
          }
        } while (Module32NextW(hSnap, &me));
      }
      CloseHandle(hSnap);
    }
    if (loaded)
      break;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  if (!loaded) {
    g_errDetail =
        L"Injection reported success but module not found via Snapshot";
    Log(L"FAIL: " + g_errDetail);
    return false;
  }
  Log(L"SUCCESS: Module found in target process.");
  return true;
}

static DWORD FindProcessId(const wchar_t *name) {
  DWORD pid = 0;
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE)
    return 0;
  PROCESSENTRY32W pe{};
  pe.dwSize = sizeof(pe);
  if (Process32FirstW(snap, &pe)) {
    do {
      if (_wcsicmp(pe.szExeFile, name) == 0) {
        pid = pe.th32ProcessID;
        break;
      }
    } while (Process32NextW(snap, &pe));
  }
  CloseHandle(snap);
  return pid;
}

static void SetStatus(const std::wstring &msg, State s) {
  g_status = msg;
  g_state = s;
  if (g_hwnd)
    InvalidateRect(g_hwnd, nullptr, TRUE);
}

// ─── Worker Thread
// ────────────────────────────────────────────────────────────
static void WorkerThread() {
  try {
    Log(L"Worker Thread Started");

    // 1. Extract embedded DLL
    SetStatus(L"Extracting VoidCheat DLL...", State::EXTRACTING);
    std::wstring dllPath = GetTempDllPath();
    Log(L"Extracting to: " + dllPath);

    if (!ExtractEmbeddedDll(dllPath)) {
      SetStatus(L"ERROR: Extract failed - " + g_errDetail, State::ERR);
      Log(L"FAIL: Extraction - " + g_errDetail);
      if (g_btnInject)
        EnableWindow(g_btnInject, TRUE);
      return;
    }
    Log(L"Extraction success");

    // 1.5 Validate DLL locally - REMOVED (Safety)
    Log(L"Skipping local validation to prevent self-injection.");

    // 1.6 Fix Permissions (Grant Everyone Read/Execute)
    std::wstring cmd =
        L"icacls \"" + dllPath + L"\" /grant Everyone:RX /T /C /Q";
    _wsystem(cmd.c_str());

    // 2. Check if CS2 already running
    DWORD pid = FindProcessId(CS2_EXE);
    Log(L"Initial PID check: " + std::to_wstring(pid));

    if (pid == 0) {
      SetStatus(L"Launching CS2...", State::LAUNCHING);
      Log(L"Launching: " + std::wstring(STEAM_URL));
      ShellExecuteW(nullptr, L"open", STEAM_URL, nullptr, nullptr, SW_SHOW);

      for (int i = 0; i < 240 && pid == 0; i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        pid = FindProcessId(CS2_EXE);
        std::wstring dots(i % 4, L'.');
        SetStatus(L"Waiting for CS2 to start" + dots, State::WAITING);
      }
      if (!pid) {
        SetStatus(L"ERROR: CS2 did not start. Open Steam manually.",
                  State::ERR);
        Log(L"FAIL: CS2 start timeout");
        if (g_btnInject)
          EnableWindow(g_btnInject, TRUE);
        return;
      }
      Log(L"CS2 started. Waiting for init...");
      // Wait for CS2 to fully initialize
      for (int i = 25; i > 0; i--) {
        SetStatus(L"CS2 found! Injecting in " + std::to_wstring(i) + L"s...",
                  State::WAITING);
        std::this_thread::sleep_for(std::chrono::seconds(1));
      }
    } else {
      SetStatus(L"CS2 running. Ensure -allow_third_party_software was used!",
                State::WAITING);
      std::this_thread::sleep_for(std::chrono::seconds(3));
    }

    // 3. Re-find PID (may have changed) and inject
    pid = FindProcessId(CS2_EXE);
    Log(L"Final PID for injection: " + std::to_wstring(pid));
    if (!pid) {
      SetStatus(L"ERROR: Lost CS2 process.", State::ERR);
      Log(L"FAIL: PID lost");
      if (g_btnInject)
        EnableWindow(g_btnInject, TRUE);
      return;
    }

    SetStatus(L"Injecting VoidCheat...", State::INJECTING);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    if (InjectDLL(pid, dllPath)) {
      SetStatus(L"Injected! Have fun & stay safe.", State::SUCCESS);
      if (g_btnInject)
        EnableWindow(g_btnInject, TRUE);
    } else {
      SetStatus(L"ERROR: " + g_errDetail, State::ERR);
      Log(L"FAIL: Injection wrapper returned false");
      if (g_btnInject)
        EnableWindow(g_btnInject, TRUE);
    }
    Log(L"Worker Thread Finished");

  } catch (...) {
    Log(L"CRASH: Unhandled exception in WorkerThread");
    SetStatus(L"CRASHED. Check logs.", State::ERR);
    if (g_btnInject)
      EnableWindow(g_btnInject, TRUE);
  }
}

// ─── Drawing
// ──────────────────────────────────────────────────────────────────
static void PaintBackground(HWND hwnd) {
  PAINTSTRUCT ps;
  HDC hdc = BeginPaint(hwnd, &ps);
  RECT rc;
  GetClientRect(hwnd, &rc);

  HBRUSH bg = CreateSolidBrush(RGB(10, 10, 10));
  FillRect(hdc, &rc, bg);
  DeleteObject(bg);
  SetBkMode(hdc, TRANSPARENT);

  HBRUSH accent = CreateSolidBrush(RGB(210, 210, 210));
  RECT accentRc = {0, 0, rc.right, 3};
  FillRect(hdc, &accentRc, accent);
  DeleteObject(accent);

  SelectObject(hdc, g_fontTitle);
  SetTextColor(hdc, RGB(255, 255, 255));
  RECT titleRc = {0, 18, rc.right, 68};
  DrawTextW(hdc, L"VOID", -1, &titleRc, DT_CENTER | DT_SINGLELINE);

  SelectObject(hdc, g_fontNorm);
  SetTextColor(hdc, RGB(90, 90, 90));
  RECT subRc = {0, 64, rc.right, 88};
  DrawTextW(hdc, L"CS2 LAUNCHER  &  INJECTOR", -1, &subRc,
            DT_CENTER | DT_SINGLELINE);

  HPEN pen = CreatePen(PS_SOLID, 1, RGB(28, 28, 28));
  HGDIOBJ oldPen = SelectObject(hdc, pen);
  MoveToEx(hdc, 30, 94, nullptr);
  LineTo(hdc, rc.right - 30, 94);
  SelectObject(hdc, oldPen);
  DeleteObject(pen);

  // Status box
  RECT sBox = {30, 108, rc.right - 30, 188};
  HBRUSH sBoxBg = CreateSolidBrush(RGB(16, 16, 16));
  HPEN sBoxBorder = CreatePen(PS_SOLID, 1, RGB(35, 35, 35));
  SelectObject(hdc, sBoxBg);
  SelectObject(hdc, sBoxBorder);
  RoundRect(hdc, sBox.left, sBox.top, sBox.right, sBox.bottom, 10, 10);
  DeleteObject(sBoxBg);
  DeleteObject(sBoxBorder);

  COLORREF dotCol = RGB(140, 140, 140);
  switch (g_state) {
  case State::SUCCESS:
    dotCol = RGB(70, 210, 90);
    break;
  case State::ERR:
    dotCol = RGB(210, 60, 60);
    break;
  case State::INJECTING:
    dotCol = RGB(80, 160, 255);
    break;
  case State::LAUNCHING:
  case State::WAITING:
    dotCol = RGB(255, 190, 50);
    break;
  case State::EXTRACTING:
    dotCol = RGB(180, 100, 255);
    break;
  default:
    break;
  }

  HBRUSH dotBr = CreateSolidBrush(dotCol);
  HGDIOBJ oldBr = SelectObject(hdc, dotBr);
  HGDIOBJ oldPen2 = SelectObject(hdc, GetStockObject(NULL_PEN));
  Ellipse(hdc, sBox.left + 14, sBox.top + 18, sBox.left + 28, sBox.top + 32);
  SelectObject(hdc, oldBr);
  SelectObject(hdc, oldPen2);
  DeleteObject(dotBr);

  SelectObject(hdc, g_fontNorm);
  SetTextColor(hdc, dotCol);
  RECT textRc = {sBox.left + 36, sBox.top + 8, sBox.right - 8, sBox.bottom - 8};
  DrawTextW(hdc, g_status.c_str(), -1, &textRc, DT_LEFT | DT_WORDBREAK);

  std::wstring dllHint = L"DLL: " + GetTempDllPath();
  SetTextColor(hdc, RGB(40, 40, 40));
  RECT dllRc = {30, 192, rc.right - 30, 210};
  DrawTextW(hdc, dllHint.c_str(), -1, &dllRc,
            DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

  SetTextColor(hdc, RGB(35, 35, 35));
  RECT footRc = {0, rc.bottom - 22, rc.right, rc.bottom - 4};
  DrawTextW(hdc, L"Void by oopa19111  \u2022  Run as Administrator", -1,
            &footRc, DT_CENTER | DT_SINGLELINE);

  EndPaint(hwnd, &ps);
}

// ─── Button subclass
// ──────────────────────────────────────────────────────────
static LRESULT CALLBACK ButtonSubclassProc(HWND hBtn, UINT msg, WPARAM wp,
                                           LPARAM lp, UINT_PTR, DWORD_PTR) {
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hBtn, &ps);
    RECT rc;
    GetClientRect(hBtn, &rc);

    bool enabled = IsWindowEnabled(hBtn) != 0;
    POINT p;
    GetCursorPos(&p);
    ScreenToClient(hBtn, &p);
    bool hover = PtInRect(&rc, p) != 0;

    COLORREF bg = (hover && enabled) ? RGB(40, 40, 40) : RGB(20, 20, 20);
    COLORREF border = enabled ? RGB(60, 60, 60) : RGB(30, 30, 30);
    COLORREF text = enabled ? (hover ? RGB(255, 255, 255) : RGB(180, 180, 180))
                            : RGB(60, 60, 60);

    HBRUSH br = CreateSolidBrush(bg);
    HPEN pn = CreatePen(PS_SOLID, 1, border);
    SelectObject(hdc, br);
    SelectObject(hdc, pn);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 8, 8);
    DeleteObject(br);
    DeleteObject(pn);

    wchar_t label[64] = {};
    GetWindowTextW(hBtn, label, 64);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, text);
    SelectObject(hdc, g_fontBtn);
    DrawTextW(hdc, label, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    EndPaint(hBtn, &ps);
    return 0;
  }
  if (msg == WM_MOUSEMOVE || msg == WM_MOUSELEAVE)
    InvalidateRect(hBtn, nullptr, FALSE);
  return DefSubclassProc(hBtn, msg, wp, lp);
}

// ─── WndProc
// ──────────────────────────────────────────────────────────────────
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
  case WM_CREATE: {
    g_btnInject = CreateWindowExW(
        0, L"BUTTON", L"LAUNCH CS2 + INJECT",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 30, 220, 330, 48, hwnd,
        (HMENU)BTN_INJECT, (HINSTANCE)GetWindowLongPtrW(hwnd, GWLP_HINSTANCE),
        nullptr);
    g_btnExit = CreateWindowExW(
        0, L"BUTTON", L"EXIT", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 370, 220,
        100, 48, hwnd, (HMENU)BTN_EXIT,
        (HINSTANCE)GetWindowLongPtrW(hwnd, GWLP_HINSTANCE), nullptr);
    SetWindowSubclass(g_btnInject, ButtonSubclassProc, 0, 0);
    SetWindowSubclass(g_btnExit, ButtonSubclassProc, 1, 0);
    return 0;
  }
  case WM_PAINT:
    PaintBackground(hwnd);
    return 0;
  case WM_ERASEBKGND:
    return 1;
  case WM_CTLCOLORBTN:
    return (LRESULT)GetStockObject(NULL_BRUSH);
  case WM_COMMAND: {
    int id = LOWORD(wp);
    if (id == BTN_EXIT) {
      DestroyWindow(hwnd);
    } else if (id == BTN_INJECT) {
      EnableWindow(g_btnInject, FALSE);
      SetWindowTextW(g_btnInject, L"Working...");
      InvalidateRect(g_btnInject, nullptr, TRUE);
      std::thread(WorkerThread).detach();
    }
    return 0;
  }
  case WM_NCHITTEST: {
    LRESULT hit = DefWindowProcW(hwnd, msg, wp, lp);
    if (hit == HTCLIENT)
      return HTCAPTION;
    return hit;
  }
  case WM_DESTROY:
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

// ─── Entry Point
// ──────────────────────────────────────────────────────────────
int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
  g_fontTitle =
      CreateFontW(46, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                  DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
  g_fontNorm =
      CreateFontW(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                  DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
  g_fontBtn =
      CreateFontW(13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInst;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
  wc.lpszClassName = L"VoidLoader";
  RegisterClassExW(&wc);

  int sw = GetSystemMetrics(SM_CXSCREEN);
  int sh = GetSystemMetrics(SM_CYSCREEN);
  g_hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_APPWINDOW, L"VoidLoader",
                           L"VoidLoader", WS_POPUP | WS_VISIBLE,
                           (sw - WIN_W) / 2, (sh - WIN_H) / 2, WIN_W, WIN_H,
                           nullptr, nullptr, hInst, nullptr);
  SetLayeredWindowAttributes(g_hwnd, 0, 248, LWA_ALPHA);
  ShowWindow(g_hwnd, SW_SHOW);
  UpdateWindow(g_hwnd);

  MSG msg{};
  while (GetMessageW(&msg, nullptr, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  DeleteObject(g_fontTitle);
  DeleteObject(g_fontNorm);
  DeleteObject(g_fontBtn);
  return 0;
}