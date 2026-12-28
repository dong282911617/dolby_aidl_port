// ============================================================================
// dms_poc.cpp —— S199｜AIDL DMS 的 A 层 PoC（DMS 内核 + 回调面）
// EN: dms_poc.cpp — S199 | A-layer PoC of AIDL DMS (DMS kernel + callback surface)
//
// 设计依据：audit/s190/S199_A_LAYER_FEASIBILITY.md
// EN: Design basis: audit/s190/S199_A_LAYER_FEASIBILITY.md
//   §2.1 对象图 / §4.2 调用序 / §6 PoC 边界 / §8 首轮实测 / §9 回调面实测
// EN:    section 2.1 object graph / 4.2 call order / 6 PoC boundary / 8 first round measurements / 9 callback surface measurements
//
// 做法：dlopen("/vendor/lib64/libdlbdsservice.so") + dlsym 裸指针直调，
// EN: Approach: dlopen("/vendor/lib64/libdlbdsservice.so") + dlsym raw pointer direct calls,
//       **不链接任何原厂 .so、不引入 HIDL 头、不使用 HIDL 类型、不用 STL 容器**。
// EN:       **links no stock .so, includes no HIDL header, uses no HIDL types, no STL containers**.
//
// 本文件包含三块：
// EN: This file has three parts:
//   [A] DMS 内核：getInstance → getDsContext → new(0x30) DsManager + init → 读/写参数
// EN:    [A] DMS kernel: getInstance -> getDsContext -> new(0x30) DsManager + init -> read/write parameters
//   [B] 回调面：自建 OnDsContextChange vtable 的 Observer，注册到 DsContext，
// EN:    [B] callback surface: self-built OnDsContextChange vtable Observer, registered with DsContext,
//               在真机上确认每个槽位（谁调用、什么触发）
// EN:                confirming each slot on a real device (who calls it, what triggers it)
//   [C] 证据：运行时 dump DsContextChangeObservable 的 vtable（符号名级），
// EN:    [C] evidence: runtime dump of DsContextChangeObservable's vtable (symbol name level),
//               以及 /proc/self/maps 里的 HIDL 借用情况
// EN:                plus the HIDL borrowing situation in /proc/self/maps
//
// ---- ABI 备忘（实测，详见 §8.7 / §9）------------------------------------
// EN: ---- ABI notes (measured, see section 8.7 / 9) ------------------------------------
//   * 返回非平凡对象（std::string / std::vector）的函数：返回槽在 **x8**，
// EN:    * functions returning non-trivial objects (std::string / std::vector): the return slot is in **x8**,
//     必须声明成 24 字节 POD by value（声明成 `void f(T* ret, void* self, …)`
// EN:      must be declared as a 24-byte POD by value (declaring `void f(T* ret, void* self, ...)`
//     会把 ret 塞进 x0、x8 留垃圾 → 库往野指针写 → SIGSEGV）。
// EN:      would put ret into x0 and leave garbage in x8 -> the lib writes to a wild pointer -> SIGSEGV).
//   * DsManager::setParameter(int,int,std::vector<int>) 的 vector 是 by-value →
// EN:    * DsManager::setParameter(int,int,std::vector<int>) takes the vector by value ->
//     **x3 = 指向 vector 对象的指针**，函数体内不析构/不搬移 → 传栈上 {begin,end,cap} 安全。
// EN:      **x3 = pointer to the vector object**, the function body neither destroys nor moves it -> passing a stack {begin,end,cap} is safe.
//   * DsManager::getProfileNameLen(int) 返回 **长度+1（含 NUL）**（@0x54620 add w0,w20,#1）。
// EN:    * DsManager::getProfileNameLen(int) returns **length+1 (including NUL)** (@0x54620 add w0,w20,#1).
// ============================================================================

#include <android/log.h>
#include <dlfcn.h>
#include <link.h>
#include <signal.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// ---------------------------------------------------------------------------
#define TAG "S199-POC"
static const char *g_step = "start";

#define LOGI(...)                                                              \
  do {                                                                        \
    fprintf(stdout, "S199-POC " __VA_ARGS__);                                  \
    fputc('\n', stdout);                                                       \
    fflush(stdout);                                                            \
    __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__);                    \
  } while (0)

// ===========================================================================
// 偏移 / 尺寸常量（全部来自反汇编，标注来源；基线用 /vendor/lib64 那份
// EN: Offset / size constants (all from disassembly, source noted; baseline is the /vendor/lib64 copy
// md5=621cd1ba6b67df503ff99811181213f1，见文档 §8.7 P4）
// EN: md5=621cd1ba6b67df503ff99811181213f1, see doc section 8.7 P4)
// ===========================================================================
static constexpr size_t kSizeofDsManager = 0x30;    // DolbyManagerService::onFirstRef @0x56910
static constexpr size_t kOffDsMgrDsContext = 0x10;  // DsManager::init @0x54100 str x0,[x19,#16]
static constexpr size_t kOffDsMgrDapEffect = 0x20;  // DsManager::init @0x54148
static constexpr size_t kOffDsMgrFlag = 0x28;       // DsManager::init @0x5410c
[[maybe_unused]] static constexpr size_t kOffCtxMgrDsContext = 0x10;  // getDsContext @0x380d8

