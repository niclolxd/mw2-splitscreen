// mw2ss.dll: split screen for the Special Ops missions of Modern Warfare 2 (2009), iw4sp.exe 64 bit (Steam).
// First step: a frame hook with test commands, and the game's 3D view drawn twice.
#include <string>
#include <vector>
#include <windows.h>
#include <d3d9.h>
#include <objbase.h>
#include <wincodec.h>
#include <hidsdi.h>
#include <setupapi.h>
#include <hidpi.h>
#include <cmath>
#include <cstddef>
#include <algorithm>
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

template <class T> T& mem(uintptr_t base, uintptr_t off) { return *reinterpret_cast<T*>(base + off); }  // base: a real address
uintptr_t g_belowAt = 0, g_aboveAt = 0;  // for the crash log
LONG CALLBACK crash_handler(EXCEPTION_POINTERS* e) {
  const DWORD code = e->ExceptionRecord->ExceptionCode;
  if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_STACK_OVERFLOW) return EXCEPTION_CONTINUE_SEARCH;
  static int said = 0;
  if (said++ < 3)
    logf("CRASH %lx at %llx, data address %llx", code, (unsigned long long)(e->ContextRecord->Rip - g_base + kImageBase),
         (unsigned long long)(e->ExceptionRecord->NumberParameters > 1 ? e->ExceptionRecord->ExceptionInformation[1] : 0));
  if (said <= 1) {
    HMODULE m = nullptr;
    char name[MAX_PATH] = "?";
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(e->ContextRecord->Rip), &m);
    if (m) GetModuleFileNameA(m, name, sizeof name);
    const char* s = strrchr(name, 92);
    const CONTEXT& c = *e->ContextRecord;
    logf("in %s +%llx, thread %lu; rax %llx rbx %llx rcx %llx rdx %llx rsi %llx rdi %llx r8 %llx r9 %llx", s ? s + 1 : name, (unsigned long long)(c.Rip - uintptr_t(m)), GetCurrentThreadId(), c.Rax, c.Rbx, c.Rcx, c.Rdx, c.Rsi, c.Rdi, c.R8, c.R9);
    MEMORY_BASIC_INFORMATION mi;
    VirtualQuery(reinterpret_cast<void*>(c.Rsp), &mi, sizeof mi);
    const uintptr_t end = uintptr_t(mi.BaseAddress) + mi.RegionSize;
    for (uintptr_t p = c.Rsp, k = 0; p + 8 <= end && p < c.Rsp + 0x600 && k < 30; p += 8) {
      const uintptr_t v = *reinterpret_cast<uintptr_t*>(p), f = v - va(0x14458fb00);
      if (f < 0x27ae00) logf("  list +%llx: frame %llu +%llx", (unsigned long long)(p - c.Rsp), (unsigned long long)(f / 0x13d700), (unsigned long long)(f % 0x13d700)), k++;
      else if (g_belowAt && v - g_belowAt < 0x100000) logf("  list +%llx: below +%llx", (unsigned long long)(p - c.Rsp), (unsigned long long)(v - g_belowAt)), k++;
      else if (g_aboveAt && v - g_aboveAt < 0xc0000) logf("  list +%llx: above +%llx", (unsigned long long)(p - c.Rsp), (unsigned long long)(v - g_aboveAt)), k++;
    }
    for (uintptr_t p = c.Rsp + 0x2b8; g_belowAt && p == c.Rsp + 0x2b8; p++) {
      const uintptr_t cur = *reinterpret_cast<uintptr_t*>(p), start = *reinterpret_cast<uintptr_t*>(p + 0x10), world = at<uintptr_t>(0x144115920);
      if (start - g_belowAt > 0x100000 || cur - g_belowAt > 0x100000 || cur - start > 0x40000) break;
      for (int i = 0; i < 0x21; i += 1)
        if (i < 4 || i > 0x1c) logf("  lightmap %x: %llx", i, (unsigned long long)mem<uintptr_t>(mem<uintptr_t>(at<uintptr_t>(0x14410fd08), 0x38), i * 8));
      logf("  ib %llx used %d cap %d", (unsigned long long)at<uintptr_t>(0x144116558), mem<int>(at<uintptr_t>(0x144116558), 0), mem<int>(at<uintptr_t>(0x144116558), 4));
      auto w = reinterpret_cast<uint16_t*>(cur - 16 < start ? start : cur - 16);
      logf("  surfaces %d in the world, lightmaps %d", mem<int>(world, 0x28 + 0x28), mem<int>(at<uintptr_t>(0x14410fd08), 0x10));
      for (int i = 0; i < 12; i++) {
        auto s = reinterpret_cast<uint32_t*>(mem<uintptr_t>(world, 0x318) + uintptr_t(w[i]) * 0x20);
        logf("  word %+lld: %04x; as surface: %x %x %x %x %x %x %x %x", (long long)(uintptr_t(w + i) - cur), w[i], s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7]);
      }
    }
    int n = 0;
    for (uintptr_t p = c.Rsp; p + 8 <= end && n < 24; p += 8) {  // return addresses into the game
      const uintptr_t v = *reinterpret_cast<uintptr_t*>(p);
      if (v < g_base + 0x1000 || v >= g_base + 0x303000) continue;
      const auto q = reinterpret_cast<const uint8_t*>(v);
      if (q[-5] == 0xE8 || (q[-6] == 0xFF && q[-5] == 0x90) || (q[-3] == 0xFF) || (q[-2] == 0xFF) || (q[-6] == 0xFF)) logf("  stack +%llx: %llx", (unsigned long long)(p - c.Rsp), (unsigned long long)(v - g_base + kImageBase)), n++;
    }
  }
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
int g_views = 1;       // 2: split screen as soon as there is a second player
bool g_split = false;  // two halves are being drawn
#ifdef MW2SS_TEST
int g_try = 0;  // "!try BITS": test switches
#else
constexpr int g_try = 0;
#endif
bool g_local = false;  // a match with player 2 on this computer

int g_pass = 0;  // which half is being built and drawn: 0 player 1's, 1 player 2's
// Where player 1's half is: 0 top, 1 bottom, 2 left, 3 right; 4 and 5: classic, the console's own two pictures, set off against each other, with player 1 above or below.
// Player 2 has the other one.
int g_place = 0;
constexpr int kPlaces = 6;
bool side_by_side() { return g_place == 2 || g_place == 3; }
bool classic() { return g_place >= 4; }
struct Half { int x, y, w, h; };
Half half_of(int pass, int w, int h) {
  const bool second = pass != (g_place & 1);  // the lower or the right one
  if (side_by_side()) return {second ? w / 2 : 0, 0, w / 2, h};
  if (classic()) {  // measured in a video of the console: each 80 % of the width, 18 of 1080 lines between them, the upper one at the left edge, the lower one at the right
    const int cw = w * 4 / 5 & ~1, ch = (h - h / 60) / 2 & ~1;
    return {second ? w - cw : 0, second ? h - ch : 0, cw, ch};
  }
  return {0, second ? h / 2 : 0, w, h / 2};
}
Half half_on_screen(int pass) { return half_of(pass, at<int>(0x140548bfc), at<int>(0x140548c00)); }
// A half as high as the screen is narrow: with the usual height of the view one would see little to the left and right. A bit more of both.
constexpr float kSideView = 1.25f;

#ifdef MW2SS_TEST
// "!speed 1": once a second how many pictures there were and what took the time, in ms
struct Speed {
  bool on = false;
  int n = 0;
  double since = 0, last = 0, worst = 0;
  double sum[5] = {}, most[5] = {};  // the match, half 1, half 2, waiting in half 1 (with the server's work ahead) and in half 2
} g_speed;
double speed_now() {
  static LARGE_INTEGER f{};
  LARGE_INTEGER t;
  if (!f.QuadPart) QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&t);
  return double(t.QuadPart) * 1000 / double(f.QuadPart);
}
struct Timed {
  int part;
  double from;
  explicit Timed(int k) : part(k), from(speed_now()) {}
  ~Timed() {
    const double ms = speed_now() - from;
    g_speed.sum[part] += ms;
    if (ms > g_speed.most[part]) g_speed.most[part] = ms;
  }
};
void tell_speed() {  // once per picture
  Speed& s = g_speed;
  const double now = speed_now();
  if (!s.on || !s.last) return s = Speed{s.on, 0, now, s.on ? now : 0}, void();
  const double ms = now - s.last;
  s.last = now;
  s.n++;
  if (ms > s.worst) s.worst = ms;
  if (now - s.since < 1000) return;
  const double n = s.n;
  logf("SPEED %s: %d pictures, %.1f a second, %.2f ms, worst %.1f; match %.2f (%.1f), half 1 %.2f (%.1f), half 2 %.2f (%.1f), waited in 1 %.2f (%.1f), in 2 %.2f (%.1f)",
       g_split ? "split" : "one view", s.n, n * 1000 / (now - s.since), (now - s.since) / n, s.worst, s.sum[0] / n, s.most[0], s.sum[1] / n, s.most[1], s.sum[2] / n, s.most[2],
       s.sum[3] / n, s.most[3], s.sum[4] / n, s.most[4]);
  s = Speed{true, 0, now, now};
}
#endif

// ---- one renderer frame has room for the lists of ONE view with shadows: give the second its own ----
// Frame data (0x14410fd00 while it is built, 0x144358f58 while it is drawn; two copies, 0x13d700 apart).
constexpr uintptr_t kFrames = 0x14458fb00, kFrameSize = 0x13d700;
// Parts that every view writes anew at the same place: kept per view, put back before that view is drawn.
// Not in here: 0x41990..0x41a67 (counters, number of views, command list), which belong to the whole frame.
struct Part { uint32_t at, size; };
constexpr Part kViewParts[] = {
    {0x0, 0x1100},        // per light: how to draw its surfaces; +0x1000 a list of the view (view +0x940)
    {0x41970, 0x20},      // which lights have a shadow map
    {0x41a68, 0xf08},     // sun shadow +0x41ec0, spot shadows +0x421e0 (number) and +0x421f0 (4 x 0x1e0)
    {0x73780, 0xd800},    // two lists of the view (view +0x4c8, +0x4d8)
    {0xdef80, 0x6000},    // a list (view +0x930) and the bits of the moving models (+0xdf380)
    {0x104f80, 0x4800},   // the lights, 0x48 each, 256 at most
};
constexpr uint32_t kPartsSize = 0x1100 + 0x20 + 0xf08 + 0xd800 + 0x6000 + 0x4800;
constexpr uint32_t kPoolA = 0x40000, kPoolB = 0x20000, kPoolC = 0x40000, kPoolD = 0x40000;
uint8_t* g_above = nullptr;  // two frames x (pool A, pool B), above the game in memory
uint8_t* g_below = nullptr;  // two frames x (pool C, pool D), below it
uint8_t* g_kept = nullptr;   // two frames x two views x kPartsSize
bool g_shadowsSplit = false;

int frame_index(uintptr_t frame) {
  if (frame == va(kFrames)) return 0;
  if (frame == va(kFrames) + kFrameSize) return 1;
  return -1;
}
uint8_t* alloc_side(bool above, size_t size) {  // less than 4 GB from the frame data
  const uintptr_t start = va(kFrames) & ~uintptr_t(0xffff);
  for (uintptr_t off = 0x10000; off < 0xe0000000; off += 0x10000)
    if (void* p = VirtualAlloc(reinterpret_cast<void*>(above ? start + off : start - off), size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))
      return static_cast<uint8_t*>(p);
  return nullptr;
}
bool shadows_init() {  // in init(), after g_base is known
  g_above = alloc_side(true, 2 * (kPoolA + kPoolB));
  g_below = alloc_side(false, 2 * (kPoolC + kPoolD));
  g_kept = static_cast<uint8_t*>(VirtualAlloc(nullptr, 4 * kPartsSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
  g_aboveAt = uintptr_t(g_above), g_belowAt = uintptr_t(g_below);
  return g_shadowsSplit = g_above && g_below && g_kept;
}
// Before the second view is built: its lists go to our memory. The game adds a counter to the start of a pool and
// takes the counters of A and B as unsigned, those of C and D as signed numbers (C counts words, D 32 bytes).
void second_view_pools() {
  const uintptr_t f = at<uintptr_t>(0x14410fd00);
  const int n = frame_index(f);
  if (n < 0) return;
  uint8_t* up = g_above + n * (kPoolA + kPoolB);
  uint8_t* down = g_below + n * (kPoolC + kPoolD);
  *reinterpret_cast<uint32_t*>(f + 0x41964) = uint32_t(reinterpret_cast<uintptr_t>(up) - (f + 0xb7f80));
  *reinterpret_cast<uint32_t*>(f + 0x41968) = uint32_t(reinterpret_cast<uintptr_t>(up) + kPoolA - (f + 0xd2f80));
  *reinterpret_cast<int32_t*>(f + 0x41960) = int32_t((intptr_t(down) - intptr_t(f + 0x80f80)) / 2);
  *reinterpret_cast<int32_t*>(f + 0x4196c) = int32_t((intptr_t(down) + kPoolC - intptr_t(f + 0x9b780)) / 32);
}
void view_parts(uintptr_t frame, int view, bool keep) {
  const int n = frame_index(frame);
  if (n < 0 || view < 0 || view > 1) return;
  uint8_t* mine = g_kept + (n * 2 + view) * kPartsSize;
  for (const Part& p : kViewParts) {
    auto theirs = reinterpret_cast<uint8_t*>(frame + p.at);
    if (keep) memcpy(mine, theirs, p.size);
    else memcpy(theirs, mine, p.size);
    mine += p.size;
  }
}
// The 3D view of one half. Without our memory: no shadows while the screen is split. The game reads the setting only
// while it builds a view, so its byte is changed just for that; the setting itself and config.cfg stay as they are.
void render_half(Refdef* r) {
  auto render = reinterpret_cast<void (*)(Refdef*)>(va(0x1400ca4b0));
  if (g_shadowsSplit) {
    if (g_pass) second_view_pools();
    render(r);
    view_parts(at<uintptr_t>(0x14410fd00), g_pass, true);
    return;
  }
  uint8_t& shadows = *reinterpret_cast<uint8_t*>(at<uintptr_t>(0x144116118) + 0x10);  // sm_enable
  const uint8_t was = shadows;
  shadows = 0;
  render(r);
  shadows = was;
}


#ifdef MW2SS_TEST
float g_viewDir[2][3] = {}, g_viewPos[2][3] = {};  // where each half looks, for the shot log
#endif
void hook_scene(Refdef* r) {  // 0x140094257: the end of 0x1400941b0
  auto render = reinterpret_cast<void (*)(Refdef*)>(va(0x1400ca4b0));
  static int said = 0;
  if (said < 3) said++, logf("view: %d %d %d x %d, tan %.3f %.3f, at %.0f %.0f %.0f", r->x, r->y, r->w, r->h, r->tanX, r->tanY, r->pos[0], r->pos[1], r->pos[2]);
#ifdef MW2SS_TEST
  memcpy(g_viewDir[g_pass & 1], r->axis, 12), memcpy(g_viewPos[g_pass & 1], r->pos, 12);
#endif
  if (!g_split) return render(r);
  const Refdef was = *r;
  const Half half = half_of(g_pass, was.w, was.h);
  const float wider = side_by_side() ? kSideView : 1.f;
  r->x = was.x + half.x, r->y = was.y + half.y, r->w = half.w, r->h = half.h;
  r->tanX = was.tanX * wider * float(r->w) / float(was.w);
  r->tanY = was.tanY * wider * float(r->h) / float(was.h);
  // While somebody looks through a scope the game draws the world only inside the scope's square, in the middle of the whole screen: beside each other each
  // half lost the outer part of its scope. The square is as high as the half there, so wider than it: the half itself.
  int* const box = reinterpret_cast<int*>(r) + 0x11c2;  // x, y, w, h, then whether it counts (0x140099d60)
  int boxWas[4];
  memcpy(boxWas, box, sizeof boxWas);
  if (side_by_side() && *reinterpret_cast<const uint8_t*>(box + 4)) box[0] = r->x, box[1] = r->y, box[2] = r->w, box[3] = r->h;
  render_half(r);
  memcpy(box, boxWas, sizeof boxWas);
  *r = was;
}
// It also begins the frame of the renderer, which empties all lists: only for the first half, or the first half's things are gone
// when they are drawn.
void bigger_batch_buffers(int only);
// Everything flat (HUD, menus, texts) of one picture goes into a list of 96 KB: two halves share it, and the pictures of the controller
// buttons are made of up to some hundred rectangles each. In 1440p and 4K the lines about the controllers in the pause menu alone filled
// it, and whatever came later was not drawn. The game asks one number for the room everywhere and gets the lists with VirtualAlloc, so
// larger ones can take their place: each when its picture begins, the number once both are there. It frees them itself at the end.
void bigger_command_lists() {
  constexpr size_t kRoom = 0x80000;
  uint64_t& room = at<uint64_t>(0x14458fa68);
  if (room != 0x18000) return;  // done; a new resolution sets it again
  auto list = [](int i) { return &at<uint64_t>(0x14458fa70 + uintptr_t(i) * 0x20); };  // place, bytes used, ..
  auto size = [&](int i) {
    MEMORY_BASIC_INFORMATION mi;
    return VirtualQuery(reinterpret_cast<void*>(*list(i)), &mi, sizeof mi) && mi.State == MEM_COMMIT ? mi.RegionSize : 0;
  };
  const int next = at<int>(0x14458fa60) & 1;
  if (size(next) < kRoom && !list(next)[1])
    if (void* p = VirtualAlloc(nullptr, kRoom, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)) *list(next) = uintptr_t(p);  // the old one stays: too small to matter
  if (size(0) >= kRoom && size(1) >= kRoom) room = kRoom, logf("room for the HUD: %d KB a picture", int(kRoom / 1024));
}
void hook_begin_frame() {  // 0x1400bcc6a
  if (g_pass) return;
  if (g_split) bigger_command_lists();
  if (g_split) bigger_batch_buffers((at<uint32_t>(0x144116560) + 1) & 1);  // a new resolution or alt-tab brings the small ones back
  reinterpret_cast<void (*)()>(va(0x14000c840))();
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
  uint32_t& number = *reinterpret_cast<uint32_t*>(frame + 0x41a30);  // sun flare and glare are kept per view
  const uint32_t was = number;
  for (g_preparing = 0; g_preparing < int(count); g_preparing++) {
    number = g_preparing;
    if (g_shadowsSplit) view_parts(frame, g_preparing, false);
    prepare(views + uintptr_t(g_preparing) * 0x13a0);
  }
  number = was;
  g_preparing = 0;
}
// Each view begins by clearing the picture, all of it: the second would wipe the first. It clears only the depth.
void hook_clear(uintptr_t device, uint8_t what, float* colour, uint32_t depth, uint8_t stencil) {
  if (g_preparing) what &= ~1;  // D3DCLEAR_TARGET
  reinterpret_cast<void (*)(uintptr_t, uint8_t, float*, uint32_t, uint8_t)>(va(0x140051070))(device, what, colour, depth, stencil);
}

// The world's indices are batched into one buffer per frame. Every view emptied it: the first view then drew with the
// indices of the second. Later views add theirs behind.
struct BatchBuffer { int used, capacity; void** ib; void* data; };
void hook_lock_batches() {  // in place of 0x140005bb7..0x140005c00
  BatchBuffer* b = at<BatchBuffer*>(0x144116558);
  const bool first = *reinterpret_cast<int*>(at<uintptr_t>(0x14410fd00) + 0x41a30) == 0;
  void* data = nullptr;
  auto lock = reinterpret_cast<long (*)(void*, unsigned, unsigned, void**, unsigned long)>((*reinterpret_cast<void***>(b->ib))[11]);
  const long hr = lock(b->ib, 0, unsigned(b->capacity) * 2, &data, first ? 0x2000 : 0x1000);
  if (hr < 0) logf("batch buffer: lock failed %lx", hr), data = nullptr;
  b->data = data;
  static int most[2] = {};
  if (first && b->used > most[0] + 400000) logf("batch buffer: %d of %d used", most[0] = b->used, b->capacity);
  if (first) b->used = 0;
  if (!data) b->used = b->capacity;  // full: the game then draws without batches
}
bool install_lock_batches() {
  auto p = reinterpret_cast<uint8_t*>(va(0x140005bb7));
  static const uint8_t want[] = {0x48, 0x8b, 0x05, 0x9a, 0x09, 0x11, 0x04, 0x4c, 0x8d, 0x4c, 0x24, 0x60, 0x33, 0xd2,
                                 0xc7, 0x44, 0x24, 0x20, 0x00, 0x20, 0x00, 0x00};
  static const uint8_t end[] = {0x48, 0x8b, 0x05, 0x5a, 0x09, 0x11, 0x04, 0x44, 0x89, 0x20};  // 0x140005bf7
  if (memcmp(p, want, sizeof want) || memcmp(p + 0x40, end, sizeof end) || !g_stubs || g_stubUsed + 16 > 0x1000) return false;
  uint8_t* s = g_stubs + g_stubUsed;
  g_stubUsed += 16;
  const uint8_t jmp[6] = {0xFF, 0x25, 0, 0, 0, 0};
  void* hook = reinterpret_cast<void*>(hook_lock_batches);
  memcpy(s, jmp, 6);
  memcpy(s + 6, &hook, 8);
  const intptr_t rel = reinterpret_cast<intptr_t>(s) - (reinterpret_cast<intptr_t>(p) + 5);
  if (rel != static_cast<int32_t>(rel)) return false;
  uint8_t code[7] = {0xE8, 0, 0, 0, 0, 0xEB, 0x43};  // call ours; jmp 0x140005c01
  const int32_t rel32 = static_cast<int32_t>(rel);
  memcpy(code + 1, &rel32, 4);
  DWORD old;
  VirtualProtect(p, sizeof code, PAGE_EXECUTE_READWRITE, &old);
  memcpy(p, code, sizeof code);
  VirtualProtect(p, sizeof code, old, &old);
  FlushInstructionCache(GetCurrentProcess(), p, sizeof code);
  return true;
}

// ==== Controllers of both players ====
// Needs at the top of the file, after windows.h: <hidsdi.h>, <setupapi.h>, <hidpi.h>, <cmath>, <cstddef>; link -lhid -lsetupapi.
struct XPad {
  DWORD packet;
  WORD buttons;
  BYTE lt, rt;
  SHORT lx, ly, rx, ry;
};
using XInputGetState_t = DWORD(WINAPI*)(DWORD, XPad*);
XInputGetState_t g_xget = nullptr;
enum : WORD {
  X_UP = 0x1, X_DOWN = 0x2, X_LEFT = 0x4, X_RIGHT = 0x8, X_START = 0x10, X_BACK = 0x20, X_L3 = 0x40, X_R3 = 0x80,
  X_LB = 0x100, X_RB = 0x200, X_A = 0x1000, X_B = 0x2000, X_X = 0x4000, X_Y = 0x8000
};
struct HidPad {
  CRITICAL_SECTION lock;
  XPad state{};
  bool open = false;
  DWORD lastReport = 0;
  bool onlyChanges = false;  // short Bluetooth reports may stop while nothing moves
  char name[48] = "";
  wchar_t path[260] = L"";  // of the last pad read here, kept while it is gone: it comes back here, and so to the same player
  uint64_t serial = 0;      // the same by cable and by Bluetooth; 0 not known
} g_hid[2];
SRWLOCK g_hidFind = SRWLOCK_INIT;  // held while looking for a pad: path and serial of both

bool hid_parse(const uint8_t* r, DWORD n, bool dualsense, bool shortReport, XPad& out) {
  // Returns false for reports we do not understand. o = offset of the left stick X byte.
  int o;
  if (r[0] == 0x01 && n >= 10) o = 1;                       // USB (both), or Bluetooth simple mode
  else if (dualsense && r[0] == 0x31 && n >= 12) o = 2;     // DualSense Bluetooth full report
  else if (!dualsense && r[0] == 0x11 && n >= 12) o = 3;    // DualShock 4 Bluetooth full report
  else return false;
  const bool btSimple = shortReport;                         // triggers come after the buttons
  const uint8_t lx = r[o], ly = r[o + 1], rx = r[o + 2], ry = r[o + 3];
  uint8_t lt, rt, b0, b1;
  if (dualsense && !btSimple) {
    lt = r[o + 4]; rt = r[o + 5]; b0 = r[o + 7]; b1 = r[o + 8];
  } else {
    b0 = r[o + 4]; b1 = r[o + 5]; lt = r[o + 7]; rt = r[o + 8];
  }
  XPad p{};
  p.lx = SHORT((int(lx) - 128) * 256);
  p.ly = SHORT(-(int(ly) - 128) * 256 - (ly < 128 ? 1 : 0));
  p.rx = SHORT((int(rx) - 128) * 256);
  p.ry = SHORT(-(int(ry) - 128) * 256 - (ry < 128 ? 1 : 0));
  p.lt = lt;
  p.rt = rt;
  WORD b = 0;
  static const WORD hat[8] = {X_UP, X_UP | X_RIGHT, X_RIGHT, X_RIGHT | X_DOWN, X_DOWN, X_DOWN | X_LEFT, X_LEFT, X_LEFT | X_UP};
  if ((b0 & 0xf) < 8) b |= hat[b0 & 0xf];
  if (b0 & 0x10) b |= X_X;  // square
  if (b0 & 0x20) b |= X_A;  // cross
  if (b0 & 0x40) b |= X_B;  // circle
  if (b0 & 0x80) b |= X_Y;  // triangle
  if (b1 & 0x01) b |= X_LB;
  if (b1 & 0x02) b |= X_RB;
  if (b1 & 0x10) b |= X_BACK;   // create / share
  if (b1 & 0x20) b |= X_START;  // options
  if (b1 & 0x40) b |= X_L3;
  if (b1 & 0x80) b |= X_R3;
  p.buttons = b;
  out = p;
  return true;
}

// The Bluetooth address of a pad. By cable the pad is asked; over Bluetooth that would change its reports, but Windows knows it.
uint64_t hid_serial(HANDLE d, bool dualsense, const HIDP_CAPS& caps) {
  wchar_t s[128] = L"";
  if (HidD_GetSerialNumberString(d, s, sizeof s) && wcslen(s) == 12) return wcstoull(s, nullptr, 16);
  uint8_t r[64] = {uint8_t(dualsense ? 0x09 : 0x12)};
  if (caps.InputReportByteLength != 64 || caps.FeatureReportByteLength > sizeof r || !HidD_GetFeature(d, r, sizeof r)) return 0;
  uint64_t n = 0;
  for (int i = 6; i > 0; i--) n = n << 8 | r[i];
  return n;
}
DWORD WINAPI hid_thread(void* second) {
  HidPad& pad = g_hid[second ? 1 : 0];
  const HidPad& other = g_hid[second ? 0 : 1];
  while (second && !g_hid[0].path[0]) Sleep(1000);  // a single pad is always the first
  for (;;) {
    // Find a PlayStation pad that is not the other one.
    AcquireSRWLockExclusive(&g_hidFind);
    HANDLE h = INVALID_HANDLE_VALUE;
    bool dualsense = false;
    DWORD len = 64;  // of a report: 64 over USB, more over Bluetooth, also for the short ones (the rest is padding)
    GUID guid;
    HidD_GetHidGuid(&guid);
    HDEVINFO set = SetupDiGetClassDevsW(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    SP_DEVICE_INTERFACE_DATA ifd{sizeof ifd};
    for (DWORD i = 0; set != INVALID_HANDLE_VALUE && h == INVALID_HANDLE_VALUE && SetupDiEnumDeviceInterfaces(set, nullptr, &guid, i, &ifd); i++) {
      DWORD need = 0;
      SetupDiGetDeviceInterfaceDetailW(set, &ifd, nullptr, 0, &need, nullptr);
      auto* det = static_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(calloc(1, need));
      if (!det) continue;
      det->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
      if (SetupDiGetDeviceInterfaceDetailW(set, &ifd, det, need, nullptr, nullptr) && wcsncmp(det->DevicePath, other.path, 259)) {
        HANDLE d = CreateFileW(det->DevicePath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (d != INVALID_HANDLE_VALUE) {
          HIDD_ATTRIBUTES a{sizeof a};
          PHIDP_PREPARSED_DATA pp = nullptr;
          HIDP_CAPS caps{};
          bool ok = HidD_GetAttributes(d, &a) && a.VendorID == 0x054c &&
                    (a.ProductID == 0x0ce6 || a.ProductID == 0x0df2 || a.ProductID == 0x05c4 || a.ProductID == 0x09cc) &&
                    HidD_GetPreparsedData(d, &pp) && HidP_GetCaps(pp, &caps) == HIDP_STATUS_SUCCESS &&
                    caps.UsagePage == 1 && (caps.Usage == 5 || caps.Usage == 4);  // the gamepad collection
          if (pp) HidD_FreePreparsedData(pp);
          uint64_t serial = 0;
          if (ok) {
            dualsense = a.ProductID == 0x0ce6 || a.ProductID == 0x0df2;
            serial = hid_serial(d, dualsense, caps);
            ok = !serial || serial != other.serial;  // else the other pad, by cable and Bluetooth at once
          }
          if (ok) {
            h = d;
            len = caps.InputReportByteLength;
            snprintf(pad.name, sizeof pad.name, "%s", dualsense ? "DualSense" : "DualShock 4");
            wcsncpy(pad.path, det->DevicePath, 259);
            pad.serial = serial;
          } else {
            CloseHandle(d);
          }
        }
      }
      free(det);
    }
    if (set != INVALID_HANDLE_VALUE) SetupDiDestroyDeviceInfoList(set);
    ReleaseSRWLockExclusive(&g_hidFind);
    if (h == INVALID_HANDLE_VALUE) {
      Sleep(2000);
      continue;
    }
    logf("playstation pad %d found (%s, reports of %lu bytes)", second ? 2 : 1, pad.name, len);
    uint8_t buf[1024];
    if (len < 10 || len > sizeof buf) len = sizeof buf;
    DWORD n = 0;
    while (ReadFile(h, buf, len, &n, nullptr)) {
      XPad p;
      const bool shortReport = buf[0] == 0x01 && len != 64;
      if (!hid_parse(buf, n, dualsense, shortReport, p)) continue;
      EnterCriticalSection(&pad.lock);
      pad.state = p;
      pad.open = true;
      pad.onlyChanges = shortReport;
      pad.lastReport = GetTickCount();
      LeaveCriticalSection(&pad.lock);
    }
    EnterCriticalSection(&pad.lock);
    pad.open = false;
    pad.state = XPad{};
    LeaveCriticalSection(&pad.lock);
    CloseHandle(h);
    logf("playstation pad %d disconnected", second ? 2 : 1);
    Sleep(1000);
  }
}

bool hid_get(HidPad& pad, XPad& out) {
  EnterCriticalSection(&pad.lock);
  const bool ok = pad.open && (pad.onlyChanges || GetTickCount() - pad.lastReport < 1000);
  if (ok) out = pad.state;
  LeaveCriticalSection(&pad.lock);
  return ok;
}

void stick2(SHORT sx, SHORT sy, float dead, float& x, float& y) {
  x = sx / 32767.f;
  y = sy / 32767.f;
  const float len = sqrtf(x * x + y * y);
  if (len <= dead) {
    x = y = 0;
    return;
  }
  const float full = (len - dead) / (1 - dead), k = (full > 1.f ? 1.f : full) / len;
  x *= k;
  y *= k;
}

// The time for "since when", never 0. (Not "| 1": that can lie a millisecond ahead, and the difference is huge then.)
DWORD tick() {
  const DWORD t = GetTickCount();
  return t ? t : 1;
}
float norm180(float a) {

  while (a > 180) a -= 360;
  while (a < -180) a += 360;
  return a;
}

struct UserCmd {  // 0x40 bytes, written by 0x1400d03a0
  int serverTime, buttons, angles[3];
  uint16_t weapon, weaponPrimary;  // the second: the gun an underbarrel launcher (a weapon of its own here) belongs to
  uint16_t offhand;
  int8_t forward, right, cam0, cam1;  // +0x1a
  uint8_t pad0[2];
  float gunPitch, gunYaw, gunOrigin[3];  // +0x20: shots go along these angles, from the eye plus this offset
  float meleeYaw;     // +0x34
  uint8_t meleeDist;  // +0x38
  int8_t loc[3];      // +0x39: place chosen on a map
  int8_t remotePitch, remoteYaw;  // +0x3c: steering a missile or drone
  uint8_t pad1[2];
};
static_assert(sizeof(UserCmd) == 0x40 && offsetof(UserCmd, forward) == 0x1a && offsetof(UserCmd, gunPitch) == 0x20 &&
              offsetof(UserCmd, remotePitch) == 0x3c);

// buttons of a command, set by 0x1400ce200 and 0x1400cf900 (the same numbers as in MW3)
enum : uint32_t {
  B_FIRE = 0x1, B_SPRINT = 0x2, B_MELEE = 0x4, B_ACTIVATE = 0x8, B_RELOAD = 0x10, B_USERELOAD = 0x20, B_PRONE = 0x100, B_CROUCH = 0x200,
  B_JUMP = 0x400, B_ADS = 0x800, B_BREATH = 0x2000, B_FRAG = 0x4000, B_SMOKE = 0x8000, B_NIGHT = 0x40000, B_THROW = 0x80000, B_REMOTE = 0x100000
};

constexpr uintptr_t kP1Ps = 0x140422440;       // player 1's playerState on the client
constexpr uintptr_t kGentities = 0x140d9e070;  // 0x2a0 each; +0xb0 in use, +0x108 gclient, which begins with the playerState
uintptr_t p2_ps() {  // real address, 0 while there is no player 2
  if (!g_local || at<int>(0x140533cb8) != 6 || !at<uint8_t>(kGentities + 0x2a0 + 0xb0) || at<int>(0x1419ada98 + 0x1678) != 4) return 0;
  const uintptr_t ps = at<uintptr_t>(kGentities + 0x2a0 + 0x108);
  return ps && mem<int>(ps, 0xaca4) == 2 ? ps : 0;
}
bool online_coop() { return !g_local && at<uint8_t>(0x14052fb5c); }  // with a friend, through the game's own lobby
bool game_menu_input() { return at<uint32_t>(0x140533cb0) & 0x11; }  // 0x10 a menu, 1 the console
// Player 2's own pause menu, in the lower half. It pauses the game for both.
enum { M_RESUME, M_SENS, M_INVERT, M_ASSIST, M_FOV, M_HUD, M_LAYOUT, M_VIEW, M_RUMBLE, M_RESTART, M_QUIT, M_COUNT };
struct P2Menu {
  bool open = false, confirm = false;  // confirm: restart or quit chosen, waiting for A (yes) or B (no)
  int item = 0, stick = 0;             // stick: the last direction, so that one push is one step
} g_p2Menu;
bool menu_has_input() { return game_menu_input() || g_p2Menu.open; }
uintptr_t weapon_def(int w) { return at<uintptr_t>(0x1403ee320 + uintptr_t(uint32_t(w)) * 8); }  // +0x60 type: 0 gun, 3 launcher under a gun
uintptr_t weapon_variant(int w) { return at<uintptr_t>(0x1403edce0 + uintptr_t(uint32_t(w)) * 8); }  // +0x28 view angle aimed, +0x58 its launcher
float dvar_float(uintptr_t holder) { return at<uintptr_t>(holder) ? mem<float>(at<uintptr_t>(holder), 0x10) : 0.f; }
bool dvar_bool(uintptr_t holder) { return at<uintptr_t>(holder) && mem<uint8_t>(at<uintptr_t>(holder), 0x10); }

// ---- who holds which pad ----
struct Pad {
  int slot = -1;  // XInput slot; 4, 5: a PlayStation pad read directly
  bool on = false;
  XPad now{};
  WORD prev = 0, held = 0, b = 0, pressed = 0, released = 0;  // held: still down from a menu, ignored until up
  float rate[2] = {};  // turning speed now, degrees a second: pitch, yaw
  int lockEnt = -1, lastEnt = -1;
  float lastAt[2] = {};
  bool wasAds = false;
  int sens = 5, fov = 65;  // 65 is the game's own view angle
  bool invert = false, assist = true;
} g_pads[2];
#ifdef MW2SS_TEST
int g_kind[2] = {-1, -1};  // "!kind 0 1": as if player 1 had an Xbox pad (0) and player 2 a PlayStation pad (1); -1: what is there
#endif
bool is_ps(const Pad& p) {  // its buttons are cross, circle, square, triangle
#ifdef MW2SS_TEST
  if (g_kind[&p - g_pads] >= 0) return g_kind[&p - g_pads] == 1;
#endif
  return p.slot >= 4;
}
bool g_p1Keyboard = false;  // player 1 stays on the keyboard: a single pad is player 2's
bool g_p2Wanted = false;    // set by the lobby once player 2 takes part; until then a single pad is player 1's

bool pad_read(int slot, XPad& out) {
  if (slot >= 4) return hid_get(g_hid[slot - 4], out);
  return slot >= 0 && g_xget && g_xget(DWORD(slot), &out) == ERROR_SUCCESS;
}
int g_padWas[2] = {-1, -1};  // the slot each player had last in this match
bool g_slotUsed[4] = {};  // as of the last look at all of them, once a second: asking an empty slot takes long
// Are two pads one, seen in two ways? They go down at the same moment, four times in a row, with the sticks alike.
// (The same buttons were not enough: two players in a menu do that at times, and player 2's pad was gone until it was plugged in again.)
struct PadTwin {
  int same = 0;
  WORD was[2] = {};
  DWORD since[2] = {}, apart = 0;  // apart: since when the two differ
  bool seen[2] = {};               // these buttons of the one were met by the other
};
bool pads_alike(PadTwin& t, const XPad& a, const XPad& b) {  // once per picture
  const DWORD now = tick();
  const WORD is[2] = {a.buttons, b.buttons};
  for (int k = 0; k < 2; k++) {
    if (is[k] == t.was[k]) continue;
    if (t.was[k] && !t.seen[k]) t.same = 0;  // a press of one pad only
    t.was[k] = is[k], t.since[k] = now, t.seen[k] = false;
  }
  if (is[0] != is[1] || abs(a.lx - b.lx) + abs(a.ly - b.ly) + abs(a.rx - b.rx) + abs(a.ry - b.ry) > 0x4000) {
    // for a moment: one is read later than the other. Longer: another player's pad
    if (!t.apart) t.apart = now;
    else if (now - t.apart > 150) t.same = 0;
    return false;
  }
  t.apart = 0;
  if (is[0] && !t.seen[0] && !t.seen[1]) t.same = abs(int(t.since[0] - t.since[1])) <= 80 ? t.same + 1 : 0;
  t.seen[0] = t.seen[1] = true;
  return t.same >= 4;
}
// Steam may present the PlayStation pad as an Xbox pad, too: then both show the same buttons at the same time.
// Other programs make a second PlayStation pad of it: so slot 5 is also compared with slot 4.
bool hid_is_double(int slot) {
  static struct {
    PadTwin with[5];
    bool yes, before;  // before: it was one until it was unplugged, so one press is enough
  } seen[2] = {};
  auto& [with, yes, before] = seen[slot - 4];
  XPad hid, x;
  if (!pad_read(slot, hid)) {
    before |= yes;
    for (PadTwin& t : with) t = PadTwin{before ? 3 : 0};
    return yes = false;
  }
  if (yes) {  // of nothing, once Steam stopped showing it
    bool any = slot == 5 && pad_read(4, x);
    for (const bool used : g_slotUsed) any |= used;
    return yes = any;
  }
  for (int i = 0; i < slot; i++)
    if ((i >= 4 || g_slotUsed[i]) && pad_read(i, x) && pads_alike(with[i], x, hid)) {
      yes = true, g_padWas[0] = g_padWas[1] = -1;
      logf("PlayStation pad %d is also %s %d", slot - 3, i == 4 ? "PlayStation pad" : "XInput slot", i == 4 ? 1 : i);
    }
  return yes;
}
void pads_assign() {
  bool there[6];
  XPad p;
  int count = 0;
  for (int i = 0; i < 6; i++) {
    count += there[i] = pad_read(i, p) && !(i >= 4 && hid_is_double(i));
    if (i < 4) g_slotUsed[i] = there[i];
  }
  for (int k = 0; k < 2; k++)
    if (g_pads[k].slot >= 0 && !there[g_pads[k].slot]) logf("player %d's pad is gone", k + 1), g_pads[k].slot = -1;
  if (!g_local) g_padWas[0] = g_padWas[1] = -1;
  const bool oneForP2 = g_p1Keyboard && count == 1 && g_padWas[0] < 0;
  // Both off, as when the computer slept: a pad that comes back alone waits for its player. An XInput slot only tells the kind.
  auto like = [](int a, int b) { return a >= 0 && (a == b || (a < 4 && b < 4)); };
  auto others = [&](int k, int i) { return g_pads[1 - k].slot < 0 && like(g_padWas[1 - k], i) && !like(g_padWas[k], i); };
  if (oneForP2) g_pads[0].slot = -1;
  for (int k = oneForP2 ? 1 : 0; k < 2; k++) {
    if (k == 1 && !g_p2Wanted && !oneForP2) break;
    for (int i = 0; i < 6 && g_pads[k].slot < 0; i++)
      if (there[i] && i != g_pads[1 - k].slot && !others(k, i)) g_pads[k].slot = i, logf("player %d: %s %d", k + 1, i >= 4 ? g_hid[i - 4].name : "XInput slot", i);
  }
  for (int k = 0; k < 2; k++)
    if (g_local && g_pads[k].slot >= 0) g_padWas[k] = g_pads[k].slot;
}
#ifdef MW2SS_TEST
struct Fake { bool on = false; XPad pad{}; DWORD until = 0; } g_fake[2];
#endif
void p2_push_cmd(const UserCmd& c);
extern float g_p2View[3];
extern bool g_p2Angles;
float g_p2Zoom = 0, g_p2Most[2] = {};  // of player 2's last picture: turning speed (view angle, stun), a stun's limits in degrees a second; 0 none
float g_p2Sway[5] = {};  // player 2's gun: pitch and yaw beside the view, and the place the shots start from
constexpr int kP2Queue = 100;
void pads_poll() {
  static DWORD scan = 0;
  hid_is_double(4);
  hid_is_double(5);
  if (!scan || GetTickCount() - scan > 1000) scan = tick(), pads_assign();
  for (Pad& p : g_pads) {
    p.on = pad_read(p.slot, p.now);
#ifdef MW2SS_TEST
    if (Fake& f = g_fake[&p - g_pads]; f.on) {  // "!pad"
      if (f.until && int(GetTickCount() - f.until) >= 0) f.pad = XPad{}, f.until = 0;
      p.on = true;
      p.now = f.pad;
    }
#endif
    if (!p.on) p.now = XPad{};
    p.held &= p.now.buttons;
    p.b = p.now.buttons & ~p.held;
    p.pressed = p.b & ~p.prev;
    p.released = p.prev & ~p.b;
    p.prev = p.b;
  }
}
void pad_forget(Pad& p) {  // what is down now counts only after it was let go
  p.held |= p.now.buttons;
  p.b = p.prev = p.pressed = p.released = 0;
}
DWORD WINAPI rumble_thread(void*);
bool pads_init() {
  CloseHandle(CreateThread(nullptr, 0, rumble_thread, nullptr, 0, nullptr));
  for (HidPad& pad : g_hid) CloseHandle(CreateThread(nullptr, 0, hid_thread, &pad == g_hid ? nullptr : &pad, 0, nullptr));
  for (const char* dll : {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"})
    if (HMODULE m = LoadLibraryA(dll))
      if ((g_xget = reinterpret_cast<XInputGetState_t>(GetProcAddress(m, "XInputGetState")))) return true;
  return false;
}

// ---- turning, for both players alike ----
// The console's tuning is still in the game: turn rates and aim assist in the aim_* dvars, the stick curve in a graph,
// enemies in sight per player in a list the server part keeps. Only the code using them for a stick is gone.
float stick_curve(float v) {  // 0..1 -> 0..1; graph: +0x40 pairs x, y; +0x140 how many
  const int which = at<uintptr_t>(0x1403cf070) ? mem<int>(at<uintptr_t>(0x1403cf070), 0x10) : 3;
  const uintptr_t g = 0x1403d0000 + uintptr_t(which & 3) * 0x148;
  const int n = at<uint16_t>(g + 0x140);
  if (n < 2 || n > 32 || !dvar_bool(0x1403cf060)) return v * v;
  for (int i = 1; i < n; i++) {
    const float x0 = at<float>(g + 0x40 + (i - 1) * 8), y0 = at<float>(g + 0x44 + (i - 1) * 8);
    const float x1 = at<float>(g + 0x40 + i * 8), y1 = at<float>(g + 0x44 + i * 8);
    if (v <= x1) return x1 > x0 ? y0 + (y1 - y0) * (v - x0) / (x1 - x0) : y1;
  }
  return at<float>(g + 0x44 + (n - 1) * 8);
}
struct AimTarget {
  int ent;
  float yaw, pitch;          // from the crosshair, degrees
  float halfYaw, halfPitch;  // size seen
  float dist;
};
// The enemy nearest the crosshair among those the server part sees from this player's eye (list rebuilt every server frame).
bool aim_target(int player, const float* eye, const float* ang, AimTarget& best) {
  if (online_coop() && at<int>(0x140543200) == 2) player = 1;  // a guest at a friend's match: the second list is ours (0x14006b230)
  const uintptr_t list = 0x1403d1b38 + uintptr_t(player) * 0x210c;  // 0x2c each, number of the entity first
  int n = at<int>(0x1403d2638 + uintptr_t(player) * 0x210c);
  n = n < 0 ? 0 : n > 64 ? 64 : n;
  float bestOff = 1e9f;
  for (int i = 0; i < n; i++) {
    const int ent = at<int>(list + uintptr_t(i) * 0x2c);
    if (ent < 2 || ent >= 0x7fe) continue;
    const uintptr_t cent = 0x140441070 + uintptr_t(ent) * 0x1a8;
    if (!(at<uint8_t>(cent + 0x18c) & 1) || at<uint8_t>(cent + 0xe0) != 0xd) continue;  // soldiers only
    const uintptr_t obj = reinterpret_cast<uintptr_t (*)(uint16_t, int)>(va(0x1401fece0))(at<uint16_t>(cent + 0x15e), 0);
    auto tag = reinterpret_cast<int (*)(uintptr_t, uintptr_t, uint16_t, float*)>(va(0x14009d800));
    float chest[3], head[3];
    if (!obj || !tag(va(cent), obj, at<uint16_t>(0x141157904), chest)) continue;  // "j_spine4"
    if (!tag(va(cent), obj, at<uint16_t>(0x141157908), head)) memcpy(head, chest, sizeof head);  // "j_head"
    const float dx = chest[0] - eye[0], dy = chest[1] - eye[1], dz = chest[2] - eye[2], flat = sqrtf(dx * dx + dy * dy);
    if (flat < 20.f) continue;
    float tall = head[2] - at<float>(cent + 0x20);
    tall = tall < 16.f ? 16.f : tall > 70.f ? 70.f : tall;
    AimTarget t;
    t.ent = ent;
    t.yaw = norm180(atan2f(dy, dx) * 57.29578f - ang[1]);
    t.pitch = norm180(-atan2f(dz, flat) * 57.29578f - ang[0]);
    t.halfYaw = atan2f(14.f, flat) * 57.29578f;
    t.halfPitch = atan2f(tall * 0.45f, flat) * 57.29578f;
    t.dist = sqrtf(flat * flat + dz * dz);
    const float off = t.yaw * t.yaw + t.pitch * t.pitch;
    if (off < bestOff) bestOff = off, best = t;
  }
  return bestOff < 1e8f;
}
// Turning of one picture in degrees. zoom: 1 from the hip, smaller the further a sight zooms in.
void pad_look(int player, uintptr_t ps, const float* eye, const float* ang, float zoom, float dt, float& outPitch, float& outYaw) {
  Pad& pad = g_pads[player];
  outPitch = outYaw = 0;
  if (!pad.on || dt <= 0) return;
  dt = dt > 0.1f ? 0.1f : dt;
  const float ads = mem<float>(ps, 0x2c0);
  const bool mounted = mem<uint32_t>(ps, 0xac) & 0x100c00;  // behind a gun, in a vehicle: no aim assist
  float rx, ry, lx, ly;
  stick2(pad.now.rx, pad.now.ry, 0.2f, rx, ry);
  stick2(pad.now.lx, pad.now.ly, 0.2f, lx, ly);
  const float push = sqrtf(rx * rx + ry * ry);
  if (push > 0) {
    const float k = stick_curve(push > 1 ? 1.f : push) / push;
    rx *= k, ry *= k;
  }
  auto mix = [&](uintptr_t hip, uintptr_t aimed) { return dvar_float(hip) + (dvar_float(aimed) - dvar_float(hip)) * ads; };
  const float speed = zoom * (pad.sens < 5 ? 0.2f * pad.sens : 1.f + 0.25f * (pad.sens - 5));
  const float slow = mounted ? 1.f : ads;  // turn rates when aiming: no aiming value behind mounted guns
  const float turn[2] = {dvar_float(0x1403cf078) + (dvar_float(0x1403cf080) - dvar_float(0x1403cf078)) * slow,
                         dvar_float(0x1403cf088) + (dvar_float(0x1403cf090) - dvar_float(0x1403cf088)) * slow};
  float want[2] = {(pad.invert ? 1.f : -1.f) * ry * turn[0] * speed, -rx * turn[1] * speed};
  AimTarget t{};
  const bool found = pad.assist && !mounted && aim_target(player, eye, ang, t);
  const uintptr_t def = weapon_def(mem<int>(ps, 0x2b4));
  // areas around the crosshair, given for a screen of 640 x 480; as wide as with the view from the hip
  auto close = [&](uintptr_t w, uintptr_t h, float z) {
    return found && fabsf(t.yaw) < t.halfYaw + atanf(dvar_float(w) / 640.f * 0.849f * z) * 57.29578f &&
           fabsf(t.pitch) < t.halfPitch + atanf(dvar_float(h) / 480.f * 0.478f * z) * 57.29578f;
  };
  const float range = found && def ? (mem<float>(def, 0x42c) + (mem<float>(def, 0x430) - mem<float>(def, 0x42c)) * ads) * dvar_float(0x1403cf050) : 0.f;
  if (dvar_bool(0x1403cf0b0) && t.dist < range && close(0x1403cf0c0, 0x1403cf0c8, zoom)) {
    want[0] *= mix(0x1403cf0d0, 0x1403cf0d8);
    want[1] *= mix(0x1403cf0e0, 0x1403cf0e8);
  }
  for (int i = 0; i < 2; i++) {  // speeding up takes a moment, slowing down does not
    const float step = dvar_float(0x1403cf0a8) * dt;
    float& r = pad.rate[i];
    if (!dvar_bool(0x1403cf098) || step <= 0 || fabsf(want[i]) <= fabsf(r)) r = want[i];
    else r += want[i] > r + step ? step : want[i] < r - step ? -step : want[i] - r;
  }
  outPitch = pad.rate[0] * dt;
  outYaw = pad.rate[1] * dt;
  // staying on an enemy who moves across, while a stick is used
  const float place[2] = {t.pitch + ang[0], t.yaw + ang[1]};
  if (found && dvar_bool(0x1403cf148) && t.ent == pad.lastEnt && t.dist < range && close(0x1403cf168, 0x1403cf170, zoom) &&
      (push > dvar_float(0x1403cf158) || sqrtf(lx * lx + ly * ly) > dvar_float(0x1403cf158))) {
    const float dp = norm180(place[0] - pad.lastAt[0]), dy = norm180(place[1] - pad.lastAt[1]), k = dvar_float(0x1403cf160);
    if (fabsf(dp) < 6.f && fabsf(dy) < 6.f) outPitch += dp * k, outYaw += dy * k;
  }
  pad.lastEnt = found ? t.ent : -1;
  memcpy(pad.lastAt, place, sizeof place);
  // the pull at the moment of aiming
  const bool aiming = pad.now.lt > 30;
  if (!aiming || ads >= 1.f || !found || t.ent != pad.lockEnt) pad.lockEnt = -1;
  if (found && aiming && !pad.wasAds && dvar_bool(0x1403cf0f0) && def && t.dist < mem<float>(def, 0x428) * dvar_float(0x1403cf058) &&
      close(0x1403cf108, 0x1403cf110, 1.f))
    pad.lockEnt = t.ent;
  pad.wasAds = aiming;
  if (pad.lockEnt >= 0) {
    float k = dvar_float(0x1403cf100) * dt;
    k = k > 1 ? 1 : k;
    outPitch += t.pitch * k;
    outYaw += t.yaw * k;
  }
}
struct Clock {
  LARGE_INTEGER last{};
  float step() {
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&f);
    const float dt = last.QuadPart ? float(double(t.QuadPart - last.QuadPart) / double(f.QuadPart)) : 0.f;
    last = t;
    return dt;
  }
};

// ---- player 1: the game's own commands, pressed by the pad ----
float g_p1Eye[3];
void game_key(int command, int id) {  // 0x1400ce450: the function behind every bound key; down is n, up is n + 1
  reinterpret_cast<void (*)(int, int, int)>(va(0x1400ce450))(0, command, id);
}
void menu_key(int key) {  // CL_KeyEvent: down and up
  // Select on a row of the key settings makes the game wait for a key and bind it. A controller's would replace both keys there: call it off.
  if (at<int>(0x141a4a220)) key = 0x1b;
  auto event = reinterpret_cast<void (*)(int, int, int, int)>(va(0x1400d0f80));
  event(0, key, 1, at<int>(0x1413260f0));
  event(0, key, 0, at<int>(0x1413260f0));
}
// Quick shots rarely let the trigger all the way up: with a pistol a clear move back is a release and a clear move in a new pull.
// Other guns: a simple threshold, so that easing off does not interrupt automatic fire.
bool trigger_down(int player, int weapon, int v) {
  static struct { bool down; int peak, low; } all[2] = {};
  auto& t = all[player];
  const uintptr_t def = weapon > 0 && weapon < 200 ? weapon_def(weapon) : 0;
  if (!def || mem<int>(def, 0x58) != 5 || !mem<int>(def, 0x64)) {  // class: 5 pistol; way of firing: 0 automatic
    t.peak = t.low = v;
    return t.down = v > (t.down ? 20 : 40);
  }
  if (t.down) {
    if (v > t.peak) t.peak = v;
    if (v <= 20 || v < t.peak - 50) t.down = false, t.low = v;
  } else {
    if (v < t.low) t.low = v;
    if (v > 40 && (v > t.low + 35 || t.low <= 20)) t.down = true, t.peak = v;
  }
  return t.down;
}
void p1_buttons() {  // once per picture, before the game builds the command
  Pad& p = g_pads[0];
  static const struct { WORD button; int command; } kKeys[] = {  // numbers of the list at 0x1403be770, like MW3's up to 26
      {X_R3, 3}, {X_RB, 5}, {X_LB, 7}, {X_L3, 9}, {X_X, 11}, {X_UP, 15}, {X_DOWN, 17}, {X_LEFT, 19}, {X_RIGHT, 21}, {X_B, 23}, {X_A, 25}, {X_BACK, 61}};
  static WORD down = 0;  // told to the game
  static bool had[2] = {};  // a controller that drops out pauses the match, once
  if (!g_local) had[0] = had[1] = false;
  static bool fire = false, aim = false, menuWas = false;
  const bool menu = game_menu_input(), match = at<int>(0x140533cb8) == 6, play = match && !menu && !g_p2Menu.open;
  static bool playWas = false;
  if (play && !playWas && (g_local || p.on)) game_key(2, 1100), game_key(14, 1101), game_key(10, 1003);  // released while the match was loading: fire, aim, sprint
  playWas = play;
  const bool fireNow = trigger_down(0, match ? at<int>(kP1Ps + 0x2b4) : 0, p.now.rt) && play, aimNow = play && p.now.lt > (aim ? 20 : 30);
  for (int i = 0; i < int(sizeof kKeys / sizeof *kKeys); i++) {
    const WORD b = kKeys[i].button;
    const bool want = play && (p.b & b);
    if (want == bool(down & b)) continue;
    down ^= b;
    game_key(kKeys[i].command + !want, 1000 + i);
  }
  if (fireNow != fire) fire = fireNow, game_key(fire ? 1 : 2, 1100);
  if (aimNow != aim) aim = aimNow, game_key(aim ? 13 : 14, 1101);
  if (menu) {
    static const struct { WORD button; int key; } kMenu[] = {{X_UP, 0x9a}, {X_DOWN, 0x9b}, {X_LEFT, 0x9c}, {X_RIGHT, 0x9d}, {X_A, 0xd}, {X_B, 0x1b}, {X_START, 0x1b}};
    static WORD was = 0;
    static DWORD next = 0;
    WORD b = 0;
    for (int k = 0; k < (match && g_local ? 2 : 1); k++) {  // the pause menu listens to both players
      const XPad& m = g_pads[k].now;
      b |= m.buttons;
      if (m.ly > 18000) b |= X_UP;  // the left stick is a d-pad here
      if (m.ly < -18000) b |= X_DOWN;
      if (m.lx < -18000) b |= X_LEFT;
      if (m.lx > 18000) b |= X_RIGHT;
    }
    if (at<int>(0x141a49dc4) == 3 && (b & (X_A | X_X))) b |= X_B;  // film of the load, "click to continue": the game takes only ESC or the mouse
    if (!menuWas) was = b;  // still down from the match
    const DWORD t = GetTickCount();
    for (const auto& k : kMenu) {
      if (!(b & k.button)) continue;
      const bool first = !(was & k.button);
      if (first || (k.button <= X_RIGHT && int(t - next) > 0)) menu_key(k.key), next = t + (first ? 400 : 120);
    }
    was = b;
    p.held |= p.now.buttons;  // what is down when the menu closes does nothing in the match
    if (match && g_local) pad_forget(g_pads[1]);
  } else if (match) {
    bool lost = false;
    for (int k = 0; k < 2; k++) {
      if (had[k] && !g_pads[k].on) lost = true, logf("player %d's controller is gone: pause", k + 1);
      had[k] = g_local && g_pads[k].on;
    }
    if ((p.pressed & X_START) || lost) menu_key(0x1b);
    if (play && (p.pressed & X_Y)) game_key(64, 1102);  // weapnext
  } else if (const int state = at<int>(0x140533cb8); (state == 1 || state == 2) && (p.pressed & (X_A | X_B | X_START))) {
    menu_key(0x1b);  // a film before the menus
  }
  menuWas = menu;
}
void hook_p1_mouse(UserCmd* c, float weaponTime) {  // 0x1400d0583: buttons and keyboard movement are in, the mouse comes now
  static Clock clock;
  const float dt = clock.step();
  const Pad& pad = g_pads[0];
  const bool frozen = at<uint32_t>(kP1Ps + 0xc) & 0x800;
  if (pad.on && !frozen && !menu_has_input()) {
    float &pitch = at<float>(0x140533d14), &yaw = at<float>(0x140533d18);
    const float ang[2] = {norm180(pitch + at<float>(0x140535d98)), norm180(yaw + at<float>(0x140535d9c))};
    float dp, dy;
    pad_look(0, va(kP1Ps), g_p1Eye, ang, at<float>(0x140533d04), dt, dp, dy);
    const float most[2] = {at<float>(0x140533d08), at<float>(0x140533d0c)};  // a stun's limit, degrees a second; 0 none
    if (most[0] > 0) dp = fmaxf(-most[0] * dt, fminf(most[0] * dt, dp));
    if (most[1] > 0) dy = fmaxf(-most[1] * dt, fminf(most[1] * dt, dy));
    pitch += dp;
    yaw += dy;
    float mx, my;
    stick2(pad.now.lx, pad.now.ly, 0.2f, mx, my);
    if (mx != 0 || my != 0) c->forward = int8_t(my * 127.f), c->right = int8_t(mx * 127.f);
  }
  reinterpret_cast<void (*)(UserCmd*, float)>(va(0x1400cfcf0))(c, weaponTime);
}
// Climbing the ice and the crawl at the end of the campaign ask for "mouse1" (left hand) and "mouse2" (right hand) themselves, whatever is
// bound to them: with a controller nobody got up there. The left and the right trigger. The game refuses this question in co-op.
int hook_key_down(int lc, const char* key) {  // 0x14016415f, server part
  const Pad& p = g_pads[0];
  if (key && p.on && !menu_has_input() && ((!_stricmp(key, "mouse1") && p.now.lt > 30) || (!_stricmp(key, "mouse2") && p.now.rt > 30))) return 1;
  return reinterpret_cast<int (*)(int, const char*)>(va(0x1400d0f40))(lc, key);
}
int8_t axis8(float v) { return int8_t(v > 1 ? 127.f : v < -1 ? -127.f : v * 127.f); }
void hook_p1_remote(int lc, UserCmd* c) {  // 0x1400d053c: steering a missile
  reinterpret_cast<void (*)(int, UserCmd*)>(va(0x1400cff70))(lc, c);
  float x, y;
  stick2(g_pads[0].now.rx, g_pads[0].now.ry, 0.2f, x, y);
  if (g_pads[0].on && (x != 0 || y != 0)) c->remotePitch = axis8((g_pads[0].invert ? 1.f : -1.f) * y), c->remoteYaw = axis8(-x);
}

// ---- the picture of player 2 must not touch player 1's command ----
void hook_aim_targets(int lc, float* eye, float* ang, float* view, float tanX, float tanY) {  // 0x1400bd2c5
  if (g_pass) return;  // there is one record only, used for player 1's knife
  memcpy(g_p1Eye, eye, sizeof g_p1Eye);
  reinterpret_cast<void (*)(int, float*, float*, float*, float, float)>(va(0x14006a570))(lc, eye, ang, view, tanX, tanY);
}

// ---- player 2: a command of our own, given to the server part ----
struct P2Input {
  uint32_t buttons;
  float pitch, yaw;  // as in the command: without the playerState's delta angles
  int8_t forward, right, remotePitch, remoteYaw;
  int time = 0;  // of the picture, as in player 1's command of the same picture
  int weapon = 0;  // chosen when the picture was made: the server part must not switch at another moment than the picture
  float sway[5] = {};  // g_p2Sway of that picture. The server part comes to it 0.2 s later, when the kick of this very shot has thrown the gun up
};
struct P2 {
  CRITICAL_SECTION lock;
  P2Input q[kP2Queue];
  int n = 0;
  P2Input last{};
  int keys[32];  // commands to tell the mission about
  int nKeys = 0;
  bool angles = false;
  float pitch = 0, yaw = 0;
  int stance = 0, stancePrev = 0;
  bool stanceHeld = false;
  DWORD stanceT0 = 0;
  bool jump = false, fire = false, aim = false, next = false;
  int slot = -1;
  int sel = 0, back = 0;
  DWORD switched = 0;
  int seq = 0;
} g_p2;
bool g_p2Paused = false;  // a menu of player 2 or the pause of player 1

float p2_zoom(uintptr_t ps) {  // as 0x1400bc1e0 for player 1
  const float hip = dvar_float(0x14051e1a8);
  const uintptr_t v = weapon_variant(mem<int>(ps, 0x2b4));
  float fov = hip > 1 ? hip : 65.f;
  if (const float aimed = v ? mem<float>(v, 0x28) : 0.f; aimed > 1.f && aimed < fov) fov += (aimed - fov) * mem<float>(ps, 0x2c0);
  return tanf(fov * 0.00872665f) / 0.63707f;
}
int p2_gun_over(uintptr_t ps, int launcher);
int weapon_type(int w);
UserCmd p2_command(uintptr_t ps, const P2Input& k, int time) {
  UserCmd c{};
  c.serverTime = time;
  c.buttons = int(k.buttons);
  c.angles[0] = int(floorf(k.pitch * 182.04445f + 0.5f)) & 0xffff;
  c.angles[1] = int(floorf(k.yaw * 182.04445f + 0.5f)) & 0xffff;
  const int weapon = k.weapon ? k.weapon : g_p2.sel;
  c.weapon = uint16_t(weapon);
  c.weaponPrimary = weapon_type(weapon) == 3 ? uint16_t(p2_gun_over(ps, weapon)) : 0;
  c.offhand = uint16_t(mem<int>(ps, 0x2a8));
  c.forward = k.forward;
  c.right = k.right;
  c.gunPitch = norm180(k.pitch + mem<float>(ps, 0x60) + k.sway[0]);
  c.gunYaw = norm180(k.yaw + mem<float>(ps, 0x64) + k.sway[1]);
  memcpy(c.gunOrigin, k.sway + 2, sizeof c.gunOrigin);
  c.remotePitch = k.remotePitch;
  c.remoteYaw = k.remoteYaw;
  return c;
}
// One command per picture, with the time player 1's of the same picture gets: the server part runs it later, and until then the
// game moves player 2 ahead in their own half as it does player 1 (0x1400b2330).
void p2_weapon(uintptr_t ps, uint32_t& buttons);
void p2_queue(uintptr_t ps, P2Input i) {
  i.time = at<int>(0x1419ada80);
  memcpy(i.sway, g_p2Sway, sizeof i.sway);
  while (g_p2.n && g_p2.q[g_p2.n - 1].time >= i.time) g_p2.n--;  // the same millisecond, or the clock began anew
  if (g_p2.n && (g_p2.n == kP2Queue || (g_p2.n >= 30 && g_p2.q[g_p2.n - 1].buttons == i.buttons))) g_p2.n--;
  g_p2.q[g_p2.n++] = i;
  g_p2.last = i;
  p2_push_cmd(p2_command(ps, i, i.time));
}
// Is the missile player 2 steers in their picture, too? The server part links it earlier: what they steered until then turned the missile
// but not their view (0x1400bef60 adds up the commands from its first picture on), and it flew beside the crosshair from there on.
bool p2_sees_remote();
void p2_frame() {  // once per picture
  static Clock clock;
  const float dt = clock.step();
  Pad& pad = g_pads[1];
  const uintptr_t ps = p2_ps();
  EnterCriticalSection(&g_p2.lock);
  if (!ps || g_p2Paused || menu_has_input() || !pad.on) {
    if (!ps) g_p2.angles = g_p2Angles = false;
    pad.held |= pad.now.buttons;
    g_p2.last.buttons = g_p2.stance == 1 ? B_CROUCH : g_p2.stance == 2 ? B_PRONE : 0;  // stay as they are
    g_p2.last.forward = g_p2.last.right = g_p2.last.remotePitch = g_p2.last.remoteYaw = 0;
    g_p2.last.weapon = 0;  // the one selected when the command runs: the mission may give another meanwhile
    if (ps && g_p2.angles) p2_queue(ps, g_p2.last);
    else g_p2.n = 0;
    LeaveCriticalSection(&g_p2.lock);
    return;
  }
  if (!g_p2.angles) {  // go on from the last angles the server has
    g_p2.pitch = mem<int>(ps, 0xacb0) * (360.f / 65536.f);
    g_p2.yaw = mem<int>(ps, 0xacb4) * (360.f / 65536.f);
    g_p2.last = P2Input{0, g_p2.pitch, g_p2.yaw, 0, 0, 0, 0, 0};
    g_p2.seq = mem<int>(ps, 0xb0);
    g_p2.angles = true;
  }
  const DWORD t = GetTickCount();
  const uint32_t pmf = mem<uint32_t>(ps, 0xc);
  const float delta[2] = {mem<float>(ps, 0x60), mem<float>(ps, 0x64)};
  const float ang[2] = {norm180(g_p2.pitch + delta[0]), norm180(g_p2.yaw + delta[1])};
  float eye[3], dp = 0, dy = 0, mx, my;
  reinterpret_cast<void (*)(uintptr_t, float*)>(va(0x14015ef40))(ps, eye);
  const bool remote = pmf & 0x80000;
  if (!(pmf & 0x800) && !remote) {
    pad_look(1, ps, eye, ang, g_p2Zoom > 0 ? g_p2Zoom : p2_zoom(ps), dt, dp, dy);
    if (g_p2Most[0] > 0) dp = fmaxf(-g_p2Most[0] * dt, fminf(g_p2Most[0] * dt, dp));
    if (g_p2Most[1] > 0) dy = fmaxf(-g_p2Most[1] * dt, fminf(g_p2Most[1] * dt, dy));
  }
  g_p2.pitch += dp;
  g_p2.yaw += dy;
  if (const float view = norm180(g_p2.pitch + delta[0]); mem<int>(ps, 4) == 0 && fabsf(view) > 85.f) g_p2.pitch = (view > 0 ? 85.f : -85.f) - delta[0];
  g_p2View[0] = norm180(g_p2.pitch + delta[0]);  // the picture turns at once
  g_p2View[1] = norm180(g_p2.yaw + delta[1]);
  g_p2Angles = !remote;
  // B: a tap crouches or stands up, holding it lies down
  if (pad.pressed & X_B) g_p2.stanceHeld = true, g_p2.stancePrev = g_p2.stance, g_p2.stanceT0 = t, g_p2.stance = 1;
  if (g_p2.stanceHeld && t - g_p2.stanceT0 >= 300) g_p2.stance = g_p2.stancePrev == 2 ? 0 : 2, g_p2.stanceHeld = false;
  if (pad.released & X_B) {
    if (g_p2.stanceHeld && g_p2.stancePrev == 1) g_p2.stance = 0;
    g_p2.stanceHeld = false;
  }
  if (pad.pressed & X_A) g_p2.jump = g_p2.stance == 0, g_p2.stance = 0;
  if (!(pad.b & X_A)) g_p2.jump = false;
  if (pad.pressed & X_Y) g_p2.next = true;
  for (int i = 0; i < 4; i++)
    if (pad.pressed & (1 << i)) g_p2.slot = i;  // up, down, left, right
  uint32_t b = 0;
  const bool fire = trigger_down(1, mem<int>(ps, 0x2b4), pad.now.rt), aim = pad.now.lt > (g_p2.aim ? 20 : 30);
  if (fire) b |= B_FIRE;
  if (aim) b |= B_ADS | B_THROW;
  if (g_p2.jump) b |= B_JUMP;
  if (pad.b & X_X) b |= B_USERELOAD;
  if (pad.b & X_LB) b |= B_SMOKE;
  if (pad.b & X_RB) b |= B_FRAG;
  if (pad.b & X_L3) b |= B_SPRINT | B_BREATH;
  if (pad.b & X_R3) b |= B_MELEE;
  if (g_p2.stance == 1) b |= B_CROUCH;
  if (g_p2.stance == 2) b |= B_PRONE;
  static const struct { WORD button; int command; } kTell[] = {{X_R3, 3}, {X_RB, 5}, {X_LB, 7}, {X_L3, 9}, {X_X, 11}, {X_UP, 15}, {X_DOWN, 17},
                                                               {X_LEFT, 19}, {X_RIGHT, 21}, {X_B, 23}, {X_A, 25}, {X_Y, 64}};
  auto tell = [](int k) { if (g_p2.nKeys < 32) g_p2.keys[g_p2.nKeys++] = k; };
  for (const auto& k : kTell)
    if (pad.pressed & k.button) tell(k.command);
  if (fire && !g_p2.fire) tell(1);
  if (aim && !g_p2.aim) tell(13);
  g_p2.fire = fire;
  g_p2.aim = aim;
  stick2(pad.now.lx, pad.now.ly, 0.2f, mx, my);
  P2Input i{b, g_p2.pitch, g_p2.yaw, int8_t(my * 127.f), int8_t(mx * 127.f), 0, 0, 0};
  if (remote) {
    float rx, ry;
    stick2(pad.now.rx, pad.now.ry, 0.2f, rx, ry);
    i.buttons |= B_REMOTE;
    if (p2_sees_remote()) {
      i.remotePitch = axis8((pad.invert ? 1.f : -1.f) * ry);
      i.remoteYaw = axis8(-rx);
    }
  }
  p2_weapon(ps, i.buttons);
  i.weapon = g_p2.sel;
  p2_queue(ps, i);
  LeaveCriticalSection(&g_p2.lock);
}

bool p2_has(uintptr_t ps, int w) {
  for (int k = 0; k < 15; k++)
    if (w && mem<int>(ps, 0x220 + k * 4) == w) return true;
  return false;
}
int p2_ammo(uintptr_t ps, int w) { return reinterpret_cast<int (*)(uintptr_t, int)>(va(0x140084a90))(ps, w); }
int weapon_type(int w) { return w && weapon_def(w) ? mem<int>(weapon_def(w), 0x60) : -1; }
int weapon_alt_of(int w) { return w && weapon_variant(w) ? mem<int>(weapon_variant(w), 0x58) : 0; }
int p2_gun_over(uintptr_t ps, int launcher) {  // the gun this launcher belongs to
  for (int k = 0; k < 15; k++)
    if (const int w = mem<int>(ps, 0x220 + k * 4); weapon_type(w) == 0 && weapon_alt_of(w) == launcher) return w;
  return 0;
}
void p2_take(int w) { g_p2.sel = w, g_p2.switched = GetTickCount(); }
void p2_cycle(uintptr_t ps, bool withAmmo) {  // 0x1400c6a10 for player 1
  const int cur = g_p2.sel, type = weapon_type(cur), want = type == 4 ? 4 : 0;
  if (type == 3) {  // from the launcher back to its gun
    if (const int gun = p2_gun_over(ps, cur)) return p2_take(gun);
  } else if (type > 0 && type != 4 && p2_has(ps, g_p2.back)) {
    return p2_take(g_p2.back);
  }
  int at0 = 0;
  for (int k = 0; k < 15; k++)
    if (mem<int>(ps, 0x220 + k * 4) == cur) at0 = k;
  for (int n = 1; n < 15; n++) {
    const int w = mem<int>(ps, 0x220 + ((at0 + n) % 15) * 4);
    if (w && w != cur && weapon_type(w) == want && (!withAmmo || p2_ammo(ps, w))) return p2_take(w);
  }
}
bool p2_switch_waits();
void p2_weapon(uintptr_t ps, uint32_t& buttons) {  // once per picture
  const DWORD t = GetTickCount();
  const int cur = mem<int>(ps, 0x2b4), state = mem<int>(ps, 0x1f8);
  if (weapon_type(cur) == 0) g_p2.back = cur;
  const DWORD since = t - g_p2.switched;
  // Empty hands (reviving, a laptop) are not a choice: the gun from before comes back, not the next one in the list.
  const bool lost = !p2_has(ps, g_p2.sel) && since > 1000 && !p2_switch_waits();
  if (cur ? (cur == g_p2.sel && since > 300) || since > 6000 || lost : lost) g_p2.sel = cur ? cur : p2_has(ps, g_p2.back) ? g_p2.back : 0;
  const uint32_t pmf = mem<uint32_t>(ps, 0xc), wf = mem<uint32_t>(ps, 0x2bc), ef = mem<uint32_t>(ps, 0xac);
  const bool dead = mem<int>(ps, 4) >= 6;
  if (!g_p2.sel && !dead && since > 1000 && !p2_switch_waits()) p2_cycle(ps, false);
  if (g_p2.slot >= 0) {  // 0x1400c0a30, conditions of 0x1400c0950
    const int slot = g_p2.slot, type = mem<int>(ps, 0x430 + slot * 4), w = mem<int>(ps, 0x440 + slot * 4);
    g_p2.slot = -1;
    const bool blocked = dead || uint32_t(state - 3) < 3 || (pmf & 0xc00) || (wf & 0x880) || (ef & 0x100000) ||
                         ((type == 1 || type == 2) && ((pmf & 8) || (ef & 0xc00) || weapon_type(cur) == 4));
    if (blocked) {
    } else if (type == 1 && p2_has(ps, w)) {
      if (w != cur) p2_take(w);
      else if (p2_has(ps, g_p2.back) && g_p2.back != w) p2_take(g_p2.back);  // pressed again: back to the gun
    } else if (type == 2) {
      if (weapon_type(cur) == 3) {
        if (const int gun = p2_gun_over(ps, cur)) p2_take(gun);
      } else if (weapon_alt_of(cur)) {
        p2_take(weapon_alt_of(cur));
      } else {
        for (int k = 0; k < 15; k++)
          if (const int g = mem<int>(ps, 0x220 + k * 4); weapon_type(g) == 0 && weapon_alt_of(g)) {
            p2_take(weapon_alt_of(g));
            break;
          }
      }
    } else if (type == 3) {
      buttons |= B_NIGHT;
    }
    logf("p2 d-pad %d: type %d weapon %d%s", slot, type, w, blocked ? " (blocked)" : "");
  }
  if (g_p2.next) {  // conditions of 0x1400c2d90
    g_p2.next = false;
    if (!dead && !(pmf & 0xc08) && !(wf & 0x880) && !(mem<uint32_t>(ps, 0x10) & 2) && !(ef & 0x100c00)) p2_cycle(ps, false);
  }
}
void p2_events(uintptr_t ps) {  // events of player 2's own movement: +0xb0 counter, +0xb4 four numbers; names at 0x1403bcd70
  const int seq = mem<int>(ps, 0xb0);
  if (seq < g_p2.seq) g_p2.seq = seq;
  if (seq > g_p2.seq + 4) g_p2.seq = seq - 4;
  for (; g_p2.seq < seq; g_p2.seq++) {
    const int e = mem<int>(ps, 0xb4 + (g_p2.seq & 3) * 4);
    if (e >= 6 && e <= 8) {  // EV_STANCE_FORCE_STAND, _CROUCH, _PRONE
      g_p2.stance = e - 6;
      const uint32_t bits = e == 7 ? B_CROUCH : e == 8 ? B_PRONE : 0;
      g_p2.last.buttons = (g_p2.last.buttons & ~(B_CROUCH | B_PRONE)) | bits;
    }
    if (e == 12) p2_cycle(ps, true);  // EV_NOAMMO
  }
}
void hook_pull_input() {  // 0x140173f0e and 0x1401745b6: the server part takes the local players' commands
  reinterpret_cast<void (*)()>(va(0x14015ce10))();
  const uintptr_t ps = p2_ps();
  if (!ps) return;
  EnterCriticalSection(&g_p2.lock);
  constexpr uintptr_t kLast = 0x1419af0c8;  // each player's last command, 0x1678 apart
  const int last = at<int>(kLast + 0x1678), now = at<int>(kLast);
  if (now > last) {
    if (mem<uint32_t>(ps, 0xc) & 0x400) g_p2.stance = 0;  // just spawned
    for (int i = 0; i < g_p2.nKeys; i++) {  // "n 25": a script waiting for a key hears it
      char s[16];
      snprintf(s, sizeof s, "n %i", g_p2.keys[i]);
      reinterpret_cast<void (*)(int, const char*)>(va(0x140166710))(1, s);
    }
    g_p2.nKeys = 0;
    if (!g_p2.angles) g_p2.last = P2Input{0, mem<int>(ps, 0xacb0) * (360.f / 65536.f), mem<int>(ps, 0xacb4) * (360.f / 65536.f), 0, 0, 0, 0, 0};
    int done = last;
    auto run = [&](P2Input k, int time) {
      UserCmd c = p2_command(ps, k, time);
      reinterpret_cast<void (*)(int, UserCmd*)>(va(0x14022d000))(1, &c);
      p2_events(ps);
      done = time;
    };
    int i = 0, first = -1;
    for (; i < g_p2.n && g_p2.q[i].time <= now; i++) {
      P2Input k = g_p2.q[i];
#ifdef MW2SS_TEST
      if (now - k.time > 1000 && (k.buttons & B_FIRE)) logf("player 2: command %d with the trigger held left out, now %d", k.time, now);
#endif
      if (k.time <= done || now - k.time > 1000) continue;  // old ones: from before a load. Less loses shots when the game hangs for a moment
      if (first < 0) first = i;
      else k.buttons = (k.buttons & ~(B_CROUCH | B_PRONE)) | (g_p2.last.buttons & (B_CROUCH | B_PRONE));  // the game may just have changed the stance
      run(k, k.time);
    }
    memmove(g_p2.q, g_p2.q + i, size_t(g_p2.n - i) * sizeof g_p2.q[0]);  // later than player 1's: next time
    g_p2.n -= i;
    if (done < now && first < 0) run(g_p2.last, now);  // no picture since: buttons are still down
  }
  LeaveCriticalSection(&g_p2.lock);
}

#ifdef MW2SS_TEST
// ---- finding out what shots do ("!shots 1", "!aim PLAYER MS") ----
uintptr_t server_ps(int player);
int g_shots = 0;  // lines left
struct NearAi { int ent = -1; float off = 1e9f, at[3] = {}; };
NearAi near_ai(const float* from, const float* dir) {  // the soldier nearest to a line (dir) or to a place (no dir)
  NearAi best;
  for (int i = 2; i < 0x7fe; i++) {
    const uintptr_t e = va(kGentities) + uintptr_t(i) * 0x2a0;
    if (!mem<uint8_t>(e, 0xb0) || !mem<uintptr_t>(e, 0x110) || mem<int>(e, 0x164) <= 0) continue;
    const float* o = &mem<float>(e, 0xe8);
    float d[3] = {o[0] - from[0], o[1] - from[1], o[2] + 40 - from[2]}, off;
    const float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (dir) {
      const float along = d[0] * dir[0] + d[1] * dir[1] + d[2] * dir[2];
      if (along < 0) continue;
      off = sqrtf(fmaxf(0, len * len - along * along));
    } else {
      off = len;
    }
    if (off < best.off) best.ent = i, best.off = off, best.at[0] = o[0], best.at[1] = o[1], best.at[2] = o[2] + 40;
  }
  return best;
}
// The soldier nearest to an eye whom a bullet would reach. "said": tell about all of them.
NearAi ai_in_sight(int player, const float* eye, bool said) {
  NearAi best;
  int all = 0, clear = 0, hits = 0;
  for (int i = 2; i < 0x7fe; i++) {
    const uintptr_t e = va(kGentities) + uintptr_t(i) * 0x2a0;
    if (!mem<uint8_t>(e, 0xb0) || !mem<uintptr_t>(e, 0x110) || mem<int>(e, 0x164) <= 0) continue;
    const float* o = &mem<float>(e, 0xe8);
    float end[3] = {o[0], o[1], o[2] + 40}, past[3];
    const float len = sqrtf((end[0] - eye[0]) * (end[0] - eye[0]) + (end[1] - eye[1]) * (end[1] - eye[1]) + (end[2] - eye[2]) * (end[2] - eye[2]));
    for (int k = 0; k < 3; k++) past[k] = eye[k] + (end[k] - eye[k]) * (len + 300) / len;
    alignas(16) uint8_t tr[0x80] = {};
    reinterpret_cast<void (*)(void*, const float*, const float*, int, int, uintptr_t)>(va(0x1401719b0))(tr, eye, past, player - 1, 0x280e831, va(0x1403c0880));
    const int hit = reinterpret_cast<uint16_t (*)(void*)>(va(0x1401f81b0))(tr);
    const float stop = *reinterpret_cast<float*>(tr) * (len + 300);
    all++, hits += hit == i, clear += stop > len - 60;
    if (said && stop > len - 60) logf("  soldier %d at %.0f: bullet stops after %.0f at entity %d, health %d, team %d, flags %x", i, len, stop, hit, mem<int>(e, 0x164), mem<uintptr_t>(e, 0x118) ? mem<int>(mem<uintptr_t>(e, 0x118), 8) : -1, mem<uint32_t>(e, 0x150));
    if (stop > len - 60 && len < best.off) best.ent = i, best.off = len, memcpy(best.at, end, sizeof end);
  }
  if (said) logf("player %d: %d soldiers, way clear to %d, bullet hits %d", player, all, clear, hits);
  return best;
}
// Where the soldiers and both cameras were in the last pictures. A shot is run 150 to 200 ms after the server's clock has passed its
// command; the game puts the soldiers back to the time of the command (0x1401a1760), so only the picture of that time counts.
struct Drawn { int time; float dir[2][3], pos[2][3]; bool valid[0x800]; float at[0x800][3]; };
Drawn g_drawn[64];
int g_drawnLast = 0;
bool two_players();
void tell_jumps() {  // pictures in which a player's camera does not move as fast as they walk
  static float was[2][3] = {};
  static int timeWas = 0, lines = 0, n[2] = {}, bad[2] = {};
  static DWORD next = 0;
  const int time = at<int>(0x140422434), dt = time - timeWas;
  if (g_shots <= 0 || !two_players() || time == timeWas) return;
  timeWas = time;
  for (int p = 0; p < 2; p++) {
    const uintptr_t ps = server_ps(p);
    const float *at_ = g_viewPos[p], *v = &mem<float>(ps, 0x28);
    const float dx = at_[0] - was[p][0], dy = at_[1] - was[p][1], ex = v[0] * dt / 1000, ey = v[1] * dt / 1000;
    const float off = sqrtf((dx - ex) * (dx - ex) + (dy - ey) * (dy - ey));
    memcpy(was[p], at_, 12);
    if (dt <= 0 || dt > 200 || mem<uint32_t>(ps, 0xc) & 0x80000) continue;
    n[p]++;
    if (off < 4 + dt * 0.08f) continue;
    bad[p]++;
    if (lines++ < 400) logf("JUMP player %d: moved %.1f %.1f in %d ms instead of %.1f %.1f; picture time %d, level %d, own time %d, error left %.1f", p + 1, dx, dy, dt, ex, ey, time,
                            at<int>(0x140d96ec8), at<int>(kP1Ps), at<float>(0x14042d2e0));
  }
  if (int(GetTickCount() - next) > 0) next = GetTickCount() + 5000, logf("JUMPS in 5 s: player 1 %d of %d pictures, player 2 %d of %d", bad[0], n[0], bad[1], n[1]), n[0] = n[1] = bad[0] = bad[1] = 0;
}
void tell_remote() {  // the flight of a missile or drone a player steers, four times a second
  static DWORD next = 0;
  if (int(GetTickCount() - next) < 0 || !two_players()) return;
  for (int p = 0; p < 2; p++) {
    const uintptr_t ps = server_ps(p);
    if (!(mem<uint32_t>(ps, 0xc) & 0x80000)) continue;
    next = GetTickCount() + 250;
    static float was[2][3] = {};
    const float *at = g_viewPos[p], *d = g_viewDir[p], m[3] = {at[0] - was[p][0], at[1] - was[p][1], at[2] - was[p][2]};
    const float flat = sqrtf(m[0] * m[0] + m[1] * m[1]);
    const int8_t* s = &mem<int8_t>(ps, 0xaca8 + 0x3c);
    logf("REMOTE player %d: at %.0f %.0f %.0f, looks pitch %.1f yaw %.1f, flies pitch %.1f yaw %.1f (%.0f units), stick %d %d, pad %d %d", p + 1, at[0], at[1], at[2],
         -asinf(d[2]) * 57.29578f, atan2f(d[1], d[0]) * 57.29578f, atan2f(-m[2], flat) * 57.29578f, atan2f(m[1], m[0]) * 57.29578f, sqrtf(flat * flat + m[2] * m[2]), s[0], s[1],
         g_pads[p].now.rx, g_pads[p].now.ry);
    memcpy(was[p], at, 12);
  }
}
void note_drawn() {  // before the next picture: everything still is as in the last one
  const int time = at<int>(0x140422434);
  if (g_shots <= 0 || at<int>(0x140533cb8) != 6 || g_drawn[g_drawnLast & 63].time == time) return;
  Drawn& d = g_drawn[++g_drawnLast & 63];
  d.time = time;
  memcpy(d.dir, g_viewDir, sizeof d.dir);
  memcpy(d.pos, g_viewPos, sizeof d.pos);
  for (int i = 0; i < 0x7fe; i++) {
    const uintptr_t cent = 0x140441070 + uintptr_t(i) * 0x1a8;
    d.valid[i] = at<uint8_t>(cent + 0x18c) & 1;
    for (int k = 0; k < 3; k++) d.at[i][k] = at<float>(cent + 0x18 + k * 4);
  }
}
float off_line(const float* from, const float* dir, const float* place) {  // from the middle of a soldier standing there
  const float d[3] = {place[0] - from[0], place[1] - from[1], place[2] + 40 - from[2]};
  const float along = d[0] * dir[0] + d[1] * dir[1] + d[2] * dir[2];
  return sqrtf(fmaxf(0, d[0] * d[0] + d[1] * d[1] + d[2] * d[2] - along * along));
}
void tell_shot(int n, const float* from, const float* dir, const NearAi& a, int hit) {
  const uintptr_t ps = server_ps(n);
  const int time = mem<int>(ps, 0), weapon = mem<int>(ps, 0x2b4);
  const Drawn* d = nullptr;
  for (const Drawn& x : g_drawn)
    if (x.time == time) d = &x;
  const char* name = weapon ? reinterpret_cast<const char* (*)(int)>(va(0x1400859e0))(weapon) : "";
  if (!d || a.ent < 0 || !d->valid[a.ent]) return logf("SHOT player %d %s: no picture of command %d or no soldier", n + 1, name, time);
  const float* p = d->at[a.ent];
  const float dx = a.at[0] - p[0], dy = a.at[1] - p[1], x = p[0] - from[0], y = p[1] - from[1];
  const float *c = d->dir[n], up = asinf(dir[2]) - asinf(c[2]), side = atan2f(dir[1], dir[0]) - atan2f(c[1], c[0]);
  logf("ANGLE player %d %s aimed %.2f: bullet %.3f up, %.3f left of the crosshair", n + 1, name, mem<float>(ps, 0x2c0), up * 57.29578f, norm180(side * 57.29578f));
  logf("SHOT player %d %s: soldier %d at %.0f, crosshair %.1f off him, bullet %.1f off him, hit entity %d; aimed %.2f, spread %.0f of 255; server has him %.1f from the picture; command %d, level %d", n + 1, name,
       a.ent, sqrtf(x * x + y * y), off_line(d->pos[n], d->dir[n], p), off_line(from, dir, p), hit, mem<float>(ps, 0x2c0), mem<float>(ps, 0x2c4), sqrtf(dx * dx + dy * dy), time, at<int>(0x140d96ec8));
}
uint64_t hook_bullet_trace(uintptr_t bp, uintptr_t def, uintptr_t who, uintptr_t br, float depth) {
  const uint64_t r = reinterpret_cast<uint64_t (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, float)>(va(0x14015ac60))(bp, def, who, br, depth);
  const int n = int((who - va(kGentities)) / 0x2a0);
  if (g_shots > 0 && n < 2) {
    g_shots--;
    const float *s = &mem<float>(bp, 0x1c), *e = &mem<float>(bp, 0x28);
    float dir[3] = {e[0] - s[0], e[1] - s[1], e[2] - s[2]};
    const float len = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    for (float& v : dir) v /= len > 0 ? len : 1;
    const NearAi a = near_ai(s, dir);
    const uintptr_t hit = mem<uintptr_t>(br, 0x30);
    logf("shot of player %d: from %.0f %.0f %.0f dir %.3f %.3f %.3f, stops after %.0f, hit entity %d (health %d, takes damage %d); nearest soldier %d is %.1f off, at %.0f %.0f %.0f", n + 1, s[0], s[1],
         s[2], dir[0], dir[1], dir[2], mem<float>(br, 0) * len, hit ? int((hit - va(kGentities)) / 0x2a0) : -1, hit ? mem<int>(hit, 0x164) : 0, hit ? mem<uint8_t>(hit, 0x139) : 0, a.ent, a.off, a.at[0], a.at[1], a.at[2]);
    if (const float* o = &mem<float>(bp, 0x10); fabsf(o[0] - s[0]) + fabsf(o[1] - s[1]) + fabsf(o[2] - s[2]) < 1)  // not the way on behind a wall
      tell_shot(n, s, dir, a, hit ? int((hit - va(kGentities)) / 0x2a0) : -1);
  }
  if (g_shots > 0 && n < 2) {  // the same soldier in the picture
    const float* eye = &mem<float>(bp, 0x1c);
    const float* end = &mem<float>(bp, 0x28);
    float dir[3] = {end[0] - eye[0], end[1] - eye[1], end[2] - eye[2]};
    const float len = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    for (float& v : dir) v /= len > 0 ? len : 1;
    const NearAi a = near_ai(eye, dir);
    if (a.ent > 0) {
      const uintptr_t cent = 0x140441070 + uintptr_t(a.ent) * 0x1a8, ps = server_ps(n);
      logf("  in the picture soldier %d is at %.0f %.0f %.0f (valid %d); shot angles %.2f %.2f, server view %.2f %.2f, picture 1 %.2f %.2f, picture 2 %.2f %.2f, level time %d, command %d, client %d", a.ent, at<float>(cent + 0x18), at<float>(cent + 0x1c),
           at<float>(cent + 0x20), at<uint8_t>(cent + 0x18c) & 1, -asinf(dir[2]) * 57.29578f, atan2f(dir[1], dir[0]) * 57.29578f, mem<float>(ps, 0x108), mem<float>(ps, 0x10c), at<float>(0x140422548), at<float>(0x14042254c), g_p2View[0], g_p2View[1],
           at<int>(0x140d96ec8), mem<int>(ps, 0), at<int>(0x140422434));
      const float* v = g_viewDir[n];
      const float vp = -asinf(v[2]) * 57.29578f, vy = atan2f(v[1], v[0]) * 57.29578f, sp = -asinf(dir[2]) * 57.29578f, sy = atan2f(dir[1], dir[0]) * 57.29578f;
      logf("AIM player %d: picture looks at %.2f %.2f, shot goes %.2f %.2f: off by %.2f %.2f; eye differs by %.1f %.1f %.1f; aimed %.2f, weapon %d state %d; in the command: gun %.2f %.2f offset %.1f %.1f %.1f", n + 1, vp, vy, sp, sy, norm180(sp - vp), norm180(sy - vy), eye[0] - g_viewPos[n][0],
           eye[1] - g_viewPos[n][1], eye[2] - g_viewPos[n][2], mem<float>(ps, 0x2c0), mem<int>(ps, 0x2b4), mem<int>(ps, 0x1f8), mem<float>(ps, 0xad68), mem<float>(ps, 0xad6c), mem<float>(ps, 0xad70), mem<float>(ps, 0xad74), mem<float>(ps, 0xad78));
    }
  }
  return r;
}
void hook_damage(uintptr_t target, uintptr_t inflictor, uintptr_t attacker, uintptr_t dir, uintptr_t point, int damage, int flags, int mod, uint32_t weapon, uint32_t loc, uint32_t a, uint32_t b) {
  const int was = mem<int>(target, 0x164);
  reinterpret_cast<void (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, int, int, int, uint32_t, uint32_t, uint32_t, uint32_t)>(va(0x140167d30))(target, inflictor, attacker, dir, point, damage, flags, mod, weapon, loc, a, b);
  if (g_shots > 0) logf("  damage %d to entity %d: health %d -> %d", damage, int((target - va(kGentities)) / 0x2a0), was, mem<int>(target, 0x164));
}
int g_aimPlayer = 0;
DWORD g_aimUntil = 0;
void test_aim() {  // looks at the nearest soldier
  if (!g_aimPlayer || int(GetTickCount() - g_aimUntil) > 0 || at<int>(0x140533cb8) != 6) return;
  const uintptr_t ps = g_aimPlayer == 2 ? p2_ps() : at<uintptr_t>(0x140d96e70);
  if (!ps) return;
  float eye[3] = {mem<float>(ps, 0x1c), mem<float>(ps, 0x20), mem<float>(ps, 0x24) + mem<float>(ps, 0x118)};
  static DWORD told = 0;
  const bool say = GetTickCount() - told > 1000;
  if (say) told = GetTickCount();
  const NearAi a = ai_in_sight(g_aimPlayer, eye, say);
  if (a.ent < 0) return;
  const float x = a.at[0] - eye[0], y = a.at[1] - eye[1], z = a.at[2] - eye[2];
  const float pitch = -atan2f(z, sqrtf(x * x + y * y)) * 57.29578f, yaw = atan2f(y, x) * 57.29578f;
  if (g_aimPlayer == 2) g_p2.pitch = norm180(pitch - mem<float>(ps, 0x60)), g_p2.yaw = norm180(yaw - mem<float>(ps, 0x64));
  else at<float>(0x140533d14) = norm180(pitch - at<float>(0x140535d98)), at<float>(0x140533d18) = norm180(yaw - at<float>(0x140535d9c));
}

#endif
#ifdef MW2SS_TEST
bool g_rumbleLog = false;  // "!rumble 1"
#endif
// ---- Rumble ----
// The PC game has none. It follows from what happens to a player: shots, wounds, going down, explosions and whatever else shakes the
// view. The motors are set by a thread of their own, as a controller may take some milliseconds to answer. A PlayStation controller
// read directly rumbles by cable only: over Bluetooth it would need another kind of report.
using XInputSetState_t = DWORD(WINAPI*)(DWORD, WORD*);
bool g_rumble[2] = {true, true};
struct RumbleOut { volatile int slot; volatile int low, high; } g_rumbleOut[2] = {{-1, 0, 0}, {-1, 0, 0}};  // 0 to 255: the heavy and the light motor
volatile DWORD g_rumbleAt = 0;  // last picture that said something
void ps_rumble(int index, int low, int high) {
  static HANDLE h[2] = {INVALID_HANDLE_VALUE, INVALID_HANDLE_VALUE};
  static wchar_t path[2][260] = {};
  static int length[2] = {};
  AcquireSRWLockShared(&g_hidFind);
  const bool other = wcscmp(path[index], g_hid[index].path) != 0;
  if (other) wcscpy(path[index], g_hid[index].path);
  ReleaseSRWLockShared(&g_hidFind);
  if (other || !g_hid[index].open) {
    if (h[index] != INVALID_HANDLE_VALUE) CloseHandle(h[index]), h[index] = INVALID_HANDLE_VALUE;
    if (!other) return;
  }
  if (h[index] == INVALID_HANDLE_VALUE) {
    h[index] = CreateFileW(path[index], GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h[index] == INVALID_HANDLE_VALUE) return;
    PHIDP_PREPARSED_DATA pp = nullptr;
    HIDP_CAPS caps{};
    if (HidD_GetPreparsedData(h[index], &pp)) HidP_GetCaps(pp, &caps), HidD_FreePreparsedData(pp);
    length[index] = caps.OutputReportByteLength;
  }
  uint8_t r[64] = {};
  if (length[index] == 48) r[0] = 0x02, r[1] = 0x03, r[3] = uint8_t(high), r[4] = uint8_t(low);       // DualSense
  else if (length[index] == 32) r[0] = 0x05, r[1] = 0x01, r[4] = uint8_t(high), r[5] = uint8_t(low);  // DualShock 4
  else return;
  DWORD n = 0;
  const BOOL sent = WriteFile(h[index], r, DWORD(length[index]), &n, nullptr);
  static bool told[2] = {};
  if (!told[index]) told[index] = true, logf("rumble of PlayStation pad %d: %s", index + 1, sent ? "ok" : "FAILED");
  if (!sent) CloseHandle(h[index]), h[index] = INVALID_HANDLE_VALUE, path[index][0] = 0;
}
DWORD WINAPI rumble_thread(void*) {
  XInputSetState_t set = nullptr;
  struct { int slot = -1, low = 0, high = 0; DWORD at = 0; } was[2];
  auto send = [&](int slot, int low, int high) {
    WORD speeds[2] = {WORD(low * 257), WORD(high * 257)};
    if (slot >= 4) ps_rumble(slot - 4, low, high);
    else if (slot >= 0 && set) set(DWORD(slot), speeds);
  };
  for (;; Sleep(8)) {
    const DWORD now = GetTickCount();
    for (const char* dll : {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"})  // whichever the reading part has loaded by now
      if (const HMODULE m = !set && g_rumbleAt ? GetModuleHandleA(dll) : nullptr) set = reinterpret_cast<XInputSetState_t>(GetProcAddress(m, "XInputSetState"));
    const bool alive = int(now - g_rumbleAt) < 250;  // loading or hanging: quiet
    for (int p = 0; p < 2; p++) {
      const int slot = g_rumbleOut[p].slot, low = alive ? g_rumbleOut[p].low : 0, high = alive ? g_rumbleOut[p].high : 0;
      if (slot != was[p].slot && (was[p].low || was[p].high)) send(was[p].slot, 0, 0);
      const bool moved = slot != was[p].slot ? low || high : abs(low - was[p].low) > 6 || abs(high - was[p].high) > 6 || (!low != !was[p].low) || (!high != !was[p].high);
      if (moved || ((low || high) && now - was[p].at > 1000)) send(slot, low, high), was[p].at = now, was[p].low = low, was[p].high = high;
      was[p].slot = slot;
    }
  }
}
// ---- What each player did, for the end screen ----
struct Stats { int kills, heads, hits, shots, revives, downs, hitTime; };
Stats g_stats[2] = {};
void stats_hit(int player, bool enemy, int before, int after, int place, int kind, int time) {  // from the server part, after the damage
  Stats& s = g_stats[player];
  if (!enemy || before <= 0) return;
  if (kind >= 1 && kind <= 3 && s.hitTime != time) s.hits++, s.hitTime = time;  // bullets; the pellets of a shotgun are one shot
  if (after > 0) return;
  s.kills++;
  if (place == 1 || place == 2) s.heads++;  // helmet, head
}
void stats_frame(int time, const bool down[2], const bool busy[2], const float place[2][3], bool playing) {  // busy: no gun in hand, as while reviving
  static bool was[2] = {};
  static int busyAt[2] = {-10000, -10000};
  static int last = 0;
  if (time + 1000 < last) g_stats[0] = g_stats[1] = Stats{}, was[0] = was[1] = false, busyAt[0] = busyAt[1] = -10000;  // a new mission or a restart
  last = time;
  if (!playing) return;
  float gap = 0;
  for (int i = 0; i < 3; i++) gap += (place[0][i] - place[1][i]) * (place[0][i] - place[1][i]);
  for (int p = 0; p < 2; p++)
    if (busy[p]) busyAt[p] = time;
  for (int p = 0; p < 2; p++) {
    if (down[p] && !was[p]) g_stats[p].downs++;
    if (!down[p] && was[p] && !down[1 - p] && gap < 150.f * 150.f && time - busyAt[1 - p] < 1500) g_stats[1 - p].revives++;  // not by a self-revive of Survival
    was[p] = down[p];
  }
}
// Two rows, columns under each other; the better number is green. top: of the first row, in 720 lines.
template <class Rect, class Text, class Width> void stats_draw(float w, float k, float top, Rect rect, Text text, Width width) {
  const float white[4] = {1, 1, 1, 0.95f}, green[4] = {0.62f, 0.95f, 0.5f, 1}, grey[4] = {0.72f, 0.74f, 0.7f, 1}, back[4] = {0, 0, 0, 0.6f};
  static const char* const names[5] = {"KILLS", "HEADSHOTS", "ACCURACY", "REVIVES", "TIMES DOWN"};
  const float size = 0.36f * k, step = 148 * k, left = (w - (120 * k + 5 * step)) / 2;
  rect(left - 14 * k, top * k - 21 * k, 120 * k + 5 * step + 28 * k, 82 * k, back);
  int v[2][5];
  for (int p = 0; p < 2; p++) {
    const Stats& s = g_stats[p];
    const int part = s.shots > 0 ? s.hits * 100 / s.shots : 0;
    const int all[5] = {s.kills, s.heads, part > 100 ? 100 : part, s.revives, s.downs};
    memcpy(v[p], all, sizeof all);
  }
  for (int c = 0; c < 5; c++) {
    const float mid = left + 120 * k + step * (float(c) + 0.5f);
    text(names[c], mid - width(names[c], size * 0.85f) / 2, top * k, size * 0.85f, grey);
    for (int p = 0; p < 2; p++) {
      char s[16];
      snprintf(s, sizeof s, c == 2 ? "%d%%" : "%d", v[p][c]);
      const bool better = c == 4 ? v[p][c] < v[1 - p][c] : v[p][c] > v[1 - p][c];
      text(s, mid - width(s, size) / 2, (top + 25 + 25 * float(p)) * k, size, better ? green : white);
    }
  }
  for (int p = 0; p < 2; p++) text(p ? "PLAYER 2" : "PLAYER 1", left, (top + 25 + 25 * float(p)) * k, size, white);
}
struct Rumbler {
  int shots = 0, health = 0;
  bool known = false, down = false;
  DWORD shotUntil = 0, hurtUntil = 0;
  float shotLow = 0, shotHigh = 0, hurt = 0;
};
Rumbler g_rumbler[2];
struct RumbleShake { int start; float strength, length, radius, place[3]; };
// shots: a number that grows with every shot; kind: class of the gun (0 rifle, 1 sniper, 2 machine gun, 3 submachine gun, 4 shotgun, 5 pistol, 7 rocket)
void rumble_player(int p, int slot, int shots, int kind, int health, bool down, const float* place, float shake) {
  Rumbler& r = g_rumbler[p];
  const DWORD now = GetTickCount();
  if (r.known && shots != r.shots) {
    static const float strong[8] = {0.35f, 0.95f, 0.4f, 0.28f, 0.9f, 0.45f, 0.5f, 1.f};
    const float s = strong[kind >= 0 && kind < 8 ? kind : 0];
    r.shotLow = s * s, r.shotHigh = s, r.shotUntil = now + (s > 0.8f ? 170 : 70);
  }
  if (r.known && health < r.health) r.hurt = fminf(1.f, 0.35f + float(r.health - health) / 80.f), r.hurtUntil = now + 220;
  if (r.known && down && !r.down) r.hurt = 1.f, r.hurtUntil = now + 600;
  r.shots = shots, r.health = health, r.down = down, r.known = true;
  float low = fminf(1.f, shake), high = low * 0.5f;
  if (int(r.shotUntil - now) > 0) low = fmaxf(low, r.shotLow), high = fmaxf(high, r.shotHigh);
  if (int(r.hurtUntil - now) > 0) low = fmaxf(low, r.hurt), high = fmaxf(high, r.hurt * 0.6f);
  const bool on = g_rumble[p] && slot >= 0;
  g_rumbleOut[p].slot = slot;
  g_rumbleOut[p].low = on ? int(low * 255) : 0;
  g_rumbleOut[p].high = on ? int(high * 255) : 0;
#ifdef MW2SS_TEST
  static int told[2] = {};
  if (const int sum = int(low * 255) * 1000 + int(high * 255); g_rumbleLog && abs(sum - told[p]) > 8000) told[p] = sum, logf("RUMBLE player %d: %d %d%s", p + 1, int(low * 255), int(high * 255), on ? "" : " (off)");
#endif
}
float shake_at(const RumbleShake& s, int time, const float* place) {
  const int age = time - s.start;
  if (s.length <= 0 || age < 0 || float(age) >= s.length || s.strength <= 0) return 0;
  float part = 1.f - float(age) / s.length;
  if (s.radius > 0) {
    const float x = s.place[0] - place[0], y = s.place[1] - place[1], z = s.place[2] - place[2], far01 = sqrtf(x * x + y * y + z * z) / s.radius;
    if (far01 >= 1) return 0;
    part *= 1.f - far01;
  }
  return s.strength * part * 1.6f;
}
void rumble_quiet() {
  for (int p = 0; p < 2; p++) {
    g_rumbler[p].known = false;
    g_rumbleOut[p].low = 0;
    g_rumbleOut[p].high = 0;
  }
}
using DamageFn_t = uint64_t (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, int, int, int, uint32_t, int, uint32_t, uint32_t);
DamageFn_t g_origDamage = nullptr;
uint64_t hook_damage_done(uintptr_t target, uintptr_t inflictor, uintptr_t attacker, uintptr_t dir, uintptr_t point, int damage, int flags, int mod, uint32_t weapon, int place,
                          uint32_t a, uint32_t b) {  // 0x140167d30, server part
  auto team = [](uintptr_t e) { const uintptr_t s = mem<uintptr_t>(e, 0x118); return s ? mem<int>(s, 8) : 0; };
  const uintptr_t first = va(kGentities);
  const int player = !g_local || !target ? -1 : attacker == first ? 0 : attacker == first + 0x2a0 ? 1 : -1;
  const int before = player >= 0 ? mem<int>(target, 0x164) : 0;
  const bool enemy = player >= 0 && target > first + 0x2a0 && team(target) && team(target) != team(attacker);  // asked before: the dead lose their side
  const uint64_t r = g_origDamage(target, inflictor, attacker, dir, point, damage, flags, mod, weapon, place, a, b);
  if (player >= 0) stats_hit(player, enemy, before, mem<int>(target, 0x164), place, mod, at<int>(0x140d96ec8));
  return r;
}
void rumble_frame();
void settings_input();
void settings_draw();
void end_hint_draw();
void end_p2_draw();
float ui_width(const char* s, float scale);
void p2_menu_frame();
void p2_menu_draw();
void repair_strings();
bool fov_preview();
void input_frame() {  // in hook_frame, before the picture is made
  pads_poll();
  settings_input();
  if (fov_preview()) at<float>(0x141a3ab00 + 0x34) = at<float>(0x14051e330 + 0x34) = 0;  // the blur behind open menus (kUiMenus, kHudMenus)
#ifdef MW2SS_TEST
  note_drawn();
  tell_remote();
  tell_jumps();
  test_aim();
#endif
  repair_strings();
  rumble_frame();
  p2_menu_frame();
  p1_buttons();
  p2_frame();
}
bool install_input() {
  logf("xinput: %s", pads_init() ? "ok" : "not found");
  bool ok = true;
  auto h = [&](uintptr_t site, uintptr_t was, auto* f) { ok = patch_call(site, was, reinterpret_cast<void*>(f)) && ok; };
  h(0x1400d0583, 0x1400cfcf0, hook_p1_mouse);
#ifdef MW2SS_TEST
  for (const uintptr_t s : {0x140159630ull, 0x14015982eull, 0x140159999ull, 0x140159ae4ull}) h(s, 0x14015ac60, hook_bullet_trace);
  h(0x14015a729, 0x140167d30, hook_damage);
#endif
  h(0x1400d053c, 0x1400cff70, hook_p1_remote);
  h(0x14016415f, 0x1400d0f40, hook_key_down);
  h(0x1400bd2c5, 0x14006a570, hook_aim_targets);
  h(0x140173f0e, 0x14015ce10, hook_pull_input);
  h(0x1401745b6, 0x14015ce10, hook_pull_input);
  return ok;
}
// ==== end of the controllers ====

// ---- player 2's own client game ----
// The game keeps ONE client game: everything a player sees (snapshots, predicted player state, camera, gun, HUD timers) lies in
// fixed places. Player 2 has a second copy that is put there while the lower half is built, and taken out again.
struct Region { uintptr_t at; uint32_t size; };
constexpr Region kOwn[] = {
    {0x14040caa0, 0x2fb90},  // cg: all of it (the size is the one the game clears at 0x1400b6050)
    {0x140440730, 0x40},     // gun in hand: 2 hands x {object, animations, rocket, ..}
    {0x141381f50, 0x4},      // object numbers 0x800 and 0x801 of the two hands
    {0x14043c8b0, 0x2bc0},   // per weapon: gloves, knife, rocket, names (200 x 0x38)
    {0x1403cf180, 0xe80},    // aim assist
    {0x1403fea60, 0x404},    // text in the middle ("cp")
    {0x1403fee68, 0x14},     // black fade ("scr_fade")
    // message windows 0, 1, 3 (messages, objectives); window 2 has the subtitles, which are for both
    {0x14052d348, 0x1000},   // texts of 0, 1
    {0x14052eb48, 0x880},    // text of 3; windows 0, 1
    {0x14052f408, 0x280},    // window 3; lines of 0, 1
    {0x14052f7a8, 0x1e0},    // lines of 3; times of 0, 1
    {0x14052f9e8, 0x60},     // times of 3
    {0x141b761a8, 0x38},     // camera on a vehicle: smoothed angles, distance, free look
    {0x1403efcc8, 0x1c},     // blur after a hit: running time, from, to, now (last one: p2_begin empties it)
};
constexpr uint32_t own_size() {
  uint32_t n = 0;
  for (const Region& r : kOwn) n += r.size;
  return n;
}
constexpr uint32_t kOwnSize = own_size();
// Written while a view is built, but meant for player 1's controls: put back after player 2's half.
constexpr Region kKeep[] = {
    {0x140533cc0, 0x60},  // aiming held, stance, weapon wanted, gun offsets, sensitivity, button bits, view angles of the next command
    {0x140533cb0, 0x4},   // who catches the keys
};
constexpr int kPsSize = 0xaca4, kClientSize = 0xafe0;
constexpr uintptr_t kCg = 0x14040caa0, kPs = 0x140422440, kSlots = 0x140540bb0;
constexpr int kSlotSize = 0x2650;

alignas(16) uint8_t g_own[kOwnSize];  // player 2's copy while player 1's is in place, and the other way round
alignas(16) uint8_t g_ps2[kPsSize];   // player 2's state as of the last server frame
bool g_ps2New = false, g_cg2 = false, g_inP2 = false;
bool g_p2Angles = false;              // the controller part sets g_p2View (pitch, yaw, roll) every frame
float g_p2View[3] = {};

uintptr_t server_ps(int player) { return at<uintptr_t>(0x140d96e70) + uintptr_t(player) * kClientSize; }
bool two_players() {
  return g_local && at<int>(0x140533cb8) == 6 && at<uint8_t>(0x14052fb5c) && at<int>(0x1403c3eb0) == 2 && at<uintptr_t>(0x140d96e70) &&
         *reinterpret_cast<int*>(server_ps(1) + kPsSize) == 2;  // connected
}
void swap_own() {
  uint8_t* q = g_own;
  for (const Region& r : kOwn) {
    std::swap_ranges(q, q + r.size, reinterpret_cast<uint8_t*>(va(r.at)));
    q += r.size;
  }
}

void orders_due();
// After 0x140234540 (jmp at 0x140234a44): the server frame is over, the game copies player 1's state for the client.
void hook_build_snapshot() {
  reinterpret_cast<void (*)()>(va(0x140234540))();
  if (!two_players()) return;
  memcpy(g_ps2, reinterpret_cast<void*>(server_ps(1)), kPsSize);
  orders_due();
  static int armsWas[2] = {-1, -1}, gunWas[2] = {-1, -1};
  for (int p = 0; p < 2; p++)
    if (const int arms = mem<int>(server_ps(p), 0x104), gun = mem<int>(server_ps(p), 0x2b4); arms != armsWas[p] || gun != gunWas[p])
      logf("player %d: arms %d, weapon %d, level time %d", p + 1, armsWas[p] = arms, gunWas[p] = gun, at<int>(0x140d96ec8));
  g_ps2New = true;
}

bool g_logOrders = false;  // "!orders 1"
// Orders of the mission to player 2. The server part queues them only for players of this machine (slots of type 2), so none for
// player 2: they are taken where they are sent. "all": the order goes to both players.
struct P2Order { bool all; char text[1024]; };
P2Order g_orders[64];
int g_orderCount = 0;
// The server part works ahead while the picture is made. Its orders reach player 1 together with the state of that step (0x1402349a0);
// taken at once by player 2 they came before it: "change the weapon" with the old state played the sound of putting the laptop away.
int g_ordersDue = 0;  // the first of g_orders, whose step player 2 has got
int g_p2Hud = -1;         // hud_drawHUD ordered for player 2 alone; -1 as the setting says
bool g_p1HudOwn = false;  // the setting was ordered for player 1 alone
void orders_due() { g_ordersDue = g_orderCount; }
bool order_is(const char* text, const char* word) {
  const size_t n = strlen(word);
  return !strncmp(text, word, n) && (!text[n] || text[n] == ' ');
}
bool p2_wants(const char* t, bool all) {
  if (order_is(t, "cs")) return false;  // see p2_strings
  if (order_is(t, "ls") || order_is(t, "ls_stop")) return !all;  // sounds "in the ear" for both: player 1 has started them
  for (const char* w : {"sw", "cp", "gm", "gmb", "obj_update", "obj_complete", "obj_failed", "opendeadscreen", "closedeadscreen", "scr_blur", "clear_blur", "scr_fade", "watersheeting",
                        "offhand", "showViewModel", "hideViewModel", "ret_lock_on", "visionset_naked", "visionset_night", "visionset_missilecam", "visionset_thermal", "visionset_pain",
                        "menu_show_notify"})
    if (order_is(t, w)) return true;
  // Not for player 2: s, mu_*, snd_*, eq*, reverb, channel volumes, amp (one pair of speakers), fog, time_slow, phys_grav (one world), menus,
  // give_achievement, gamesave*, openvictoryscreen (one screen, player 1's progress).
  return false;
}
int g_endPopup = -1;  // number of the menu the mission ended with (order "popupopen N" to player 1); -1 none
DWORD g_endPopupAt = 0;
const char* end_popup() {  // its name once the mission is over; "" else (other menus are ordered the same way)
  const char* name = g_endPopup < 0 || g_endPopup > 31 ? nullptr : reinterpret_cast<const char* (*)(int)>(va(0x1400ca1e0))(0xec7 + g_endPopup);
  return name && !strncmp(name, "coop_eog_summary", 16) ? name : "";
}
void take_order(uintptr_t client, const char* text, bool all) {
  static char ear[128] = "";
  static int earAt = -1;
  if (!text || !g_local) return;  // also while the map loads or restarts: its scripts begin there
  const int now = at<int>(0x140d96ec8);
  const bool two = client == va(0x1419af110), hud = order_is(text, "setclientdvar") && strstr(text, "hud_drawHUD");
  if (hud) {
    const char* v = strrchr(text, ' ');
    const bool on = v && !strchr(v, '0');
    if (!two) g_p1HudOwn = !all;
    else g_p2Hud = all ? -1 : on;
    return;
  }
  if (!two && order_is(text, "popupopen")) g_endPopup = atoi(text + 10), g_endPopupAt = GetTickCount(), logf("menu ordered for player 1: %s", text);
  if (!two) {
    if (!all && order_is(text, "ls")) snprintf(ear, sizeof ear, "%s", text), earAt = now;
    return;
  }
  if (!p2_wants(text, all)) {
    static int told = 0;
    if (!all && !order_is(text, "s") && !order_is(text, "cs") && told++ < 40) logf("order for player 2 left out: %.100s", text);
    return;
  }
  if (order_is(text, "ls") && now == earAt && !strncmp(text, ear, sizeof ear - 1)) return;  // the same for player 1 just now: once is enough
  if (g_orderCount >= 64) return logf("too many orders for player 2: %.60s", text);
  g_orders[g_orderCount].all = all;
  snprintf(g_orders[g_orderCount++].text, sizeof g_orders[0].text, "%s", text);
}
// The game turns the sound down for a player who is hurt, down, dazed or holds their breath (2 to 4). There is one pair of speakers here:
// the other one would hear nothing, either.
void hook_channel_volumes(int why, uintptr_t volumes, int ms) {  // calls of 0x14023d050
  if (why >= 2 && why <= 4 && two_players()) return;
  reinterpret_cast<void (*)(int, uintptr_t, int)>(va(0x14023d050))(why, volumes, ms);
}
void queue_order(uintptr_t client, const char* text);
void hook_queue_one(uintptr_t client, const char* text) {  // 0x140233c55: to one player
#ifdef MW2SS_TEST
  if (text && !strncmp(text, "give_achievement", 16)) return logf("test: not given: %.60s", text);  // tests must not unlock anything for the user
#endif
  take_order(client, text, false);
  queue_order(client, text);
}
void hook_queue_all(uintptr_t client, const char* text) {  // 0x140233c83: to every player, once for each
#ifdef MW2SS_TEST
  if (text && !strncmp(text, "give_achievement", 16)) return logf("test: not given: %.60s", text);  // tests must not unlock anything for the user
#endif
  take_order(client, text, true);
  queue_order(client, text);
}
// Config strings are shared, but the client game keeps these in a form of its own: objectives, targets, compass. The order that one has
// changed comes to player 2 before player 1's client has put the new text in place: player 2 then read the old one again, and the box
// around a target that was gone stayed. So look at the texts themselves.
uint32_t g_strings[0x46];
template <class F> void each_string(F f) {
  int k = 0;
  auto one = [&](int n) {
    uint32_t h = 2166136261u;
    if (const char* t = reinterpret_cast<const char* (*)(int)>(va(0x1400ca1e0))(n))
      for (; *t; t++) h = (h ^ uint8_t(*t)) * 16777619u;
    f(n, g_strings[k++], h);
  };
  one(9), one(0xb);
  for (int n = 0x10; n < 0x30; n++) one(n);
  for (int n = 0x50; n < 0x70; n++) one(n);
  for (int n = 0x890; n <= 0x892; n++) one(n);
}
// Sometimes the order that a text has changed never arrives, for player 1 neither: seen with the targets of the Predator, whose boxes
// stayed when the server part had none left. Both parts run here: what is still different after a while is put right as the order
// would have done it (0x1400c97e0). Player 1's client game is in place.
void repair_strings() {
  static DWORD since[0xfa8] = {};
  if (!two_players()) return memset(since, 0, sizeof since), void();
  for (int k = 0; k < 0xfa8; k++) [&](int n) {
    DWORD& t = since[n];
    auto text = reinterpret_cast<const char* (*)(int)>(va(0x14021a370));
    uint16_t& mine = at<uint16_t>(0x1405d8d02 + uintptr_t(n) * 2);
    const uint16_t theirs = at<uint16_t>(0x1419b58f2 + uintptr_t(n) * 2);
    const char *a = text(mine), *b = text(theirs);
    // From 0x88e on (names of things) the server part keeps small letters only (0x140232450), the order had the text as it was written.
    if (mine == theirs || !a || !b || !(n < 0x88e ? strcmp(a, b) : _stricmp(a, b))) return void(t = 0);
    if (!t) return void(t = tick());
    if (GetTickCount() - t < 700) return;
    t = 0;
    logf("text %x was not told: \"%.60s\" is \"%.60s\"", n, a, b);
    char own[1024];
    snprintf(own, sizeof own, "%s", b);
    reinterpret_cast<void (*)(unsigned)>(va(0x14021a8b0))(mine);
    mine = reinterpret_cast<uint16_t (*)(const char*, int, int)>(va(0x14021b2d0))(own, 0, 0x14);
    reinterpret_cast<void (*)(int, int)>(va(0x1400b4460))(0, n);
  }(k);
}
// The orders of a server frame go to player 1's client in one piece, over the last one: when the game hangs for a moment and two server
// frames follow each other, those of the first were lost (or read from the wrong text). Behind what is not read yet, instead.
void hook_hand_over(int lc, int* fresh) {  // 0x140234a02; bytes, number of the last order, number before the first, texts, place of each
  int &size = at<int>(0x14054784c), &last = at<int>(0x140547850), &read = at<int>(0x140547854);
  if (!g_local || lc != 0 || read >= last || size <= 0 || fresh[2] != last || size + fresh[0] > 0x1000 || fresh[1] - read > 0x7f)
    return reinterpret_cast<void (*)(int, int*)>(va(0x1400d5470))(lc, fresh);
  if (fresh[1] == last) return;
  memcpy(reinterpret_cast<char*>(va(0x140547858)) + size, fresh + 3, size_t(fresh[0]));
  for (int i = last + 1; i <= fresh[1]; i++) at<int>(0x140548858 + uintptr_t(i & 0x7f) * 4) = fresh[0x403 + (i & 0x7f)] + size;
#ifdef MW2SS_TEST
  static int told = 0;
  if (told++ < 200) logf("orders %d to %d were not read yet, %d to %d go behind them", read + 1, last, last + 1, fresh[1]);
#endif
  size += fresh[0];
  last = fresh[1];
}
void p2_strings() {
  each_string([](int n, uint32_t& was, uint32_t is) {
    if (was == is) return;
    was = is;
    reinterpret_cast<void (*)(int, int)>(va(0x1400b4460))(0, n);
  });
}
bool p2_switch_waits() {  // a weapon ordered, but not told yet: nothing to choose by ourselves
  for (int i = 0; i < g_orderCount; i++)
    if (order_is(g_orders[i].text, "sw")) return true;
  return false;
}
void run_p2_commands() {  // player 2's client game is in place
  p2_strings();
  const int due = g_ordersDue < g_orderCount ? g_ordersDue : g_orderCount;
  for (int i = 0; i < due; i++) {
    const char* c = g_orders[i].text;
    if (order_is(c, "sw")) {  // the weapon goes into player 2's commands, as well
      EnterCriticalSection(&g_p2.lock);
      p2_take(atoi(c + 3));
      LeaveCriticalSection(&g_p2.lock);
    }
    if (g_logOrders) logf("player 2 order%s: %.160s", g_orders[i].all ? " (both)" : "", c);
    reinterpret_cast<void (*)(const char*)>(va(0x1401efa80))(c);
    reinterpret_cast<void (*)(int)>(va(0x1400b4890))(0);
    reinterpret_cast<void (*)()>(va(0x1401ef000))();
  }
  if (due < g_orderCount) memmove(g_orders, g_orders + due, size_t(g_orderCount - due) * sizeof g_orders[0]);
  g_orderCount -= due;
  g_ordersDue = 0;
}

bool p2_sees_remote() {  // player 2's copy is not in place
  const uint8_t* ps = g_own + (kPs - kCg);
  return g_cg2 && (*reinterpret_cast<const uint32_t*>(ps + 0xc) & 0x80000) && *reinterpret_cast<const int*>(ps + 0x44) != 0x7ff;
}
// In a vehicle every picture turns the view as far as the vehicle has turned, and the game puts the turned view into the next command.
// That of player 2 is made here: without this their gun stayed behind while the helicopter turned, and player 1's went along.
void hook_view_to_command(int lc, float* angles) {  // calls of 0x1400ca760 from 0x1400bc3e0 and 0x14027f9e0; without the delta angles
  if (!g_inP2) return reinterpret_cast<void (*)(int, float*)>(va(0x1400ca760))(lc, angles);
  EnterCriticalSection(&g_p2.lock);
  g_p2.pitch = angles[0];
  g_p2.yaw = angles[1];
  LeaveCriticalSection(&g_p2.lock);
}
// The first time: a copy of player 1's client game with player 2's state and no gun yet. Player 1's is in place.
void p2_begin() {
  uint8_t* q = g_own;
  for (const Region& r : kOwn) memcpy(q, reinterpret_cast<void*>(va(r.at)), r.size), q += r.size;
  uint8_t* cg = g_own;
  auto put = [&](uintptr_t addr, int v) { memcpy(cg + (addr - kCg), &v, 4); };
  const uintptr_t first = va(0x14040cae0);
  memcpy(cg + 0x40, g_ps2, kPsSize);               // snapshot buffers 0x14040cae0 and 0x140417784
  memcpy(cg + (0x140417784 - kCg), g_ps2, kPsSize);
  memcpy(cg + (kPs - kCg), g_ps2, kPsSize);
  memcpy(cg + 0x30, &first, 8);                    // previous and next player state
  memcpy(cg + 0x38, &first, 8);
  put(kCg, 1);                                     // number of the player
  put(0x14042d2d8, 0);                             // no predicted state yet
  put(0x140431cfc, 0);                             // weapon the gun in hand was built for
  int weapon;
  memcpy(&weapon, g_ps2 + 0x2b4, 4);
  put(0x140431b5c, weapon);                        // weapon selected
  memset(g_own + 0x2fb90, 0, 0x40 + 0x4);          // no objects: the game builds player 2's at 0x1400c5b70
  memset(g_own + kOwnSize - 0x1c, 0, 0x1c);
  // No messages yet: player 2 gets their own as orders (0x1400cb220 empties a window the same way).
  for (const uintptr_t window : {0x14052f348ull, 0x14052f388ull, 0x14052f408ull}) {  // 0, 1, 3
    uint8_t* w = g_own;
    for (const Region& r : kOwn) {
      if (window >= r.at && window + 0x40 <= r.at + r.size) memset(w + (window - r.at) + 0x30, 0, 0x10);
      w += r.size;
    }
  }
  each_string([](int, uint32_t& was, uint32_t is) { was = is; });  // the copy has them
  g_cg2 = true;
  g_ps2New = false;
}
// The sound part still has room for two listeners and takes the one nearer to each sound. On PC the second one only serves "amp" orders,
// within a radius and with a volume of its own; for player 2 it reaches everywhere at full volume.
bool g_ear2 = false;
void second_ear_off() {
  if (g_ear2) reinterpret_cast<void (*)(int)>(va(0x1402384d0))(1);
  g_ear2 = false;
}
void second_ear(int ent, uintptr_t pos, uintptr_t axis, float* vel) {
#ifdef MW2SS_TEST
  if (g_try & 256) return second_ear_off();  // "!try 256": player 1 hears alone, as in the game
#endif
  at<int>(0x141a28fd4) = 40000;  // radius, squared as a whole number by the game
  reinterpret_cast<void (*)(int, int, uintptr_t, uintptr_t, float*)>(va(0x14023db90))(1, ent, pos, axis, vel);
  g_ear2 = true;
}
float hook_second_ear_volume(float* place) {  // 0x1402af58b
  return g_ear2 ? 1.f : reinterpret_cast<float (*)(float*)>(va(0x140237ba0))(place);
}
int g_slotsWas[2][3], g_newSnapWas = 0;
extern CRITICAL_SECTION g_roles;
bool g_rolesHeld = false;
uint8_t g_keepWas[0x64];
void p2_put_back() {  // end of player 2's half; also after an error, for which the game jumps out of the picture
  if (!g_inP2) return;
  for (int i = 0; i < 2; i++) memcpy(reinterpret_cast<void*>(va(kSlots + i * kSlotSize)), g_slotsWas[i], 12);
  at<int>(0x14051debc) = g_newSnapWas;
  swap_own();
  uint8_t* k = g_keepWas;
  for (const Region& r : kKeep) memcpy(reinterpret_cast<void*>(va(r.at)), k, r.size), k += r.size;
  g_inP2 = false;
  g_pass = 0;
  if (g_rolesHeld) g_rolesHeld = false, LeaveCriticalSection(&g_roles);
}
void p2_forget() {  // before 0x1400a92b0 (call at 0x1400ca79d) and on a new map: frees player 2's gun
  p2_put_back();
  if (g_cg2) {
    swap_own();
    for (int hand = 0; hand < 2; hand++) {
      reinterpret_cast<void (*)(int, int)>(va(0x1401feee0))(0x800 + hand, 0);
      if (auto tree = at<uintptr_t>(0x140440738 + hand * 0x20)) reinterpret_cast<void (*)(uintptr_t)>(va(0x1401fe610))(tree);
    }
    memset(reinterpret_cast<void*>(va(0x140440730)), 0, 0x40);
    swap_own();
  }
  g_cg2 = g_ps2New = false;
  g_orderCount = g_ordersDue = 0;
  g_p2Hud = -1;
  g_p1HudOwn = false;
  second_ear_off();
}
void hook_cg_shutdown() {
  p2_forget();
  reinterpret_cast<void (*)()>(va(0x1400a92b0))();
}

// What 0x1400bc170 does for player 1, without the parts that belong to all entities. Player 2's client game is in place.
void p2_snapshot(int time, int frame, float between, const uintptr_t* snaps) {
  at<uintptr_t>(0x14040cac0) = snaps[0];
  at<uintptr_t>(0x14040cac8) = snaps[1];
  // 0x1400b2860: what the last frame had, for the events and the correction of the prediction
  memcpy(reinterpret_cast<void*>(va(0x14043c204)), reinterpret_cast<void*>(va(0x14042245c)), 12);
  at<int>(0x14043c200) = at<int>(kPs);
  reinterpret_cast<void (*)(uintptr_t, uintptr_t)>(va(0x1400b0d70))(va(kPs), va(0x14043c210));
  at<int>(0x140422438) = at<int>(0x140422434);
  at<int>(0x140422434) = time;
  at<int>(0x140422430) = frame;
  at<float>(0x14042242c) = between;
  at<uint8_t>(0x14043c1f0) = 0;
  if (g_ps2New) {  // 0x1400b8000 and 0x1400b90d0
    g_ps2New = false;
    const uintptr_t next = at<uintptr_t>(0x14040cad8), other = next == va(0x14040cae0) ? va(0x140417784) : va(0x14040cae0);
    at<uintptr_t>(0x14040cad0) = next;
    at<uintptr_t>(0x14040cad8) = other;
    memcpy(reinterpret_cast<void*>(other), g_ps2, kPsSize);
    auto o = reinterpret_cast<float*>(next + 0x1c);
    auto n = reinterpret_cast<float*>(other + 0x1c);
    if (fabsf(o[0] - n[0]) + fabsf(o[1] - n[1]) + fabsf(o[2] - n[2]) > 200) {  // moved by the mission: no sliding
      memcpy(reinterpret_cast<void*>(next), reinterpret_cast<void*>(other), kPsSize);
      at<uint8_t>(0x14043c1f0) = 1;
    }
    memcpy(reinterpret_cast<void*>(va(kPs)), reinterpret_cast<void*>(other), kPsSize);
    run_p2_commands();
    reinterpret_cast<void (*)(int)>(va(0x1400c5fd0))(0);  // camouflage of the weapons
  }
  at<int>(kCg + 0x2fb20) = 0;  // 0x140097ea0
  // State, camera and body from the server's last word; 0x1400b2330 then runs the commands that are newer. The slots are swapped
  // already, so this is about player 2.
  reinterpret_cast<void (*)(int)>(va(0x1400b28b0))(0);
  // The arms, for every weapon player 2 has by now. The game does it when a player joins (0x1400b8a20); a gun without arms
  // ends it with an error.
  if (const int arms = at<int>(kPs + 0x104); arms > 0) {
    const auto name = reinterpret_cast<uintptr_t (*)(int)>(va(0x1400ca1e0))(arms + 0x897);
    reinterpret_cast<void (*)(int, uintptr_t)>(va(0x1400c5880))(0, reinterpret_cast<uintptr_t (*)(uintptr_t)>(va(0x140012ad0))(name));
  }
  // The weapon selected: ammo number, bullets, weapon name and d-pad marks are about this one, not about the gun in hand. For
  // player 1 the weapon keys set it (0x1400c54a0); without this player 2 kept seeing the ammo of the first weapon.
  if (const int weapon = g_p2.sel ? g_p2.sel : at<int>(kPs + 0x2b4); weapon != at<int>(0x140431b5c)) {
    at<int>(0x140431b5c) = weapon;
    at<int>(0x140431b60) = time;  // since when: the name shows for a while
  }
  at<int>(0x140431af0) = (g_pads[1].b & X_BACK) && !menu_has_input();  // +scores (0x1400932b0) shows the objectives (0x1400936e0)
}

// Registered weapons: player 1's list grows during the mission, and an event of an unregistered weapon ends the game.
void share_weapons() {
  uint8_t* mine = g_own + 0x2fb90 + 0x40 + 0x4;
  auto theirs = reinterpret_cast<uint8_t*>(va(0x14043c8b0));
  for (int i = 0; i < 200; i++, mine += 0x38, theirs += 0x38)
    if (!*reinterpret_cast<int*>(mine + 0x1c) && *reinterpret_cast<int*>(theirs + 0x1c)) memcpy(mine, theirs, 0x38);
}

// The game takes the width of the blur from the height of the whole screen: twice as much of a half as of the full picture.
void hook_blur(float radius, int target, uint64_t unused, uintptr_t view) {  // 0x140048908
  const int whole = at<int>(0x144113724), mine = *reinterpret_cast<int*>(view + 0x16c);
  if (mine > 0 && mine < whole) radius *= float(mine) / float(whole);
  reinterpret_cast<void (*)(float, int, uint64_t, uintptr_t)>(va(0x140061bd0))(radius, target, unused, view);
}

// ---- menus over both halves ----
// The pause menu is known to the HUD, too, and marked as visible for both: the HUD of each half painted it, and the menu part
// once more into the lower half. Now the halves leave out what the menu part has open, and it is painted once, over everything.
constexpr uintptr_t kHudMenus = 0x14051e330, kUiMenus = 0x141a3ab00;  // +0x34 blur, +0x38 menus, +0x1438 number, +0x1440 open ones, +0x14c0 number
bool g_menuLate = false;
bool menu_is_open(uintptr_t menu) {
  const int n = at<int>(kUiMenus + 0x14c0);
  for (int i = 0; i < n && i < 16; i++)
    if (at<uintptr_t>(kUiMenus + 0x1440 + i * 8) == menu) return true;
  return false;
}
// With the pause menu come its background, the objectives and the map: menus of their own, visible while it is open.
bool menu_over_both(uintptr_t menu) {
  if (menu_is_open(menu)) return true;
  const char* name = menu ? mem<const char*>(menu, 0) : nullptr;
  if (!name || !at<int>(kUiMenus + 0x14c0)) return false;
  for (const char* s : {"pausedbkgnd", "objectiveinfo", "overheadmap"})
    if (!strcmp(name, s)) return true;
  return false;
}
bool menu_darkens(uintptr_t menu) {
  const char* name = menu ? mem<const char*>(menu, 0) : nullptr;
  return name && (strstr(name, "paus") || strstr(name, "blur") || strstr(name, "objective") || strstr(name, "overhead"));
}
// Classic: the map stands outside the picture, in the black corner beside it, where a half cannot draw. So each half has its map drawn in the layout of the corner, the orders
// (0x14458fab0: list, bytes used, .., the last one) are taken out of the list again, and come back once the whole screen is drawn.
bool g_mapOnly = false, g_mapLeft = false;  // which menus are painted: the map alone, all but the map
bool is_map(uintptr_t menu) {
  const char* const name = menu ? mem<const char*>(menu, 0) : nullptr;
  return name && strstr(name, "minimap");  // "compassv2" is the arc above the ammo
}
struct MapOrders {
  uint8_t bytes[0x6000];
  size_t used;
  float larger, dx, dy;  // how the layout is changed for it; found out from where the map then stands
} g_mapOrders[2];
// Classic view: "Press and hold .. for .." larger and higher, as measured in a video of the console.
void hints_place() {
  float* const p = &at<float>(0x1405e0c60);
  const float larger = 1.14f;
  p[0] *= larger, p[1] *= larger;
  for (const int i : {4, 5, 0xa, 0xb, 0xc, 0xd, 0x12, 0x13, 0x14, 0x15}) p[i] /= larger;
  p[0x1a] = fmaxf(0, (p[8] - 640.f * p[0]) / 2);
  p[9] -= 2 * 88.f * float(at<int>(0x140548c00)) / 1080;
}
int paint_hud_menus(bool open, bool clear = false) {  // only the open menus, or all but them; returns how many were left out
  static uintptr_t was[640];
  uintptr_t* list = &at<uintptr_t>(kHudMenus + 0x38);
  int& count = at<int>(kHudMenus + 0x1438);
  int& stack = at<int>(kHudMenus + 0x14c0);
  const int n = count, stackWas = stack;
  auto paint = reinterpret_cast<void (*)(uintptr_t)>(va(0x140258df0));
  if (n < 0 || n > 640) {
    if (!open) paint(va(kHudMenus));
    return 0;
  }
  memcpy(was, list, size_t(n) * 8);
  uintptr_t hint = 0;
  int k = 0, maps = 0;  // the map set aside does not count as left out: that means a pause
  for (int i = 0; i < n; i++)
    if (!open && !g_mapOnly && g_split && classic() && was[i] && mem<const char*>(was[i], 0) && !strcmp(mem<const char*>(was[i], 0), "cursorhints")) hint = was[i], maps++;
    else if (menu_over_both(was[i]) == open && !(clear && menu_darkens(was[i])) && !(g_mapOnly && !is_map(was[i])) && !(g_mapLeft && is_map(was[i]))) list[k++] = was[i];
    else if (g_mapLeft && is_map(was[i])) maps++;
  count = k;
  if (open) stack = 0;  // the HUD's own open ones belong to the halves
  if (!open || k) paint(va(kHudMenus));
  if (hint) {
    float* const p = &at<float>(0x1405e0c60);
    float before[0x1b];
    memcpy(before, p, sizeof before);
    hints_place();
    list[0] = hint, count = 1;
    paint(va(kHudMenus));
    memcpy(p, before, sizeof before);
  }
  memcpy(list, was, size_t(n) * 8);
  count = n;
  stack = stackWas;
  return n - k - maps;
}
void map_take() {  // in a half: its map, into g_mapOrders
  uint64_t* const l = at<uint64_t*>(0x14458fab0);
  MapOrders& o = g_mapOrders[g_pass & 1];
  const uint64_t from = l[1], last = l[3];
  const int W = at<int>(0x140548bfc), H = at<int>(0x140548c00);
  const Half mine = half_of(g_pass, W, H);
  const float seen = float(H) * 228 / 1080, side = seen / 0.828f, rim = (side - seen) / 2, gap = float(H) / 540;  // measured as well: beside the upper picture at its lower edge, beside the lower one at its upper edge; around the map its picture is empty
  const bool upper = mine.y == 0;
  const float wantX = (upper ? float(mine.w) + gap : float(mine.x) - gap - seen) - rim - float(H) / 270, wantY = (upper ? float(mine.h) - seen : float(mine.y)) - rim + float(H) * 11 / 1080;  // its rim is not even
  float* const place = &at<float>(0x1405e0c60);
  float was[0x1c];
  memcpy(was, place, sizeof was);
  if (!(o.larger > 0.1f && o.larger < 20)) o.larger = 1.8f, o.dx = o.dy = 0;
  for (const int i : {0, 1}) place[i] *= o.larger;
  for (const int i : {4, 5, 0xa, 0xb, 0xc, 0xd, 0x12, 0x13, 0x14, 0x15}) place[i] /= o.larger;
  for (const int i : {0xe, 0x10, 0x16, 0x18}) place[i] += o.dx, place[i + 1] += o.dy;
  for (const int i : {0xa, 0xc, 0x12, 0x14}) place[i] += o.dx / place[0], place[i + 1] += o.dy / place[1];
  g_mapOnly = true;
  paint_hud_menus(false);
  g_mapOnly = false;
  memcpy(place, was, sizeof was);
  const uint64_t n = l[1] - from;
  o.used = n <= sizeof o.bytes ? size_t(n) : 0;
  memcpy(o.bytes, reinterpret_cast<void*>(l[0] + from), o.used);
  l[1] = from, l[3] = last;
  const float* map = nullptr;  // the largest square
  for (size_t p = 0; p + 56 <= o.used;) {
    const uint32_t head = *reinterpret_cast<const uint32_t*>(o.bytes + p);
    const float* const f = reinterpret_cast<const float*>(o.bytes + p);
    if ((head & 0xffff) == 8 && fabsf(f[6] - f[7]) < 1 && (!map || f[6] > map[6])) map = f;
    if (!(head >> 16)) break;
    p += head >> 16;
  }
  if (!map || map[6] < 1) return void(o.used = 0);
  const float offX = wantX - map[4], offY = wantY - map[5], size = side / map[6];
  const bool right = fabsf(offX) < 1 && fabsf(offY) < 1 && fabsf(size - 1) < 0.01f;
  if (!right) o.larger *= size, o.dx += offX, o.dy += offY;
#ifdef MW2SS_TEST
  static int told = 0;
  if (o.used && told < 12) {
    told++;
    logf("map of player %d: at %.1f %.1f, %.1f; wanted %.1f %.1f, %.1f; right %d", g_pass + 1, map[4], map[5], map[6], wantX, wantY, side, right);
    for (size_t p = 0; told < 3 && p < o.used;) {
      const uint8_t* c = o.bytes + p;
      const auto f = reinterpret_cast<const float*>(c);
      const uint32_t head = *reinterpret_cast<const uint32_t*>(c);
      logf("map order %x, %d bytes: %.1f %.1f %.1f %.1f | %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f", head & 0xffff, head >> 16, f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], f[10], f[11], f[12]);
      if (!(head >> 16)) break;
      p += head >> 16;
    }
  }
#endif
  if (!right) o.used = 0;  // not in its place yet: in the next picture
}
void map_give() {  // once the whole screen is drawn
  uint64_t* const l = at<uint64_t*>(0x14458fab0);
  for (MapOrders& o : g_mapOrders) {
    if (o.used && l[1] + o.used + 0x4000 < at<uint64_t>(0x14458fa68)) memcpy(reinterpret_cast<void*>(l[0] + l[1]), o.bytes, o.used), l[1] += o.used;
    o.used = 0;
  }
}
bool fov_preview();
void hook_hud_menus(uintptr_t dc) {  // 0x140094026
  if (!g_split) return reinterpret_cast<void (*)(uintptr_t)>(va(0x140258df0))(dc);
  if (fov_preview()) {  // without the dark layers and the blur behind an open menu
    paint_hud_menus(false, true);
    at<float>(kHudMenus + 0x34) = 0;
    return;
  }
  const float blur = at<float>(kHudMenus + 0x34);  // what the open menus blur; both halves read it
  g_mapLeft = classic();
  if (paint_hud_menus(false)) at<float>(kHudMenus + 0x34) = blur;
  g_mapLeft = false;
  if (!classic()) return;
  const float now = at<float>(kHudMenus + 0x34);  // painting sets it: what the first time said counts, or the blur of the pause menu stayed
  map_take();
  at<float>(kHudMenus + 0x34) = now;
}
struct Arrow { bool due; const float* place; float x, y, w, h; int hAlign, vAlign; const float* rgba; void* material; } g_arrow = {};
bool g_arrowLater = false;  // the arrow of the mouse waits until our own page is drawn, or it was below it
void draw_arrow() {
  if (!g_arrow.due) return;
  g_arrow.due = false;
  const Arrow& a = g_arrow;
  reinterpret_cast<void (*)(const float*, float, float, float, float, int, int, const float*, void*)>(va(0x140243c80))(a.place, a.x, a.y, a.w, a.h, a.hAlign, a.vAlign, a.rgba, a.material);
}
void hook_main_menu(int lc) {  // 0x1400d59fe, 0x1400d5a56
  g_arrowLater = at<int>(0x140533cb8) <= 1;  // hook_ui_over draws it
  reinterpret_cast<void (*)(int)>(va(0x14024d540))(lc);
  g_arrowLater = false;
}
void hook_menu(int lc) {  // 0x1400d590f: would go into the list of the lower half
  if (g_split) g_menuLate = true;
  else hook_main_menu(lc);
}
void ui_rect(float x, float y, float w, float h, const float* rgba);
bool fov_preview();
void fov_bar_draw();
void page_draw();
bool page_open();
void draw_said();
void end_stats_draw();
void classic_frame() {  // black around the two pictures
  const float black[4] = {0, 0, 0, 1};
  const int w = at<int>(0x140548bfc), h = at<int>(0x140548c00);
  const Half a = half_of(g_place & 1, w, h), b = half_of(!(g_place & 1), w, h);  // the upper, the lower
  ui_rect(float(a.w), 0, float(w - a.w), float(a.h), black), ui_rect(0, float(b.y), float(b.x), float(b.h), black), ui_rect(0, float(a.h), float(w), float(b.y - a.h), black);
}
void hook_after_halves() {  // 0x1400d5934: from here on things are drawn over the whole screen
  reinterpret_cast<void (*)()>(va(0x14000e900))();
  draw_said();
  if (g_split && at<int>(0x140533cb8) == 6) {
    const float line[4] = {0, 0, 0, 1};
    const float w = float(at<int>(0x140548bfc)), h = float(at<int>(0x140548c00));
    if (side_by_side()) ui_rect(w / 2 - 1, 0, 2, h, line);
    else if (classic()) classic_frame(), map_give();
    else ui_rect(0, h / 2 - 1, w, 2, line);
  }
  if (g_menuLate && fov_preview()) {  // the menu is away for a moment: the players see what they change
    g_menuLate = false;
    page_open() ? page_draw() : fov_bar_draw();
    return;
  }
  if (!g_menuLate) return p2_menu_draw();
  g_menuLate = false;
  reinterpret_cast<void (*)()>(va(0x1400dad10))();  // the layout of the match, as for the game's own call
  reinterpret_cast<void (*)()>(va(0x1400db060))();
  static int said = 0;
  const int left = paint_hud_menus(true);
  if (said < 2) said++, logf("menu over both halves: %d of the HUD's menus open", at<int>(kHudMenus + 0x1438) - left);
  g_arrowLater = true;
  reinterpret_cast<void (*)(int)>(va(0x14024d540))(0);
  g_arrowLater = false;
  reinterpret_cast<void (*)()>(va(0x1400dad20))();
  settings_draw();
  end_p2_draw();
  end_hint_draw();
  end_stats_draw();
  draw_arrow();
}

// The game updates the sounds while it builds a view, and then stops every loop that was not asked for since the last time. With two
// views that was twice a picture: a loop only one half asks for (effects, what a hurt player hears) was stopped by the other and
// began again, over and over. Now once, after both halves.
bool g_halves = false, g_soundsDue = false;
#ifdef MW2SS_TEST
void popping_updated();
int g_popPictures = 0;
#endif
void hook_sound_update() {  // calls of 0x1400d5190
  if (g_halves && !(g_try & 64)) {  // "!try 64": in each half, as it was once, to see that "!popping" tells
    g_soundsDue = true;
    return;
  }
#ifdef MW2SS_TEST
  popping_updated();
#endif
  reinterpret_cast<void (*)()>(va(0x1400d5190))();
}

// The whole match frame. Replaces hook_active_frame.
// While player 2's half is made slot 0 is "someone far away". A step of the server part in that time (a console command or a setting that
// has to wait for it ends one, or it runs on a thread of its own) took no commands of player 1, who then was pulled back for seconds, and
// dropped the orders to them: music, hints, weapon changes. So it never sees the slots that way round.
CRITICAL_SECTION g_roles;  // held while the slots are the other way round, and during a step on another thread
DWORD g_drawThread = 0;
template <class F> void with_roles(const char* what, F f) {
  const bool same = GetCurrentThreadId() == g_drawThread;
#ifdef MW2SS_TEST
  static int told = 0;
  if (g_inP2 && told < 150) told++, logf("ROLES: %.60s during player 2's half, %s thread", what, same ? "same" : "another");
#endif
  if (!g_local) return f();
  if (same) {
    if (!g_inP2) return f();
    int other[2][3];
    for (int i = 0; i < 2; i++) {
      memcpy(other[i], reinterpret_cast<void*>(va(kSlots + i * kSlotSize)), 12);
      memcpy(reinterpret_cast<void*>(va(kSlots + i * kSlotSize)), g_slotsWas[i], 12);
    }
    f();
    if (g_inP2)
      for (int i = 0; i < 2; i++) memcpy(reinterpret_cast<void*>(va(kSlots + i * kSlotSize)), other[i], 12);
    return;
  }
  bool got = false;  // not for ever: the picture may be waiting for this step
  for (const DWORD t = GetTickCount(); !(got = TryEnterCriticalSection(&g_roles)) && GetTickCount() - t < 60;) SwitchToThread();
  f();
  if (got) LeaveCriticalSection(&g_roles);
}
// The game makes a part of the next server step in the middle of every picture, in the time that is left. In player 2's half that part
// would see the roles the wrong way round, and it can be most of the step. Player 1's half has done it already.
#ifdef MW2SS_TEST
extern bool g_trace;
#endif
// The scripts run in there, too, and the AC-130 works its zoom out from cg_fov: for them it is the game's own angle, not that of player 1.
struct PlainFov {
  float* v = nullptr;
  float own = 0;
  PlainFov() {
    const uintptr_t dvar = at<uintptr_t>(0x14051e1a8);
    if (!g_split || !dvar || g_pads[0].fov == 65 || mem<float>(dvar, 0x10) != float(g_pads[0].fov) + 0.01f) return;  // as OwnFov sets it
    v = &mem<float>(dvar, 0x10), own = *v;
    *v = 65;
  }
  ~PlainFov() {
    if (v && *v == 65) *v = own;
  }
};
uint64_t hook_server_ahead() {  // 0x140233de0, called by the picture of the match
  if (g_inP2) return 0;
#ifdef MW2SS_TEST
  const Timed t(3);
#endif
  const PlainFov plain;
  return reinterpret_cast<uint64_t (*)()>(va(0x140233de0))();
}
// Before a picture is built the game waits until the graphics card is done with the last one, 12 ms at most, against slow controls. Player
// 1's half has waited, and nothing went to the card since. Once more in player 2's half would only let the card stand still.
void hook_card_wait(uintptr_t work) {  // 0x1400bcc65
#ifdef MW2SS_TEST
  const Timed t(g_inP2 ? 4 : 3);
#endif
  if (g_inP2 && !(g_try & 32)) return;
  reinterpret_cast<void (*)(uintptr_t)>(va(0x1400d5130))(work);
}
template <uintptr_t kFn> void hook_server_step() {  // 0x1402349a0 hands the orders over: only to those who sit here
#ifdef MW2SS_TEST
  static int told = 0;
  if (g_inP2 && told++ < 12) logf("ROLES: called from %llx", (unsigned long long)(uintptr_t(__builtin_return_address(0)) - g_base + 0x140000000));
#endif
#ifdef MW2SS_TEST
  if (kFn == 0x1402349a0 && g_trace)
    logf("TRACE hand over: %d bytes, orders %d to %d; client has %d, read %d; picture did %d of %d; slot types %d %d, level %d", at<int>(0x1419ada9c), at<int>(0x1419adaa4) + 1,
         at<int>(0x1419adaa0), at<int>(0x140547850), at<int>(0x140547854), at<int>(0x14040cab0), at<int>(0x14040cab4), at<int>(kSlots), at<int>(kSlots + kSlotSize), at<int>(0x140d96ec8));
#endif
  with_roles(kFn == 0x140234260 ? "end of a server step" : kFn == 0x1402349a0 ? "handing over" : "start of a server step", [] { reinterpret_cast<void (*)()>(va(kFn))(); });
}
#ifdef MW2SS_TEST
// "!trace 1": the way of the orders to player 1
bool g_trace = false;
uint64_t hook_order_run(int lc, uint32_t number) {  // 0x1400c97e0
  const char* text = reinterpret_cast<const char*>(va(0x140547858)) + at<int>(0x140548858 + uintptr_t(number & 0x7f) * 4);
  if (g_trace) logf("TRACE run %u%s: %.70s", number, g_inP2 ? " (half 2)" : "", text);
  return reinterpret_cast<uint64_t (*)(int, uint32_t)>(va(0x1400c97e0))(lc, number);
}
#endif
void queue_order(uintptr_t client, const char* text) {
#ifdef MW2SS_TEST
  if (g_trace && client == va(0x1419ada98)) logf("TRACE queue %d%s: %.70s", mem<int>(client, 8) + 1, g_inP2 ? " (half 2)" : "", text);
#endif
  with_roles(text, [&] { reinterpret_cast<void (*)(uintptr_t, const char*)>(va(0x140232c30))(client, text); });
}
// Speeding up a missile: the event is for the one who steers it, and only player 1's half looks at events (0x14009f9a0, case 0x5a).
int g_p2Boost = -1;  // the missile
void hook_event(uintptr_t ent, int event, int value) {  // server part
  reinterpret_cast<void (*)(uintptr_t, int, int)>(va(0x14019e570))(ent, event, value);
  if (event != 0x5a || !two_players()) return;
  const int n = int((ent - va(kGentities)) / 0x2a0);
  if (mem<int>(server_ps(1), 0x44) == n) g_p2Boost = n;
}
// Shakes of the camera: four of {start, strength, length, radius, place[3], distance, ..}, one list for both halves. Explosions have a place
// and a radius and are for both; without a radius it is the boost of the player who steers.
struct Shake { int start; float strength, length, radius, rest[5]; };
static_assert(sizeof(Shake) == 0x24);
Shake g_shakesWas[4], g_shakesP2[4], g_p2Shake{};
void p2_boost(int time) {  // before player 2's picture
  Shake* const s = &at<Shake>(0x1403efcf0);
  memcpy(g_shakesWas, s, sizeof g_shakesWas);
  for (int i = 0; i < 4; i++)
    if (s[i].radius == 0) s[i] = Shake{};
  auto over = [&](const Shake& k) { return k.start > time || float(time) >= float(k.start) + k.length; };
  if (g_p2Boost >= 0) {
    reinterpret_cast<void (*)(int, float, int, float*, float)>(va(0x14008d2d0))(0, at<float>(0x14031f744), 1000, &at<float>(0x14042d310), 0.f);
    for (int i = 0; i < 4; i++)
      if (s[i].start == time && s[i].radius == 0 && s[i].length > 0) g_p2Shake = s[i];
    if (const uintptr_t sound = at<uintptr_t>(0x140404e48)) reinterpret_cast<void (*)(int, int, uintptr_t)>(va(0x1400a6e00))(0, g_p2Boost, sound);
    g_p2Boost = -1;
  } else if (g_p2Shake.length > 0 && !over(g_p2Shake)) {
    for (int i = 0; i < 4; i++)
      if (over(s[i])) {
        s[i] = g_p2Shake;
        break;
      }
  }
}
void p2_boost_end(int time) {
  const Shake* const s = &at<Shake>(0x1403efcf0);
  for (int i = 0; i < 4; i++) {  // something on player 2's riot shield (0x1400c35a0, 0x1400c35e0, 0x1400c1cd0) begins in their half: it goes on in the next pictures
    bool known = s[i].start != time || s[i].length <= 0;  // those have a radius, too (100), like an explosion of the same time
    for (const Shake& k : g_shakesP2) known = known || !memcmp(&s[i], &k, 16);  // start, strength, length, radius
    if (!known) g_p2Shake = s[i];
  }
  memcpy(reinterpret_cast<void*>(va(0x1403efcf0)), g_shakesWas, sizeof g_shakesWas);
}
// Who an event is for. The events of soldiers, guns and bullets are looked at once, in player 1's half, and there only as player 1:
// what is meant for player 2 alone is kept until their half.
uintptr_t g_p2Gun = 0;  // the mounted gun player 2 stands at
int g_p2GunSeen = 0;    // number of its events looked at so far
uintptr_t g_p2Hits[8];  // bullets that hit player 2's shield
int g_p2HitCount = 0;
struct Bullet { float from[3], to[3]; };
Bullet g_bullets[32];
int g_bulletCount = 0;
void gun_events(int lc, uintptr_t cent) { reinterpret_cast<void (*)(int, uintptr_t)>(va(0x14009f840))(lc, cent); }
void p2_gun_keep() {  // before player 1's half: it would play the gun as somebody else's
  g_p2Gun = 0;
  const int ent = mem<int>(reinterpret_cast<uintptr_t>(g_ps2), 0x16c);
  if (!(mem<uint32_t>(reinterpret_cast<uintptr_t>(g_ps2), 0xac) & 0xc00) || ent < 2 || ent >= 0x7fe) return;
  const uintptr_t cent = va(0x140441070) + uintptr_t(ent) * 0x1a8;
  if (!(mem<uint8_t>(cent, 0x18c) & 1) || mem<uint8_t>(cent, 0xe0) != 8 || !mem<uint8_t>(cent, 0x157) || mem<uint16_t>(cent, 0x160) != 1) return;
  g_p2Gun = cent;
  g_p2GunSeen = mem<int>(cent, 0x194);
  mem<int>(cent, 0x194) = mem<int>(cent, 0x170);
}
void hook_own_gun(int ent) {  // 0x1400bccb2: the mounted gun of the player whose half it is; for player 1 the game plays its events next
  reinterpret_cast<void (*)(int)>(va(0x14009c960))(ent);
  if (!g_inP2 || !g_p2Gun || g_p2Gun != va(0x140441070) + uintptr_t(ent) * 0x1a8) return;
  mem<int>(g_p2Gun, 0x194) = g_p2GunSeen;
  gun_events(0, g_p2Gun);
  g_p2Gun = 0;
}
void hook_client_event(int lc, uintptr_t cent, int event, uint8_t own) {  // calls of 0x14009f9a0
  auto play = reinterpret_cast<void (*)(int, uintptr_t, int, uint8_t)>(va(0x14009f9a0));
  if (g_split && event == 0x4f) {  // an effect for some players only: "%08x" and more. There is one world of effects for both halves
    const char* text = reinterpret_cast<const char* (*)(int)>(va(0x1400ca1e0))(mem<int>(cent, 0xe8) + 0xdb7);
    unsigned who = 0;
    int& me = at<int>(0x140422540);
    if (text && sscanf(text, "%8x", &who) == 1 && (me == 0 || me == 1) && !(who >> me & 1) && (who >> (me ^ 1) & 1)) {
      const int was = me;
      me ^= 1;
      play(lc, cent, event, own);
      me = was;
      return;
    }
  }
  if (g_split && !g_inP2 && event == 0x39 && mem<uint16_t>(cent, 0x162) == 1 && g_p2HitCount < 8) g_p2Hits[g_p2HitCount++] = cent;
  play(lc, cent, event, own);
}
void hook_bullet_path(int lc, int shooter, int weapon, const float* from, const float* to, int surface, int event) {  // calls of 0x1400c2410
  if (g_split && !g_inP2 && g_bulletCount < 32) {
    Bullet& b = g_bullets[g_bulletCount++];
    memcpy(b.from, from, 12);
    memcpy(b.to, to, 12);
  }
  reinterpret_cast<void (*)(int, int, int, const float*, const float*, int, int)>(va(0x1400c2410))(lc, shooter, weapon, from, to, surface, event);
}
void p2_other_events() {  // in player 2's half, after the events of their own state
  for (int i = 0; i < g_p2HitCount; i++) reinterpret_cast<void (*)(int, uintptr_t, int, uint8_t)>(va(0x14009f9a0))(0, g_p2Hits[i], 0x39, 0);
  const float* eye = &at<float>(0x14042d310);
  for (int i = 0; i < g_bulletCount; i++) {  // whizzing past the head, as 0x1400c2410 does it for player 1
    const Bullet& b = g_bullets[i];
    float d[3] = {b.to[0] - b.from[0], b.to[1] - b.from[1], b.to[2] - b.from[2]};
    const float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (len < 128) continue;
    for (float& v : d) v /= len;
    const float along = (eye[0] - b.from[0]) * d[0] + (eye[1] - b.from[1]) * d[1] + (eye[2] - b.from[2]) * d[2];
    if (along < 64 || along + 64 > len) continue;
    float at_[3], off = 0;
    for (int k = 0; k < 3; k++) at_[k] = b.from[k] + d[k] * along, off += (at_[k] - eye[k]) * (at_[k] - eye[k]);
    if (off > 140.f * 140.f) continue;
    for (int k = 0; k < 3; k++) at_[k] -= d[k] * 16;
    reinterpret_cast<uint32_t (*)(int, const float*, uintptr_t)>(va(0x1400a6e60))(0x7fe, at_, at<uintptr_t>(0x140405ff8));
  }
  g_p2HitCount = g_bulletCount = 0;
}
// Each player's own view angle: cg_fov while their half is made. Missions that set another angle themselves keep it.
float* g_fovSet = nullptr;  // cg_fov while it is a player's own
struct OwnFov {
  float* v = nullptr;
  float was = 0;
  explicit OwnFov(int player) {
    const uintptr_t dvar = at<uintptr_t>(0x14051e1a8);
    if (!g_split || !dvar || g_pads[player].fov == 65) return;
    static float set = 0;  // still there after an error in the middle of a picture
    float& now = mem<float>(dvar, 0x10);
    if (set != 0 && now == set) now = 65;
    const uintptr_t scale = at<uintptr_t>(player ? 0x14051e1c8 : 0x14051e1c0);  // cg_playerFovScale: the zoom of the AC-130
    if (now != 65 || (scale && mem<float>(scale, 0x10) != 1)) return;
    if (mem<uint32_t>(server_ps(player), 0xc) & 0x3000000) {  // no gun of their own in hand: with its largest gun that factor is 1
      auto find = reinterpret_cast<uintptr_t (*)(const char*)>(va(0x14026bdf0));
      if (find("ac130_player_num") && reinterpret_cast<int (*)(const char*)>(va(0x14026c010))("ac130_player_num") == player) return;
    }
    v = &now, was = now;
    now = set = float(g_pads[player].fov) + 0.01f;
    g_fovSet = v;
  }
  ~OwnFov() {
    if (v) *v = was, g_fovSet = nullptr;
  }
};
void hook_active_frame(int lc, int a, int b) {  // 0x1400d58fa
  g_drawThread = GetCurrentThreadId();
  auto frame = reinterpret_cast<void (*)(int, int, int)>(va(0x1400bca00));
#ifdef MW2SS_TEST
  const Timed t(0);
  g_popPictures++;
#endif
  g_pass = 0;
  const bool p2 = g_views > 1 && two_players() && (g_cg2 || g_ps2New);
  g_split = p2;
  if (!p2) {
    if (g_cg2) p2_forget();
    return frame(lc, a, b);
  }
  if (!g_cg2) p2_begin();
  g_halves = true;
  g_soundsDue = false;
  // Player 2's shots are played from their own state below, not from the body as well.
  at<int>(0x140441070 + 0x1a8 + 0x194) = at<int>(0x140441070 + 0x1a8 + 0x170);
  p2_gun_keep();  // nor those of a mounted gun
  g_p2HitCount = g_bulletCount = 0;
  {
    const OwnFov own(0);
#ifdef MW2SS_TEST
    const Timed t(1);
#endif
    frame(lc, a, b);
  }
  // The list of 2D commands of a view ends with a zero that the game writes once per picture. Without one here the upper half
  // went on with player 2's list: their scope, damage and hints showed in both halves.
  reinterpret_cast<void (*)()>(va(0x14000c800))();

  // Helpers still work on the first half (skins, effects) with pointers into the client game: let them finish. All of them: the test the
  // game mostly uses (0x140030930) leaves out the physics of the effects, and debris was moved while the second half changed it.
  reinterpret_cast<void (*)(uintptr_t)>(va(0x1400301e0))(va(g_try & 128 ? 0x140030930 : 0x140030960));
  // All models of the first half are still listed, player 2's own body among them. The second half lists everything again.
  if (!(g_try & 16)) reinterpret_cast<void (*)()>(va(0x140007b60))();
  uint8_t* k = g_keepWas;
  for (const Region& r : kKeep) memcpy(k, reinterpret_cast<void*>(va(r.at)), r.size), k += r.size;
  const int time = at<int>(0x140422434), step = at<int>(0x140422430);
  const float between = at<float>(0x14042242c);
  const uintptr_t snaps[2] = {at<uintptr_t>(0x14040cac0), at<uintptr_t>(0x14040cac8)};
  g_newSnapWas = at<int>(0x14051debc);
  for (int i = 0; i < 2; i++) memcpy(g_slotsWas[i], reinterpret_cast<void*>(va(kSlots + i * kSlotSize)), 12);
  bool roles = false;
  for (const DWORD t = GetTickCount(); !(roles = TryEnterCriticalSection(&g_roles)) && GetTickCount() - t < 60;) SwitchToThread();
  g_rolesHeld = roles;
  share_weapons();
  swap_own();
  g_inP2 = true;
  g_pass = 1;
  // As on the computer of a co-op guest: slot 1 is the player at this machine, slot 0 the one far away.
  at<int>(kSlots) = 1;
  at<int>(kSlots + kSlotSize) = 2;
  at<int>(kSlots + kSlotSize + 8) = 0;
  at<int>(0x14051debc) = 0;  // events of the entities: once, in the first half

  at<float>(0x140533d08) = at<float>(0x140533d0c) = 0;  // player 1's limits; written again (0x1400c99a0) only while player 2 is stunned
  p2_snapshot(time, step, between, snaps);
  p2_boost(time);
  memcpy(g_shakesP2, reinterpret_cast<void*>(va(0x1403efcf0)), sizeof g_shakesP2);
  {
    const OwnFov own(1);
#ifdef MW2SS_TEST
    const Timed t(2);
#endif
    frame(0, 0, 0);
  }
  p2_boost_end(time);
  g_p2Zoom = at<float>(0x140533d04);  // 0x1400941b0 has just written it; p2_put_back brings player 1's back
  g_p2Most[0] = at<float>(0x140533d08), g_p2Most[1] = at<float>(0x140533d0c);
  {  // where the gun points: 0x1400941b0 has just put it into the next command
    const float pitch = norm180(at<float>(0x140533cf0) - at<float>(0x140422548)), yaw = norm180(at<float>(0x140533cf4) - at<float>(0x14042254c));
    const bool sane = fabsf(pitch) < 20 && fabsf(yaw) < 20 && fabsf(at<float>(0x140533cf8)) + fabsf(at<float>(0x140533cfc)) + fabsf(at<float>(0x140533d00)) < 60;
    g_p2Sway[0] = sane ? pitch : 0;
    g_p2Sway[1] = sane ? yaw : 0;
    for (int i = 0; i < 3; i++) g_p2Sway[2 + i] = sane ? at<float>(0x140533cf8 + i * 4) : 0;
  }
  reinterpret_cast<void (*)(uintptr_t)>(va(0x1400301e0))(va(0x140030930));

  p2_put_back();
  g_halves = false;
  if (g_soundsDue || at<int>(0x14410fc80)) {  // the game's own mark for "still to do": it would be a second time
    at<int>(0x14410fc80) = 0;
    hook_sound_update();
  }
  // Skeletons are kept relative to the eye they were made for: the next one to ask (aim assist) makes them anew.
  reinterpret_cast<void (*)()>(va(0x1400d4a10))();
}

// Steps inside 0x1400bca00 that must happen once per frame: skipped in player 2's half.
template <uintptr_t Fn> void hook_once(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d) {
  if (!g_inP2) reinterpret_cast<void (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t)>(va(Fn))(a, b, c, d);
}
void hook_entity_anims(uintptr_t object, uint8_t notify) {  // the animations move on by the time of the frame: once
  if (!g_inP2) reinterpret_cast<void (*)(uintptr_t, uint8_t)>(va(0x14009d8b0))(object, notify);
}
void hook_listener(int lc, int ent, uintptr_t pos, uintptr_t axis, float* vel) {
  if (g_inP2) return second_ear(ent, pos, axis, vel);
  reinterpret_cast<void (*)(int, int, uintptr_t, uintptr_t, float*)>(va(0x14023db90))(lc, ent, pos, axis, vel);
}
// Many scripts only know "level.player", the first player: near player 2 alone soldiers said nothing, a passing tank did not shake the
// controller, bodies vanished before their eyes. The text of a script passes here before it is read. What is put in are functions the
// scripts have already (maps\_utility), each fragment is taken where it stands, and a script without it stays as it is.
const char* const kBoth[][2] = {
    // shouting and calling out: only within some distance of a player
    {"Distance( level.player.origin, self.origin ) > level.bcs_maxTalkingDistFromPlayer", "Distance( get_closest_player( self.origin ).origin, self.origin ) > level.bcs_maxTalkingDistFromPlayer"},
    {"Distance( level.player.origin, burster.origin ) > anim.fbt_desiredDistMax", "Distance( get_closest_player( burster.origin ).origin, burster.origin ) > anim.fbt_desiredDistMax"},
    {"if( Distance( self.origin, level.player.origin ) < 1024 )", "if( Distance( self.origin, get_closest_player( self.origin ).origin ) < 1024 )"},
    {"if ( distance( grenade.origin, level.player.origin ) < 512 )", "if ( distance( grenade.origin, get_closest_player( grenade.origin ).origin ) < 512 )"},
    // the last grenade of a dying soldier not right beside a player; bodies and helmets do not vanish while a player is near or looks
    {"if ( distance( self.origin, level.player.origin ) < 175 )", "if ( distance( self.origin, maps\\_utility::get_closest_player( self.origin ).origin ) < 175 )"},
    {"if ( distanceSquared( self.origin, level.player.origin ) > 512 * 512 )", "if ( distanceSquared( self.origin, get_closest_player( self.origin ).origin ) > 512 * 512 )"},
    {"if ( !within_fov( level.player.origin, level.player.angles, self.origin, DEATH_DELETE_FOV ) )",
     "if ( !within_fov( level.player.origin, level.player.angles, self.origin, DEATH_DELETE_FOV ) && !within_fov( level.players[ level.players.size - 1 ].origin, level.players[ level.players.size - 1 ].angles, "
     "self.origin, DEATH_DELETE_FOV ) )"},
    {"self.attacker == level.player && damageType == \"melee\"", "isPlayer( self.attacker ) && damageType == \"melee\""},
    // shaking and rumble
    {"while ( level.player IsTouching( areatrigger ) && self.rumbleon", "while ( any_players_istouching( areatrigger ) && self.rumbleon"},
    {"if ( DistanceSquared( self.origin, level.player.origin ) > 9000000 )", "if ( DistanceSquared( self.origin, get_closest_player( self.origin ).origin ) > 9000000 )"},
    {"level.player PlayRumbleOnEntity( self.v[ \"rumble\" ] );", "foreach ( player in level.players ) player PlayRumbleOnEntity( self.v[ \"rumble\" ] );"},
    // the first rockets miss a player, and the first seconds in the showers are safe
    {"if ( guy.enemy != level.player )", "if ( !isPlayer( guy.enemy ) )"},
    {"thread rpgPlayerRepulsor_create();", "thread rpgPlayerRepulsor_create( guy.enemy );"},
    {"rpgPlayerRepulsor_create()", "rpgPlayerRepulsor_create( player )"},
    {"Missile_CreateRepulsorEnt( level.player, 5000, 800 )", "Missile_CreateRepulsorEnt( player, 5000, 800 )"},
    {"level.player delayThread( 6, maps\\_gameskill::update_player_attacker_accuracy );",
     "foreach ( player in level.players ) { player.attackeraccuracy = 0; player delayThread( 6, maps\\_gameskill::update_player_attacker_accuracy ); }"},
    // whom soldiers go for, and soldiers who only come while a player is in their area
    {"level.player setthreatbiasgroup( \"player\" );", "foreach ( player in level.players ) player setthreatbiasgroup( \"player\" );"},
    {"while ( requires_player && !level.player isTouching( trigger ) )", "while ( requires_player && !any_players_istouching( trigger ) )"},
    {"while ( !level.player isTouching( trigger ) )", "while ( !any_players_istouching( trigger ) )"},
};
char* hook_script_text(uintptr_t name, const char* file, uintptr_t where, int kind) {  // calls of 0x140217950
  static char* mine = nullptr;  // read to its end before the next one is asked for
  char* const text = reinterpret_cast<char* (*)(uintptr_t, const char*, uintptr_t, int)>(va(0x140217950))(name, file, where, kind);
  if (!text || !g_local || !strstr(text, "level.player")) return text;
#ifdef MW2SS_TEST
  if (g_try & 512) return text;  // "!try 512" before the start: as in the game
#endif
  char* now = text;
  int changed = 0;
  for (const auto& b : kBoth) {
    const size_t was = strlen(b[0]), is = strlen(b[1]);
    for (size_t from = 0;;) {
      const char* const p = strstr(now + from, b[0]);
      if (!p) break;
      const size_t before = p - now, rest = strlen(p + was) + 1;
      char* const made = static_cast<char*>(malloc(before + is + rest));
      if (!made) break;
      memcpy(made, now, before);
      memcpy(made + before, b[1], is);
      memcpy(made + before + is, p + was, rest);
      if (now != text) free(now);
      now = made, from = before + is, changed++;
    }
  }
  if (!changed) return text;
  free(mine);
  mine = now;
  logf("script %.60s: %d places for both players", file, changed);
  return mine;
}
// Scripts wait for a spoken line to end. How long it takes is told to the server ("sl"), in co-op by the one of the two computers the
// line belongs to. Here is only one: a line of the other's was never told, and every line of the radio after it waited for good.
void hook_sound_length(uint64_t line, uint16_t ms, int always, int whose) {  // calls of 0x1400a91e0
#ifdef MW2SS_TEST
  static int told = 0;
  if (told < 200) told++, logf("sound length: %d, %d ms, always %d, whose %d%s", int(line), ms, always, whose, whose && !always ? " (was not told)" : "");
#endif
  reinterpret_cast<void (*)(uint64_t, uint16_t, int, int)>(va(0x1400a91e0))(line, ms, g_local ? 1 : always, whose);
}
void hook_reverb_off(int channel, int fade) {
  if (!g_inP2) reinterpret_cast<void (*)(int, int)>(va(0x1402381a0))(channel, fade);
}
void hook_reverb(int channel, uintptr_t room, float dry, float wet, uintptr_t flags) {
  if (!g_inP2) reinterpret_cast<void (*)(int, uintptr_t, float, float, uintptr_t)>(va(0x14023d140))(channel, room, dry, wet, flags);
}
bool g_p1Stunned = false;
uintptr_t g_p1Ringing = 0;  // the loop asked for in player 1's half of this picture
void hook_shellshock(uintptr_t lc, uintptr_t kind, int start, int length) {  // 0x1400bcbdc
  const bool over = !start || at<int>(0x14051dca8) - start >= length;
  if (!g_inP2) g_p1Stunned = !over, g_p1Ringing = 0;
  if (g_inP2 && (!start || !kind || (over && g_p1Stunned))) {  // not stunned: leave player 1's sound alone
    at<float>(0x14043b5b8) = 1.0f;
    at<int>(0x14043b5bc) = at<int>(0x14043b5c0) = at<int>(0x14043b5c4) = at<int>(0x14043b5d0) = 0;
    return;
  }
  reinterpret_cast<void (*)(uintptr_t, uintptr_t, int, int)>(va(0x1400b7a20))(lc, kind, start, length);
}

// The ringing belongs to nobody (entity 0x7ff). On a channel with one sound per entity two different ones would stop each other in every
// picture, and the closing sound of one player the ringing of the other: player 2's then belong to the world (0x7fe).
uint32_t hook_ringing(uintptr_t alias, uintptr_t alias2, float mix, float volume, uint32_t ent, const float* place, uint32_t from, uint32_t how) {  // 0x1400b7f61
  if (!g_inP2) g_p1Ringing = alias;
  else if (g_p1Ringing && alias && strcmp(mem<const char*>(g_p1Ringing, 0), mem<const char*>(alias, 0))) ent = 0x7fe;
  return reinterpret_cast<uint32_t (*)(uintptr_t, uintptr_t, float, float, uint32_t, const float*, uint32_t, uint32_t)>(va(0x14023a060))(alias, alias2, mix, volume, ent, place, from, how);
}
uint32_t hook_ringing_end(uintptr_t alias, uint32_t ent, const float* place, uint32_t from, uint32_t how) {  // 0x1400b7fd5
  return reinterpret_cast<uint32_t (*)(uintptr_t, uint32_t, const float*, uint32_t, uint32_t)>(va(0x14023a880))(alias, g_inP2 && g_p1Ringing ? 0x7fe : ent, place, from, how);
}

// The commands a view looks at (0x1400ca200 the last number, 0x1400ca300 one of them): player 2's own in their half.
UserCmd g_p2Cmds[128];
int g_p2CmdLast = 0;
void p2_push_cmd(const UserCmd& c) {
  if (g_p2CmdLast && g_p2Cmds[g_p2CmdLast & 127].serverTime > c.serverTime) g_p2CmdLast = 0;  // a restart
  if (!g_p2CmdLast || g_p2Cmds[g_p2CmdLast & 127].serverTime != c.serverTime) g_p2CmdLast++;
  g_p2Cmds[g_p2CmdLast & 127] = c;
}
int hook_cmd_last(int lc) { return g_inP2 ? g_p2CmdLast : at<int>(0x140535d20 + uintptr_t(lc) * 0xce9c); }
uint64_t hook_cmd_get(int lc, int n, UserCmd* out) {
  const int last = hook_cmd_last(lc);
  if (n > last || n <= last - 128 || n <= 0) {
    if (g_inP2) memset(out, 0, sizeof *out);
    return 0;
  }
  memcpy(out, g_inP2 ? &g_p2Cmds[n & 127] : reinterpret_cast<UserCmd*>(va(0x140533d20 + uintptr_t(lc) * 0xce9c + (n & 127) * 0x40)), 0x40);
  return 1;
}

// ---- the HUD of each half ----
// 0x140006356 draws the HUD from inside the renderer, once per view. All of it is placed by the structure at 0x1405e0c60:
// [0] [1] pixels per unit, [2] [3] the same for things that fill the picture, [4] [5] the reverse, [8] [9] width and height,
// [0xa..0xd] [0x12..0x15] the safe edges in units, [0xe..0x11] [0x16..0x19] in pixels, [0x1a] left edge of the 4:3 area.
// Made for half the height alone everything is half as big: texts are drawn larger by g_hudScale, the crosshair, the scope
// and what fills the picture are not.
float g_hudScale = 1.3f;  // "!hud 1.3"
float hud_scale() { return side_by_side() ? g_hudScale / 2 : classic() ? g_hudScale * 1.2f : g_hudScale; }  // of a half's height: texts are as large as one above the other
void hud_place(float scale) {
  float* const p = &at<float>(0x1405e0c60);
  const Half half = half_on_screen(g_pass);
  const float w = float(half.w), h = float(half.h);
  // narrow edges instead of the safe area of a TV, whose settings are only changed for this calculation
  float *safe[4], was[4];
  for (int i = 0; i < 4; i++) {
    static const uintptr_t dvars[4] = {0x1405e0b60, 0x1405e0b68, 0x1405e0b70, 0x1405e0b78};  // horizontal, vertical, twice
    safe[i] = reinterpret_cast<float*>(at<uintptr_t>(dvars[i]) + 0x10);
    was[i] = *safe[i];
    *safe[i] = 1.f - 2.f * (i & 1 ? 16.f : 24.f) * (at<int>(0x140548c00) / 720.f) / (i & 1 ? h : w);
  }
  reinterpret_cast<void (*)(float*, float, float, float, float, int, int)>(va(0x1400db0b0))(p, 0, 0, w, h, int(w), int(h));
  for (int i = 0; i < 4; i++) *safe[i] = was[i];
  if (side_by_side() && p[0] < p[1]) {  // narrower than 4:3 the game squeezes everything: scopes were eggs
    const float by = p[1] / p[0];
    p[0] = p[1], p[4] = p[5];
    for (const int i : {0xa, 0xc, 0x12, 0x14}) p[i] /= by;  // left and right edge
  }
  if (classic()) {  // the edges on the right and below, as measured in a video of the console: the upper picture ends inside the screen and needs hardly any
    const float inch = float(at<int>(0x140548c00)) / 1080, right = (half.y ? -55.f : 10.f) * inch, down = (half.y ? 6.f : 30.f) * inch;
    for (const int i : {0x10, 0x18}) p[i] += right, p[i + 1] += down;
    for (const int i : {0xc, 0x14}) p[i] += right / p[0], p[i + 1] += down / p[1];
  }
  p[0] *= scale;
  p[1] *= scale;
  for (const int i : {4, 5, 0xa, 0xb, 0xc, 0xd, 0x12, 0x13, 0x14, 0x15}) p[i] /= scale;
  const float left = (w - 640.f * p[0]) / 2;
  p[0x1a] = left > 0 || side_by_side() ? left : 0;
}
// The d-pad lies far below the middle: with larger texts in half the height its lower part was outside the picture. Up by what is missing.
float g_dpadUp = 0;
float dpad_missing(const float* rect) {  // x, y, w, h, then the alignments as bytes: 2 middle, 3 bottom
  const int from = reinterpret_cast<const uint8_t*>(rect)[0x11];
  const float room = from == 2 ? 240.f / hud_scale() - 6 : from == 3 ? 0.f : 480.f / hud_scale() - 6;
#ifdef MW2SS_TEST
  static int told = 0;
  if (told++ < 3) logf("DPAD: %.0f %.0f, %.0f x %.0f, from %d %d", rect[0], rect[1], rect[2], rect[3], reinterpret_cast<const uint8_t*>(rect)[0x10], from);
#endif
  return fmaxf(0, rect[1] + rect[3] - room);
}
void hook_dpad(int lc, float* rect, void* rgba, void* material) {  // 0x1400af7fd
  float r[5];
  memcpy(r, rect, sizeof r);
  g_dpadUp = g_split ? dpad_missing(rect) : 0;
  r[1] -= g_dpadUp;
  reinterpret_cast<void (*)(int, float*, void*, void*)>(va(0x14008ba40))(lc, r, rgba, material);
}
// As on the consoles: a cross, and what each direction brings around it. The PC game has only a row of pictures, for the number keys.
bool glyph_draw(char id, float x, float y, float w, float h, float alpha);
void hook_dpad_slot(int lc, float* rect, float x, float y, uint64_t slot, uint64_t rgba, uint64_t b, uint64_t c, uint64_t d, uint64_t e) {
  // Measured in a video of the console, in lines of 1080: the cross 64 wide, the pictures 54 (they have a wide rim) and 50 beside, 44 above its middle.
  const float* const p = &at<float>(0x1405e0c60);
  const float inch = float(at<int>(0x140548c00)) / 1080;
  const float line = inch / p[0] / (classic() ? 1.f : 1.2f), kArm = 32 * line, kPic = 54 * line;  // one of these lines in units
  // the middle of the cross, from the middle of the bottom edge
  const float kX = (p[8] / 2 - (classic() ? 108 : 106) * inch) / p[0], kY = -(classic() ? 65 : 55) * inch / p[1];  // inside the arc of the compass
  const int n = int(slot & 3);  // up, down, left, right
  float r[5];
  memcpy(r, rect, sizeof r);
  if (g_split && g_pads[g_inP2 ? 1 : 0].on) {
    r[0] = kX - kPic / 2 + (n == 2 ? -1 : n == 3 ? 1 : 0) * 50 * line;
    r[1] = kY - kPic / 2 + (n == 0 ? -44 : n == 1 ? 44 : 3) * line;
    r[2] = r[3] = kPic;
    float size;  // the number, 22 beside the middle of its picture and 16 high
    memcpy(&size, &c, sizeof size);
    size *= 1.63f;
    memcpy(&c, &size, sizeof size);
    x += 1 - 5 * line, y += 8.5f - 19 * line;
    reinterpret_cast<uint8_t*>(r)[0x10] = 2, reinterpret_cast<uint8_t*>(r)[0x11] = 3;
    bool any = false;
    for (int i = 0; i < 4; i++) any |= reinterpret_cast<uint8_t (*)(int, uint32_t)>(va(0x14008b280))(lc, i) != 0;  // as for the game's own: a used up weapon is none
    if (at<uint32_t>(kPs + 0xc) & 0x3000000) any = false;  // in the AC-130 or behind the helicopter's gun there is nothing to choose
    if (n == 0 && any) {
      auto place = reinterpret_cast<uintptr_t (*)(int)>(va(0x1400daf10))(lc);
      const float* fade = reinterpret_cast<const float*>(rgba);
      float q[4] = {kX - kArm, kY - kArm, kArm * 2, kArm * 2};  // the D-pad of this player's own pad
      reinterpret_cast<void (*)(uintptr_t, float*, float*, float*, float*, int, int)>(va(0x1400da670))(place, q, q + 1, q + 2, q + 3, 2, 3);
      glyph_draw('H', q[0], q[1], q[2], q[3], (fade ? fade[3] : 1.f) * 0.9f);
    }
  } else if (g_split) {
    r[1] -= dpad_missing(rect);  // drawn without the cross behind them
  }
  reinterpret_cast<void (*)(int, float*, float, float, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t)>(va(0x14008b5a0))(lc, r, x, y, slot, rgba, b, c, d, e);
}
// The figure that crouches or lies down (0x1400addf0). Its place is free on the PC, where the d-pad is a row of pictures; here it lay on the cross. So left of the compass's arc, above the weapon's name.
void hook_stance(int lc, const float* rect, uint64_t rgba, uint64_t font, uint64_t scale, uint64_t style) {  // 0x1400af128
  float r[5];
  memcpy(r, rect, sizeof r);
  if (g_split && g_pads[g_inP2 ? 1 : 0].on) {
    const float* const p = &at<float>(0x1405e0c60);
    const float inch = float(at<int>(0x140548c00)) / 1080, line = inch / p[0] / (classic() ? 1.f : 1.2f);  // as for the d-pad
    r[0] = (p[8] / 2 - (classic() ? 108 : 106) * inch) / p[0] - 115 * line - fabsf(r[2]) / 2;  // less than nothing: the picture is mirrored
    r[1] = -(classic() ? 65 : 55) * inch / p[1] - 92 * line - fabsf(r[3]) / 2;
    reinterpret_cast<uint8_t*>(r)[0x10] = 2, reinterpret_cast<uint8_t*>(r)[0x11] = 3;
  }
  reinterpret_cast<void (*)(int, const float*, uint64_t, uint64_t, uint64_t, uint64_t)>(va(0x1400addf0))(lc, r, rgba, font, scale, style);
}
void hook_draw_hud(int lc) {
  static uintptr_t show = 0;  // the menus of the HUD ask for this setting by its name
  if (!show) show = reinterpret_cast<uintptr_t (*)(const char*)>(va(0x14026bdf0))("hud_drawHUD");
  const uint8_t was = show ? mem<uint8_t>(show, 0x10) : 0;
  if (g_split && g_inP2 && show && (g_p2Hud >= 0 || g_p1HudOwn)) mem<uint8_t>(show, 0x10) = g_p2Hud != 0;
  if (g_split) hud_place(hud_scale());
  reinterpret_cast<void (*)(int)>(va(0x140093ac0))(lc);
  if (show) mem<uint8_t>(show, 0x10) = was;
  if (g_split) reinterpret_cast<void (*)()>(va(0x1400db060))();  // the whole screen again: the game's own call
}
// Texts of the missions. The column of letters at the right edge of the AC-130 picture has 12 lines, of which 10 fit in a half: it ends
// at the last empty line before the edge, which is the shorter column the consoles show. A text above the upper edge (title of the
// Predator, cut from hud_size 132 on) moves down to it.
void hook_hud_text(int lc, char* text, const int* elem, float* layout) {  // 0x1400a3ed1, 0x1400a3f2f
  float &top = layout[1];
  const float line = layout[0x89], end = float(half_on_screen(g_pass).h);
  if (g_split && line > 0) {
    if (top < 0) top = 0;
    char *gap = nullptr, *last = nullptr;
    float bottom = top + line;
    for (char* c = text; *c; c++) {
      if (*c != '\n') continue;
      if (c[1] == '\n') gap = c;
      if ((bottom += line) > end) {
        if (gap || last) *(gap ? gap : last) = 0;
        break;
      }
      last = c;
    }
  }
  reinterpret_cast<void (*)(int, char*, const int*, float*)>(va(0x1400a39c0))(lc, text, elem, layout);
}
// Crosshair with the scope (480 units high: exactly the half), and the grenade arrows around it.
template <uintptr_t Fn> void hook_hud_centre(int lc) {
  if (g_split) hud_place(1.f);
  reinterpret_cast<void (*)(int)>(va(Fn))(lc);
  if (g_split) hud_place(hud_scale());
}
// Message windows: 0 notices, 1 bold ones, 2 what people say. That is the same for both: once, at the bottom of the screen.
constexpr float kSubtitles = 0.76f;  // of the size in the normal game
struct Said {
  bool due;
  int lc, x, y, alignX, alignY;
  void* font;
  float scale, colour[4];
  int style, align, mode;
} g_said = {};
void hook_messages(int lc, int window, int x, int y, int alignX, int alignY, void* font, float scale, const float* colour, int style, int align, int mode) {  // 0x1402551a3
  if (g_split && window == 2) {
    if (side_by_side()) {  // once, across both halves: hook_after_halves draws it
      g_said = {true, lc, x, y, alignX, alignY, font, scale * kSubtitles, {colour[0], colour[1], colour[2], colour[3]}, style, align, mode};
      return;
    }
    if (g_pass == (g_place & 1)) return;
    scale *= kSubtitles * 2.f / hud_scale();
  }
  reinterpret_cast<void (*)(int, int, int, int, int, int, void*, float, const float*, int, int, int)>(va(0x1400cb4f0))(
      lc, window, x, y, alignX, alignY, font, scale, colour, style, align, mode);
}
void draw_said() {  // side by side: what people say, in the middle of the screen and above the ammo
  if (!g_said.due) return;
  g_said.due = false;
  if (!g_split || at<int>(0x140533cb8) != 6) return;
  reinterpret_cast<void (*)()>(va(0x1400db060))();  // the layout of the whole screen
  reinterpret_cast<void (*)(int, int, int, int, int, int, void*, float, const float*, int, int, int)>(va(0x1400cb4f0))(
      g_said.lc, 2, g_said.x, g_said.y - 34, g_said.alignX, g_said.alignY, g_said.font, g_said.scale, g_said.colour, g_said.style, g_said.align, g_said.mode);
}
void hook_subtitle(int lc, const char* text, int ms, int width) {  // 0x1400a9719: smaller letters, longer lines
  reinterpret_cast<void (*)(int, const char*, int, int)>(va(0x1400ca810))(lc, text, ms, g_split && width == 320 ? 443 : width);
}

void hook_bodies(int lc) {  // 0x1400bcc9c
#ifdef MW2SS_TEST
  static int said = 0;
  if (g_inP2 && said++ < 3)
    for (int i = 0; i < 2; i++) logf("body %d: %.0f %.0f %.0f flags %x eflags %x", i, at<float>(0x140441088 + i * 0x1a8), at<float>(0x14044108c + i * 0x1a8), at<float>(0x140441090 + i * 0x1a8), at<uint32_t>(0x1404411fc + i * 0x1a8), at<uint32_t>(0x14044115c + i * 0x1a8));
#endif
  if (g_inP2) p2_other_events();
  if (g_try & (g_inP2 ? 1 : 2)) return;
  reinterpret_cast<void (*)(int)>(va(0x1400b0680))(lc);
}
void hook_own_things(uint32_t player) {  // 0x1400bcc3f
  if (g_inP2 && (g_try & 4)) player = 0;
  if (g_inP2 && (g_try & 8)) return;
  reinterpret_cast<void (*)(uint32_t)>(va(0x1400030d0))(player);
}
// Effects fixed to the gun in hand (object numbers 0x800, 0x801) are moved while player 1's half is built, when these numbers
// mean player 1's gun. Player 2's start where the tag of their gun is now and stay there.
void hook_gun_effect(uintptr_t fx, uint32_t object, uint32_t tag) {  // calls of 0x1400a1990
  if (!g_inP2 || object < 0x800 || object > 0x801) return reinterpret_cast<void (*)(uintptr_t, uint32_t, uint32_t)>(va(0x1400a1990))(fx, object, tag);
  const uintptr_t gun = reinterpret_cast<uintptr_t (*)(int, int)>(va(0x1401fece0))(int(object), 0);
  float axis[9], at3[3];
  if (!gun || !fx || !reinterpret_cast<uint8_t (*)(uintptr_t, uintptr_t, uint32_t, float*, float*)>(va(0x14009d610))(va(object & 1 ? 0x14043b688 : 0x14043b618), gun, tag, axis, at3)) return;
  reinterpret_cast<void (*)(int, uintptr_t, int, float*, float*, uint32_t, uint8_t)>(va(0x14011a150))(0, fx, at<int>(0x14051dca8), at3, axis, 0x7ff, 0);
}
// ---- Controller buttons as pictures ----
// Anywhere in a text, "\x01" and a letter stand for a button. The game's text drawing (0x14000d0f0) and measuring
// (0x140009b30) are hooked: they leave room for it, and it is drawn there (glyphs.h).
//   PlayStation: a cross, b circle, c square, d triangle; Xbox: A B C(X) D(Y)
//   e L1, f R1, g L2, h R2, i LB, j RB, k LT, l RT, m L3, n R3, u/v/w/x D-pad up/down/left/right, y Create, z Back
void ui_rect(float x, float y, float w, float h, const float* rgba);
void ui_text(const char* s, float x, float y, float scale, const float* rgba);
bool detour(uintptr_t fn, const uint8_t* expect, size_t n, void* hook, void** original) {  // the first n bytes: whole instructions, no rip-relative ones
  auto p = reinterpret_cast<uint8_t*>(va(fn));
  if (memcmp(p, expect, n) || !g_stubs || g_stubUsed + 64 > 0x1000) return false;
  auto jump = [](uint8_t* at, uintptr_t to) {
    const uint8_t jmp[6] = {0xFF, 0x25, 0, 0, 0, 0};
    memcpy(at, jmp, 6);
    memcpy(at + 6, &to, 8);
  };
  uint8_t *old = g_stubs + g_stubUsed, *stub = old + 48;
  g_stubUsed += 64;
  memcpy(old, p, n);
  jump(old + n, uintptr_t(p) + n);
  jump(stub, uintptr_t(hook));
  *original = old;  // before the jump: the game may call it at once
  const int32_t rel = int32_t(intptr_t(stub) - (intptr_t(p) + 5));
  DWORD was;
  VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &was);
  p[0] = 0xE9;
  memcpy(p + 1, &rel, 4);
  for (size_t i = 5; i < n; i++) p[i] = 0x90;
  VirtualProtect(p, n, was, &was);
  FlushInstructionCache(GetCurrentProcess(), p, n);
  return true;
}
#define GLYPH_TABLE 0
#define GLYPH_MATERIAL 0x98
#define GLYPH_IMAGE 0x80
#define GLYPH_TEXTURE 0
#define GLYPH_ENTRY_IMAGE 8
#define GLYPH_FONTS {{"fonts/bigFont", 26, true}, {"fonts/extraBigFont", 26, true}, {"fonts/smallFont", 16, false}, {"fonts/boldFont", 21, false}, {"fonts/normalFont", 21, false}, {"fonts/objectiveFont", 21, false}, {"fonts/hudBigFont", 22, true}, {"fonts/hudSmallFont", 13, false}}
#define GLYPH_L1 GlyphBox{32, 18, 32}
#ifdef MW2SS_TEST
#define GLYPH_TEST
#endif
const void* glyph_like() { return at<void*>(0x140548c28); }
void glyph_quad(float x, float y, float w, float h, const float* c, void* material) {
  reinterpret_cast<void (*)(float, float, float, float, float, float, float, float, const float*, void*)>(va(0x14000cd20))(x, y, w, h, 0, 0, 1, 1, c, material);
}
bool glyph_pad_ps() { return is_ps(g_inP2 ? g_pads[1] : g_pads[0].on ? g_pads[0] : g_pads[1]); }  // of the player whose half is being drawn
void capital_place(void* font, float* middle, float* height) {  // where the font draws its capitals, from the line
  const uintptr_t glyph = mem<uintptr_t>(uintptr_t(font), 0x20) + ('B' - 0x20) * 0x18;
  *height = mem<uint8_t>(glyph, 6);
  *middle = mem<int8_t>(glyph, 3) + *height / 2;
}
#include "glyphs.h"
float line_in(float top, float high, float scale) {  // where the line of a text has to be for its capitals to stand in the middle
  void* const font = at<void*>(0x141a3aae8);
  float middle = 0, tall = 0;
  if (font) capital_place(font, &middle, &tall);
  return top + high / 2 - middle * scale;
}

using RawText_t = void* (*)(const char* s, int max, void* font, float x, float y, float sx, float sy, float rot, const float* rgba, int style, int cursor, char cursorChar);
using RawWidth_t = int (*)(const char* s, int max, void* font);
RawText_t g_origText = nullptr;
RawWidth_t g_origWidth = nullptr;
float button_room(char id, void* font) { return glyph_box(id, font).room; }
const char* button_mark(const char* name, bool ps);
// "Back - ESC" in the game's menus: with a controller in player 1's hands the button that does the same (B is sent as ESC).
bool end_screen_up();
const char* menu_text(const char* s, char (&own)[256]) {
  const bool end = s && strstr(s, "ESC") && end_screen_up();  // there it does nothing (hook_menu_key), so nothing is named
  if (!s || (!g_pads[0].on && !end)) return s;
  if (!game_menu_input()) {  // the hints of the campaign for hook_key_down; they name no command
    if (g_local) return s;
    for (const char* mouse : {"Left Mouse", "Right Mouse"})
      if (const char* m = strstr(s, mouse); m && strlen(s) < 200) {
        snprintf(own, sizeof own, "%.*s%s%s", int(m - s), s, button_mark(*mouse == 'L' ? "LT" : "RT", is_ps(g_pads[0])), m + strlen(mouse));
        return own;
      }
    return s;
  }
  size_t n = strlen(s);
  if (n < 3 || n > 200) return s;
  const char* tail = s + n;  // "Back ^0- ^3ESC^7": colours behind it stay
  while (n > 3 && (s[n - 1] == ' ' || (s[n - 2] == '^' && isdigit(static_cast<unsigned char>(s[n - 1]))))) n -= s[n - 1] == ' ' ? 1 : 2, tail = s + n;
  if (strncmp(s + n - 3, "ESC", 3)) return s;
  if (n > 3 && isalpha(static_cast<unsigned char>(s[n - 4]))) return s;  // the end of another word
  if (end) {
    n -= 3;
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '-' || (n > 1 && s[n - 2] == '^'))) n -= s[n - 1] == ' ' || s[n - 1] == '-' ? 1 : 2;
    snprintf(own, sizeof own, "%.*s", n ? int(n) : 1, n ? s : " ");
    return own;
  }
  snprintf(own, sizeof own, "%.*s%s%s", int(n - 3), s, button_mark("B", is_ps(g_pads[0])), tail);
  return own;
}
int hook_text_width(const char* s, int max, void* font) {  // 0x140009b30
  char own[256];
  s = menu_text(s, own);
  if (!s || !strchr(s, '\x01')) return g_origWidth(s, max, font);
  const GlyphHint hint(s);
  char part[512];
  float w = 0;
  while (*s) {
    const char* m = strchr(s, '\x01');
    const size_t n = m ? size_t(m - s) : strlen(s);
    snprintf(part, sizeof part, "%.*s", int(n < 511 ? n : 511), s);
    if (part[0]) w += g_origWidth(part, 0, font);
    if (!m || !m[1]) break;
    w += button_room(m[1], font);
    s = m + 2;
  }
  return int(w + 0.5f);
}
void* hook_text(const char* s, int max, void* font, float x, float y, float sx, float sy, float rot, const float* rgba, int style, int cursor, char cursorChar) {  // 0x14000d0f0
  char own[256];
  s = menu_text(s, own);
  if (!s || !strchr(s, '\x01')) return g_origText(s, max, font, x, y, sx, sy, rot, rgba, style, cursor, cursorChar);
  const GlyphHint hint(s);
  void* cmd = nullptr;
  char part[512], color[3] = "";
  while (*s) {
    const char* m = strchr(s, '\x01');
    const size_t n = m ? size_t(m - s) : strlen(s);
    snprintf(part, sizeof part, "%s%.*s", color, int(n < 500 ? n : 500), s);
    for (size_t i = 0; i + 1 < n; i++)  // the colour goes on after the picture
      if (s[i] == '^' && s[i + 1] >= '0' && s[i + 1] <= '9') color[0] = '^', color[1] = s[i + 1];
    if (n) {
      cmd = g_origText(part, max, font, x, y, sx, sy, rot, rgba, style, -1, 0);
      x += g_origWidth(part, 0, font) * sx;
    }
    if (!m || !m[1]) break;
    const char id = m[1];
    float middle, tall;
    capital_place(font, &middle, &tall);
    const GlyphBox box = glyph_box(id, font);
    const float wide = box.w * sy, high = box.h * sy, left = floorf(x + (box.room * sx - wide) / 2 + 0.5f), top = floorf(y + middle * sy - high / 2 + 0.5f);
    const float alpha = rgba ? rgba[3] : 1.f;
    if (const char* const name = glyph_file(id, glyph_style(id)); !glyph_draw(id, left, top, wide, high, alpha) && name)
      g_origText(name, 0x7fffffff, font, left, y, sx, sy, rot, rgba, style, -1, 0);  // no picture: its name
    x += button_room(id, font) * sx;
    s = m + 2;
  }
  return cmd;
}
const char* button_mark(const char* name, bool ps) {  // the picture for a button's name in words; the name itself without the hooks
  static const struct { const char *name, *ps, *xbox; } marks[] = {
      {"SQUARE", "\x01""c", "\x01""C"}, {"X", "\x01""c", "\x01""C"}, {"CROSS", "\x01""a", "\x01""A"}, {"A", "\x01""a", "\x01""A"},
      {"CIRCLE", "\x01""b", "\x01""B"}, {"B", "\x01""b", "\x01""B"}, {"TRIANGLE", "\x01""d", "\x01""D"}, {"Y", "\x01""d", "\x01""D"},
      {"L1", "\x01""e", "\x01""i"}, {"LB", "\x01""e", "\x01""i"}, {"R1", "\x01""f", "\x01""j"}, {"RB", "\x01""f", "\x01""j"},
      {"L2", "\x01""g", "\x01""k"}, {"LT", "\x01""g", "\x01""k"}, {"R2", "\x01""h", "\x01""l"}, {"RT", "\x01""h", "\x01""l"},
      {"L3", "\x01""m", "\x01""m"}, {"LS", "\x01""m", "\x01""m"}, {"R3", "\x01""n", "\x01""n"}, {"RS", "\x01""n", "\x01""n"},
      {"D-PAD UP", "\x01""u", "\x01""u"}, {"D-PAD DOWN", "\x01""v", "\x01""v"}, {"D-PAD LEFT", "\x01""w", "\x01""w"}, {"D-PAD RIGHT", "\x01""x", "\x01""x"},
      {"CREATE", "\x01""y", "\x01""z"}, {"BACK", "\x01""y", "\x01""z"}};
  if (g_origText && g_origWidth)
    for (const auto& m : marks)
      if (!strcmp(name, m.name)) return ps ? m.ps : m.xbox;
  return name;
}
bool install_buttons() {
  static const uint8_t text[] = {0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7c, 0x24, 0x20}, width[] = {0x48, 0x89, 0x4c, 0x24, 0x08};
  static const uint8_t damaged[7] = {0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x08};
  logf("numbers of the players: %s", detour(0x140167d30, damaged, sizeof damaged, reinterpret_cast<void*>(hook_damage_done), reinterpret_cast<void**>(&g_origDamage)) ? "ok" : "FAILED");
  return detour(0x140009b30, width, sizeof width, reinterpret_cast<void*>(hook_text_width), reinterpret_cast<void**>(&g_origWidth)) &&
         detour(0x14000d0f0, text, sizeof text, reinterpret_cast<void*>(hook_text), reinterpret_cast<void**>(&g_origText));
}

// ---- settings of each player, changed in the pause menu; read by settings_load ----
void settings_save() {
  char path[MAX_PATH + 20];
  snprintf(path, sizeof path, "%smw2ss.cfg", g_dir);
  FILE* f = fopen(path, "w");
  if (!f) return logf("cannot write mw2ss.cfg");
  fputs("# MW2 Split-Screen. Read when the game starts; delete this file for the standard values.\n"
        "# sensitivity 1 to 10, invert and aim_assist 0 or 1, fov 65 to 90, hud_size in percent (50 to 200)\n"
        "# player1_half: 0 top, 1 bottom, 2 left, 3 right, 4 classic top, 5 classic bottom\n", f);
  for (int p = 0; p < 2; p++)
    fprintf(f, "p%d_sensitivity %d\np%d_invert %d\np%d_aim_assist %d\np%d_fov %d\np%d_rumble %d\n", p + 1, g_pads[p].sens, p + 1, g_pads[p].invert, p + 1, g_pads[p].assist, p + 1,
            g_pads[p].fov, p + 1, g_rumble[p]);
  fprintf(f, "hud_size %d\nplayer1_half %d\n", int(g_hudScale * 100 + 0.5f), g_place);
  fclose(f);
}
uintptr_t top_menu();
const char* menu_name(uintptr_t m);
bool pause_menu_up() { return g_split && !*end_popup() && at<int>(0x140533cb8) == 6 && (at<uint32_t>(0x140533cb0) & 0x10); }
bool settings_up() {  // not in the options or the question before quitting
  if (!pause_menu_up()) return false;
  const uintptr_t m = top_menu();
  return m && !strcmp(menu_name(m), "pausedmenu");
}
struct { bool open = false; int row = 0; } g_page;  // "SPLIT-SCREEN"
DWORD g_fovAt = 0;  // when the view was last changed in player 1's pause menu
bool page_open() { return g_page.open; }
bool fov_preview() {
  if (g_page.open && (!g_local || !settings_up())) g_page.open = false;
  if (g_page.open) return true;
  if (g_fovAt && (tick() - g_fovAt > 1500 || !settings_up())) g_fovAt = 0;
  return g_fovAt != 0;
}
void fov_step(Pad& p, int by);
void hud_step(int by);
int hud_shown();
void place_step(int by);
const char* const kPlaceNames[] = {"TOP", "BOTTOM", "LEFT", "RIGHT", "CLASSIC, TOP", "CLASSIC, BOTTOM"};
// The two choices as in the World at War mod: how the screen is shared, and which part is player 1's.
const char* layout_name() { return g_place >= 4 ? "CLASSIC" : g_place >= 2 ? "SIDE BY SIDE" : "TOP AND BOTTOM"; }
const char* side_name() { return g_place == 2 ? "LEFT" : g_place == 3 ? "RIGHT" : g_place & 1 ? "BOTTOM" : "TOP"; }
void layout_step(int by) { g_place = (g_place / 2 + by + 3) % 3 * 2 + (g_place & 1), settings_save(); }
void side_step() { g_place ^= 1, settings_save(); }
constexpr char kPageEntry[] = "so_split_page";
uintptr_t menu_item(uintptr_t menu, int i);
int menu_items(uintptr_t menu);
const char* item_name(uintptr_t item);
// The entry stands under "Quit", as a copy of it with another text. Without split screen the menu gets its own list back.
void pause_entry() {
  alignas(16) static uint8_t entry[0x1e8];
  static uintptr_t items[40], menuOf = 0, was = 0;
  const uintptr_t m = top_menu();
  if (!m || strcmp(menu_name(m), "pausedmenu")) return;
  const bool there = m == menuOf && mem<uintptr_t>(m, 0x168) == reinterpret_cast<uintptr_t>(items);
  if (there == g_local) return;
  if (there) {
    mem<uintptr_t>(m, 0x168) = was;
    mem<int>(m, 0xbc)--;
    if (mem<int>(m, 0xc4) >= mem<int>(m, 0xbc)) mem<int>(m, 0xc4) = -1;
    return;
  }
  const int count = menu_items(m);
  uintptr_t quit = 0;
  for (int i = 0; i < count; i++)
    if (!strcmp(item_name(menu_item(m, i)), "arcade_quit")) quit = menu_item(m, i);
  if (!quit || count >= 39) return;
  memcpy(entry, reinterpret_cast<void*>(quit), sizeof entry);
  const uintptr_t e = reinterpret_cast<uintptr_t>(entry);
  const float height = mem<float>(quit, 0x1c + 12);
  mem<const char*>(e, 0) = kPageEntry;
  mem<const char*>(e, 0xf0) = "Split-Screen";
  mem<float>(e, 0x1c + 4) += height;  // as in add_split_button
  mem<float>(e, 8 + 4) += height;
  mem<uint32_t>(e, 0x50) &= ~3u;
  mem<uint64_t>(e, 0xb8) = 0;
  struct Formula { int what; const void* how; };  // worked out in every picture: 1 is the height on the screen, the others are colours
  static Formula kept[16];
  const auto* formulas = mem<const Formula*>(e, 0x198);
  int n = 0;
  for (int i = 0; formulas && i < mem<int>(e, 0x194) && n < 16; i++)
    if (formulas[i].what != 1) kept[n++] = formulas[i];
  mem<int>(e, 0x194) = n;
  mem<const Formula*>(e, 0x198) = kept;
  was = mem<uintptr_t>(m, 0x168), menuOf = m;
  for (int i = 0; i < count; i++) items[i] = menu_item(m, i);
  items[count] = e;
  mem<uintptr_t>(m, 0x168) = reinterpret_cast<uintptr_t>(items);
  mem<int>(m, 0xbc) = count + 1;
  logf("split-screen entry in the pause menu");
}
void settings_input() {  // once per picture; these buttons do nothing in the game's menus
  pause_entry();
  static WORD was[2] = {};
  bool changed = false;
  const bool up = settings_up() && !g_page.open;
  for (int i = 0; i < 2; i++) {
    Pad& p = g_pads[i];
    const WORD down = p.now.buttons & ~was[i];
    was[i] = p.now.buttons;
    if (!p.on || !up) continue;
    static int triggers[2] = {};
    const int pull = p.now.rt > 100 ? 1 : p.now.lt > 100 ? -1 : 0;
    if (pull && pull != triggers[i]) fov_step(p, pull), g_fovAt = tick(), changed = true;
    triggers[i] = pull;
    if ((down & X_RB) && p.sens < 10) p.sens++, changed = true;
    if ((down & X_LB) && p.sens > 1) p.sens--, changed = true;
    if (down & X_Y) p.assist = !p.assist, changed = true;
    if (down & X_X) p.invert = !p.invert, changed = true;
    if (down & X_BACK) g_rumble[i] = !g_rumble[i], changed = true;
    if (const int size = (down & X_R3) ? 1 : (down & X_L3) ? -1 : 0) hud_step(size), g_fovAt = tick(), changed = true;
  }
  if (changed) settings_save();
}
void set_paused(int on) { reinterpret_cast<void (*)(const char*, int)>(va(0x14026e080))("cl_paused", on); }
void p2_menu_close() {
  if (!g_p2Menu.open) return;
  g_p2Menu.open = false;
  pad_forget(g_pads[1]);  // the closing button does nothing in the match
  if (!game_menu_input()) set_paused(0);     // else player 1's menu has paused the game by now
  settings_save();
  logf("player 2's menu closed");
}
int stick_dir(const XPad& n) { return n.ly < -18000 ? 1 : n.ly > 18000 ? 2 : n.lx > 18000 ? 3 : n.lx < -18000 ? 4 : 0; }
// 100 is the usual 130 % of the setting: texts as large as they fit everywhere.
int hud_shown() { return int(g_hudScale / 1.3f * 100 + 0.5f); }
void hud_step(int by) {
  const int to = hud_shown() + by * 5;
  g_hudScale = float(to < 70 ? 70 : to > 120 ? 120 : to) * 0.013f;
}
void fov_step(Pad& p, int by) { p.fov = p.fov + by * 5 < 65 ? 65 : p.fov + by * 5 > 90 ? 90 : p.fov + by * 5; }
void p2_menu_input(Pad& p) {
  const int dir = stick_dir(p.now);
  const bool step = dir != g_p2Menu.stick;
  g_p2Menu.stick = dir;
  const int dy = (p.pressed & X_DOWN) || (step && dir == 1) ? 1 : (p.pressed & X_UP) || (step && dir == 2) ? -1 : 0;
  const int dx = (p.pressed & X_RIGHT) || (step && dir == 3) ? 1 : (p.pressed & X_LEFT) || (step && dir == 4) ? -1 : 0;
  const bool a = p.pressed & X_A;
  if (p.pressed & X_START) return p2_menu_close();
  if (g_p2Menu.confirm) {
    if (p.pressed & X_B) g_p2Menu.confirm = false;
    else if (a) {
      const bool quit = g_p2Menu.item == M_QUIT;
      p2_menu_close();
      reinterpret_cast<void (*)(int, int, const char*)>(va(0x1401ef150))(0, 0, quit ? "disconnect" : "fast_restart");
    }
    return;
  }
  if (p.pressed & X_B) return p2_menu_close();
  g_p2Menu.item = (g_p2Menu.item + dy + M_COUNT) % M_COUNT;
  switch (g_p2Menu.item) {
    case M_RESUME: if (a) p2_menu_close(); break;
    case M_SENS: if (p.sens + dx >= 1 && p.sens + dx <= 10) p.sens += dx; break;
    case M_FOV: fov_step(p, dx); break;
    case M_HUD: hud_step(dx); break;
    case M_LAYOUT: if (a || dx) layout_step(dx < 0 ? -1 : 1); break;
    case M_VIEW: if (a || dx) side_step(); break;
    case M_RUMBLE: if (a || dx) g_rumble[1] = !g_rumble[1]; break;
    case M_INVERT: if (a || dx) p.invert = !p.invert; break;
    case M_ASSIST: if (a || dx) p.assist = !p.assist; break;
    default: if (a) g_p2Menu.confirm = true; break;
  }
}
void rumble_frame() {  // once per picture
  g_rumbleAt = GetTickCount();
  if (two_players()) {
    const uintptr_t ps[2] = {server_ps(0), server_ps(1)};
    const bool down[2] = {(mem<uint32_t>(ps[0], 0xc) & 1) || mem<int>(ps[0], 0x14c) <= 0, (mem<uint32_t>(ps[1], 0xc) & 1) || mem<int>(ps[1], 0x14c) <= 0};
    const bool busy[2] = {!mem<int>(ps[0], 0x2b4), !mem<int>(ps[1], 0x2b4)};
    float place[2][3];
    for (int p = 0; p < 2; p++) memcpy(place[p], &mem<float>(ps[p], 0x1c), 12);
    stats_frame(at<int>(0x140422434), down, busy, place, !*end_popup());
  }
  if (!two_players() || game_menu_input() || g_p2Menu.open || *end_popup()) return rumble_quiet();
  const int time = at<int>(0x140422434);
  const auto* shakes = &at<RumbleShake>(0x1403efcf0);
  for (int p = 0; p < 2; p++) {
    static int seen[2] = {}, shots[2] = {};
    const uintptr_t ps = server_ps(p);
    const int events = mem<int>(ps, 0xb0);  // a ring of the last four; 30 and 31: a shot, the last one in the clip
    if (events < seen[p] || events - seen[p] > 4) seen[p] = events;
    for (; seen[p] < events; seen[p]++)
      if ((mem<int>(ps, 0xb4 + (seen[p] & 3) * 4) & ~1) == 30) shots[p]++, g_stats[p].shots++;
    const float place[3] = {mem<float>(ps, 0x1c), mem<float>(ps, 0x20), mem<float>(ps, 0x24)};
    float shake = p ? shake_at(reinterpret_cast<const RumbleShake&>(g_p2Shake), time, place) : 0;
    for (int i = 0; i < 4; i++)
      if (p == 0 || shakes[i].radius > 0) shake = fmaxf(shake, shake_at(shakes[i], time, place));  // without a place: player 1's own
    const uintptr_t def = weapon_def(mem<int>(ps, 0x2b4));
    rumble_player(p, g_pads[p].on ? g_pads[p].slot : -1, shots[p], def ? mem<int>(def, 0x58) : 0, mem<int>(ps, 0x14c), mem<uint32_t>(ps, 0xc) & 1, place, shake);
  }
}
void p2_menu_frame() {
  Pad& p = g_pads[1];
  const bool can = g_local && g_split && at<int>(0x140533cb8) == 6 && !game_menu_input() && !*end_popup();
  if (g_p2Menu.open) {
    if (!can) return p2_menu_close();
    set_paused(1);
    p2_menu_input(p);
  } else if (can && p.on && (p.pressed & X_START)) {
    g_p2Menu = P2Menu{};
    g_p2Menu.open = true;
    g_p2Menu.stick = stick_dir(p.now);
    set_paused(1);
    logf("player 2's menu opened");
  }
}
void p2_menu_draw() {  // looks like the one of the MW3 mod
  if (!g_p2Menu.open) return;
  const float W = float(at<int>(0x140548bfc)), H = float(at<int>(0x140548c00)), k = H / 720.f;
  const Half half = half_on_screen(1);
  const float y0 = float(half.y), hh = float(half.h), top = side_by_side() ? y0 + hh / 4 : y0;
  const float dim[4] = {0, 0, 0, 0.6f}, white[4] = {1, 1, 1, 1}, grey[4] = {0.65f, 0.65f, 0.65f, 1};
  const float bar[4] = {1, 1, 1, 0.16f}, hint[4] = {0.8f, 0.8f, 0.8f, 0.8f};
  const Pad& p = g_pads[1];
  ui_rect(float(half.x), y0, float(half.w), hh, dim);
  const float w = W * 0.32f, x = float(half.x) + (float(half.w) - w) / 2;
  ui_text("PLAYER 2 - PAUSED", x, top + 62 * k, 0.55f * k, white);
  static const char* const names[M_COUNT] = {"RESUME", "LOOK SENSITIVITY", "INVERT LOOK", "AIM ASSIST", "FIELD OF VIEW", "HUD SIZE (BOTH)", "SCREEN LAYOUT", "PLAYER 1 POSITION", "RUMBLE", "RESTART MISSION", "QUIT MISSION"};
  for (int i = 0; i < M_COUNT; i++) {
    const float y = top + (92 + 22 * i) * k;
    const bool sel = i == g_p2Menu.item;
    if (sel) ui_rect(x - 10 * k, y - (line_in(0, 22, 0.38f)) * k, w + 20 * k, 22 * k, bar);
    ui_text(sel && g_p2Menu.confirm ? (i == M_QUIT ? "QUIT FOR BOTH PLAYERS?" : "RESTART FOR BOTH PLAYERS?") : names[i], x, y, 0.38f * k, sel ? white : grey);
    char v[16] = "";
    if (i == M_SENS) snprintf(v, sizeof v, "%d", p.sens);
    if (i == M_FOV) snprintf(v, sizeof v, "%d", p.fov);
    if (i == M_RUMBLE) snprintf(v, sizeof v, "%s", g_rumble[1] ? "ON" : "OFF");
    if (i == M_HUD) snprintf(v, sizeof v, "%d", hud_shown());
    if (i == M_INVERT) snprintf(v, sizeof v, "%s", p.invert ? "ON" : "OFF");
    if (i == M_ASSIST) snprintf(v, sizeof v, "%s", p.assist ? "ON" : "OFF");
    if (i == M_LAYOUT) snprintf(v, sizeof v, "%s", layout_name());
    if (i == M_VIEW) snprintf(v, sizeof v, "%s", side_name());
    if (v[0]) ui_text(v, fminf(x + w - 50 * k, x + w - ui_width(v, 0.38f * k)), y, 0.38f * k, sel ? white : grey);
  }
  const bool ps = is_ps(p);
  char h[80];
  snprintf(h, sizeof h, g_p2Menu.confirm ? "%s YES    %s NO" : "%s SELECT    %s BACK", button_mark("A", ps), button_mark("B", ps));
  ui_text(h, x, top + 338 * k, 0.28f * k, hint);
  const Half other = half_on_screen(0);
  const char* const told = "PLAYER 2 PAUSED THE GAME";
  ui_text(told, float(other.x) + (float(other.w) - ui_width(told, 0.32f * k)) / 2, side_by_side() ? float(other.h) / 2 : float(other.y + other.h) - 24 * k, 0.32f * k, white);
}
void end_hint_draw() {  // under the end screen, which names no buttons
  if (!g_split || !*end_popup() || !game_menu_input() || (!g_pads[0].on && !g_pads[1].on)) return;
  const bool ps = is_ps(g_pads[0].on ? g_pads[0] : g_pads[1]);
  const float k = at<int>(0x140548c00) / 720.f, white[4] = {1, 1, 1, 0.9f};
  char h[96];
  snprintf(h, sizeof h, "%s %s CHOOSE     %s SELECT", button_mark("D-PAD LEFT", ps), button_mark("D-PAD RIGHT", ps), button_mark("A", ps));
  const float size = 0.36f * k;
  ui_text(h, (at<int>(0x140548bfc) - ui_width(h, size)) / 2, 640 * k, size, white);
}
// The end screen has player 1's numbers only: those of player 2 are for the screen of a second computer ("coop_eog_summary2"). Missions with
// numbers of their own (time and gates of a race, points, hits) leave them in settings, title and value of up to six lines; here they
// go under the end screen. The others show the partner's kills themselves.
const char* setting_text(const char* name) {
  const uintptr_t d = reinterpret_cast<uintptr_t (*)(const char*)>(va(0x14026bdf0))(name);
  const char* s = d && mem<uint8_t>(d, 0xc) == 7 ? mem<const char*>(d, 0x10) : nullptr;  // 7: a text
  return s ? s : "";
}
const char* game_text(const char* s) {  // "@NAME" in the game's language
  if (*s != '@') return s;
  const char* t = reinterpret_cast<const char* (*)(const char*)>(va(0x1402420b0))(s + 1);
  return t ? t : "";
}
bool end_screen_up();
void end_stats_draw() {
  if (g_split && end_screen_up()) stats_draw(float(at<int>(0x140548bfc)), float(at<int>(0x140548c00)) / 720.f, 60, ui_rect, ui_text, ui_width);
}
void end_p2_draw() {
  if (!g_split || !end_screen_up() || strcmp(setting_text("ui_eog_custom"), "1")) return;
  char part[8][160];
  int n = 0;
  snprintf(part[n++], sizeof part[0], "PLAYER 2");
  if (const char* won = game_text(setting_text("ui_eog_success_heading_player2")); *won) snprintf(part[n++], sizeof part[0], "%s", won);
  for (int row = 1; row <= 6; row++) {
    char name[40];
    auto cell = [&](int column, int player) {
      snprintf(name, sizeof name, "ui_eog_r%dc%d_player%d", row, column, player);
      return setting_text(name);
    };
    const char *title = cell(1, 2), *value = cell(2, 2);
    if (!*title || !*value || strstr(title, "_OTHER") || strstr(title, "_PARTNER")) continue;  // partner: player 1, whose numbers are above
    if ((strstr(title, "TIME") || strstr(title, "DIFFICULTY") || strstr(title, "CIVS_KILLED")) && !strcmp(value, cell(2, 1))) continue;  // the same for both
    snprintf(part[n++], sizeof part[0], "%s: %s", game_text(title), game_text(value));
  }
  if (n < 2) return;
  const float W = float(at<int>(0x140548bfc)), k = at<int>(0x140548c00) / 720.f, size = 0.32f * k, gap = 28 * k;
  const float white[4] = {1, 1, 1, 0.95f}, back[4] = {0, 0, 0, 0.6f};
  float wide[8], total[8] = {};
  int line[8], lines = 1;
  for (int i = 0; i < n; i++) {
    wide[i] = ui_width(part[i], size);
    float& t = total[lines - 1];
    if (t > 0 && t + gap + wide[i] > W * 0.92f) total[lines++] = wide[i];
    else t += (t > 0 ? gap : 0) + wide[i];
    line[i] = lines - 1;
  }
  const float y0 = 614 * k - (lines - 1) * 23 * k;  // the last line stays above the hint about the buttons
  for (int l = 0, i = 0; l < lines; l++) {
    const float y = y0 + l * 23 * k;
    float x = (W - total[l]) / 2;
    ui_rect(x - 12 * k, y - 18 * k, total[l] + 24 * k, 23 * k, back);
    for (; i < n && line[i] == l; i++) ui_text(part[i], x, y, size, white), x += wide[i] + gap;
  }
}
void settings_draw() {  // over the pause menu, at the bottom of the screen
  if (!settings_up()) return;
  const float k = at<int>(0x140548c00) / 720.f, white[4] = {1, 1, 1, 0.9f}, back[4] = {0, 0, 0, 0.55f};
  ui_rect(30 * k, 636 * k, 1130 * k, 62 * k, back);
  for (int i = 0; i < 2; i++) {
    const Pad& p = g_pads[i];
    const bool ps = is_ps(p);
    char s[200];
    if (p.on)
      snprintf(s, sizeof s, "PLAYER %d:  %s %s look speed %d    %s aim assist %s    %s invert %s    %s %s view %d    %s %s HUD %d    %s rumble %s", i + 1, button_mark("LB", ps), button_mark("RB", ps), p.sens, button_mark("Y", ps),
               p.assist ? "on" : "off", button_mark("X", ps), p.invert ? "on" : "off",
               button_mark("LT", ps), button_mark("RT", ps), p.fov, button_mark("LS", ps), button_mark("RS", ps), hud_shown(), button_mark(ps ? "CREATE" : "BACK", ps),
               g_rumble[i] ? "on" : "off");
    else
      snprintf(s, sizeof s, "PLAYER %d:  no controller", i + 1);
    ui_text(s, 44 * k, (660 + 27 * i) * k, 0.36f * k, white);
  }
}

// ---- "SPLIT-SCREEN" in the pause menu: a page of its own; behind it both halves show at once what is chosen ----
enum { PG_LAYOUT, PG_SIDE, PG_HUD, PG_BACK, PG_COUNT };
void page_key(int key) {  // the keys of the menus; a controller's buttons come as such
  if (key == 0x1b) return void(g_page.open = false);
  if (key == 0x9a || key == 0x9b) g_page.row = (g_page.row + (key == 0x9a ? PG_COUNT - 1 : 1)) % PG_COUNT;
  const bool enter = key == 0xd || key == 0xbf;
  const int by = key == 0x9c ? -1 : key == 0x9d || enter ? 1 : 0;
  if (!by) return;
  if (g_page.row == PG_LAYOUT) layout_step(by);
  if (g_page.row == PG_SIDE) side_step();
  if (g_page.row == PG_HUD && !enter) hud_step(by), settings_save();
  if (g_page.row == PG_BACK && enter) g_page.open = false;
}
void page_draw() {
  const float k = float(at<int>(0x140548c00)) / 720.f, W = float(at<int>(0x140548bfc)), w = 470 * k, x = (W - w) / 2, y = 246 * k;
  const float back[4] = {0.03f, 0.04f, 0.04f, 0.86f}, bar[4] = {1, 1, 1, 0.16f}, white[4] = {1, 1, 1, 1}, grey[4] = {0.65f, 0.65f, 0.65f, 1};
  ui_rect(x, y, w, 212 * k, back);
  ui_text("SPLIT-SCREEN", x + 20 * k, y + 40 * k, 0.55f * k, white);
  for (int i = 0; i < PG_COUNT; i++) {
    static const char* const names[] = {"SCREEN LAYOUT", "PLAYER 1 POSITION", "HUD SIZE", "BACK"};
    const float at = y + (78 + 28 * i) * k;
    const bool on = i == g_page.row;
    if (on) ui_rect(x + 10 * k, at - line_in(0, 28, 0.42f) * k, w - 20 * k, 28 * k, bar);
    ui_text(names[i], x + 20 * k, at, 0.42f * k, on ? white : grey);
    char v[40] = "";
    if (i == PG_HUD) snprintf(v, sizeof v, "< %d >", hud_shown());
    else if (i != PG_BACK) snprintf(v, sizeof v, "< %s >", i == PG_LAYOUT ? layout_name() : side_name());
    if (v[0]) ui_text(v, x + w - 20 * k - ui_width(v, 0.42f * k), at, 0.42f * k, on ? white : grey);
  }
  char h[120];
  const bool ps = is_ps(g_pads[g_pads[0].on ? 0 : 1]);
  if (g_pads[0].on || g_pads[1].on) snprintf(h, sizeof h, "%s %s CHANGE    %s BACK", button_mark("D-PAD LEFT", ps), button_mark("D-PAD RIGHT", ps), button_mark("B", ps));
  else snprintf(h, sizeof h, "ARROW KEYS: CHANGE    ESC: BACK");
  ui_text(h, x + 20 * k, y + 196 * k, 0.32f * k, grey);
}
void fov_bar_draw() {  // in each half, instead of the pause menu
  const float k = float(at<int>(0x140548c00)) / 720.f, size = 0.4f * k;
  const float white[4] = {1, 1, 1, 0.95f}, back[4] = {0, 0, 0, 0.55f};
  for (int i = 0; i < 2; i++) {
    if (!g_pads[i].on) continue;
    char s[120];
    snprintf(s, sizeof s, "PLAYER %d:  %s %s  FIELD OF VIEW %d    HUD SIZE %d", i + 1, button_mark("LT", is_ps(g_pads[i])), button_mark("RT", is_ps(g_pads[i])), g_pads[i].fov, hud_shown());
    const Half half = half_on_screen(i);
    const float w = ui_width(s, size), x = float(half.x) + (float(half.w) - w) / 2, y = float(half.y + half.h) - 24 * k;
    ui_rect(x - 14 * k, y - 25 * k, w + 28 * k, 36 * k, back);
    ui_text(s, x, y, size, white);
  }
}

// Hints name the button of the player whose half is drawn.
const char* button_of(const char* binding, bool ps) {
  static const struct { const char *start, *ps, *xbox; } names[] = {
      {"+activate", "SQUARE", "X"}, {"+usereload", "SQUARE", "X"}, {"+reload", "SQUARE", "X"}, {"+gostand", "CROSS", "A"},
      {"+moveup", "CROSS", "A"}, {"+stance", "CIRCLE", "B"}, {"togglecrouch", "CIRCLE", "B"}, {"toggleprone", "CIRCLE", "B"},
      {"gocrouch", "CIRCLE", "B"}, {"goprone", "CIRCLE", "B"}, {"+movedown", "CIRCLE", "B"}, {"+prone", "CIRCLE", "B"}, {"lowerstance", "CIRCLE", "B"},
      {"raisestance", "CROSS", "A"}, {"weapnext", "TRIANGLE", "Y"}, {"+frag", "R1", "RB"}, {"+smoke", "L1", "LB"}, {"+attack", "R2", "RT"},
      {"+speed", "L2", "LT"}, {"+toggleads", "L2", "LT"}, {"+throw", "L2", "LT"}, {"+melee_breath", "L3", "LS"}, {"+melee", "R3", "RS"},
      {"+breath", "L3", "LS"}, {"+holdbreath", "L3", "LS"}, {"+sprint", "L3", "LS"}, {"+actionslot 1", "D-PAD UP", "D-PAD UP"},
      {"+actionslot 2", "D-PAD DOWN", "D-PAD DOWN"}, {"+actionslot 3", "D-PAD LEFT", "D-PAD LEFT"}, {"+actionslot 4", "D-PAD RIGHT", "D-PAD RIGHT"},
      {"+nightvision", "D-PAD UP", "D-PAD UP"}, {"+scores", "CREATE", "BACK"},
      {"+forward", "LEFT STICK UP", "LEFT STICK UP"}, {"+back", "LEFT STICK DOWN", "LEFT STICK DOWN"}};
  for (const auto& n : names)
    if (!strncmp(binding, n.start, strlen(n.start))) return ps ? n.ps : n.xbox;
  return nullptr;
}
int hook_key_text(int lc, const char* binding, char* out, int size) {  // calls of 0x14025b980
  const Pad& pad = g_pads[g_inP2 ? 1 : 0];
  const char* name = binding && out && size > 0 && (pad.on || g_inP2) ? button_of(binding, is_ps(pad)) : nullptr;
  if (!name) return reinterpret_cast<int (*)(int, const char*, char*, int)>(va(0x14025b980))(lc, binding, out, size);
  snprintf(out, size_t(size), "%s", button_mark(name, is_ps(pad)));
  return 1;
}
// With a controller a tap reloads; holding revives, uses something or takes a gun from the ground, as on the consoles. On PC the hold time is 0.
void hook_use(uintptr_t ent) {  // 0x14015c52d, server part
  auto use = reinterpret_cast<void (*)(uintptr_t)>(va(0x1401abe10));
  const uintptr_t player = (ent - va(kGentities)) / 0x2a0, dvar = at<uintptr_t>(0x140d9c050), client = mem<uintptr_t>(ent, 0x108);
  if (player > 1 || !dvar || !client || !g_pads[player].on) return use(ent);
  if (online_coop()) return use(ent);  // both computers work out the match from the players' commands: another hold time here, and they part
  int target = int(mem<uint16_t>(client, 0xae04)) - 1;  // what the button is being held for; on the first press still nothing:
  if (target < 0) target = mem<int>(client, 0x1a8);     // then what the hint is about, or it would be taken at once
  // Everything but a grenade (3): beside a downed partner a tap could only revive, never reload.
  bool held = target >= 0 && target < 0x7ff && mem<uint8_t>(va(kGentities) + uintptr_t(target) * 0x2a0, 0) != 3;
  // Where the mission's prompt says "Press" (a door to breach) a tap is enough. Its text is config string 0x70 + number.
  if (const int text = mem<int>(client, 0x1a4); held && text >= 0 && text < 0x40) {
    const char* key = reinterpret_cast<const char* (*)(int)>(va(0x14021a370))(at<uint16_t>(0x1419b58f2 + uintptr_t(0x70 + text) * 2));
    const char* s = key && *key && !strstr(key, "REVIVE") ? reinterpret_cast<const char* (*)(const char*)>(va(0x14024ead0))(key) : nullptr;
    if (s && !_strnicmp(s, "press", 5) && !strstr(s, "hold") && !strstr(s, "HOLD")) held = false;
    for (const char* k : {"BREACH_ACTIVATE", "CACHE_USE", "PLATFORM_HINTSTR_", "HINT_PLANTBEACON"})  // the same ones in the other languages
      if (key && strstr(key, k)) held = false;
  }
  int& hold = mem<int>(dvar, 0x10);
  const int was = hold;
  if (held) hold = 250;
  use(ent);
  hold = was;
}
const char* hook_pickup_text(const char* key) {  // calls of 0x14024ead0 in the prompt
  const char* s = reinterpret_cast<const char* (*)(const char*)>(va(0x14024ead0))(key);
  if (!s || online_coop() || !g_pads[g_inP2 ? 1 : 0].on || (strcmp(key, "PLATFORM_PICKUPNEWWEAPON") && strcmp(key, "PLATFORM_SWAPWEAPONS")) || _strnicmp(s, "press", 5) || (s[5] != ' ' && s[5] != '^')) return s;  // "Press^3 &&1 ^7to swap for"
  static char out[512];
  snprintf(out, sizeof out, "%s%s", s[1] == 'R' ? "HOLD" : "Hold", s + 5);
  return out;
}
// Keys written as [{+actionslot 4}] in the texts of the missions (0x14025bd10).
void hook_key_in_text(int lc, const char* binding, char* out, int size) {  // 0x14025bdce
  const Pad& pad = g_pads[g_inP2 ? 1 : 0];
  const char* name = binding && out && size > 0 && (pad.on || g_inP2) ? button_of(binding, is_ps(pad)) : nullptr;
  if (!name) return reinterpret_cast<void (*)(int, const char*, char*, int)>(va(0x14025a910))(lc, binding, out, size);
  snprintf(out, size_t(size), "%s", button_mark(name, is_ps(pad)));
}
#ifdef MW2SS_TEST
// "!sounds N": the next N sounds that begin, and loops stopped because nobody asked for them any more.
int g_sounds = 0;
// "!popping SECONDS": which sounds began again and again in that time, and what ended them. A loop goes on without beginning anew, so one
// that begins five times within a second is the fault. Others are listed when they were cut off as often: shots do that, too.
struct Popping {
  char name[48];
  int ent, starts, lower, cuts[3];  // cuts: not asked for, by another sound of the same entity and channel, no free voice
  int shortCuts, five;              // cut within 200 ms; shortest time for five starts
  DWORD last[5];
  bool loop;
} g_pop[256];
int g_popN = 0, g_popUpdates = 0;
DWORD g_popFrom = 0, g_popUntil = 0;
Popping* popping_of(uintptr_t alias, int ent) {
  const char* name = alias ? mem<const char*>(alias, 0) : nullptr;
  if (!g_popUntil || !name) return nullptr;
  for (int i = 0; i < g_popN; i++)
    if (g_pop[i].ent == ent && !strncmp(g_pop[i].name, name, sizeof g_pop[i].name - 1)) return &g_pop[i];
  if (g_popN == 256) return nullptr;
  Popping& p = g_pop[g_popN++];
  p = Popping{};
  snprintf(p.name, sizeof p.name, "%s", name);
  p.ent = ent, p.loop = mem<uint8_t>(alias, 0x50) & 1, p.five = 1 << 30;
  return &p;
}
void popping_begins(uintptr_t alias, int ent) {
  Popping* p = popping_of(alias, ent);
  if (!p) return;
  const DWORD now = GetTickCount();
  if (p->starts >= 4 && int(now - p->last[(p->starts + 1) % 5]) < p->five) p->five = int(now - p->last[(p->starts + 1) % 5]);
  p->last[p->starts++ % 5] = now;
  p->lower += g_inP2;
}
void popping_cut(int channel, int why) {
  Popping* p = popping_of(at<uintptr_t>(0x141a2a588 + uintptr_t(channel) * 0xd0), at<int>(0x141a2a504 + uintptr_t(channel) * 0xd0));
  if (!p) return;
  p->cuts[why]++;
  if (p->starts && GetTickCount() - p->last[(p->starts - 1) % 5] < 200) p->shortCuts++;
}
void popping_start(int seconds) {
  g_popN = g_popPictures = g_popUpdates = 0;
  g_popFrom = GetTickCount();
  g_popUntil = seconds > 0 ? (g_popFrom + seconds * 1000) | 1 : 0;
}
void popping_updated() {  // the sounds are about to be updated
  g_popUpdates++;
  if (!g_popUntil || int(GetTickCount() - g_popUntil) < 0) return;
  int starts = 0, loops = 0, faults = 0, shown = 0;
  for (int i = 0; i < g_popN; i++) {
    const Popping& p = g_pop[i];
    starts += p.starts;
    if (p.loop) loops += p.starts;
    const bool fast = p.five <= 1000, fault = p.loop && fast;
    faults += fault;
    if ((fault || (fast && p.shortCuts >= 5)) && shown++ < 20)
      logf("popping: %s %s%s, entity %d: %d starts (%d in the lower half), five within %d ms; cut: %d not asked for, %d same entity, %d no voice; %d of them within 200 ms", fault ? "FAULT" : "look at",
           p.name, p.loop ? " (loop)" : "", p.ent, p.starts, p.lower, p.five, p.cuts[0], p.cuts[1], p.cuts[2], p.shortCuts);
  }
  logf("popping: %d ms, %d pictures, %d updates of the sounds, %d sounds began, %d of them loops, %d kinds%s: %d FAULTS", int(GetTickCount() - g_popFrom), g_popPictures, g_popUpdates, starts, loops, g_popN,
       g_popN == 256 ? " (list full)" : "", faults);
  g_popUntil = 0;
}
uint32_t hook_sound_start(uintptr_t alias, uintptr_t alias2, float mix, float volume, float pitch, uint32_t ent, float* place, uint32_t* handle, uint32_t from, char main, float rate, uint32_t how, int depth) {
  const uint32_t r = reinterpret_cast<uint32_t (*)(uintptr_t, uintptr_t, float, float, float, uint32_t, float*, uint32_t*, uint32_t, char, float, uint32_t, int)>(va(0x14023a9b0))(
      alias, alias2, mix, volume, pitch, ent, place, handle, from, main, rate, how, depth);
  if (alias && r != 0 && r != 0xffffffffu) popping_begins(alias, int(ent));
  if (g_sounds > 0 && alias && r != 0 && r != 0xffffffffu) {  // 0: a loop that goes on
    g_sounds--;
    logf("sound %s%s, entity %d, %s half, handle %x", mem<const char*>(alias, 0), mem<uint8_t>(alias, 0x50) & 1 ? " (loop)" : "", int(ent), g_inP2 ? "lower" : "upper", r);
  }
  return r;
}
void loop_stopped(int channel) {
  if (g_sounds <= 0) return;
  const uintptr_t alias = at<uintptr_t>(0x141a2a588 + uintptr_t(channel) * 0xd0);
  g_sounds--;
  logf("  loop stopped on channel %d: %s, entity %d", channel, alias ? mem<const char*>(alias, 0) : "-", at<int>(0x141a2a504 + uintptr_t(channel) * 0xd0));
}
void hook_loop_stop(int channel) {
  loop_stopped(channel);
  popping_cut(channel, 0);
  reinterpret_cast<void (*)(int)>(va(0x1402ad1a0))(channel);
}
void hook_stream_stop(int channel) {  // 0x14023f5c1
  loop_stopped(channel);
  popping_cut(channel, 0);
  reinterpret_cast<void (*)(int)>(va(0x1402ad1b0))(channel);
}
template <uintptr_t kFn, int kWhy> void hook_sound_cut(int channel) {
  popping_cut(channel, kWhy);
  reinterpret_cast<void (*)(int)>(va(kFn))(channel);
}
#endif
// Thermal pictures and stuns mix the last picture into the new one. On PC the game can only keep and draw the whole screen from its top
// left corner: player 2 saw player 1's half shine through. Without it for player 2; a flash whitens their half instead.
void hook_old_picture(int lc, int ms) {  // calls of 0x1400b75b0
  // In two halves player 1's picture became a smear, as well: 0 switches it off.
  reinterpret_cast<void (*)(int, int)>(va(0x1400b75b0))(lc, g_split ? 0 : ms);
}
void hook_flash(int lc) {  // 0x1400bd427
  if (!g_inP2 && !(g_place & 1)) return reinterpret_cast<void (*)(int)>(va(0x1400b7670))(lc);  // its frozen picture is right in the top left corner only
  const int start = at<int>(0x14043b5b0), length = at<int>(0x14043b5b4), left = start + length - at<int>(0x140422434);
  const uintptr_t kind = at<uintptr_t>(0x14043b5a8);
  if (!start || length < 1 || left < 1 || !kind) return;
  const int fade = mem<int>(kind, 0xc) > 0 ? mem<int>(kind, 0xc) : 1;  // as the frozen picture of player 1; their white alone (8) fades sooner
  const float white[4] = {1, 1, 1, left >= fade ? 1.f : float(left) / float(fade)};
  ui_rect(0, 0, float(at<int>(0x140548bfc)), float(at<int>(0x140548c00)), white);
}
bool install_player2() {
  bool ok = true;
  auto put = [&](uintptr_t site, uintptr_t was, auto* hook) { ok = patch_call(site, was, reinterpret_cast<void*>(hook)) && ok; };
  put(0x140234a44, 0x140234540, hook_build_snapshot);
  put(0x1400bcc9c, 0x1400b0680, hook_bodies);
  put(0x1400bcc40, 0x1400030d0, hook_own_things);
  put(0x1400bccb2, 0x14009c960, hook_own_gun);
  for (const uintptr_t s : {0x14009f8fdull, 0x14009f98aull, 0x1400b0ef6ull, 0x1400b0f59ull}) put(s, 0x14009f9a0, hook_client_event);
  for (const uintptr_t s : {0x1400c1ca7ull, 0x1400c23fcull}) put(s, 0x1400c2410, hook_bullet_path);
  put(0x1400ca79d, 0x1400a92b0, hook_cg_shutdown);
  put(0x1400bcc7b, 0x1400cf800, hook_once<0x1400cf800>);  // builds player 1's next command
  put(0x1400bcae5, 0x14011f3d0, hook_once<0x14011f3d0>);  // time of the effects
  put(0x1400bccd8, 0x1400f6fc0, hook_once<0x1400f6fc0>);  // loose objects
  put(0x1400bccf0, 0x1401e80c0, hook_once<0x1401e80c0>);  // physics
  put(0x1400bcd4e, 0x1402381a0, hook_reverb_off);  // room sound
  put(0x1400bcd85, 0x14023d140, hook_reverb);
  put(0x1400bcb24, 0x14009d8b0, hook_entity_anims);
  put(0x1400bcb71, 0x14009d8b0, hook_entity_anims);
  put(0x1400bd130, 0x14023db90, hook_listener);
  put(0x1400bcbdc, 0x1400b7a20, hook_shellshock);
  put(0x1400b7f61, 0x14023a060, hook_ringing);
  put(0x1400b7fd5, 0x14023a880, hook_ringing_end);
  for (const uintptr_t s : {0x1400bc7a2ull, 0x1400bc909ull, 0x1402804b1ull}) put(s, 0x1400ca760, hook_view_to_command);
  for (const uintptr_t s : {0x1400c39e0ull, 0x1400c357bull, 0x1400c4243ull}) put(s, 0x1400a1990, hook_gun_effect);
  for (const uintptr_t s : {0x1400ac4efull, 0x1400ac551ull, 0x1400ac586ull, 0x1400ac5d6ull, 0x1400accf1ull, 0x1400acd11ull, 0x1400acd31ull,
                            0x1400ae651ull, 0x1400ae986ull, 0x1400aef30ull})
    put(s, 0x14025b980, hook_key_text);
  put(0x1400bd427, 0x1400b7670, hook_flash);
  for (const uintptr_t s : {0x1400bd4b1ull}) put(s, 0x1400b75b0, hook_old_picture);
  put(0x14015c52d, 0x1401abe10, hook_use);
  put(0x14025bdce, 0x14025a910, hook_key_in_text);
  for (const uintptr_t s : {0x1400ac515ull, 0x1400ac535ull, 0x1400ac56aull}) put(s, 0x14024ead0, hook_pickup_text);
  put(0x140006356, 0x140093ac0, hook_draw_hud);
  for (const uintptr_t s : {0x14000634bull, 0x140011a8eull, 0x140011b89ull}) put(s, 0x1400d5190, hook_sound_update);
#ifdef MW2SS_TEST
  for (const uintptr_t s : {0x14023a0f5ull, 0x14023a1beull, 0x14023a286ull, 0x14023a316ull, 0x14023a5aeull, 0x14023a765ull, 0x14023a8d6ull, 0x14023a936ull, 0x14023a99aull}) put(s, 0x14023a9b0, hook_sound_start);
  for (const uintptr_t s : {0x14023f521ull, 0x14023f571ull}) put(s, 0x1402ad1a0, hook_loop_stop);
  put(0x14023f5c1, 0x1402ad1b0, hook_stream_stop);
  for (const uintptr_t s : {0x14023ac2bull, 0x14023acbaull}) put(s, 0x1402ad1a0, hook_sound_cut<0x1402ad1a0, 1>);
  put(0x14023ac77, 0x1402ad1b0, hook_sound_cut<0x1402ad1b0, 1>);
  for (const uintptr_t s : {0x14023877eull, 0x140238812ull}) put(s, 0x1402ad1a0, hook_sound_cut<0x1402ad1a0, 2>);
  for (const uintptr_t s : {0x14023de77ull, 0x14023df17ull}) put(s, 0x1402ad1b0, hook_sound_cut<0x1402ad1b0, 2>);
#endif
  for (const uintptr_t s : {0x1401ee9fcull, 0x1401ef388ull, 0x14022d184ull, 0x14022e9f0ull, 0x1402331aeull, 0x140233232ull, 0x14023339aull, 0x140233576ull,
                            0x1402343aeull, 0x14026e58full})
    put(s, 0x140234260, hook_server_step<0x140234260>);
  for (const uintptr_t s : {0x140233408ull, 0x140233595ull, 0x140233eb4ull, 0x1402343f0ull}) put(s, 0x140234400, hook_server_step<0x140234400>);
  for (const uintptr_t s : {0x1400b7353ull, 0x1400b7e6eull, 0x1400b7eb0ull, 0x1400c1337ull}) put(s, 0x14023d050, hook_channel_volumes);
  for (const uintptr_t s : {0x140230f77ull, 0x1402343b3ull}) put(s, 0x1402349a0, hook_server_step<0x1402349a0>);
  put(0x1400af7fd, 0x14008ba40, hook_dpad);
  put(0x1400af128, 0x1400addf0, hook_stance);
  for (const uintptr_t s : {0x140216b16ull, 0x140216cedull}) put(s, 0x140217950, hook_script_text);
  for (const uintptr_t s : {0x1400b5be6ull, 0x140237905ull, 0x1402379c5ull, 0x140239a56ull, 0x14023b117ull}) put(s, 0x1400a91e0, hook_sound_length);
  for (const uintptr_t s : {0x1400af864ull}) put(s, 0x14008b5a0, hook_dpad_slot);
  for (const uintptr_t s : {0x1400bcc5aull}) put(s, 0x140233de0, hook_server_ahead);
  put(0x1400bcc65, 0x1400d5130, hook_card_wait);
  put(0x14017c6c7ull, 0x14019e570, hook_event);
#ifdef MW2SS_TEST
  for (const uintptr_t s : {0x1400b5eccull}) put(s, 0x1400c97e0, hook_order_run);
#endif
  put(0x140234a02, 0x1400d5470, hook_hand_over);
  put(0x140233c55, 0x140232c30, hook_queue_one);
  put(0x140233c83, 0x140232c30, hook_queue_all);
  put(0x1402af58b, 0x140237ba0, hook_second_ear_volume);
  put(0x140048908, 0x140061bd0, hook_blur);
  put(0x140094026, 0x140258df0, hook_hud_menus);
  put(0x1400d590f, 0x14024d540, hook_menu);
  put(0x1400d5934, 0x14000e900, hook_after_halves);
  put(0x1400a3ed1, 0x1400a39c0, hook_hud_text);
  put(0x1400a3f2f, 0x1400a39c0, hook_hud_text);
  put(0x140093f71, 0x140098e30, hook_hud_centre<0x140098e30>);
  put(0x140093f78, 0x140098280, hook_hud_centre<0x140098280>);
  put(0x1402551a3, 0x1400cb4f0, hook_messages);
  put(0x1400a9719, 0x1400ca810, hook_subtitle);
  for (const uintptr_t s : {0x14009356full, 0x1400acc7dull, 0x1400b241eull, 0x1400b2ed0ull, 0x1400bcf88ull, 0x1400bf066ull, 0x1400bf333ull,
                            0x14027fc3cull, 0x14027fd32ull})
    put(s, 0x1400ca200, hook_cmd_last);
  for (const uintptr_t s : {0x140093591ull, 0x14009359full, 0x1400acc8bull, 0x1400b242eull, 0x1400b24dbull, 0x1400b2510ull, 0x1400b2edeull,
                            0x1400bcf9aull, 0x1400bf074ull, 0x1400bf341ull, 0x14027fc7bull, 0x14027fc8aull, 0x14027fd51ull})
    put(s, 0x1400ca300, hook_cmd_get);
  return ok;
}

// ---- player 2 as a co-op guest who never left this computer ----
// The game hosts a co-op match whose second slot holds an address of type 1, which its own packet sender refuses before it
// reaches any socket. Player 2's commands are handed to the server part directly (hook_pull_input).
struct BytePatch {
  uintptr_t addr;
  uint8_t bytes[8];
  size_t n;
  uint8_t orig[8];
  bool on;
};
void set_patch(BytePatch& b, bool on) {
  if (b.on == on) return;
  auto p = reinterpret_cast<uint8_t*>(va(b.addr));
  DWORD old;
  VirtualProtect(p, b.n, PAGE_EXECUTE_READWRITE, &old);
  if (on) memcpy(b.orig, p, b.n);
  memcpy(p, on ? b.bytes : b.orig, b.n);
  VirtualProtect(p, b.n, old, &old);
  FlushInstructionCache(GetCurrentProcess(), p, b.n);
  b.on = on;
}
BytePatch g_guestPatches[] = {
    {0x14022f400, {0xC3}, 1, {}, false},                    // no frames to the guest
    {0x14022ec30, {0x32, 0xC0, 0xC3}, 3, {}, false},        // the guest is never behind
    {0x14022f990, {0xB0, 0x01, 0xC3}, 3, {}, false},        // no answers to anything from the network
    {0x1400d5bb0, {0xB0, 0x01, 0xC3}, 3, {}, false},        // the pause menu stops the game, as when playing alone
    {0x1400d7380, {0xC3}, 1, {}, false},                    // the end of a match would switch the online lobby on again
    {0x14025b9c0, {0xB8, 0x0C, 0, 0, 0, 0xC3}, 6, {}, false},  // afterwards to the Special Ops menu, not to the online lobby
    {0x14025ba40, {0xB8, 0x0C, 0, 0, 0, 0xC3}, 6, {}, false},
    {0x1402341a0, {0xC3}, 1, {}, false},                    // a new resolution would save, leave the match and load it without player 2: not now
};
struct NetAdr { int type; uint8_t ip[4]; uint16_t port; uint8_t pad[10]; };
static_assert(sizeof(NetAdr) == 0x14);

// Both views share the buffers of batched indices. Two halves fill them, and what the game does then is broken on PC: larger ones.
void bigger_batch_buffers(int only) {  // at the menus, where nothing is drawn from them; or the one of the next picture
  constexpr int kMost = 0x400000;
  void* device = at<void*>(0x14410fd20);
  for (int i = 0; i < 2 && device; i++) {
    if (only >= 0 && i != only) continue;
    auto& b = at<BatchBuffer>(0x144116528 + uintptr_t(i) * sizeof(BatchBuffer));
    if (!b.ib || b.data || b.capacity >= kMost) continue;
    void** ib = nullptr;
    auto create = reinterpret_cast<long (*)(void*, unsigned, unsigned long, int, int, void***, void*)>((*reinterpret_cast<void***>(device))[27]);
    const long hr = create(device, kMost * 2, 0x208, 101, 0, &ib, nullptr);  // dynamic, write only; 16 bit
    logf("batch buffer %d: %d -> %d entries, %lx", i, b.capacity, kMost, hr);
    if (hr < 0 || !ib) continue;
    reinterpret_cast<unsigned long (*)(void*)>((*reinterpret_cast<void***>(b.ib))[2])(b.ib);
    b.ib = ib;
    b.capacity = kMost;
  }
}
// A restart does not shut the client game down as a new map does: player 2's copy, gun and controls of the old round would live
// on. The gun has to go before the game throws all its objects away, and the view angles have to be taken from the new spawn.
void p2_new_round() {
  p2_forget();
  g_endPopup = -1;
  EnterCriticalSection(&g_p2.lock);
  g_p2.n = g_p2.nKeys = 0;
  g_p2.last = P2Input{};
  g_p2.angles = g_p2Angles = false;
  g_p2.stance = g_p2.stancePrev = 0;
  g_p2.stanceHeld = g_p2.jump = g_p2.fire = g_p2.aim = g_p2.next = false;
  g_p2.slot = -1;
  g_p2.sel = g_p2.back = 0;
  g_p2.switched = GetTickCount() - 60000;  // take the weapon the new round gives
  g_p2CmdLast = 0;
  memset(g_p2Sway, 0, sizeof g_p2Sway);
  g_p2Zoom = g_p2Most[0] = g_p2Most[1] = 0;
  g_p2Boost = -1;  // the clock begins anew: a shake of the old round would come again at its time
  g_p2Shake = Shake{};
  LeaveCriticalSection(&g_p2.lock);
}
void hook_new_round() {  // 0x14022c97c in the restart, 0x1402326c5 in the map load: first the game waits for its helpers
  reinterpret_cast<void (*)()>(va(0x1401fe3f0))();
  if (g_local || g_cg2) p2_new_round();
}
// Names over heads and on the last screen: in co-op the game asks the online lobby, which knows nobody here.
const char* hook_player_name(int player) {  // 0x1400d3121
  if (!g_local) return reinterpret_cast<const char* (*)(int)>(va(0x1400d7670))(player);
  return player == 1 ? "Player 2" : reinterpret_cast<const char* (*)()>(va(0x140240b80))();
}
bool install_match() {
  bool ok = patch_call(0x14022c97c, 0x1401fe3f0, reinterpret_cast<void*>(hook_new_round));
  ok = patch_call(0x1402326c5, 0x1401fe3f0, reinterpret_cast<void*>(hook_new_round)) && ok;
  return patch_call(0x1400d3121, 0x1400d7670, reinterpret_cast<void*>(hook_player_name)) && ok;
}
// ---- room for what two halves show ----
// One picture has 128 KB for the surfaces of its moving models (players, vehicles, doors). Two halves need more, and whatever comes last
// was not drawn: a truck popped in and out ("MAX_SCENE_SURFS_SIZE exceeded"). References into it are 16 bit x 4, so 256 KB can be used.
// The pool lies at frame +0x42980 and is only reached through that number inside instructions: they get another number, which leads
// from both frames into memory of ours.
struct PoolPlace { uintptr_t at; uint32_t before; uint16_t field; };  // place of the number, the four bytes in front of it, field in a surface
constexpr PoolPlace kPoolPlaces[] = {
    {0x140003ba4, 0x004981c1, 0x08}, {0x140003ca1, 0xcf4881c6, 0x00}, {0x140003e7a, 0x294981c6, 0x00}, {0x140012cfd, 0x0f044805, 0x00},
    {0x1400169ef, 0x004981c2, 0x08}, {0x140016b54, 0x004981c2, 0x08}, {0x140017333, 0xc04c8d9a, 0x00}, {0x14001735c, 0x2bca81e9, 0x00},
    {0x1400532c8, 0xd14881c7, 0x00}, {0x14005e68a, 0x0fb7848a, 0x12}, {0x14005eb4b, 0x0fb784be, 0x12}, {0x14005ecee, 0x0fb78cbe, 0x14},
    {0x14005ed65, 0x0fb684be, 0x18}, {0x14005ed72, 0x0fb684be, 0x19}, {0x14005ed82, 0x0fb684be, 0x1a}, {0x14005ed96, 0x0fb684be, 0x1b},
    {0x14005efb8, 0x0f1084be, 0x2c}, {0x14005efd4, 0x0f108cbe, 0x3c}, {0x14005efe4, 0x438b84be, 0x44}, {0x14005eff4, 0x0f1084be, 0x28},
    {0x14005f0e6, 0x4b8b94be, 0x20}, {0x140060618, 0x488b949e, 0x00}, {0x14006063e, 0x488b9c9e, 0x08}, {0x140064a5b, 0x44498dbd, 0x00},
    {0x140064dda, 0x488d3c8d, 0x00}, {0x140064f88, 0x4b8b9cb7, 0x20}, {0x140065008, 0x432b84b7, 0x00}, {0x140065019, 0x02498db7, 0x44},
    {0x14006511b, 0x0f10b4b7, 0x28}};
// Six places add the number to the reference before it is multiplied by 4: 0x42980 / 4.
constexpr uintptr_t kPoolSteps[] = {0x14005dfa4, 0x14005e2dd, 0x14005e3ac, 0x14005e5a8, 0x1400643d6, 0x1400648d2};
// Two make a reference out of an address, with the part of the number that 16 bits x 4 can hold.
constexpr uintptr_t kPoolShort[] = {0x1400041aa, 0x140004396};
constexpr uintptr_t kPoolLimits[] = {0x140012cc0, 0x140017306, 0x1400531a7};  // cmp eax, 0x20000
constexpr uint32_t kPoolSize = 0x40000;
bool bigger_surface_pool() {  // in init(): all places fit, or nothing is changed
  for (const PoolPlace& p : kPoolPlaces) {
    auto b = reinterpret_cast<const uint8_t*>(va(p.at));
    const uint32_t before = uint32_t(b[-4]) << 24 | uint32_t(b[-3]) << 16 | uint32_t(b[-2]) << 8 | b[-1];
    uint32_t number;
    memcpy(&number, b, 4);
    if (before != p.before || number != 0x42980u + p.field) return logf("surface pool: other code at %llx", (unsigned long long)p.at), false;
  }
  for (const uintptr_t at : kPoolSteps)
    if (uint32_t number; memcpy(&number, reinterpret_cast<void*>(va(at)), 4), number != 0x42980 / 4) return logf("surface pool: other step at %llx", (unsigned long long)at), false;
  for (const uintptr_t at : kPoolShort)
    if (uint32_t number; memcpy(&number, reinterpret_cast<void*>(va(at)), 4), number != 0x2980) return logf("surface pool: other reference at %llx", (unsigned long long)at), false;
  static const uint8_t limit[5] = {0x3d, 0, 0, 2, 0};
  for (const uintptr_t at : kPoolLimits)
    if (memcmp(reinterpret_cast<void*>(va(at)), limit, 5)) return logf("surface pool: other limit at %llx", (unsigned long long)at), false;
  const uintptr_t frame = va(kFrames);
  uint8_t* mine = nullptr;
  for (uintptr_t off = 0x10000; off < 0x70000000 && !mine; off += 0x10000)  // within reach of a signed 32 bit number
    for (const uintptr_t place : {(frame & ~uintptr_t(0xffff)) - off - 0x200000, (frame & ~uintptr_t(0xffff)) + off})
      if ((mine = static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(place), kFrameSize + kPoolSize + 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)))) break;
  if (!mine) return logf("surface pool: no memory"), false;
  const int32_t base = int32_t(reinterpret_cast<intptr_t>(mine) - intptr_t(frame));
  auto write = [](uintptr_t at, int32_t v) {
    auto p = reinterpret_cast<uint8_t*>(va(at));
    DWORD old;
    VirtualProtect(p, 4, PAGE_EXECUTE_READWRITE, &old);
    memcpy(p, &v, 4);
    VirtualProtect(p, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 4);
  };
  for (const PoolPlace& p : kPoolPlaces) write(p.at, base + p.field);
  for (const uintptr_t at : kPoolSteps) write(at, base / 4);
  for (const uintptr_t at : kPoolShort) write(at, base);
  for (const uintptr_t at : kPoolLimits) write(at + 1, kPoolSize);
  return true;
}

// The light on models comes from a picture with 4096 places: 2048 for things that stand still, 2048 for those that move. Two halves run
// out of the first ("Too much model lighting used - not drawing static model"), few moving things are ever lit. While two play: 3072 and
// 1024. More places would need a taller picture, but the places of standing models are kept in one byte.
bool g_shareLight = false;
constexpr uintptr_t kLightStill = 0x14489a380, kLightFirstMoving = 0x14488a2c4, kLightMoving = 0x14488a300;
void share_light(bool two) {  // at the menus
  const int still = two ? 0xc00 : 0x800, was = two ? 0x800 : 0xc00;
  if (at<int>(kLightStill) == still) return;  // asked of the game: a new resolution sets its own numbers again
  if (at<int>(kLightStill) != was || at<int>(kLightFirstMoving) != was || at<int>(kLightMoving) != 0x1000 - was)
    return logf("light places: %d and %d, left alone", at<int>(kLightStill), at<int>(kLightMoving));
  at<int>(kLightStill) = at<int>(kLightFirstMoving) = still;
  at<int>(kLightMoving) = 0x1000 - still;
  at<int>(0x14488a360) = (0x1000 - still) / 8;   // the same as bits, in bytes
  at<int>(0x14488a364) = (0x1000 - still) / 32;  // and in words
  reinterpret_cast<void (*)()>(va(0x14002a790))();  // all places are free again, as after loading a map
  logf("light places: %d for standing, %d for moving models", still, 0x1000 - still);
}
// A moving thing remembers its place. One from before the change may lie below the first of its kind now: it gets a new one.
uint32_t hook_model_light(float* pos, uint16_t* place, void* fn, uintptr_t arg, uint16_t* out, uint32_t a, char b) {  // calls of 0x140029820
  if (*place && int(*place) <= at<int>(kLightFirstMoving)) *place = 0;
  return reinterpret_cast<uint32_t (*)(float*, uint16_t*, void*, uintptr_t, uint16_t*, uint32_t, char)>(va(0x140029820))(pos, place, fn, arg, out, a, b);
}
bool install_room() {
  bool ok = true;
  for (const uintptr_t site : {0x1400165c0ull, 0x1400166a8ull, 0x1400168eeull, 0x140029dadull}) ok = patch_call(site, 0x140029820, reinterpret_cast<void*>(hook_model_light)) && ok;
  g_shareLight = ok;
  return bigger_surface_pool() && ok;
}
#ifdef MW2SS_TEST
void tell_limits() {  // "!limits": what the renderer has left out since the last time, by its own list of warnings
  static uint32_t seen[64] = {};
  int n = 0;
  for (int i = 0; i < 0x3c; i++) {
    const uint32_t v = at<uint32_t>(0x14489a520 + uintptr_t(i) * 4);
    if (v == seen[i]) continue;
    seen[i] = v;
    n++;
    const char* s = at<const char*>(0x1403700a0 + uintptr_t(i) * 8);
    logf("limit %x at picture %u: %.100s", i, v, s ? s : "-");
  }
  logf("limits reached: %d; picture %u, light places %d of %d used, %d free again", n, at<uint32_t>(0x14411344c), at<int>(0x14489a384), at<int>(kLightStill), at<int>(0x14489a388));
  for (int f = 0; f < 2; f++) {
    const uintptr_t frame = va(kFrames) + uintptr_t(f) * kFrameSize;
    logf("picture data %d: model surfaces %x of 40000, sorted %x of 4000, lit surfaces %x, effects %x", f, mem<uint32_t>(frame, 0x41994), mem<uint32_t>(frame, 0x41990), mem<uint32_t>(frame, 0x419a0),
         mem<uint32_t>(frame, 0x419ac));
  }
}
#endif
constexpr uintptr_t kProfile = 0x1405df550, kGuestProfile = 0x1405deb80;  // player 1's and the guest's, 0x9a0 bytes of the same form
bool local_start(const char* map, int skill, bool roleP2) {
  if (at<int>(0x140533cb8) >= 3) return logf("start refused: already in a match"), false;
  auto setup = reinterpret_cast<void (*)(int, void*, NetAdr*, int, void*, int, void*, int)>(va(0x140203190));
  auto setBool = reinterpret_cast<void (*)(const char*, bool)>(va(0x14026d850));
  auto setString = reinterpret_cast<void (*)(const char*, const char*)>(va(0x14026e3b0));
  auto setInt = reinterpret_cast<void (*)(void*, int)>(va(0x14026e020));
  at<int>(0x1405431d8) = 0;
  at<DWORD>(0x140540b5c) = GetTickCount();
  NetAdr here{2, {127, 0, 0, 1}, 0, {}}, guest{1, {0xde, 0xad, 0xbe, 0xef}, 0x5353, {}};
  setup(0, &at<uint8_t>(0x140540ba0), &here, 0, &at<uint8_t>(0x1405411d8), 0x1000, &at<uint8_t>(0x1405421d8), 0x1000);
  setup(1, &at<uint8_t>(0x1405431f0), &guest, 0, &at<uint8_t>(0x140543828), 0x1000, &at<uint8_t>(0x140544828), 0x1000);
  at<int>(0x141919314) = 2;       // players
  at<uint8_t>(0x141905302) = 1;   // this is the host
  at<uint8_t>(0x14052fb5c) = 1;   // co-op
  // The scripts ask each player's profile: stars (time to beat), how often "take cover" is still to be shown. A guest sends theirs when they
  // join; empty, player 2 was never told to take cover. A copy: what the mission writes into it is never saved.
  memcpy(&at<uint8_t>(kGuestProfile), &at<uint8_t>(kProfile), 0x9a0);
  setBool("solo_play", false);
  reinterpret_cast<void (*)(void*, bool)>(va(0x14026d800))(at<void*>(0x141905308), true);  // "coop"
  setBool("specialops", true);
  setString("coop_mapName", map);
  setString("coop_start", roleP2 ? "so_char_client" : "so_char_host");
  for (const uintptr_t d : {0x1419c5ee0ull, 0x1419c5f00ull, 0x1419c5f08ull})
    if (void* v = at<void*>(d)) setInt(v, skill);
  bigger_batch_buffers(-1);
  if (g_shareLight) share_light(true);
  for (BytePatch& b : g_guestPatches) set_patch(b, true);
  g_local = g_p2Wanted = true;
  g_views = 2;
  logf("local co-op start: %s", map);
  reinterpret_cast<void (*)(int)>(va(0x14022e1a0))(0);
  return true;
}
void local_stop() {  // back at the menus
  g_local = g_p2Wanted = g_split = false;
  g_views = 1;
  at<int>(0x140543200) = 0;
  at<int>(0x141919314) = at<int>(0x1403c3eb0) = 1;
  at<uint8_t>(0x141905302) = at<uint8_t>(0x14052fb5c) = 0;
  reinterpret_cast<void (*)(void*, bool)>(va(0x14026d800))(at<void*>(0x141905308), false);
  at<uint8_t>(0x14192d7e3) = at<uint8_t>(0x14192d8f4) = 0;  // no longer waiting for a guest
  memset(&at<uint8_t>(kGuestProfile), 0, 0x9a0);
  reinterpret_cast<void (*)(const char*, bool)>(va(0x14026d850))("solo_play", true);  // else the game opens the menu for two computers
  p2_new_round();
  if (g_shareLight) share_light(false);
  for (BytePatch& b : g_guestPatches) set_patch(b, false);
  logf("local co-op ended");
}
#ifdef MW2SS_TEST
bool g_god = false;  // "!god 1"
int g_killAll = 0;   // "!killall PLAYER": every enemy, by this player's hand
int g_hurt = 0;      // "!hurt PLAYER": goes down
int g_flash = 0;     // "!flash PLAYER": as by an enemy's flash grenade
int g_flashTell = 0, g_flashWas = 0, g_flashAt = 0;  // whose flash to look for afterwards, start of their last one, level time of the command
// What the game does for each entity near a flash grenade (0x1401688e0 calls 0x140166be0): checks distance and sight, then notifies
// "flashbang" with place, nearness, angle, thrower and team. The mission's own script (flashMonitor) works out the seconds and orders
// the shellshock "flashbang". Nobody downed is flashed; other soldiers are left alone, except those the script flashes along.
void flash_player() {
  const int p = g_flash - 1;
  g_flash = 0;
  const uintptr_t e = va(kGentities) + uintptr_t(p) * 0x2a0, ps = server_ps(p);
  float at[3];
  reinterpret_cast<void (*)(uintptr_t, float*)>(va(0x14015ef40))(ps, at);  // the eye
  const float yaw = mem<float>(ps, 0x10c) / 57.29578f;
  at[0] += 30 * cosf(yaw), at[1] += 30 * sinf(yaw);
  g_flashWas = mem<int>(ps, 0x470), g_flashTell = p + 1, g_flashAt = ::at<int>(0x140d96ec8);
  reinterpret_cast<void (*)(uintptr_t, float*, float, float, uintptr_t, int)>(va(0x140166be0))(e, at, 1000.f, 300.f, 0, 1);  // no thrower, team 1 (axis)
  logf("flash for player %d at %.0f %.0f %.0f", p + 1, at[0], at[1], at[2]);
}
void tell_flash() {  // +0x46c number of the shellshock, +0x470 start, +0x474 length in ms: the client half reads the same places
  const uintptr_t ps = server_ps(g_flashTell - 1);
  const int now = at<int>(0x140d96ec8), start = mem<int>(ps, 0x470);
  if (start == g_flashWas && now >= g_flashAt && now - g_flashAt < 500) return;
  if (start == g_flashWas) {
    logf("flash: the script did not answer (player %d downed, wall between, or not two living players)", g_flashTell);
  } else {
    char name[64] = "";
    reinterpret_cast<void (*)(int, char*, int)>(va(0x140232190))(0xeb7 + mem<int>(ps, 0x46c), name, sizeof name);
    logf("flash: player %d has shellshock %d '%s' from %d for %d ms, level time %d", g_flashTell, mem<int>(ps, 0x46c), name, start, mem<int>(ps, 0x474), now);
  }
  g_flashTell = 0;
}
char g_find[40] = "";  // "!find TEXT": things of the mission with a name that contains it
void find_things() {
  const uintptr_t names = at<uintptr_t>(0x141466008);
  int left = 40;
  for (int i = 2; i < 0x7fe && left; i++) {
    const uintptr_t e = va(kGentities) + uintptr_t(i) * 0x2a0;
    if (!mem<uint8_t>(e, 0xb0)) continue;
    for (int o = 0x100; o < 0x2a0; o += 2) {
      const uint16_t n = mem<uint16_t>(e, o);
      if (n < 2) continue;
      const char* s = reinterpret_cast<const char*>(names + 4 + uintptr_t(n) * 16);
      if (strnlen(s, 64) > 60 || !strstr(s, g_find)) continue;
      const float* p = &mem<float>(e, 0xe8);
      logf("FIND %d +%x %s at %.0f %.0f %.0f", i, o, s, p[0], p[1], p[2]);
      left--;
      break;
    }
  }
  logf("FIND done");
  g_find[0] = 0;
}
float g_put[6] = {};  // "!put PLAYER X Y Z YAW PITCH"
void put_player() {
  const int p = int(g_put[0]) - 1;
  g_put[0] = 0;
  const uintptr_t ps = server_ps(p);
  memcpy(&mem<float>(ps, 0x1c), g_put + 1, 12);
  memset(&mem<float>(ps, 0x28), 0, 12);
  if (p) g_p2.pitch = norm180(g_put[5] - mem<float>(ps, 0x60)), g_p2.yaw = norm180(g_put[4] - mem<float>(ps, 0x64));
  else at<float>(0x140533d14) = norm180(g_put[5] - at<float>(0x140535d98)), at<float>(0x140533d18) = norm180(g_put[4] - at<float>(0x140535d9c));
}
void hurt_player() {
  const uintptr_t e = va(kGentities) + uintptr_t(g_hurt - 1) * 0x2a0;
  g_hurt = 0;
  float dir[3] = {0, 0, 1};
  const uintptr_t world = va(kGentities) + uintptr_t(0x7fe) * 0x2a0;
  reinterpret_cast<void (*)(uintptr_t, uintptr_t, uintptr_t, float*, uintptr_t, int, int, int, uint32_t, uint32_t, uint32_t, uint32_t)>(va(0x140167d30))(e, world, world, dir, e + 0xe8, 2000, 0, 0, 0, 0, 0, 0);
  logf("hurt: health %d", mem<int>(e, 0x164));
}
void kill_all() {
  const uintptr_t me = va(kGentities) + uintptr_t(g_killAll - 1) * 0x2a0;
  g_killAll = 0;
  int n = 0;
  float dir[3] = {0, 0, 1};
  for (int i = 2; i < 0x7fe; i++) {
    const uintptr_t e = va(kGentities) + uintptr_t(i) * 0x2a0;
    if (!mem<uint8_t>(e, 0xb0) || !mem<uintptr_t>(e, 0x110) || mem<int>(e, 0x164) <= 0 || !mem<uintptr_t>(e, 0x118) || mem<int>(mem<uintptr_t>(e, 0x118), 8) != 1) continue;  // team 1
    reinterpret_cast<void (*)(uintptr_t, uintptr_t, uintptr_t, float*, uintptr_t, int, int, int, uint32_t, uint32_t, uint32_t, uint32_t)>(va(0x140167d30))(e, me, me, dir, e + 0xe8, 20000, 0, 2, mem<uint32_t>(server_ps(me == va(kGentities) ? 0 : 1), 0x2b4), 0, 0, 0);
    n++;
  }
  logf("killed %d", n);
}
#endif
void hook_sv_frame(int msec) {  // also runs while the game waits for a guest to load
  if (g_local) {
#ifdef MW2SS_TEST
    if (g_killAll && two_players() && !at<uint8_t>(0x14192d7e3)) kill_all();
    if (g_hurt && two_players()) hurt_player();
    if (g_put[0] > 0 && two_players()) put_player();
    if (g_find[0] && two_players()) find_things();
    if (g_flashTell && two_players()) tell_flash();
    if (g_flash && two_players() && !at<uint8_t>(0x14192d7e3)) flash_player();
    for (int p = 0; p < 2 && g_god && two_players(); p++) mem<int>(server_ps(p), 0x14c) = mem<int>(va(kGentities) + uintptr_t(p) * 0x2a0, 0x164) = 100;
#endif
    at<uint8_t>(0x140545834) = 1;  // player 2 has loaded
    at<int>(0x140545838) = reinterpret_cast<int (*)()>(va(0x140293dc0))();
    static DWORD since = 0;
    if (!at<uint8_t>(0x14192d7e3) || at<int>(0x140533cb8) != 6) since = 0;
    else if (!since) since = GetTickCount();
    else if (GetTickCount() - since > 5000) {
      logf("load wait forced to end, level time %d", at<int>(0x140d96ec8));
      at<uint8_t>(0x14192d7e3) = 0;
      reinterpret_cast<void (*)(void*, int)>(va(0x14026e020))(at<void*>(0x1413260e8), 0);
      since = 0;
    }
  }
  reinterpret_cast<void (*)(int)>(va(0x140233190))(msec);
}

// ---- Split screen in the game's own menus ----
// "SPLIT SCREEN" stands under "SOLO PLAY" in the Special Ops menu and opens the same lists of missions. Beside the list both
// players are shown. Choosing a mission gives the difficulty and the roles where there are any, both players say they are
// ready, and it starts. Nothing here goes through the game's online lobby: the mission is read from the list.
constexpr uintptr_t kUi = 0x141a3ab00;  // open menus from +0x1440, how many at +0x14c0
constexpr uint32_t kItemSize = 0x1e8;
struct LobbyMission { const char *map, *name; bool roles; };  // roles: a gunner in the air and one on the ground
const LobbyMission kMissions[] = {
    {"so_killspree_trainer", "THE PIT"},         {"so_rooftop_contingency", "SNIPER FI"},     {"so_killspree_favela", "O CRISTO REDENTOR"},
    {"so_forest_contingency", "EVASION"},        {"so_crossing_so_bridge", "SUSPENSION"},     {"so_ac130_co_hunted", "OVERWATCH", true},
    {"so_killspree_invasion", "BODY COUNT"},     {"so_defuse_favela_escape", "BOMB SQUAD"},   {"so_snowrace1_cliffhanger", "RACE"},
    {"so_chopper_invasion", "BIG BROTHER", true}, {"so_hidden_so_ghillies", "HIDDEN"},        {"so_showers_gulag", "BREACH & CLEAR"},
    {"so_snowrace2_cliffhanger", "TIME TRIAL"},  {"so_defense_invasion", "HOMELAND SECURITY"}, {"so_intel_boneyard", "SNATCH & GRAB"},
    {"so_download_arcadia", "WARDRIVING"},       {"so_demo_so_bridge", "WRECKAGE"},           {"so_sabotage_cliffhanger", "ACCEPTABLE LOSSES"},
    {"so_escape_airport", "TERMINAL"},           {"so_takeover_estate", "ESTATE TAKEDOWN"},   {"so_assault_oilrig", "WETWORK"},
    {"so_juggernauts_favela", "HIGH EXPLOSIVE"}, {"so_takeover_oilrig", "ARMOR PIERCING"}};
enum { LR_SKILL, LR_ROLE, LR_PLACE, LR_READY, LR_COUNT };
struct Lobby {
  bool on = false;                       // "SPLIT SCREEN" was chosen
  const LobbyMission* chosen = nullptr;  // picked in the list, being set up
  int row = LR_READY, skill = 1;
  bool role2 = false, ready[2] = {};
  DWORD bothSince = 0;
} g_lobby;
int g_skillWas[3] = {-1, -1, -1};  // the game's own difficulty settings, put back afterwards
constexpr uintptr_t kSkills[3] = {0x1419c5ee0, 0x1419c5f00, 0x1419c5f08};

uintptr_t top_menu() {  // the one that has the keys; real address
  return at<int>(kUi + 0x14c0) < 1 ? 0 : reinterpret_cast<uintptr_t (*)(uintptr_t)>(va(0x140257720))(va(kUi));
}
const char* menu_name(uintptr_t menu) {
  const char* n = menu ? mem<const char*>(menu, 0) : nullptr;
  return n ? n : "";
}
int menu_items(uintptr_t menu) { return menu && mem<uintptr_t>(menu, 0x168) ? mem<int>(menu, 0xbc) : 0; }
uintptr_t menu_item(uintptr_t menu, int i) { return i < 0 || i >= menu_items(menu) ? 0 : mem<uintptr_t*>(menu, 0x168)[i]; }
const char* item_name(uintptr_t item) {
  const char* n = item ? mem<const char*>(item, 0) : nullptr;
  return n ? n : "";
}
const char* menu_focus(uintptr_t menu) { return menu ? item_name(menu_item(menu, mem<int>(menu, 0xc4))) : ""; }

// The new button: a copy of "SOLO PLAY" with another text, one row further down; what stood there moves down.
constexpr char kSplitButton[] = "so_split";
void add_split_button(uintptr_t menu) {
  alignas(16) static uint8_t button[kItemSize];
  static uintptr_t items[80];
  const int count = menu_items(menu);
  int solo = -1;
  for (int i = 0; i < count; i++) {
    const char* n = item_name(menu_item(menu, i));
    if (!strcmp(n, kSplitButton)) return;  // done
    if (!strcmp(n, "so_singleplayer")) solo = i;
  }
  if (solo < 0 || count >= 79) return;
  const uintptr_t from = menu_item(menu, solo);
  const float height = mem<float>(from, 0x1c + 12), row = mem<float>(from, 0x1c + 4) + height;
  if (height < 5 || height > 60) return;
  const uint16_t align = mem<uint16_t>(from, 0x1c + 16);
  for (int i = 0; i < count; i++) {
    const uintptr_t it = menu_item(menu, i);
    float& y = mem<float>(it, 0x1c + 4);  // +0x1c: the place within the menu, +8: on the screen (0x14025d5f0)
    if (mem<uint16_t>(it, 0x1c + 16) == align && y >= row - 0.5f && y < 400) y += height, mem<float>(it, 8 + 4) += height;
  }
  memcpy(button, reinterpret_cast<void*>(from), kItemSize);
  const uintptr_t b = reinterpret_cast<uintptr_t>(button);
  mem<const char*>(b, 0) = kSplitButton;
  mem<const char*>(b, 0xf0) = "SPLIT SCREEN";
  mem<float>(b, 0x1c + 4) = row;
  mem<float>(b, 8 + 4) += height;
  mem<uint32_t>(b, 0x50) &= ~3u;      // neither under the mouse nor chosen
  mem<uint64_t>(b, 0xb8) = 0;         // size of the text: measured again
  for (int i = 0, n = 0; i < count; i++) {
    items[n++] = menu_item(menu, i);
    if (i == solo) items[n++] = b;
  }
  if (int& cursor = mem<int>(menu, 0xc4); cursor > solo) cursor++;
  mem<uintptr_t>(menu, 0x168) = reinterpret_cast<uintptr_t>(items);
  mem<int>(menu, 0xbc) = count + 1;
  logf("split screen button added (%d items)", count + 1);
}

bool lobby_page() { return g_lobby.on && !g_local && !online_coop() && at<int>(0x140533cb8) <= 1 && !strncmp(menu_name(top_menu()), "popmenu_specops_", 16); }
const LobbyMission* lobby_focus() {  // the entries of the list bear the names of the maps, some with "_gray"
  const char* n = menu_focus(top_menu());
  for (const LobbyMission& m : kMissions)
    if (const size_t k = strlen(m.map); !strncmp(n, m.map, k) && (!n[k] || !strcmp(n + k, "_gray"))) return &m;
  return nullptr;
}
void place_step(int by) {
  g_place = (g_place + by + kPlaces) % kPlaces;
  settings_save();
}
bool lobby_row_used(int row) { return row != LR_ROLE || (g_lobby.chosen && g_lobby.chosen->roles); }
void lobby_reset() {
  g_lobby.chosen = nullptr;
  g_lobby.ready[0] = false;
  g_lobby.bothSince = 0;
}
// Where the rows of the panel were drawn, in parts of the picture: for the mouse.
struct { float x0, x1, y0[LR_COUNT], y1[LR_COUNT]; } g_lobbyPlace = {};
int lobby_row_at_mouse() {
  POINT p;
  RECT c;
  const HWND w = GetForegroundWindow();
  if (!GetCursorPos(&p) || !ScreenToClient(w, &p) || !GetClientRect(w, &c) || c.right < 1 || c.bottom < 1) return -1;
  const float x = float(p.x) / float(c.right), y = float(p.y) / float(c.bottom);
  if (x < g_lobbyPlace.x0 || x > g_lobbyPlace.x1) return -1;
  for (int i = 0; i < LR_COUNT; i++)
    if (lobby_row_used(i) && y >= g_lobbyPlace.y0[i] && y < g_lobbyPlace.y1[i]) return i;
  return -1;
}
bool lobby_catches(int key, int down) {  // player 1's keys at the menus; true: the game's menus do not get it
  Lobby& l = g_lobby;
  const uintptr_t top = top_menu();
  bool press = key == 0xd || key == 0xbf;
  if (key == 200) {  // mouse: only on the list, not on the buttons at the bottom
    POINT p;
    RECT r;
    const HWND w = GetForegroundWindow();
    press = GetCursorPos(&p) && ScreenToClient(w, &p) && GetClientRect(w, &r) && p.x * 100 < r.right * 40;
    // On narrow screens (16:10, 4:3) the buttons reach further: SOLO PLAY pressed there still led to split screen. As the game does it (0x1402578d0).
    if (const uintptr_t item = top ? menu_item(top, mem<int>(top, 0xc4)) : 0; item && !press)
      press = reinterpret_cast<int (*)(int, uintptr_t, float, float)>(va(0x14025ab90))(0, item + 8, at<float>(kUi + 0x10), at<float>(kUi + 0x14)) != 0;
  }
  if (!strcmp(menu_name(top), "main_specops") && down && press) {
    const char* n = menu_focus(top);
    if (!strcmp(n, kSplitButton)) {
      l.on = true;
      g_p1Keyboard = !(g_pads[0].now.buttons & X_A);  // with a single controller it is player 2's then
      logf("split screen chosen with %s", g_p1Keyboard ? "keyboard or mouse" : "a controller");
    } else if (!strncmp(n, "so_", 3)) {
      l.on = false;
    }
    return false;  // the button does what "SOLO PLAY" does
  }
  if (!lobby_page()) return false;
  if (key == 200 && l.chosen)
    if (const int row = lobby_row_at_mouse(); row >= 0) {
      if (!down) return true;
      l.row = row;
      if (row == LR_PLACE) return place_step(1), true;
      if (row == LR_READY) {
        l.ready[0] = !l.ready[0];
      } else {
        if (row == LR_SKILL) l.skill = l.skill % 3 + 1;
        if (row == LR_ROLE) l.role2 = !l.role2;
        l.ready[0] = l.ready[1] = false;
      }
      return true;
    }
  if (key == 200 && down && l.chosen) {  // a click: choose another one, or a button at the bottom
    lobby_reset();
    if (!press) return false;
  }
  if (!l.chosen) {
    if (!press) return false;
    if (down && (l.chosen = lobby_focus())) {
      l.row = LR_SKILL;
      l.ready[0] = l.ready[1] = false;  // player 2 agrees to this one
      logf("lobby: %s", l.chosen->map);
      return true;
    }
    return l.chosen != nullptr;
  }
  if (!down) return true;
  if (key == 0x9a || key == 0x9b) {
    const int d = key == 0x9a ? LR_COUNT - 1 : 1;
    do l.row = (l.row + d) % LR_COUNT;
    while (!lobby_row_used(l.row));
  }
  if (key == 0x9c || key == 0x9d) {
    if (l.row == LR_SKILL) l.skill = (l.skill - 1 + (key == 0x9d ? 1 : 2)) % 3 + 1;
    if (l.row == LR_ROLE) l.role2 = !l.role2;
    if (l.row == LR_PLACE) place_step(key == 0x9d ? 1 : 3);
    else if (l.row != LR_READY) l.ready[0] = l.ready[1] = false;
  }
  if (key == 0xd || key == 0xbf) {
    if (l.row == LR_READY) l.ready[0] = !l.ready[0];
    else l.row = LR_READY;
  }
  if (key == 0x1b) lobby_reset();
  return true;
}
// The end of a mission ("coop_eog_summary"): try again or quit. "Back" closes it for good, and both players are left in a dead
// match without any menu. It has no way back: that key is ignored there, and should the menu be gone all the same it is opened again.
bool end_screen_up() {
  return *end_popup() && !strncmp(menu_name(top_menu()), "coop_eog_summary", 16);  // the notes over it (new stars) close by themselves
}
void end_screen_frame() {  // once per picture
  if (g_endPopup < 0) return;
  const DWORD now = GetTickCount();
  if (!g_local || at<int>(0x140533cb8) != 6) {
    if (at<int>(0x140533cb8) <= 1) g_endPopup = -1;
    g_endPopupAt = now;
    return;
  }
  const char* name = end_popup();
  if (!*name) return;
  static int told = 0;
  if (at<int>(0x141a3ab00 + 0x14c0) > 0 && at<uint32_t>(0x140533cb0) & 0x10) {  // some menu is open
    g_endPopupAt = now;
    return;
  }
  if (now - g_endPopupAt < 800) return;  // also the time "try again" and "quit" need
  g_endPopupAt = now;
  const bool known = reinterpret_cast<uintptr_t (*)(uintptr_t, const char*)>(va(0x140259d30))(va(0x141a3ab00), name) != 0;
  if (!known && !int(reinterpret_cast<uint64_t (*)(uint64_t, const char*, int)>(va(0x14024aea0))(0, name, 7))) {
    logf("end screen %s does not exist", name);
    g_endPopup = -1;
    return;
  }
  const int state = at<int>(0x141a49dc4);
  const uint64_t done = reinterpret_cast<uint64_t (*)(int, const char*, char)>(va(0x14024d410))(0, name, 1);
  if (told++ < 10) logf("end screen %s opened again: %d (menu %s, state %d)", name, int(done & 0xffffffff), known ? "known" : "was not loaded", state);
}
void hook_menu_key(int lc, int key, int down) {  // calls of 0x14024c540
  if (key == 0x1b && at<int>(0x140533cb8) == 6 && end_screen_up()) return;
  if (at<int>(0x140533cb8) <= 1 && lobby_catches(key, down)) return;
  if (g_page.open) {
    if (down) page_key(key);
    return;
  }
  if (down && g_local && settings_up() && (key == 0xd || key == 0xbf || key == 200) && !strcmp(menu_focus(top_menu()), kPageEntry)) {
    const uintptr_t item = menu_item(top_menu(), mem<int>(top_menu(), 0xc4));
    if (key == 200 && !reinterpret_cast<int (*)(int, uintptr_t, float, float)>(va(0x14025ab90))(0, item + 8, at<float>(kUi + 0x10), at<float>(kUi + 0x14))) return;
    g_page.open = true, g_page.row = 0;
    logf("split-screen page");
    return;
  }
  reinterpret_cast<void (*)(int, int, int)>(va(0x14024c540))(lc, key, down);
}

// Bravo to Echo open with 4, 8, 20 and 40 stars; two friends on a new PC could only choose from the first five missions. The menus compare the stars with a
// table of the game (row: group, column 5: stars needed): there every group gets what Alpha has, 0. Stars, best times and what is saved stay as they are.
void open_all_groups() {
  struct Cell { const char* text; int hash; };
  struct Table { const char* name; int columns, rows; Cell* cells; }* t = nullptr;
  reinterpret_cast<void (*)(const char*, Table**)>(va(0x14026b0e0))("sp/specopstable.csv", &t);
  if (!t || !t->cells || t->columns < 6) return;
  auto cell = [&](int row, int column) -> Cell& { return t->cells[row * t->columns + column]; };
  auto row_of = [&](const char* group) {
    for (int r = 0; r < t->rows; r++)
      if (cell(r, 1).text && !strcmp(cell(r, 1).text, group)) return r;
    return -1;
  };
  const int alpha = row_of("so_alpha");
  if (alpha < 0 || !cell(alpha, 5).text || strcmp(cell(alpha, 5).text, "0")) return;  // not the table we know
  Cell none = cell(alpha, 5);
#ifdef MW2SS_TEST
  if (g_try & 512) none.text = "99";  // to see them locked
#endif
  int opened = 0;
  for (const char* group : {"so_bravo", "so_charlie", "so_delta", "so_echo"})
    if (const int r = row_of(group); r >= 0 && cell(r, 5).text && strcmp(cell(r, 5).text, none.text)) cell(r, 5) = none, opened++;
  if (opened) logf("groups of missions: %d now need %s stars", opened, none.text);
}

void lobby_frame() {  // once per picture, before the controllers are read
  Lobby& l = g_lobby;
  if (g_local || at<int>(0x140533cb8) > 1) return;
  for (int i = 0; i < 3; i++)
    if (g_skillWas[i] >= 0) {
      if (void* v = at<void*>(kSkills[i])) reinterpret_cast<void (*)(void*, int)>(va(0x14026e020))(v, g_skillWas[i]);
      g_skillWas[i] = -1;
    }
  const uintptr_t top = top_menu();
  static char last[64] = "";
  if (strncmp(menu_name(top), last, sizeof last - 1)) {
    snprintf(last, sizeof last, "%s", menu_name(top));
    logf("menu: %s", last[0] ? last : "-");
    lobby_reset();
    l.ready[1] = false;
  }
  if (!strcmp(last, "main_specops")) add_split_button(top);
  static uint32_t looked = 0;
  if ((!strcmp(last, "main_specops") || !strcmp(last, "levels_challenge") || !strncmp(last, "coop_", 5)) && GetTickCount() - looked > 200) looked = GetTickCount(), open_all_groups();
  const bool page = lobby_page(), two = page || (l.on && !strcmp(last, "levels_challenge"));
  if (two != g_p2Wanted || (!two && (g_p1Keyboard || g_pads[1].slot >= 0))) {  // player 2 has a controller only while there is a player 2
    g_p2Wanted = two;
    if (!two) g_p1Keyboard = false;
    g_pads[1].slot = -1;
    if (two && g_p1Keyboard) g_pads[0].slot = -1;
    pads_assign();
  }
  // The list of the groups listens to player 1 only. Is their controller gone, the one left takes over there, or nobody could go on or back.
  if (two && !page && !g_p1Keyboard && g_pads[0].slot < 0 && g_pads[1].slot >= 0 && !g_pads[1].now.buttons) {
    g_pads[0].slot = g_pads[1].slot;
    g_pads[1].slot = -1;
    logf("the only controller left is player 1's now");
  }
  if (!page) return;
  if (g_pads[0].slot >= 0 && g_pads[1].slot >= 0 && ((g_pads[0].pressed | g_pads[1].pressed) & X_Y)) {  // the two controllers trade places
    const int slot = g_pads[0].slot;
    g_pads[0].slot = g_pads[1].slot, g_pads[1].slot = slot;
    pad_forget(g_pads[0]), pad_forget(g_pads[1]);
    // The button still down is the other player's now and counted as pressed anew: held, it swapped them in every picture. Everything has to be let go first.
    g_pads[0].held = g_pads[1].held = 0xFFFF;
    l.ready[0] = l.ready[1] = false;
    logf("the controllers are swapped: player 1 has slot %d, player 2 %d", g_pads[0].slot, g_pads[1].slot);
    return;
  }
  const Pad& p2 = g_pads[1];
  if (p2.on && (p2.pressed & X_B)) {
    if (!l.ready[1] && !g_pads[0].on) hook_menu_key(0, 0x1b, 1);  // the only controller: it can go back, too
    l.ready[1] = false;
  }
  if (p2.on && (p2.pressed & X_A) && l.chosen) l.ready[1] = !l.ready[1];
  if (!p2.on) l.ready[1] = false;
  if (!l.chosen || !l.ready[0] || !l.ready[1]) {
    l.bothSince = 0;
    return;
  }
  if (!l.bothSince) l.bothSince = tick();
  if (int(GetTickCount() - l.bothSince) < 3000) return;
  const LobbyMission* m = l.chosen;
  for (int i = 0; i < 3; i++)
    if (const uintptr_t v = at<uintptr_t>(kSkills[i])) g_skillWas[i] = mem<int>(v, 0x10);
  lobby_reset();
  l.ready[1] = false;
  local_start(m->map, l.skill, m->roles && l.role2);
}

// ---- drawing it ----
int screen_w() { return at<int>(0x140548bfc); }
int screen_h() { return at<int>(0x140548c00); }
void ui_rect(float x, float y, float w, float h, const float* rgba) {
  reinterpret_cast<void (*)(float, float, float, float, float, float, float, float, const float*, void*)>(va(0x14000cd20))(x, y, w, h, 0, 0, 1, 1, rgba,
                                                                                                                        at<void*>(0x140548c28));
}
void ui_text(const char* s, float x, float y, float scale, const float* rgba) {
  if (void* font = at<void*>(0x141a3aae8))  // fonts/hudbigfont
    reinterpret_cast<void (*)(const char*, int, void*, float, float, float, float, float, const float*, int)>(va(0x14000d2a0))(s, 0x7fffffff, font, x, y, scale, scale,
                                                                                                                             0.f, rgba, 3);
}
float ui_width(const char* s, float scale) {
  void* font = at<void*>(0x141a3aae8);
  return font ? float(reinterpret_cast<int (*)(const char*, int, void*)>(va(0x140009b30))(s, 0x7fffffff, font)) * scale : 0.f;
}
const char* mission_name(const LobbyMission& m) {  // in the game's language
  char key[80] = "SPECIAL_OPS_";
  size_t n = strlen(key);
  for (const char* c = m.map; *c && n + 1 < sizeof key; c++) key[n++] = char(*c >= 'a' && *c <= 'z' ? *c - 32 : *c);
  key[n] = 0;
  const char* s = reinterpret_cast<const char* (*)(const char*)>(va(0x1402420b0))(key);
  return s && *s && strcmp(s, key) ? s : m.name;
}
#ifdef MW2SS_TEST
bool g_sheet = false;  // "!sheet 1": all button pictures at once
void glyph_sheet() {
  if (!g_sheet) return;
  const float w = float(at<int>(0x140548bfc)), h = float(at<int>(0x140548c00)), back[4] = {0.1f, 0.1f, 0.12f, 1}, white[4] = {1, 1, 1, 1};
  ui_rect(0, 0, w, h, back);
  static const char* const rows[] = {"Xbox  \x01""A \x01""B \x01""C \x01""D \x01""i \x01""j \x01""k \x01""l \x01""z \x01""s end", "PS  \x01""a \x01""b \x01""c \x01""d \x01""e \x01""f \x01""g \x01""h \x01""y \x01""o end", "Pad  \x01""m \x01""n \x01""u \x01""v \x01""w \x01""x \x01""q end"};
  float y = h * 0.08f;
  for (const float s : {0.3f, 0.5f, 0.75f, 1.2f})
    for (const char* r : rows) ui_text(r, w * 0.03f, y, s * h / 720, white), y += h * (0.022f + 0.058f * s);
}
#endif
void lobby_draw() {  // on the right, below the picture of the mission
  Lobby& l = g_lobby;
  const float k = float(screen_h()) / 720.f, middle = (float(screen_w()) - 1280 * k) / 2, over = middle + (752 + 431 + 8) * k - float(screen_w());
  const float left = over > 0 ? middle - over : middle;  // 4:3 screens
  const float white[4] = {1, 1, 1, 0.95f}, grey[4] = {0.72f, 0.74f, 0.7f, 1}, green[4] = {0.62f, 0.95f, 0.5f, 1}, red[4] = {1, 0.45f, 0.38f, 1},
              card[4] = {0.08f, 0.1f, 0.09f, 0.92f}, bar[4] = {0.45f, 0.5f, 0.43f, 0.95f}, head[4] = {0.16f, 0.19f, 0.18f, 0.95f};
  constexpr float x0 = 752, w0 = 431;  // the game's own panel; its lines about solo play are covered
  auto box = [&](float x, float y, float w, float h, const float* c) { ui_rect(left + x * k, y * k, w * k, h * k, c); };
  auto text = [&](const char* s, float x, float y, float size, const float* c) { ui_text(s, left + x * k, y * k, size * k, c); };
  auto right = [&](const char* s, float x, float y, float size, const float* c) { ui_text(s, left + x * k - ui_width(s, size * k), y * k, size * k, c); };
  char s[200];
  const float back[4] = {0.2f, 0.2f, 0.2f, 1};
  box(x0, 454, w0, 176, back);
  float y = l.chosen ? 456 : 480;
  const float low = l.chosen ? 6 : 0;  // the cards of the players are lower while there are rows below them
  int rows = 0;
  for (int i = 0; i < LR_COUNT; i++) rows += lobby_row_used(i);
  const float step = rows > 3 ? 27 : 30;
  if (l.chosen) {
    box(x0, y, w0, 28, head);
    text(mission_name(*l.chosen), x0 + 14, line_in(y, 28, 0.38f), 0.38f, white);
    y += 30;
  }
  for (int p = 0; p < 2; p++) {
    const Pad& pad = g_pads[p];
    const bool here = p == 0 || pad.on, ps = is_ps(pad);
    box(x0, y, w0, 40 - low, card);
    box(x0, y, 4, 40 - low, l.ready[p] ? green : here ? bar : red);
    snprintf(s, sizeof s, "PLAYER %d", p + 1);
    text(s, x0 + 14, y + 18 - low / 3, 0.4f, white);
    const char* device = !here ? "Connect a controller" : !pad.on ? "Keyboard and mouse" : ps ? g_hid[pad.slot - 4].name : "Xbox controller";
    text(device, x0 + 14, y + 35 - low * 0.8f, 0.31f, here ? grey : red);
    if (l.ready[p]) right("READY", x0 + w0 - 12, line_in(y, 40 - low, 0.46f), 0.46f, green);
    else if (p == 0 || (here && !l.chosen)) right(l.chosen ? "Not ready" : p == 0 ? "Choosing a mission" : "Waiting", x0 + w0 - 12, line_in(y, 40 - low, 0.36f), 0.36f, grey);
    else if (here) {
      snprintf(s, sizeof s, "Press %s when ready", button_mark("A", ps));
      right(s, x0 + w0 - 12, line_in(y, 40 - low, 0.36f), 0.36f, white);
    }
    y += 44 - low;
  }
  if (l.bothSince) {
    const int left3 = 3 - int((GetTickCount() - l.bothSince) / 1000);
    snprintf(s, sizeof s, "STARTING IN %d", left3 < 1 ? 1 : left3);
    box(x0, y, w0, 34, head);
    text(s, x0 + (w0 - ui_width(s, 0.42f)) / 2, line_in(y, 34, 0.42f), 0.42f, green);
  } else if (l.chosen) {
    static const char* const skills[] = {"", "REGULAR", "HARDENED", "VETERAN"};
    for (int i = 0; i < LR_COUNT; i++) {
      if (!lobby_row_used(i)) continue;
      const bool on = i == l.row;
      box(x0, y, w0, step - 2, on ? bar : head);
      const float W = float(screen_w()), H = float(screen_h());
      g_lobbyPlace.x0 = (left + x0 * k) / W, g_lobbyPlace.x1 = (left + (x0 + w0) * k) / W;
      g_lobbyPlace.y0[i] = y * k / H, g_lobbyPlace.y1[i] = (y + step) * k / H;
      if (i == LR_READY) snprintf(s, sizeof s, "%s", l.ready[0] ? "WAITING FOR PLAYER 2" : "READY UP");
      if (i == LR_SKILL) snprintf(s, sizeof s, "< %s >", skills[l.skill]);
      if (i == LR_ROLE) snprintf(s, sizeof s, "< PLAYER %d >", l.role2 ? 2 : 1);
      if (i == LR_PLACE) snprintf(s, sizeof s, "< %s >", kPlaceNames[g_place]);
      if (i == LR_READY) {
        text(s, x0 + 14, line_in(y, step - 2, 0.38f), 0.38f, on ? white : grey);
      } else {
        text(i == LR_SKILL ? "DIFFICULTY" : i == LR_ROLE ? "GUNNER IN THE AIR" : "PLAYER 1'S HALF", x0 + 14, line_in(y, step - 2, 0.35f), 0.35f, on ? white : grey);
        right(s, x0 + w0 - 12, line_in(y, step - 2, 0.33f), 0.33f, on ? white : grey);
      }
      y += step;
    }
  }
  if (!l.bothSince && g_pads[0].slot >= 0 && g_pads[1].slot >= 0) {
    snprintf(s, sizeof s, "%s SWAP CONTROLLERS", button_mark("Y", is_ps(g_pads[0])));
    right(s, x0 + w0 - 12, y + 15, 0.28f, l.chosen ? white : grey);
  }
}
void hook_ui_over(int lc) {  // 0x1400d5a81: after the menus of this picture
  reinterpret_cast<void (*)(int)>(va(0x14024d530))(lc);
#ifdef MW2SS_TEST
  if (g_sheet) return glyph_sheet();
#endif
  if (at<int>(0x140533cb8) <= 1 && lobby_page()) lobby_draw();
  draw_arrow();
}
void hook_menu_cursor(const float* place, float x, float y, float w, float h, int hAlign, int vAlign, const float* rgba, void* material) {  // 0x14024d725
  static POINT last = {-1, -1};  // the real mouse: the game itself moves its arrow when a menu opens (0x14024d410)
  static DWORD moved = 0;
  POINT now = last;
  GetCursorPos(&now);
  if (last.x != -1 && (now.x != last.x || now.y != last.y)) moved = tick();
  last = now;
  if (g_pads[0].on && (!moved || GetTickCount() - moved > 3000)) return;
  g_arrow = {true, place, x, y, w, h, hAlign, vAlign, rgba, material};
  if (!g_arrowLater) draw_arrow();
}
bool install_lobby() {
  if (!patch_call(0x14024d725, 0x140243c80, reinterpret_cast<void*>(hook_menu_cursor))) logf("arrow of the mouse: FAILED");
  for (const uintptr_t site : {0x1400d59feull, 0x1400d5a56ull})
    if (!patch_call(site, 0x14024d540, reinterpret_cast<void*>(hook_main_menu))) logf("arrow of the mouse, menus: FAILED");
  bool ok = patch_call(0x1400d5a81, 0x14024d530, reinterpret_cast<void*>(hook_ui_over));
  for (const uintptr_t site : {0x1400d0df1ull, 0x1400d11faull, 0x1400d12a3ull, 0x1400d12f3ull, 0x1400d179aull})
    ok = patch_call(site, 0x14024c540, reinterpret_cast<void*>(hook_menu_key)) && ok;
  return ok;
}

// ---- frame hook and test commands ----
#ifdef MW2SS_TEST
// "!walk MENU MENU ...": opens each menu, goes through it with player 1's (simulated) controller alone, and tells which rows it never came to and
// whether B leaves it.
struct { char list[2000]; char menu[64]; int step = 0, moves = 0, dir = 0; DWORD at = 0; std::vector<int> seen; } g_walk;
void walk_frame() {
  auto& w = g_walk;
  const DWORD t = GetTickCount();
  if (w.at && int(t - w.at) < 0) return;
  const uintptr_t m = top_menu();
  const char* name = m ? *reinterpret_cast<const char* const*>(m + 0) : "";
  if (!name) name = "";
  if (w.step == 0) {
    if (!w.list[0]) return;
    if (name[0] && strcmp(name, "main_selection") && strcmp(name, "main_specops") && w.moves++ < 12) {  // what the last one left open
      char line[100];
      snprintf(line, sizeof line, "closemenu %s\n", name);
      reinterpret_cast<void (*)(int, int, const char*)>(va(0x1401ef150))(0, 0, line);
      w.at = t + 150;
      return;
    }
    char* sp = strchr(w.list, ' ');
    if (sp) *sp = 0;
    snprintf(w.menu, sizeof w.menu, "%s", w.list);
    if (sp) memmove(w.list, sp + 1, strlen(sp + 1) + 1); else w.list[0] = 0;
    if (!w.menu[0]) return;
    char line[100];
    snprintf(line, sizeof line, "openmenu %s\n", w.menu);
    reinterpret_cast<void (*)(int, int, const char*)>(va(0x1401ef150))(0, 0, line);
    w.step = 1, w.moves = w.dir = 0, w.seen.clear(), w.at = t + 1300;
    return;
  }
  const int cur = m ? *reinterpret_cast<int*>(m + 0xc4) : -1;
  if (w.step == 1) {
    if (strcmp(name, w.menu)) { logf("WALK %s: did not open (\"%s\" is there)", w.menu, name); w.step = 0; return; }
    if (std::find(w.seen.begin(), w.seen.end(), cur) == w.seen.end()) w.seen.push_back(cur), w.moves = 0;
    else w.moves++;
    if (w.moves > 2) w.moves = 0, w.dir++;  // round: down, then up
    if (w.dir < 2 && w.seen.size() < 90) {
      static const WORD kDir[] = {X_DOWN, X_UP};
      g_fake[0] = {true, {0, kDir[w.dir]}, (GetTickCount() + 60) | 1};
      w.at = t + 130;
      return;
    }
    const int n = *reinterpret_cast<int*>(m + 0xbc);
    uintptr_t* items = *reinterpret_cast<uintptr_t**>(m + 0x168);
    auto rect = [&](int i) { return reinterpret_cast<float*>(items[i] + 8); };
    std::string got, lost, keys;
    auto list = [&](uintptr_t k) {
      for (int left = 40; k && left; k = *reinterpret_cast<uintptr_t*>(k + 16), left--) keys += " " + std::to_string(*reinterpret_cast<int*>(k)) + (*reinterpret_cast<int*>(k) > 32 && *reinterpret_cast<int*>(k) < 127 ? std::string("=") + char(*reinterpret_cast<int*>(k)) : "");
    };
    list(*reinterpret_cast<uintptr_t*>(m + 0x100));
    for (int i = 0; i < n; i++)
      if (items[i] && *reinterpret_cast<uintptr_t*>(items[i] + 0x158) && reinterpret_cast<uintptr_t (*)(int, uintptr_t)>(va(0x14025d530))(0, items[i])) keys += " [" + std::to_string(i) + "]", list(*reinterpret_cast<uintptr_t*>(items[i] + 0x158));
    if (!keys.empty()) logf("WALK %s KEYS:%.500s", w.menu, keys.c_str());
    for (int i : w.seen)
      if (i >= 0 && i < n) got += std::string(" ") + std::to_string(i) + ":" + (*reinterpret_cast<const char**>(items[i]) ? *reinterpret_cast<const char**>(items[i]) : "-");
    for (int i = 0; i < n; i++) {
      if (!items[i] || !reinterpret_cast<uintptr_t (*)(int, uintptr_t)>(va(0x14025d160))(0, items[i])) continue;
      bool ok = false;
      for (int k : w.seen) ok = ok || (k >= 0 && k < n && (k == i || (fabsf(rect(k)[0] - rect(i)[0]) < 2 && fabsf(rect(k)[1] - rect(i)[1]) < 2)));
      char one[160];
      snprintf(one, sizeof one, " %d:%s(type %d at %.0f %.0f, %.0f x %.0f)", i, *reinterpret_cast<const char**>(items[i]) ? *reinterpret_cast<const char**>(items[i]) : "-", *reinterpret_cast<int*>(items[i] + 0xc4), rect(i)[0], rect(i)[1], rect(i)[2], rect(i)[3]);
      if (!ok) lost += one;
    }
    logf("WALK %s: %d rows:%.700s", w.menu, int(w.seen.size()), got.c_str());
    if (!lost.empty()) logf("WALK %s NOT REACHED:%.900s", w.menu, lost.c_str());
    g_fake[0] = {true, {0, X_B}, (GetTickCount() + 60) | 1};
    w.step = 2, w.at = t + 500;
    return;
  }
  if (!strcmp(name, w.menu)) {
    logf("WALK %s: B does not leave it", w.menu);
    char line[100];
    snprintf(line, sizeof line, "closemenu %s\n", w.menu);
    reinterpret_cast<void (*)(int, int, const char*)>(va(0x1401ef150))(0, 0, line);
  }
  w.step = 0, w.at = t + 200;
}
void run_line(char* line) {
  logf("command: %s", line);
  if (!strncmp(line, "!views ", 7)) {
    g_views = atoi(line + 7);
  } else if (!strncmp(line, "!start ", 7)) {  // !start MAP [role2]
    char map[64] = "", role[16] = "";
    sscanf(line + 7, "%63s %15s", map, role);
    local_start(map, 1, !strcmp(role, "role2"));
  } else if (!strncmp(line, "!pad ", 5)) {  // !pad PLAYER BUTTONS LX LY RX RY LT RT MS, or !pad PLAYER off
    int p = 0, lx = 0, ly = 0, rx = 0, ry = 0, lt = 0, rt = 0, ms = 0;
    unsigned b = 0;
    if (sscanf(line + 5, "%d %x %d %d %d %d %d %d %d", &p, &b, &lx, &ly, &rx, &ry, &lt, &rt, &ms) >= 2 && (p == 1 || p == 2)) {
      g_fake[p - 1] = {true, {0, WORD(b), BYTE(lt), BYTE(rt), SHORT(lx), SHORT(ly), SHORT(rx), SHORT(ry)}, ms ? (GetTickCount() + ms) | 1 : 0};
    } else {
      g_fake[p == 1 ? 0 : 1].on = false;
    }
  } else if (!strncmp(line, "!say ", 5)) {  // as if somebody in the mission said it
    hook_subtitle(0, line + 5, 8000, 320);
  } else if (!strncmp(line, "!buzz ", 6)) {  // a real controller: slot
    const int slot = atoi(line + 6);
    if (slot >= 4) ps_rumble(slot - 4, 120, 120), Sleep(250), ps_rumble(slot - 4, 0, 0);
    XPad p;
    logf("BUZZ slot %d: there %d", slot, pad_read(slot, p));
  } else if (!strcmp(line, "!stats")) {
    for (int p = 0; p < 2; p++) logf("STATS %d: kills %d heads %d hits %d shots %d revives %d downs %d", p + 1, g_stats[p].kills, g_stats[p].heads, g_stats[p].hits, g_stats[p].shots, g_stats[p].revives, g_stats[p].downs);
  } else if (!strncmp(line, "!rumble ", 8)) {
    g_rumbleLog = atoi(line + 8) != 0;
  } else if (!strncmp(line, "!place ", 7)) {  // 0 to 3: where player 1's half is
    g_place = unsigned(atoi(line + 7)) % kPlaces;
  } else if (!strncmp(line, "!hud ", 5)) {
    if (const float f = float(atof(line + 5)); f >= 0.5f && f <= 2.f) g_hudScale = f;
  } else if (!strncmp(line, "!only ", 6)) {  // "!only 2": a single controller is player 2's, "!only 1": player 1's
    g_p1Keyboard = atoi(line + 6) == 2;
    g_pads[0].slot = g_pads[1].slot = -1;
  } else if (!strncmp(line, "!popping ", 9)) {
    popping_start(atoi(line + 9));
  } else if (!strncmp(line, "!sounds ", 8)) {
    g_sounds = atoi(line + 8);
  } else if (!strncmp(line, "!shots ", 7)) {
    g_shots = atoi(line + 7);
  } else if (!strncmp(line, "!aim ", 5)) {  // !aim PLAYER MS
    int p = 0, ms = 0;
    sscanf(line + 5, "%d %d", &p, &ms);
    g_aimPlayer = p, g_aimUntil = GetTickCount() + ms;
  } else if (!strcmp(line, "!limits")) {
    tell_limits();
  } else if (!strncmp(line, "!walk ", 6)) {
    snprintf(g_walk.list + strlen(g_walk.list), sizeof g_walk.list - strlen(g_walk.list), "%s%s", g_walk.list[0] ? " " : "", line + 6);
  } else if (!strncmp(line, "!table ", 7)) {  // a table of the game, row by row
    struct Cell { const char* text; int hash; };
    struct Table { const char* name; int columns, rows; Cell* cells; }* t = nullptr;
    reinterpret_cast<void (*)(const char*, Table**)>(va(0x14026b0e0))(line + 7, &t);
    logf("table %s: %d columns, %d rows", line + 7, t ? t->columns : -1, t ? t->rows : -1);
    for (int r = 0; t && r < t->rows; r++) {
      std::string row;
      for (int c = 0; c < t->columns; c++) row += std::string(c ? " | " : "") + (t->cells[r * t->columns + c].text ? t->cells[r * t->columns + c].text : "");
      logf("  %d: %.300s", r, row.c_str());
    }
  } else if (!strcmp(line, "!hudmenus")) {
    for (int i = 0; i < at<int>(kHudMenus + 0x1438); i++)
      if (const uintptr_t m = at<uintptr_t>(kHudMenus + 0x38 + i * 8); m && (mem<int>(m, 0x50) & 4)) logf("hud menu %d %s%s, flags %x %x", i, mem<const char*>(m, 0) ? mem<const char*>(m, 0) : "-", menu_is_open(m) ? " (open)" : "", mem<int>(m, 0x4c), mem<int>(m, 0x50));
    for (int i = 0; i < at<int>(kUiMenus + 0x14c0); i++) logf("open %d %s", i, mem<const char*>(at<uintptr_t>(kUiMenus + 0x1440 + i * 8), 0));
    for (int i = 0; i < at<int>(kHudMenus + 0x14c0); i++) logf("hud open %d %s", i, mem<const char*>(at<uintptr_t>(kHudMenus + 0x1440 + i * 8), 0));
  } else if (!strncmp(line, "!orders ", 8)) {
    g_logOrders = atoi(line + 8) != 0;
  } else if (!strncmp(line, "!hurt ", 6)) {
    g_hurt = atoi(line + 6) == 2 ? 2 : 1;
  } else if (!strncmp(line, "!trace ", 7)) {
    g_trace = atoi(line + 7) != 0;
  } else if (!strncmp(line, "!find ", 6)) {
    snprintf(g_find, sizeof g_find, "%s", line + 6);
    g_find[strcspn(g_find, "\r\n")] = 0;
  } else if (!strncmp(line, "!put ", 5)) {
    sscanf(line + 5, "%f %f %f %f %f %f", g_put, g_put + 1, g_put + 2, g_put + 3, g_put + 4, g_put + 5);
  } else if (!strncmp(line, "!flash ", 7)) {
    g_flash = atoi(line + 7) == 2 ? 2 : 1;
  } else if (!strncmp(line, "!killall ", 9)) {
    g_killAll = atoi(line + 9) == 1 ? 1 : 2;
  } else if (!strncmp(line, "!god ", 5)) {
    g_god = atoi(line + 5);
  } else if (!strncmp(line, "!speed ", 7)) {
    g_speed.on = atoi(line + 7) != 0;
  } else if (!strncmp(line, "!try ", 5)) {
    g_try = atoi(line + 5);
  } else if (!strncmp(line, "!key ", 5)) {  // !key 13: a key for the menus
    menu_key(atoi(line + 5));
  } else if (!strcmp(line, "!menu")) {
    const uintptr_t m = top_menu();
    logf("menu %s, %d items, focus \"%s\", state %d, split screen %d", menu_name(m), menu_items(m), menu_focus(m), at<int>(0x140533cb8), g_lobby.on);
    for (int i = 0; i < menu_items(m); i++)
      if (const uintptr_t it = menu_item(m, i); *item_name(it))
        logf("  %d %s at %.0f %.0f, %.0f x %.0f, flags %x", i, item_name(it), mem<float>(it, 8), mem<float>(it, 12), mem<float>(it, 16), mem<float>(it, 20), mem<uint32_t>(it, 0x50));
  } else if (!strncmp(line, "!sheet ", 7)) {
    extern bool g_sheet;
    g_sheet = atoi(line + 7) != 0;
  } else if (!strncmp(line, "!kind ", 6)) {
    sscanf(line + 6, "%d %d", &g_kind[0], &g_kind[1]);
  } else if (!strcmp(line, "!glyphs")) {  // which button pictures read, and how big they come out (file or carried inside the mod)
    for (const char* p = "ABCDabcdefghijklmnouvwxyzsq"; *p; p++)
      for (int ps = 0; ps < 2; ps++)
        if (const Glyph* g = glyph_for(*p, ps)) logf("glyph %c %s %d x %d", *p, ps ? "ps3" : "xbox", g->w, g->h);
  } else if (!strncmp(line, "!psdiff ", 8)) {  // what changed in a player's state since the last time
    static uint8_t was[2][0x600];
    const int p = line[8] == '2';
    const uintptr_t ps = server_ps(p);
    std::string out;
    for (int o = 0; o < 0x600; o += 4)
      if (const int a = *reinterpret_cast<int*>(was[p] + o), b = mem<int>(ps, o); a != b && abs(b - a) < 100000) out += " " + std::to_string(o) + ":" + std::to_string(a) + ">" + std::to_string(b);
    logf("PSDIFF %d%.900s", p + 1, out.c_str());
    memcpy(was[p], reinterpret_cast<void*>(ps), sizeof was[p]);
  } else if (!strcmp(line, "!who")) {
    for (int p = 0; p < 2; p++) {
      const uintptr_t ps = server_ps(p);
      if (!at<uintptr_t>(0x140d96e70)) break;
      logf("player %d: connected %d, at %.0f %.0f %.0f, view %.1f %.1f, health %d, weapon %d %s, flags %x", p + 1, mem<int>(ps, 0xaca4), mem<float>(ps, 0x1c),
           mem<float>(ps, 0x20), mem<float>(ps, 0x24), mem<float>(ps, 0x108), mem<float>(ps, 0x10c), mem<int>(ps, 0x14c), mem<int>(ps, 0x2b4),
           weapon_def(mem<int>(ps, 0x2b4)) ? mem<const char*>(weapon_def(mem<int>(ps, 0x2b4)), 0) : "-", mem<uint32_t>(ps, 0xc));
    }
    for (int i = 0; i < 2; i++)
      logf("camera %d: at %.0f %.0f %.0f, yaw %.1f, pitch %.1f", i + 1, g_viewPos[i][0], g_viewPos[i][1], g_viewPos[i][2],
           atan2f(g_viewDir[i][1], g_viewDir[i][0]) * 57.29578f, -asinf(g_viewDir[i][2]) * 57.29578f);
    for (int p = 0; p < 2; p++) logf("use %d: hint %d entity %d text %d", p + 1, mem<int>(server_ps(p), 0x1a0), mem<int>(server_ps(p), 0x1a8), mem<int>(server_ps(p), 0x1a4));
    logf("players %d, slot 2 state %d, level time %d, split %d", at<int>(0x1403c3eb0), at<int>(0x1419b0320), at<int>(0x140d96ec8), g_split);
  } else {
    reinterpret_cast<void (*)(int, int, const char*)>(va(0x1401ef150))(0, 0, line);
  }
}
#endif
void hook_frame() {  // 0x1400d5b5f: once per frame, before it is drawn
#ifdef MW2SS_TEST
  walk_frame();
  tell_speed();
#endif
  p2_put_back();
  if (g_fovSet) *g_fovSet = 65, g_fovSet = nullptr;  // an error jumps out of the picture
  g_halves = false;
  g_pass = 0;
  end_screen_frame();
  static DWORD last = 0;
  if (GetTickCount() - last > 100) {
    last = GetTickCount();
#ifdef MW2SS_TEST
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
#endif
    static int state = -1;
    if (const int now = at<int>(0x140533cb8); now != state) logf("connection state %d -> %d", state, now), state = now;
  }
  static bool inMatch = false;  // the menus, the load, the match
  const int state = at<int>(0x140533cb8);
  if (state >= 3) inMatch = true;
  if (g_local && inMatch && state <= 1) local_stop();
  static DWORD waiting = 0;  // started, but no match came: an error on the way
  if (!g_local || state > 1) waiting = 0;
  else if (!waiting) waiting = tick();
  else if (GetTickCount() - waiting > 10000) waiting = 0, local_stop();
  if (state <= 1) inMatch = false;
  lobby_frame();
  input_frame();
  reinterpret_cast<void (*)()>(va(0x1400d5890))();
}

// ---- settings: mw2ss.cfg beside this DLL, made with the standard values the first time ----
void settings_load() {
  char path[MAX_PATH + 20], line[160], key[32];
  snprintf(path, sizeof path, "%smw2ss.cfg", g_dir);
  FILE* f = fopen(path, "r");
  if (!f) {
    if ((f = fopen(path, "w"))) {
      fputs("# MW2 Split-Screen. Read when the game starts; delete this file for the standard values.\n"
            "# sensitivity 1 to 10, invert and aim_assist 0 or 1, fov 65 to 90, hud_size in percent (50 to 200)\n"
        "# player1_half: 0 top, 1 bottom, 2 left, 3 right, 4 classic top, 5 classic bottom\n"
            "p1_sensitivity 5\np1_invert 0\np1_aim_assist 1\np1_fov 65\np2_sensitivity 5\np2_invert 0\np2_aim_assist 1\np2_fov 65\nhud_size 130\nplayer1_half 0\n", f);
      fclose(f);
    }
    return;
  }
  while (fgets(line, sizeof line, f)) {
    int v = 0;
    if (line[0] == '#' || sscanf(line, "%31s %d", key, &v) != 2) continue;
    if (!strcmp(key, "player1_half") && v >= 0 && v < kPlaces) g_place = v;
    if (!strcmp(key, "hud_size") && v >= 50 && v <= 200) g_hudScale = float(v) / 100.f;
    if (key[0] != 'p' || (key[1] != '1' && key[1] != '2') || key[2] != '_') continue;
    Pad& p = g_pads[key[1] - '1'];
    if (!strcmp(key + 3, "sensitivity") && v >= 1 && v <= 10) p.sens = v;
    if (!strcmp(key + 3, "rumble")) g_rumble[key[1] - '1'] = v != 0;
    if (!strcmp(key + 3, "fov") && v >= 65 && v <= 90) p.fov = v;
    if (!strcmp(key + 3, "invert")) p.invert = v != 0;
    if (!strcmp(key + 3, "aim_assist")) p.assist = v != 0;
  }
  fclose(f);
}

DWORD WINAPI init(void*) {
  g_base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
  GetModuleFileNameA(g_self, g_dir, sizeof g_dir);
  if (char* s = strrchr(g_dir, '\\')) s[1] = 0;
  if (GetFileAttributesA(g_dir) == INVALID_FILE_ATTRIBUTES) g_dir[0] = 0;  // letters this Windows cannot write so: the game runs in its folder anyway
  char path[MAX_PATH + 20];
  snprintf(path, sizeof path, "%smw2ss.log", g_dir);
  g_log = fopen(path, "w");
  logf("mw2ss loaded, base %llx", (unsigned long long)g_base);
  AddVectoredExceptionHandler(1, crash_handler);
  settings_load();
  for (HidPad& pad : g_hid) InitializeCriticalSection(&pad.lock);  // the game goes on meanwhile: before any hook that uses them
  InitializeCriticalSection(&g_p2.lock);
  InitializeCriticalSection(&g_roles);
  g_stubs = alloc_near(g_base, 0x1000);
  logf("frame of the match: %s", patch_call(0x1400d58fa, 0x1400bca00, reinterpret_cast<void*>(hook_active_frame)) ? "ok" : "FAILED");
  logf("begin of the frame: %s", patch_call(0x1400bcc6a, 0x14000c840, reinterpret_cast<void*>(hook_begin_frame)) ? "ok" : "FAILED");
  for (const uintptr_t site : {0x14004539c, 0x1400456ee})
    logf("views prepared: %s", patch_call(site, 0x14005c620, reinterpret_cast<void*>(hook_prepare_view)) ? "ok" : "FAILED");
  for (const uintptr_t site : {0x14005ba12, 0x14005c484})
    logf("clear of a view: %s", patch_call(site, 0x140051070, reinterpret_cast<void*>(hook_clear)) ? "ok" : "FAILED");
  logf("batches of both views: %s", install_lock_batches() ? "ok" : "FAILED");
  logf("room for two halves: %s", install_room() ? "ok" : "FAILED");
  logf("shadows for two views: %s", shadows_init() ? "ok" : "off while split");
  logf("controllers: %s", install_input() ? "ok" : "FAILED");
  logf("button pictures: %s", install_buttons() ? "ok" : "FAILED, names instead");
  logf("player 2 view: %s", install_player2() ? "ok" : "FAILED");
  bool serverHook = true;
  for (const uintptr_t site : {0x1401fc2efull}) serverHook = patch_call(site, 0x140233190, reinterpret_cast<void*>(hook_sv_frame)) && serverHook;
  logf("menus: %s", install_lobby() ? "ok" : "FAILED");
  logf("server frame: %s", serverHook ? "ok" : "FAILED");
  logf("rounds: %s", install_match() ? "ok" : "FAILED");
  logf("view hook: %s", patch_call(0x140094257, 0x1400ca4b0, reinterpret_cast<void*>(hook_scene)) ? "ok" : "FAILED");
  logf("frame hook: %s", patch_call(0x1400d5b5f, 0x1400d5890, reinterpret_cast<void*>(hook_frame)) ? "ok" : "FAILED");  // last: it needs all the others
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
