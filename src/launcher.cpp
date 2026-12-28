// mw2ss.exe [-game FOLDER] [arguments for the game]: starts iw4sp.exe from its own folder (or FOLDER) and loads mw2ss.dll,
// which lies beside this program.
// Windows: start it directly while Steam runs, or as the game's launch option:  "FOLDER\mw2ss.exe" %command%
// SteamOS and Linux (Proton), launch option:  bash -c 'exec "${@/iw4sp.exe/mw2ss.exe}"' -- %command%
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <cstdio>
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
  char b[4096];
  DWORD n = 0;
  while (ReadFile(f, b, sizeof b, &n, nullptr) && n) s.append(b, n);
  LARGE_INTEGER size{};
  if (!GetFileSizeEx(f, &size) || size.QuadPart != LONGLONG(s.size())) s.clear();  // all or nothing: it may be written back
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

// Settings from another screen: when the screen cannot show their resolution, the game falls back to 640x480 and keeps that.
static bool screen_has(DWORD w, DWORD h) {  // any of the screens: the game may be set to another one (r_monitor)
  DISPLAY_DEVICEW d{};
  d.cb = sizeof d;
  for (DWORD k = 0; EnumDisplayDevicesW(nullptr, k, &d, 0); k++) {
    if (!(d.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) continue;
    DEVMODEW m{};
    m.dmSize = sizeof m;
    for (DWORD i = 0; EnumDisplaySettingsW(d.DeviceName, i, &m); i++)
      if (m.dmPelsWidth == w && m.dmPelsHeight == h) return true;
  }
  return false;
}
static void fix_resolution(const std::wstring& game) {
  const std::wstring path = game + L"players\\config.cfg", fresh = path + L".new";
  std::string s = read_file(path);
  auto value = [&](const char* key, size_t& at, size_t& len) {
    const std::string k = std::string("seta ") + key + " \"";
    at = s.find(k);
    if (at == std::string::npos) return false;
    at += k.size();
    const size_t end = s.find('"', at);
    len = end - at;
    return end != std::string::npos;
  };
  size_t at, len;
  unsigned w = 0, h = 0;
  if (!value("r_mode", at, len) || sscanf(s.substr(at, len).c_str(), "%ux%u", &w, &h) != 2) return;
  DEVMODEW now{};
  now.dmSize = sizeof now;
  if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &now) || now.dmPelsWidth < 640) return;
  if (screen_has(w, h) && !(w == 640 && h == 480 && now.dmPelsWidth > 1000)) return;
  s.replace(at, len, std::to_string(now.dmPelsWidth) + "x" + std::to_string(now.dmPelsHeight));
  if (value("r_displayRefresh", at, len)) s.replace(at, len, std::to_string(now.dmDisplayFrequency) + " Hz");
  HANDLE f = CreateFileW(fresh.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
  if (f == INVALID_HANDLE_VALUE) return;
  DWORD n = 0;
  const bool ok = WriteFile(f, s.data(), DWORD(s.size()), &n, nullptr) && n == s.size() && FlushFileBuffers(f);
  CloseHandle(f);
  if (!ok || !MoveFileExW(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) DeleteFileW(fresh.c_str());
}

// "Set Optimal Settings?" comes up on a new graphics card, in a window no controller can answer. No keeps the settings.
// Its title is in the language of the game: from the game's localization.txt. The same question comes after an update of the game.
static std::string g_titles[2] = {"Set Optimal Settings?", "Recommended Settings Updated"};
static void read_titles(const std::wstring& game) {
  const std::string s = read_file(game + L"localization.txt");
  static const char* const keys[2] = {"WIN_COMPUTER_CHANGE_TITLE", "WIN_CONFIGURE_UPDATED_TITLE"};
  for (int i = 0; i < 2; i++) {
    const size_t k = s.find(keys[i]), a = k == std::string::npos ? k : s.find('"', k), b = a == std::string::npos ? a : s.find('"', a + 1);
    if (b != std::string::npos && b > a + 1 && b - a < 80) g_titles[i] = s.substr(a + 1, b - a - 1);
  }
}
static BOOL CALLBACK say_no(HWND h, LPARAM pid) {
  DWORD p = 0;
  wchar_t kind[16];
  char title[80];
  GetWindowThreadProcessId(h, &p);
  if (p != DWORD(pid) || !GetClassNameW(h, kind, 16) || wcscmp(kind, L"#32770")) return TRUE;
  if (GetWindowTextA(h, title, 80) && (title == g_titles[0] || title == g_titles[1])) PostMessageW(h, WM_COMMAND, IDNO, 0);
  return TRUE;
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
    if (!itself && a != L"-splitscreen") args += L" " + quoted(a);  // that one is from the icon on Linux
  }
  const std::wstring exe = game + L"iw4sp.exe", id = game + L"steam_appid.txt";
  if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) {
    MessageBoxW(nullptr, L"iw4sp.exe is not in this folder.\n\nPut mw2ss.exe and mw2ss.dll into the folder of Modern Warfare 2 (Steam: right-click the game, Manage, Browse local files).", L"MW2 split-screen", MB_ICONERROR);
    return 1;
  }
  if (GetFileAttributesW((here + L"mw2ss.dll").c_str()) == INVALID_FILE_ATTRIBUTES) {
    MessageBoxW(nullptr, L"mw2ss.dll is missing beside mw2ss.exe. If a virus scanner took it away, allow it there and install the mod again.", L"MW2 split-screen", MB_ICONERROR);
    return 1;
  }
  for (int i = 0; game_running(); i++) {  // just closed, it needs a moment to go
    if (i == 20) {
      MessageBoxW(nullptr, L"Modern Warfare 2 is already running. Close it first, then start it with mw2ss.exe.", L"MW2 split-screen", MB_ICONERROR);
      return 1;
    }
    Sleep(250);
  }
  // The game deletes this file as it starts. Other programs in the folder (IW4x) keep their number in it: put it back.
  const std::string idWas = read_file(id);
  // Left behind when the game did not close by itself: it then asks about "safe mode" in a window no controller can answer.
  DeleteFileW((game + L"__iw4sp").c_str());
  fix_resolution(game);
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
  read_titles(game);
  const bool ok = inject(pi.hProcess, here + L"mw2ss.dll");
  const DWORD why = GetLastError();
  auto put_back = [&] {
    if (idWas.empty() || read_file(id) == idWas) return;
    HANDLE f = CreateFileW(id.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD n;
    if (f != INVALID_HANDLE_VALUE) WriteFile(f, idWas.data(), DWORD(idWas.size()), &n, nullptr), CloseHandle(f);
  };
  put_back();
  for (int i = 0; ok && i < 40 && WaitForSingleObject(pi.hProcess, 500) == WAIT_TIMEOUT; i++) EnumWindows(say_no, LPARAM(pi.dwProcessId));
  put_back();  // a slow start may have deleted it only now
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