// ---- OnDsContextChange 槽位（vptr 相对偏移）--------------------------------
// EN: ---- OnDsContextChange slot layout (offsets relative to the vptr) --------------------------------
// 证据链：DsContextChangeObservable::<X> 会遍历 std::list 的每个观察者，
// EN: Evidence chain: DsContextChangeObservable::<X> iterates every observer in the std::list,
//         执行 `ldr x0,[node+32]`（观察者指针）→ `ldr x8,[x0]`（vptr）
// EN:          doing `ldr x0,[node+32]` (observer pointer) -> `ldr x8,[x0]` (vptr)
//         → `ldr x8,[x8,#N]` → `blr x8`。下面每个 N 都给出"哪条指令"。
// EN:          -> `ldr x8,[x8,#N]` -> `blr x8`. Below every N is given with "which instruction".
// vtable 符号 _ZTVN5dolby25DsContextChangeObservableE 大小 0x60（12 项
// EN: vtable symbol _ZTVN5dolby25DsContextChangeObservableE size 0x60 (12 entries
// = offset-to-top + typeinfo + 10 个函数指针）⇒ 函数槽为 +0x00 … +0x48。
// EN: = offset-to-top + typeinfo + 10 function pointers) => the function slots are +0x00 ... +0x48.
static constexpr size_t kSlotDtor1                    = 0x00;  // D1 完整对象析构（推断，见 §9 vtable dump）
// EN: D1 complete object destructor (inferred, see section 9 vtable dump)
static constexpr size_t kSlotDtor2                    = 0x08;  // D0 删除对象析构（推断）
// EN: D0 deleting object destructor (inferred)
static constexpr size_t kSlotOnLoad                   = 0x10;  // Observable::onLoad      @0x321b8 ldr x8,[x8,#16]
static constexpr size_t kSlotOnDapOnChanged           = 0x18;  // ...::onDapOnChanged     @0x32260 ldr x8,[x8,#24]
static constexpr size_t kSlotOnSelectedProfileChanged = 0x20;  // ...::onSelectedProfileChanged @0x32300 ldr x8,[x8,#32]
static constexpr size_t kSlotOnSelProfileParamChanged = 0x28;  // ...::onSelectedProfileParameterChanged @0x323a8
static constexpr size_t kSlotOnSelProfileEpChanged    = 0x30;  // ...::onSelectedProfileEndpointChanged  @0x3245c
static constexpr size_t kSlotOnSelProfileIeqChanged   = 0x38;  // ...::onSelectedProfileIeqChanged       @0x32508
static constexpr size_t kSlotOnSelProfileGeqChanged   = 0x40;  // ...::onSelectedProfileGeqChanged       @0x325b0
static constexpr size_t kSlotOnSelTuningChanged       = 0x48;  // ...::onSelectedTuningChanged           @0x32664

static constexpr int kNumSlots = 10;   // vtable 里 10 个函数指针（+0x00 … +0x48）
// EN: the 10 function pointers in the vtable (+0x00 ... +0x48)

struct SlotInfo {
  size_t off;
  const char *name;
  int nargs;      // 除 this 之外的参数个数（按反汇编符号签名）
  // EN: number of arguments besides this (per the disassembly symbol signature)
};
static constexpr SlotInfo kSlots[kNumSlots] = {
    {kSlotDtor1, "~DsContextChangeObservable (D1)", 0},
    {kSlotDtor2, "~DsContextChangeObservable (D0)", 0},
    {kSlotOnLoad, "onLoad(DsContext&)", 1},
    {kSlotOnDapOnChanged, "onDapOnChanged(DsContext&,bool)", 2},
    {kSlotOnSelectedProfileChanged, "onSelectedProfileChanged(DsContext&)", 1},
    {kSlotOnSelProfileParamChanged, "onSelectedProfileParameterChanged(DsContext&,Profile&)", 2},
    {kSlotOnSelProfileEpChanged, "onSelectedProfileEndpointChanged(DsContext&,Port,ProfileEndpoint&)", 3},
    {kSlotOnSelProfileIeqChanged, "onSelectedProfileIeqChanged(DsContext&,IeqPreset&)", 2},
    {kSlotOnSelProfileGeqChanged, "onSelectedProfileGeqChanged(DsContext&,GeqPreset&)", 2},
    {kSlotOnSelTuningChanged, "onSelectedTuningChanged(DsContext&,Port,Tuning&)", 3},
};

// ===========================================================================
// libc++ 24 字节对象布局（不链 libc++，只镜像布局）
// EN: libc++ 24-byte object layout (do not link libc++, only mirror the layout)
// ===========================================================================
struct alignas(16) CxxVec24 {   // std::__1::vector<int> {begin,end,cap}
  int *begin;
  int *end;
  int *cap;
};
struct alignas(16) CxxStr24 {   // std::__1::string
  unsigned char b[24];
};

