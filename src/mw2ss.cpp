// mw2ss.dll: split screen for the Special Ops missions of Modern Warfare 2 (2009), iw4sp.exe 64 bit (Steam).
// First step: a frame hook with test commands, and the game's 3D view drawn twice.
#include <windows.h>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace {

HINSTANCE g_self = nullptr;

// ---- addresses, for image base 0x140000000 ----
constexpr uintptr_t kImageBase = 0x140000000;
uintptr_t g_base = 0;
inline uintptr_t va(uintptr_t addr) { return g_base + (addr - kImageBase); }
template <class T> T& at(uintptr_t addr) { return *reinterpret_cast<T*>(va(addr)); }

// ---- log ----
FILE* g_log = nullptr;
void logf(const char* fmt, ...) {
  if (!g_log) return;
  SYSTEMTIME t;
  GetLocalTime(&t);
  fprintf(g_log, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
  va_list ap;
  va_start(ap, fmt);
  vfprintf(g_log, fmt, ap);
  va_end(ap);
  fputc('\n', g_log);
  fflush(g_log);
}
char g_dir[MAX_PATH];  // where this DLL lies, with trailing backslash: log and test commands

LONG CALLBACK crash_handler(EXCEPTION_POINTERS* e) {
  const DWORD code = e->ExceptionRecord->ExceptionCode;
  if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_STACK_OVERFLOW) return EXCEPTION_CONTINUE_SEARCH;
  static int said = 0;
  if (said++ < 3)
    logf("CRASH %lx at %llx, data address %llx", code, (unsigned long long)(e->ContextRecord->Rip - g_base + kImageBase),
         (unsigned long long)(e->ExceptionRecord->NumberParameters > 1 ? e->ExceptionRecord->ExceptionInformation[1] : 0));
  return EXCEPTION_CONTINUE_SEARCH;
}

// ---- hooks at call sites: a jump within reach of the game's code leads to ours ----
uint8_t* g_stubs = nullptr;
size_t g_stubUsed = 0;
uint8_t* alloc_near(uintptr_t addr, size_t size) {
  SYSTEM_INFO si;
  GetSystemInfo(&si);
  const uintptr_t gran = si.dwAllocationGranularity;
  for (uintptr_t off = gran; off < 0x70000000; off += gran)
    for (uintptr_t cand : {(addr & ~(gran - 1)) - off, (addr & ~(gran - 1)) + off})
      if (void* p = VirtualAlloc(reinterpret_cast<void*>(cand), size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)) return static_cast<uint8_t*>(p);
  return nullptr;
}
bool patch_call(uintptr_t site, uintptr_t expected, void* hook) {
  auto p = reinterpret_cast<uint8_t*>(va(site));
  if ((p[0] != 0xE8 && p[0] != 0xE9) || reinterpret_cast<uintptr_t>(p) + 5 + *reinterpret_cast<int32_t*>(p + 1) != va(expected)) {
    logf("patch_call %llx: other code there (%02x)", (unsigned long long)site, p[0]);
    return false;
  }
  if (!g_stubs || g_stubUsed + 16 > 0x1000) return false;
  uint8_t* s = g_stubs + g_stubUsed;
  g_stubUsed += 16;
  const uint8_t jmp[6] = {0xFF, 0x25, 0, 0, 0, 0};
  memcpy(s, jmp, 6);
  memcpy(s + 6, &hook, 8);
  const intptr_t rel = reinterpret_cast<intptr_t>(s) - (reinterpret_cast<intptr_t>(p) + 5);
  if (rel != static_cast<int32_t>(rel)) return false;
  DWORD old;
  VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
  *reinterpret_cast<int32_t*>(p + 1) = static_cast<int32_t>(rel);
  VirtualProtect(p, 5, old, &old);
  FlushInstructionCache(GetCurrentProcess(), p, 5);
  return true;
}

// ---- the 3D view ----
// The camera handed to the renderer: +0x00 x, y, width, height; +0x10 tangents of half the view angles; +0x18 position;
// +0x24 forward, left, up. The renderer numbers the views of a frame itself (0x140004a40) and has room for four.
struct Refdef {
  int x, y, w, h;
  float tanX, tanY;
  float pos[3];
  float axis[9];
};
int g_test = 0;  // log lines left after "!views"
int g_views = 1;  // "!views N": 1 as the game does it; 2 the same picture in both halves; 3 the lower one looks to the left

int g_pass = 0;  // which half is being built and drawn: 0 the upper, 1 the lower

