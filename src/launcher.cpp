// mw2ss.exe [-game FOLDER] [arguments for the game]: starts iw4sp.exe and loads mw2ss.dll, which lies beside this program.
// Steam has to be running.
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <string>

static bool inject(HANDLE proc, const std::wstring& dll) {
  const size_t bytes = (dll.size() + 1) * sizeof(wchar_t);
  void* mem = VirtualAllocEx(proc, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
  auto load = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
  if (!mem || !WriteProcessMemory(proc, mem, dll.c_str(), bytes, nullptr)) return false;
  HANDLE th = CreateRemoteThread(proc, nullptr, 0, load, mem, 0, nullptr);
  if (!th) return false;
  WaitForSingleObject(th, 10000);
  DWORD code = 0;
  GetExitCodeThread(th, &code);
  CloseHandle(th);
  return code != 0;
}
static bool game_running() {
  HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  PROCESSENTRY32W e{};
  e.dwSize = sizeof e;
  bool on = false;
  for (BOOL ok = Process32FirstW(s, &e); ok && !on; ok = Process32NextW(s, &e)) on = !_wcsicmp(e.szExeFile, L"iw4sp.exe");
  CloseHandle(s);
  return on;
}
static std::string read_file(const std::wstring& p) {
  std::string s;
  HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
  if (f == INVALID_HANDLE_VALUE) return s;
  char b[256];
  DWORD n = 0;
  if (ReadFile(f, b, sizeof b, &n, nullptr)) s.assign(b, n);
  CloseHandle(f);
  return s;
}

int wmain(int argc, wchar_t** argv) {
  wchar_t self[MAX_PATH];
  GetModuleFileNameW(nullptr, self, MAX_PATH);
  std::wstring here = self;
  here.resize(here.find_last_of(L"\\/") + 1);
  std::wstring game = here, args;
  for (int i = 1; i < argc; i++) {
    if (!wcscmp(argv[i], L"-game") && i + 1 < argc) game = std::wstring(argv[++i]) + L"\\";
    else if (const std::wstring a = argv[i]; a.size() < 9 || _wcsicmp(a.c_str() + a.size() - 9, L"iw4sp.exe")) // Steam's %command% names the game itself
      args += a.find(L' ') == std::wstring::npos ? L" " + a : L" \"" + a + L"\"";
  }
  const std::wstring exe = game + L"iw4sp.exe", id = game + L"steam_appid.txt";
  // The game deletes this file as it starts. Other programs in the folder (IW4x) keep their number in it: put it back.
  const std::string idWas = read_file(id);
  // Left behind when the game did not close by itself: it then asks about "safe mode" in a window no controller can answer.
  if (!game_running()) DeleteFileW((game + L"__iw4sp").c_str());
  SetEnvironmentVariableW(L"SteamAppId", L"10180");
  SetEnvironmentVariableW(L"SteamGameId", L"10180");
  std::wstring cmd = L"\"" + exe + L"\"" + args;
  STARTUPINFOW si{sizeof si};
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, game.c_str(), &si, &pi)) {
    wprintf(L"starting iw4sp.exe failed (%lu)\n", GetLastError());
    return 1;
  }
  WaitForInputIdle(pi.hProcess, 15000);
  Sleep(1500);
  const bool ok = inject(pi.hProcess, here + L"mw2ss.dll");
  if (!idWas.empty() && read_file(id) != idWas) {
    HANDLE f = CreateFileW(id.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD n;
    if (f != INVALID_HANDLE_VALUE) WriteFile(f, idWas.data(), DWORD(idWas.size()), &n, nullptr), CloseHandle(f);
  }
  wprintf(L"game %lu, mod %ls\n", pi.dwProcessId, ok ? L"loaded" : L"NOT loaded");
  return ok ? 0 : 1;
}