static void cxxstr_read(const CxxStr24 &s, const char **out, size_t *len) {
  if (s.b[0] & 1u) {
    *len = *reinterpret_cast<const size_t *>(s.b + 8);
    *out = *reinterpret_cast<const char *const *>(s.b + 16);
  } else {
    *len = static_cast<size_t>(s.b[0] >> 1);
    *out = reinterpret_cast<const char *>(s.b + 1);
  }
}

// ===========================================================================
// [B] 自建 vtable 的 Observer
// EN: [B] the self-built vtable Observer
//   对象只有一个字段 vptr；vtable 12 项（2 头 + 10 函数）。
// EN:    the object has only one field vptr; vtable 12 entries (2 header + 10 functions).
//   每个槽都是**我们自己的**函数，只做计数 + 打印，绝不跳转到未知指针。
// EN:    every slot is **our own** function, only counts + prints, never jumps to an unknown pointer.
// ===========================================================================
static volatile int g_cbHits[kNumSlots];
static volatile int g_totalHits[kNumSlots];    // 全程累计（§9 汇总表用）
// EN: cumulative over the whole run (for the section 9 summary table)
static volatile uintptr_t g_cbArgs[kNumSlots][3];
static volatile uintptr_t g_lastArgs[kNumSlots][3];   // 不复位：汇总表用
// EN: not reset: used for the summary table

template <int IDX>
static void cb_stub(void *self, uintptr_t a0, uintptr_t a1, uintptr_t a2) {
  const SlotInfo &si = kSlots[IDX];
  g_cbHits[IDX] = g_cbHits[IDX] + 1;
  g_totalHits[IDX] = g_totalHits[IDX] + 1;
  g_cbArgs[IDX][0] = a0;
  g_cbArgs[IDX][1] = a1;
  g_cbArgs[IDX][2] = a2;
  g_lastArgs[IDX][0] = a0;
  g_lastArgs[IDX][1] = a1;
  g_lastArgs[IDX][2] = a2;
  if (si.nargs == 0) {
    LOGI("CB slot=+0x%02zx %-52s self=%p args=0", si.off, si.name, self);
  } else if (si.nargs == 1) {
    LOGI("CB slot=+0x%02zx %-52s self=%p args=1 arg0=0x%lx", si.off, si.name, self,
         static_cast<unsigned long>(a0));
  } else if (si.nargs == 2) {
    LOGI("CB slot=+0x%02zx %-52s self=%p args=2 arg0=0x%lx arg1=0x%lx", si.off, si.name, self,
         static_cast<unsigned long>(a0), static_cast<unsigned long>(a1));
  } else {
    LOGI("CB slot=+0x%02zx %-52s self=%p args=3 arg0=0x%lx arg1=0x%lx arg2=0x%lx", si.off,
         si.name, self, static_cast<unsigned long>(a0), static_cast<unsigned long>(a1),
         static_cast<unsigned long>(a2));
  }
}

// vtable: [0]=offset-to-top, [1]=typeinfo(NULL 即可：库侧不会 RTTI 我们的对象),
// EN: vtable: [0]=offset-to-top, [1]=typeinfo (NULL is fine: the lib side does not RTTI our object),
//         [2..11] = 函数槽（对应 vptr+0x00 … vptr+0x48）
// EN:         [2..11] = function slots (corresponding to vptr+0x00 ... vptr+0x48)
static void *g_obsVt[2 + kNumSlots] = {
    0,
    0,
    reinterpret_cast<void *>(&cb_stub<0>),
    reinterpret_cast<void *>(&cb_stub<1>),
    reinterpret_cast<void *>(&cb_stub<2>),
    reinterpret_cast<void *>(&cb_stub<3>),
    reinterpret_cast<void *>(&cb_stub<4>),
    reinterpret_cast<void *>(&cb_stub<5>),
    reinterpret_cast<void *>(&cb_stub<6>),
    reinterpret_cast<void *>(&cb_stub<7>),
    reinterpret_cast<void *>(&cb_stub<8>),
    reinterpret_cast<void *>(&cb_stub<9>),
};

struct ObserverObj {
  void *vptr;      // = &g_obsVt[2]（Itanium ABI：对象里存的是"第一个函数槽"的地址）
  // EN: = &g_obsVt[2] (Itanium ABI: the object stores the address of the "first function slot")
  uint64_t magic;  // 自检用
  // EN: for self-check
};
static ObserverObj g_obs;

// ===========================================================================
// 函数指针
// EN: function pointers
// ===========================================================================
typedef void *(*fn_getInstance)();
typedef void *(*fn_getDsContext)(void *self);
typedef void (*fn_ctor)(void *self);
typedef int (*fn_init)(void *self);
typedef int (*fn_i_v)(void *self);
typedef int (*fn_i_i)(void *self, int a);
typedef void (*fn_v_bb)(void *self, int b);                  // setDsOn(bool)/setSelectedProfile(int)
typedef CxxVec24 (*fn_getParam)(void *self, int profile, int param);        // sret x8
typedef int (*fn_setParam)(void *self, int profile, int param, CxxVec24 *v);
typedef CxxStr24 (*fn_getName)(void *self, int profile);                    // sret x8
typedef void (*fn_regObs)(void *dsCtx, void *obs);
typedef CxxStr24 (*fn_getTuningName)(void *self, int port);
typedef int (*fn_availLen)(void *self, int port);
typedef CxxVec24 (*fn_availList)(void *self, int port);   // vector<string>: 24B 头
// EN: vector<string>: 24B header