void hook_scene(Refdef* r) {  // 0x140094257: the end of 0x1400941b0
  auto render = reinterpret_cast<void (*)(Refdef*)>(va(0x1400ca4b0));
  static int said = 0;
  if (said < 3) said++, logf("view: %d %d %d x %d, tan %.3f %.3f, at %.0f %.0f %.0f", r->x, r->y, r->w, r->h, r->tanX, r->tanY, r->pos[0], r->pos[1], r->pos[2]);
  if (g_views < 2) return render(r);
  const Refdef was = *r;
  r->h = was.h / 2;
  r->y = was.y + g_pass * r->h;
  r->tanY = was.tanY * float(r->h) / float(was.h);
  if (g_views == 3 && g_pass)
    for (int i = 0; i < 3; i++) {
      r->axis[i] = was.axis[3 + i];
      r->axis[3 + i] = -was.axis[i];
    }
  render(r);
  *r = was;
}
// It also begins the frame of the renderer, which empties all lists: only for the first half, or the first half's things are gone
// when they are drawn.
void hook_begin_frame() {  // 0x1400bcc6a
  if (g_pass == 0) reinterpret_cast<void (*)()>(va(0x14000c840))();
}
// CG_DrawActiveFrame: the camera, everything in the scene, the 3D view. Once per half, as the consoles did it per player.
void hook_active_frame(int lc, int a, int b) {
  auto frame = reinterpret_cast<void (*)(int, int, int)>(va(0x1400bca00));
  for (g_pass = 0; g_pass < (g_views < 2 ? 1 : 2); g_pass++) {
    frame(lc, a, b);
    if (g_views > 1 && g_test > 0) g_test--, logf("pass %d done, views so far %d", g_pass, at<int>(0x1441136f0));
  }
  g_pass = 0;
}

// The drawing part prepares only the view with the last number, although it shows them all: the console version prepared one
// per player. All of them, in order.
int g_preparing = 0;
void hook_prepare_view(uintptr_t last) {  // calls of 0x14005c620
  auto prepare = reinterpret_cast<void (*)(uintptr_t)>(va(0x14005c620));
  const uintptr_t frame = at<uintptr_t>(0x144358f58);
  const uintptr_t views = *reinterpret_cast<uintptr_t*>(frame + 0x41a38);
  const uint32_t count = *reinterpret_cast<uint32_t*>(frame + 0x41a34);
  if (count < 2 || count > 4) return prepare(last);
  for (g_preparing = 0; g_preparing < int(count); g_preparing++) prepare(views + uintptr_t(g_preparing) * 0x13a0);
  g_preparing = 0;
}
// Each view begins by clearing the picture, all of it: the second would wipe the first. It clears only the depth.
void hook_clear(uintptr_t device, uint8_t what, float* colour, uint32_t depth, uint8_t stencil) {
  if (g_preparing) what &= ~1;  // D3DCLEAR_TARGET
  reinterpret_cast<void (*)(uintptr_t, uint8_t, float*, uint32_t, uint8_t)>(va(0x140051070))(device, what, colour, depth, stencil);
}

// ---- frame hook and test commands ----
void run_line(char* line) {
  logf("command: %s", line);
  if (!strncmp(line, "!views ", 7)) {
    g_views = atoi(line + 7);
    g_test = 4;
  } else {
    reinterpret_cast<void (*)(int, int, const char*)>(va(0x1401ef150))(0, 0, line);
  }
}
void hook_frame() {  // 0x1400d5b5f: once per frame, before it is drawn
  static DWORD last = 0;
  if (GetTickCount() - last > 100) {
    last = GetTickCount();
    char path[MAX_PATH + 20];
    snprintf(path, sizeof path, "%smw2ss_cmd.txt", g_dir);
    if (FILE* f = fopen(path, "r")) {
      char lines[8][256];
      int n = 0;
      while (n < 8 && fgets(lines[n], sizeof lines[0], f)) lines[n][strcspn(lines[n], "\r\n")] = 0, n++;
      fclose(f);
      DeleteFileA(path);
      for (int i = 0; i < n; i++)
        if (lines[i][0]) run_line(lines[i]);
    }
    static int state = -1;
    if (const int now = at<int>(0x140533cb8); now != state) logf("connection state %d -> %d", state, now), state = now;
  }
  reinterpret_cast<void (*)()>(va(0x1400d5890))();
}

DWORD WINAPI init(void*) {
  g_base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
  GetModuleFileNameA(g_self, g_dir, sizeof g_dir);
  if (char* s = strrchr(g_dir, '\\')) s[1] = 0;
  char path[MAX_PATH + 20];
  snprintf(path, sizeof path, "%smw2ss.log", g_dir);
  g_log = fopen(path, "w");
  logf("mw2ss loaded, base %llx", (unsigned long long)g_base);
  AddVectoredExceptionHandler(1, crash_handler);
  g_stubs = alloc_near(g_base, 0x1000);
  logf("frame hook: %s", patch_call(0x1400d5b5f, 0x1400d5890, reinterpret_cast<void*>(hook_frame)) ? "ok" : "FAILED");
  logf("frame of the match: %s", patch_call(0x1400d58fa, 0x1400bca00, reinterpret_cast<void*>(hook_active_frame)) ? "ok" : "FAILED");
  logf("begin of the frame: %s", patch_call(0x1400bcc6a, 0x14000c840, reinterpret_cast<void*>(hook_begin_frame)) ? "ok" : "FAILED");
  for (const uintptr_t site : {0x14004539c, 0x1400456ee})
    logf("views prepared: %s", patch_call(site, 0x14005c620, reinterpret_cast<void*>(hook_prepare_view)) ? "ok" : "FAILED");
  for (const uintptr_t site : {0x14005ba12, 0x14005c484})
    logf("clear of a view: %s", patch_call(site, 0x140051070, reinterpret_cast<void*>(hook_clear)) ? "ok" : "FAILED");
  logf("view hook: %s", patch_call(0x140094257, 0x1400ca4b0, reinterpret_cast<void*>(hook_scene)) ? "ok" : "FAILED");
  return 0;
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    g_self = self;
    CloseHandle(CreateThread(nullptr, 0, init, nullptr, 0, nullptr));
  }
  return TRUE;
}
