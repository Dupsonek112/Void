#include <Windows.h>
#include <cstdio> // For FILE, fopen_s, fprintf

// Minimal logging helper
void LogDLL(const char *msg) {
  FILE *f = nullptr;
  fopen_s(&f, "C:\\Users\\Public\\void_dll_log.txt", "a");
  if (f) {
    fprintf(f, "[DLL] %s\n", msg);
    fclose(f);
  }
}

void MainThread(HMODULE hModule);

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call,
                      LPVOID lpReserved) {
  switch (ul_reason_for_call) {
  case DLL_PROCESS_ATTACH:
    LogDLL("DLL_PROCESS_ATTACH Entry");
    DisableThreadLibraryCalls(hModule);
    CreateThread(nullptr, 0, (LPTHREAD_START_ROUTINE)MainThread, hModule, 0,
                 nullptr);
    LogDLL("Thread Created");
    break;
  case DLL_PROCESS_DETACH:
    LogDLL("DLL_PROCESS_DETACH");
    break;
  }
  return TRUE;
}

// External hook function
namespace Hooks {
void Initialize();
void Cleanup();
} // namespace Hooks

void MainThread(HMODULE hModule) {
  LogDLL("MainThread Started");

  char procName[MAX_PATH];
  if (GetModuleFileNameA(nullptr, procName, MAX_PATH)) {
    if (strstr(procName, "cs2.exe") == nullptr) {
      LogDLL("Process is NOT cs2.exe. Aborting initialization.");
      FreeLibraryAndExitThread(hModule, 0);
      return;
    }
  }
  LogDLL("Process verified as CS2.");

  LogDLL("Console Skipped");

  // Initialize Hooks
  LogDLL("Initializing Hooks...");
  Hooks::Initialize();
  LogDLL("Hooks Initialized");

  // Audit: Check if offsets are valid before running
  // Beep to indicate success
  Beep(750, 300);

  // Main loop
  while (true) {
    if (GetAsyncKeyState(VK_END) & 1)
      break;
    Sleep(100);
  }

  // Cleanup
  LogDLL("Cleaning up...");
  Hooks::Cleanup();

  // Unload DLL
  LogDLL("Unloading...");
  FreeLibraryAndExitThread(hModule, 0);
}