struct SymSpec {
  const char *mangled;
  uintptr_t expected_off;
  const char *note;
};
static constexpr SymSpec kSyms[] = {
    {"_ZN7android9SingletonIN5dolby16DsContextManagerEE11getInstanceEv", 0x37bf8, "getInstance()"},
    {"_ZN5dolby16DsContextManager12getDsContextEv", 0x380bc, "getDsContext()"},
    {"_ZN5dolby9DsManagerC1Ev", 0x5404c, "DsManager::DsManager()"},
    {"_ZN5dolby9DsManager4initEv", 0x54098, "DsManager::init()"},
    {"_ZN5dolby9DsManager16getNumOfProfilesEv", 0x545c0, "getNumOfProfiles()"},
    {"_ZN5dolby9DsManager7getDsOnEv", 0x54580, "getDsOn()"},
    {"_ZN5dolby9DsManager18getSelectedProfileEv", 0x546e0, "getSelectedProfile()"},
    {"_ZN5dolby9DsManager17getProfileNameLenEi", 0x545c8, "getProfileNameLen(int)"},
    {"_ZN5dolby9DsManager14getProfileNameEi", 0x54638, "getProfileName(int)"},
    {"_ZN5dolby9DsManager12getParameterEii", 0x548b8, "getParameter(int,int)"},
    {"_ZN5dolby9DsManager12setParameterEiiNSt3__16vectorIiNS1_9allocatorIiEEEE", 0x54800, "setParameter(int,int,vec)"},
    {"_ZN5dolby9DsManager7setDsOnEb", 0x54428, "setDsOn(bool)"},
    {"_ZN5dolby9DsManager18setSelectedProfileEi", 0x54660, "setSelectedProfile(int)"},
    {"_ZN5dolby9DsContext16registerObserverEPNS_17OnDsContextChangeE", 0x33530, "DsContext::registerObserver"},
    {"_ZN5dolby9DsContext18unregisterObserverEPNS_17OnDsContextChangeE", 0x33568, "DsContext::unregisterObserver"},
    {"_ZTVN5dolby25DsContextChangeObservableE", 0x5bb78, "vtable of DsContextChangeObservable"},
};
static constexpr size_t kSymCount = sizeof(kSyms) / sizeof(kSyms[0]);

static struct {
  void *h = nullptr;
  uintptr_t base = 0;
  fn_getInstance getInstance = nullptr;
  fn_getDsContext getDsContext = nullptr;
  fn_ctor dsm_ctor = nullptr;
  fn_init dsm_init = nullptr;
  fn_i_v getNumOfProfiles = nullptr;
  fn_i_v getDsOn = nullptr;
  fn_i_v getSelectedProfile = nullptr;
  fn_i_i getProfileNameLen = nullptr;
  fn_getName getProfileName = nullptr;
  fn_getParam getParameter = nullptr;
  fn_setParam setParameter = nullptr;
  fn_v_bb setDsOn = nullptr;
  fn_v_bb setSelectedProfile = nullptr;
  fn_regObs registerObserver = nullptr;
  fn_regObs unregisterObserver = nullptr;
  void **vtable = nullptr;
} G;

// ===========================================================================
// 崩溃兜底
// EN: crash fallback
// ===========================================================================
static void on_fatal(int sig, siginfo_t *si, void *uc) {
  const char *p = "\nS199-POC !!CRASH!! step: ";
  (void)!write(1, p, strlen(p));
  (void)!write(1, g_step, strlen(g_step));
  char line[160];
  uintptr_t addr = si ? reinterpret_cast<uintptr_t>(si->si_addr) : 0;
  uintptr_t pc = 0;
#if defined(__aarch64__)
  if (uc) pc = static_cast<uintptr_t>(reinterpret_cast<ucontext_t *>(uc)->uc_mcontext.pc);
#endif
  int n = snprintf(line, sizeof(line), " signal=%d si_addr=%p pc=%p", sig,
                   reinterpret_cast<void *>(addr), reinterpret_cast<void *>(pc));
  if (n > 0) (void)!write(1, line, static_cast<size_t>(n));
  (void)!write(1, "\n", 1);
  _exit(139);
}

static void install_crash_handlers() {
  struct sigaction sa;
  memset(&sa, 0, sizeof(sa));
  sa.sa_sigaction = on_fatal;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = SA_RESETHAND | SA_SIGINFO;
  sigaction(SIGSEGV, &sa, nullptr);
  sigaction(SIGBUS, &sa, nullptr);
  sigaction(SIGABRT, &sa, nullptr);
  sigaction(SIGILL, &sa, nullptr);
  sigaction(SIGFPE, &sa, nullptr);
}

