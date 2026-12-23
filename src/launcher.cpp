// mw2ss.exe [-game FOLDER] [arguments for the game]: starts iw4sp.exe from its own folder (or FOLDER) and loads mw2ss.dll,
// which lies beside this program.
// Windows: start it directly while Steam runs, or as the game's launch option:  "FOLDER\mw2ss.exe" %command%
// SteamOS and Linux (Proton), launch option:  bash -c 'exec "${@/iw4sp.exe/mw2ss.exe}"' -- %command%
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <string>

static void fail(const wchar_t* what) {
  wchar_t msg[600];
  wsprintfW(msg, L"%s (error %lu).", what, GetLastError());
  MessageBoxW(nullptr, msg, L"MW2 split-screen", MB_ICONERROR);
}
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
static std::wstring quoted(const std::wstring& a) {  // as the C runtime takes it apart again
  if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos) return a;
  std::wstring out = L"\"";
  size_t slashes = 0;
  for (const wchar_t c : a) {
    if (c == L'\\') {
      slashes++;
      continue;
    }
    out.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
    slashes = 0;
    out += c;
  }
  out.append(slashes * 2, L'\\');
  return out + L"\"";
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  int argc = 0;
  wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  wchar_t self[MAX_PATH];
  GetModuleFileNameW(nullptr, self, MAX_PATH);
  std::wstring here = self;
  here.resize(here.find_last_of(L"\\/") + 1);
  std::wstring game = here, args;
  bool first = true;
  for (int i = 1; i < argc; i++) {
    const std::wstring a = argv[i];
    if (a == L"-game" && i + 1 < argc) {
      game = std::wstring(argv[++i]) + L"\\";
      continue;
    }
    // Steam's %command% begins with the game itself
    const bool itself = first && a.size() >= 9 && !_wcsicmp(a.c_str() + a.size() - 9, L"iw4sp.exe");
    first = false;
    if (!itself) args += L" " + quoted(a);
  }
  const std::wstring exe = game + L"iw4sp.exe", id = game + L"steam_appid.txt";
  if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) {
    MessageBoxW(nullptr, L"iw4sp.exe is not in this folder.\n\nPut mw2ss.exe and mw2ss.dll into the folder of Modern Warfare 2 (Steam: right-click the game, Manage, Browse local files).", L"MW2 split-screen", MB_ICONERROR);
    return 1;
  }
  // The game deletes this file as it starts. Other programs in the folder (IW4x) keep their number in it: put it back.
  const std::string idWas = read_file(id);
  // Left behind when the game did not close by itself: it then asks about "safe mode" in a window no controller can answer.
  if (!game_running()) DeleteFileW((game + L"__iw4sp").c_str());
  // Started outside Steam the game asks Steam to start it again, without the mod, unless its number is here.
  SetEnvironmentVariableW(L"SteamAppId", L"10180");
  SetEnvironmentVariableW(L"SteamGameId", L"10180");
  std::wstring cmd = L"\"" + exe + L"\"" + args;
  STARTUPINFOW si{sizeof si};
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, game.c_str(), &si, &pi)) {
    fail(L"Starting iw4sp.exe failed");
    return 1;
  }
  WaitForInputIdle(pi.hProcess, 15000);
  Sleep(1500);
  const bool ok = inject(pi.hProcess, here + L"mw2ss.dll");
  const DWORD why = GetLastError();
  if (!idWas.empty() && read_file(id) != idWas) {
    HANDLE f = CreateFileW(id.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD n;
    if (f != INVALID_HANDLE_VALUE) WriteFile(f, idWas.data(), DWORD(idWas.size()), &n, nullptr), CloseHandle(f);
  }
  if (!ok) {
    if (WaitForSingleObject(pi.hProcess, 0) != WAIT_TIMEOUT) {
      MessageBoxW(nullptr, L"The game closed before the mod could load. Is Steam running?", L"MW2 split-screen", MB_ICONERROR);
    } else {
      SetLastError(why);
      fail(L"Loading mw2ss.dll failed; the game runs without the mod");
    }
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return ok ? 0 : 1;
}