static int count_maps(const char *needle, char *first_line, size_t first_len) {
  FILE *f = fopen("/proc/self/maps", "r");
  if (!f) return -1;
  char line[512];
  int n = 0;
  bool got = false;
  while (fgets(line, sizeof(line), f)) {
    if (strstr(line, needle)) {
      if (!got && first_line && first_len) {
        strncpy(first_line, line, first_len - 1);
        first_line[first_len - 1] = 0;
        got = true;
      }
      n++;
    }
  }
  fclose(f);
  return n;
}

static void reset_cb_stats() {
  for (int i = 0; i < kNumSlots; i++) {
    g_cbHits[i] = 0;
    g_cbArgs[i][0] = 0;
    g_cbArgs[i][1] = 0;
    g_cbArgs[i][2] = 0;
  }
}
static void reset_cb_totals() {
  for (int i = 0; i < kNumSlots; i++) g_totalHits[i] = 0;
}

// ===========================================================================
int main() {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  install_crash_handlers();
  memset(&g_obs, 0, sizeof(g_obs));
  g_obs.vptr = reinterpret_cast<void *>(&g_obsVt[2]);
  g_obs.magic = 0x53313939504F4301ULL;   // "S199POC" + 1
  reset_cb_stats();
  reset_cb_totals();

  LOGI("==== S199 A 层 PoC (内核+回调) begin pid=%d ====", static_cast<int>(getpid()));

  // ---- stage0 环境 --------------------------------------------------------
  // EN: ---- stage0 environment --------------------------------------------------------
  g_step = "stage0-env";
  {
    const char *xml = "/vendor/etc/dolby/dax-default.xml";
    const char *db = "/data/vendor/dolby/dax_sqlite3.db";
    LOGI("stage0 xml exists=%d readable=%d | db exists=%d", access(xml, F_OK) == 0,
         access(xml, R_OK) == 0, access(db, F_OK) == 0);
    if (access(xml, R_OK) != 0) {
      LOGI("stage0 FAIL: dax-default.xml 不可读");
      return 10;
    }
  }

  // ---- stage1 dlopen ------------------------------------------------------
  g_step = "stage1-dlopen";
  const char *LIB = getenv("S199_LIB");
  if (!LIB || !*LIB) LIB = "/vendor/lib64/libdlbdsservice.so";
  G.h = dlopen(LIB, RTLD_NOW | RTLD_GLOBAL);
  if (!G.h) {
    LOGI("stage1 dlopen(%s) FAIL: %s", LIB, dlerror());
    return 11;
  }
  LOGI("stage1 dlopen(%s) ok", LIB);

  // ---- stage2 dlsym -------------------------------------------------------
  g_step = "stage2-dlsym";
  void *p_vtable = nullptr;
  for (size_t i = 0; i < kSymCount; i++) {
    void *p = dlsym(G.h, kSyms[i].mangled);
    if (!p) {
      LOGI("stage2 dlsym FAIL [%zu] %s : %s", i, kSyms[i].mangled, dlerror());
      return 12;
    }
    Dl_info info;
    if (G.base == 0 && dladdr(p, &info) && info.dli_fbase)
      G.base = reinterpret_cast<uintptr_t>(info.dli_fbase);
    uintptr_t off = reinterpret_cast<uintptr_t>(p) - G.base;
    LOGI("stage2 dlsym[%2zu] off=0x%05zx expect=0x%05zx %s  %s", i, static_cast<size_t>(off),
         static_cast<size_t>(kSyms[i].expected_off),
         (off == kSyms[i].expected_off) ? "OK" : "MISMATCH(!)", kSyms[i].note);
    const char *m = kSyms[i].mangled;
    if (!strcmp(m, kSyms[0].mangled)) G.getInstance = (fn_getInstance)p;
    else if (!strcmp(m, kSyms[1].mangled)) G.getDsContext = (fn_getDsContext)p;
    else if (!strcmp(m, kSyms[2].mangled)) G.dsm_ctor = (fn_ctor)p;
    else if (!strcmp(m, kSyms[3].mangled)) G.dsm_init = (fn_init)p;
    else if (!strcmp(m, kSyms[4].mangled)) G.getNumOfProfiles = (fn_i_v)p;
    else if (!strcmp(m, kSyms[5].mangled)) G.getDsOn = (fn_i_v)p;
    else if (!strcmp(m, kSyms[6].mangled)) G.getSelectedProfile = (fn_i_v)p;
    else if (!strcmp(m, kSyms[7].mangled)) G.getProfileNameLen = (fn_i_i)p;
    else if (!strcmp(m, kSyms[8].mangled)) G.getProfileName = (fn_getName)p;
    else if (!strcmp(m, kSyms[9].mangled)) G.getParameter = (fn_getParam)p;
    else if (!strcmp(m, kSyms[10].mangled)) G.setParameter = (fn_setParam)p;
    else if (!strcmp(m, kSyms[11].mangled)) G.setDsOn = (fn_v_bb)p;
    else if (!strcmp(m, kSyms[12].mangled)) G.setSelectedProfile = (fn_v_bb)p;
    else if (!strcmp(m, kSyms[13].mangled)) G.registerObserver = (fn_regObs)p;
    else if (!strcmp(m, kSyms[14].mangled)) G.unregisterObserver = (fn_regObs)p;
    else if (!strcmp(m, kSyms[15].mangled)) p_vtable = p;
  }
  LOGI("stage2 module base=%p", reinterpret_cast<void *>(G.base));

  // ---- stage2b：运行时 dump 原厂 vtable（符号名级证据）--------------------
  // EN: ---- stage2b: runtime dump of the stock vtable (symbol-name-level evidence) --------------------
  g_step = "stage2b-vtable";
  if (p_vtable) {
    G.vtable = reinterpret_cast<void **>(p_vtable);
    LOGI("stage2b _ZTVN5dolby25DsContextChangeObservableE @%p : off2top=%ld typeinfo=%p",
         p_vtable, static_cast<long>(reinterpret_cast<intptr_t>(G.vtable[0])),
         G.vtable[1]);
    for (int i = 0; i < kNumSlots; i++) {
      void *fn = G.vtable[2 + i];
      Dl_info di;
      const char *nm = "?";
      if (fn && dladdr(fn, &di) && di.dli_sname) nm = di.dli_sname;
      LOGI("stage2b   vptr+0x%02zx = %p  %s", static_cast<size_t>(i * 8),
           fn ? fn : nullptr, nm);
    }
  } else {
    LOGI("stage2b vtable symbol 未解析到（跳过 dump）");
  }

  // ---- stage3/4：内核初始化 ----------------------------------------------
  // EN: ---- stage3/4: kernel initialisation ----------------------------------------------
  g_step = "stage3-getInstance";
  void *mgr = G.getInstance();
  LOGI("stage3 getInstance() -> mgr=%p", mgr);
  g_step = "stage4-getDsContext";
  void *dsCtx = mgr ? G.getDsContext(mgr) : nullptr;
  LOGI("stage4 getDsContext() -> dsCtx=%p", dsCtx);
  if (!dsCtx) {
    LOGI("stage4 dsCtx==nullptr → init 未成功；**不调用任何 DsManager 方法**（防崩）");
    LOGI("RESULT dsCtx=FAIL");
    return 20;
  }

  g_step = "stage5-DsManager-new";
  void *dm = calloc(1, kSizeofDsManager);
  G.dsm_ctor(dm);
  LOGI("stage5 new DsManager(0x%zx)=%p ctor done", kSizeofDsManager, dm);
  g_step = "stage6-DsManager-init";
  int rc = G.dsm_init(dm);
  LOGI("stage6 DsManager::init() -> rc=%d", rc);
  void *dmCtx = *reinterpret_cast<void **>(static_cast<char *>(dm) + kOffDsMgrDsContext);
  LOGI("stage6 probe dm+0x10=%p (==getDsContext? %s)  dm+0x20=%p dm+0x28=%d", dmCtx,
       dmCtx == dsCtx ? "YES" : "NO",
       *reinterpret_cast<void **>(static_cast<char *>(dm) + kOffDsMgrDapEffect),
       *reinterpret_cast<int *>(static_cast<char *>(dm) + kOffDsMgrFlag));

  g_step = "stage7-read";
  int nProfiles = G.getNumOfProfiles(dm);
  int dapOn = G.getDsOn(dm);
  int selProfile = G.getSelectedProfile(dm);
  int nameLen = G.getProfileNameLen(dm, 1);
  CxxStr24 nm1 = G.getProfileName(dm, 1);
  const char *np = nullptr;
  size_t nl = 0;
  cxxstr_read(nm1, &np, &nl);
  LOGI("stage7 profiles=%d dapOn=%d selected=%d profileName(1)=\"%.*s\"(len=%zu, lenApi=%d)",
       nProfiles, dapOn, selProfile, static_cast<int>(nl), np ? np : "", nl, nameLen);

  int profile = (selProfile >= 0 && selProfile < nProfiles) ? selProfile : 0;
  const int kParam = 104;  // ieid（S190/DsParams）
  // EN: ieid (S190/DsParams)

  // ---- stage8：装 Observer ------------------------------------------------
  // EN: ---- stage8: install Observer ------------------------------------------------
  g_step = "stage8-registerObserver";
  LOGI("stage8 observer obj=%p vptr=%p (self-built vtable, 10 slots)", &g_obs, g_obs.vptr);
  reset_cb_stats();
  G.registerObserver(dsCtx, &g_obs);
  LOGI("stage8 registerObserver done; onLoad(+0x10) hits=%d (注册即回调)", (int)g_cbHits[2]);

  // ---- stage9：触发 1 —— 改参数（ieid 104 取反）--------------------------
  // EN: ---- stage9: trigger 1 — change a parameter (ieid 104 inverted) --------------------------
  g_step = "stage9-trigger-setParameter";
  {
    CxxVec24 v0 = G.getParameter(dm, profile, kParam);
    int base = (v0.begin && v0.end && v0.begin < v0.end) ? v0.begin[0] : 0;
    int target = base ? 0 : 1;
    reset_cb_stats();
    int vals[1] = {target};
    CxxVec24 v{vals, vals + 1, vals + 1};
    LOGI("stage9 [T1] setParameter(pf=%d, param=%d, {%d}) (baseline=%d)", profile, kParam, target,
         base);
    int r = G.setParameter(dm, profile, kParam, &v);
    LOGI("stage9 [T1] rc=%d  callbacks fired (per slot):", r);
    for (int i = 0; i < kNumSlots; i++)
      if (g_cbHits[i]) LOGI("stage9 [T1]   hit +0x%02zx %s x%d", kSlots[i].off, kSlots[i].name,
                            (int)g_cbHits[i]);
    CxxVec24 vb = G.getParameter(dm, profile, kParam);
    LOGI("stage9 [T1] readback=%d (expect %d)", (vb.begin && vb.end) ? vb.begin[0] : -999, target);
    // 还原
    // EN: restore
    int rv[1] = {base};
    CxxVec24 vr{rv, rv + 1, rv + 1};
    G.setParameter(dm, profile, kParam, &vr);
    LOGI("stage9 [T1] restored to %d", base);
  }

  // ---- stage10：触发 2 —— 切 profile -------------------------------------
  // EN: ---- stage10: trigger 2 — switch profile -------------------------------------
  g_step = "stage10-trigger-setSelectedProfile";
  if (nProfiles > 1) {
    int other = (profile + 1) % nProfiles;
    reset_cb_stats();
    LOGI("stage10 [T2] setSelectedProfile(%d) (was %d)", other, profile);
    G.setSelectedProfile(dm, other);
    LOGI("stage10 [T2] now=%d  callbacks fired:", G.getSelectedProfile(dm));
    for (int i = 0; i < kNumSlots; i++)
      if (g_cbHits[i]) LOGI("stage10 [T2]   hit +0x%02zx %s x%d", kSlots[i].off, kSlots[i].name,
                            (int)g_cbHits[i]);
    G.setSelectedProfile(dm, profile);   // 还原
    // EN: restore
    LOGI("stage10 [T2] restored selected=%d", G.getSelectedProfile(dm));
  } else {
    LOGI("stage10 [T2] 只有 %d 个 profile，跳过", nProfiles);
  }

  // ---- stage11：触发 3 —— 总开关 -----------------------------------------
  // EN: ---- stage11: trigger 3 — master switch -----------------------------------------
  g_step = "stage11-trigger-setDsOn";
  {
    reset_cb_stats();
    int off = dapOn ? 0 : 1;
    LOGI("stage11 [T3] setDsOn(%d) (was %d)", off, dapOn);
    G.setDsOn(dm, off);
    LOGI("stage11 [T3] now=%d  callbacks fired:", G.getDsOn(dm));
    for (int i = 0; i < kNumSlots; i++)
      if (g_cbHits[i]) LOGI("stage11 [T3]   hit +0x%02zx %s x%d", kSlots[i].off, kSlots[i].name,
                            (int)g_cbHits[i]);
    G.setDsOn(dm, dapOn);   // 还原
    // EN: restore
    LOGI("stage11 [T3] restored dapOn=%d", G.getDsOn(dm));
  }

  // ---- stage11b：触发 4 —— GEQ 频段（param 110 = gebg, 20 段）------------
  // EN: ---- stage11b: trigger 4 — GEQ band (param 110 = gebg, 20 bands) -------------
  // 触发链：setParameter → ParameterAdapter(110) → DsContext::setProfileGeqParameter
  // EN: trigger chain: setParameter -> ParameterAdapter(110) -> DsContext::setProfileGeqParameter
  //         (@0x346a0 `ldr x8,[x8,#64]` = Observable +0x40 = onSelectedProfileGeqChanged)
  // 可逆：只动 band[0] 取反，随后写回原 20 个值。
  // EN: reversible: only inverts band[0], then writes the original 20 values back.
  g_step = "stage11b-trigger-geq";
  {
    const int kGeq = 110;
    CxxVec24 g0 = G.getParameter(dm, profile, kGeq);
    size_t n = (g0.begin && g0.end) ? static_cast<size_t>(g0.end - g0.begin) : 0;
    LOGI("stage11b [T4] baseline getParameter(%d,%d) -> n=%zu band0=%d", profile, kGeq, n,
         n ? g0.begin[0] : -999);
    if (n >= 1) {
      int *orig = static_cast<int *>(malloc(n * sizeof(int)));
      int *nw = static_cast<int *>(malloc(n * sizeof(int)));
      memcpy(orig, g0.begin, n * sizeof(int));
      memcpy(nw, orig, n * sizeof(int));
      nw[0] = orig[0] ? 0 : 1;
      reset_cb_stats();
      CxxVec24 v{nw, nw + n, nw + n};
      LOGI("stage11b [T4] setParameter(%d,%d, band0 %d->%d)", profile, kGeq, orig[0], nw[0]);
      int r = G.setParameter(dm, profile, kGeq, &v);
      LOGI("stage11b [T4] rc=%d  callbacks fired:", r);
      for (int i = 0; i < kNumSlots; i++)
        if (g_cbHits[i]) LOGI("stage11b [T4]   hit +0x%02zx %s x%d", kSlots[i].off, kSlots[i].name,
                              (int)g_cbHits[i]);
      CxxVec24 gb = G.getParameter(dm, profile, kGeq);
      LOGI("stage11b [T4] readback band0=%d (expect %d)",
           (gb.begin && gb.end) ? gb.begin[0] : -999, nw[0]);
      CxxVec24 vr{orig, orig + n, orig + n};
      G.setParameter(dm, profile, kGeq, &vr);
      LOGI("stage11b [T4] restored band0=%d", orig[0]);
      free(orig);
      free(nw);
    } else {
      LOGI("stage11b [T4] param %d 无 translator（n=0），跳过", kGeq);
    }
  }

  // ---- stage12：注销 ------------------------------------------------------
  // EN: ---- stage12: unregister ------------------------------------------------------
  g_step = "stage12-unregisterObserver";
  G.unregisterObserver(dsCtx, &g_obs);
  LOGI("stage12 unregisterObserver done");

  // ---- stage13：回调面汇总表（全程累计）---------------------------------
  // EN: ---- stage13: callback surface summary table (cumulative over the run) ---------------------------------
  g_step = "stage13-cb-summary";
  LOGI("============ §9 回调槽位汇总（本次运行累计命中） ============");
  LOGI("%-7s %-50s %-5s %s", "offset", "语义（mangled 见 §9 表）", "hits", "last args");
  for (int i = 0; i < kNumSlots; i++) {
    if (kSlots[i].nargs == 0)
      LOGI("+0x%02zx   %-50s %-5d -", kSlots[i].off, kSlots[i].name, (int)g_totalHits[i]);
    else if (kSlots[i].nargs == 1)
      LOGI("+0x%02zx   %-50s %-5d arg0=0x%lx", kSlots[i].off, kSlots[i].name,
           (int)g_totalHits[i], static_cast<unsigned long>(g_lastArgs[i][0]));
    else if (kSlots[i].nargs == 2)
      LOGI("+0x%02zx   %-50s %-5d arg0=0x%lx arg1=0x%lx", kSlots[i].off, kSlots[i].name,
           (int)g_totalHits[i], static_cast<unsigned long>(g_lastArgs[i][0]),
           static_cast<unsigned long>(g_lastArgs[i][1]));
    else
      LOGI("+0x%02zx   %-50s %-5d arg0=0x%lx arg1=0x%lx arg2=0x%lx", kSlots[i].off,
           kSlots[i].name, (int)g_totalHits[i], static_cast<unsigned long>(g_lastArgs[i][0]),
           static_cast<unsigned long>(g_lastArgs[i][1]),
           static_cast<unsigned long>(g_lastArgs[i][2]));
  }
  int hitSlots = 0, missSlots = 0;
  for (int i = 0; i < kNumSlots; i++) {
    if (g_totalHits[i] > 0) hitSlots++;
    else missSlots++;
  }
  LOGI("命中 %d 个槽 / 未命中 %d 个槽（未命中=本次未触发，不等于无效）", hitSlots, missSlots);
  LOGI("===========================================================");

  // ---- stage14：HIDL 借用情况 --------------------------------------------
  // EN: ---- stage14: HIDL borrowing situation --------------------------------------------
  g_step = "stage14-maps";
  {
    char l1[512] = {0}, l2[512] = {0}, l3[512] = {0}, l4[512] = {0};
    int nDss = count_maps("libdlbdsservice.so", l1, sizeof(l1));
    int nHidl = count_maps("libhidlbase.so", l2, sizeof(l2));
    int nDms = count_maps("vendor.dolby.hardware.dms@1.0.so", l3, sizeof(l3));
    int nHwb = count_maps("libhwbinder.so", l4, sizeof(l4));
    LOGI("stage14 maps: dss=%d hidlbase=%d dms1.0=%d hwbinder=%d", nDss, nHidl, nDms, nHwb);
    if (nHidl > 0 && l2[0]) {
      char *p = strchr(l2, '/');
      LOGI("stage14 hidlbase path = %s", p ? p : "(?)");
    }
  }

  g_step = "stage15-summary";
  LOGI("==================== S199-POC SUMMARY ====================");
  LOGI("[%s] dsCtx != 0            : %p", dsCtx ? "OK" : "NG", dsCtx);
  LOGI("[%s] DsManager::init rc==0 : %d", rc == 0 ? "OK" : "NG", rc);
  LOGI("[%s] profiles == 5         : %d", nProfiles == 5 ? "OK" : "NG", nProfiles);
  LOGI("[%s] profileName(1)        : \"%.*s\"", nl > 0 ? "OK" : "NG", static_cast<int>(nl),
       np ? np : "");
  LOGI("回调面：每槽命中次数见 CB 行；未收到的槽=本次未触发（见 §9 触发源）");
  LOGI("RESULT %s", (dsCtx && rc == 0 && nProfiles == 5) ? "PASS" : "PARTIAL-FAIL");
  LOGI("==========================================================");
  return (dsCtx && rc == 0 && nProfiles == 5) ? 0 : 1;
}
