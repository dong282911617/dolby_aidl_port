// ============================================================================
// dolbydmsd.cpp —— S200｜AIDL DMS **B 层**服务端
// EN: dolbydmsd.cpp — S200 | AIDL DMS **B layer** server
//
// 结构：
// EN: Structure:
//   [A] A 层内核装载（复用 S199 PoC：dlopen libdlbdsservice + dlsym + new(0x30) DsManager）
// EN:    [A] A-layer kernel load (reuses S199 PoC: dlopen libdlbdsservice + dlsym + new(0x30) DsManager)
//   [B] 自建 OnDsContextChange vtable（10 槽，槽位见 S199 §9.2），回调**只入队**
// EN:    [B] self-built OnDsContextChange vtable (10 slots, see S199 section 9.2), callbacks **enqueue only**
//   [C] 事件工作线程：出队 → 在安全上下文里取值（getSelectedProfile/getProfileName/
// EN:    [C] event worker thread: dequeue -> read values in a safe context (getSelectedProfile/getProfileName/
//       getParameter）→ 通过 oneway 回调扇出给所有已订阅的 AIDL 客户端
// EN:        getParameter) -> fan out via oneway callbacks to every subscribed AIDL client
//   [D] IDolbyDms（BnDolbyDms）实现：控制面 11 个方法
// EN:    [D] IDolbyDms (BnDolbyDms) implementation: 11 control-plane methods
//   [E] main：装内核 → 注册观察者 → AServiceManager_addService → READY → 常驻
// EN:    [E] main: load kernel -> register observer -> AServiceManager_addService -> READY -> stay resident
//
// 关键纪律（来自 S199 §9.4 / §9.7）：
// EN: Key discipline (from S199 section 9.4 / 9.7):
//   * getInstance() 必须先于 DsManager::init()（顺序错 → rc=-19）
// EN:    * getInstance() must come before DsManager::init() (wrong order -> rc=-19)
//   * getDsContext()==0 时绝不碰 DsManager（会 SIGSEGV）
// EN:    * when getDsContext()==0 never touch DsManager (SIGSEGV)
//   * A 层回调是**同步发生在调用线程**的，所以回调里只 push 队列，绝不在回调里再调 DsManager
// EN:    * A-layer callbacks happen **synchronously on the calling thread**, so the callback only pushes to the queue, never calls DsManager inside it
//     （那条路径可能正持 DsContext 的 mutex @+0x68）
// EN:      (that path may be holding DsContext's mutex @+0x68)
//   * 每个回调参数都是库内对象指针（DsContext&/Profile&/...），不能跨 Binder 传 → 必须在
// EN:    * every callback argument is a library-internal object pointer (DsContext&/Profile&/...), cannot cross Binder -> must be
//     本进程内展开成 int/String/数组
// EN:      expanded into int/String/array inside this process
//
// 偏移基线：/vendor/lib64/libdlbdsservice.so md5=621cd1ba6b67df503ff99811181213f1
// EN: Offset baseline: /vendor/lib64/libdlbdsservice.so md5=621cd1ba6b67df503ff99811181213f1
// ============================================================================

#include <android/binder_ibinder.h>
#include <android/binder_parcel.h>
#include <android/binder_status.h>
#include <android/log.h>
#include <dlfcn.h>
#include <link.h>
#include <sys/system_properties.h>
#include <signal.h>
#include <unistd.h>

#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>
#include <algorithm>

#include "aidl/dolby/dms/IDolbyDms.h"
#include "aidl/dolby/dms/IDolbyDmsClient.h"

// libbinder_ndk 的稳定 C 入口；NDK r27c 的 sysroot 里缺 android/binder_manager.h
// EN: libbinder_ndk's stable C entry points; the NDK r27c sysroot lacks android/binder_manager.h
// （stub 库也没导出这两个符号），故此处按 AOSP binder_manager.h 的原型声明，
// EN: (the stub library does not export these two symbols either), so the AOSP binder_manager.h prototype is declared here,
// 运行时由设备 /system/lib64/libbinder_ndk.so 提供（实测导出 @@LIBBINDER_NDK）。
// EN: provided at runtime by the device's /system/lib64/libbinder_ndk.so (measured to export @@LIBBINDER_NDK).
extern "C" {
AIBinder* AServiceManager_getService(const char* instance);
binder_status_t AServiceManager_addService(AIBinder* binder, const char* instance);
AIBinder* AServiceManager_checkService(const char* instance);
// 同上：NDK r27c sysroot 缺 android/binder_process.h，按 AOSP 原型声明；
// EN: Same as above: the NDK r27c sysroot lacks android/binder_process.h, declared per the AOSP prototype;
// 设备 /system/lib64/libbinder_ndk.so 导出（@@LIBBINDER_NDK）。
// EN: exported by the device's /system/lib64/libbinder_ndk.so (@@LIBBINDER_NDK).
void ABinderProcess_setThreadPoolMaxThreadCount(uint32_t numThreads);
void ABinderProcess_startThreadPool();
void ABinderProcess_joinThreadPool();
}

#define TAG "S200"
#define LOGI(...)                                                              \
  do {                                                                        \
    fprintf(stdout, "S200 " __VA_ARGS__);                                      \
    fputc('\n', stdout);                                                       \
    fflush(stdout);                                                            \
    __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__);                    \
  } while (0)
#define LOGE(...)                                                              \
  do {                                                                        \
    fprintf(stdout, "S200 !!" __VA_ARGS__);                                    \
    fputc('\n', stdout);                                                       \
    fflush(stdout);                                                            \
    __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__);                   \
  } while (0)
#define LOGW(...)                                                              \
  do {                                                                        \
    fprintf(stdout, "S200 ~" __VA_ARGS__);                                     \
    fputc('\n', stdout);                                                       \
    fflush(stdout);                                                            \
    __android_log_print(ANDROID_LOG_WARN, TAG, __VA_ARGS__);                    \
  } while (0)

static const char* kServiceName = "dolby.dms.IDolbyDms/default";

namespace {
// S255：推送开关与计数（定义在文件后部，这里先声明）
// EN: S255: push switch and counters (defined later in the file, declared here first)
static std::atomic<bool> g_pushEnabled;
static int pushAll4cc();
static void refreshPushSwitch();


// ===========================================================================
// [A] A 层：符号与 ABI（全部来自 S199 §2/§3/§9 的反汇编；勿改顺序）
// EN: [A] layer: symbols and ABI (all from S199 section 2/3/9 disassembly; do not reorder)
// ===========================================================================
constexpr size_t kSizeofDsManager = 0x30;    // onFirstRef @0x56910 → new(0x30)
constexpr size_t kOffDsMgrDsContext = 0x10;  // DsManager::init @0x54100

struct alignas(16) CxxVec24 {  // std::__1::vector<int>
  int* begin;
  int* end;
  int* cap;
};
struct alignas(16) CxxStr24 {  // std::__1::string
  unsigned char b[24];
};

inline CxxStr24 cxxstr_make(const std::string& s) {   // S440：按 libc++ SSO/long 双布局构造
// EN: S440: construct per libc++ SSO/long dual layout
  CxxStr24 r{}; r.b[0]=0; r.b[1]=0; r.b[2]=0;
  if (s.size() <= 22) {                     // SSO：b[0]=size<<1，数据在 b+1
  // EN: SSO: b[0]=size<<1, data at b+1
    r.b[0] = (unsigned char)(s.size() << 1);
    if (!s.empty()) memcpy(r.b + 1, s.data(), s.size());
  } else {                                  // long：b[0]|=1，size@b+8，ptr@b+16
  // EN: long: b[0]|=1, size@b+8, ptr@b+16
    char* q = static_cast<char*>(::operator new(s.size() + 1));
    memcpy(q, s.data(), s.size()); q[s.size()] = 0;
    r.b[0] = 1;
    *reinterpret_cast<size_t*>(r.b + 8) = s.size();
    *reinterpret_cast<char**>(r.b + 16) = q;
  }
  return r;
}

inline void cxxstr_read(const CxxStr24& s, const char** out, size_t* len) {
  if (s.b[0] & 1u) {
    *len = *reinterpret_cast<const size_t*>(s.b + 8);
    *out = *reinterpret_cast<const char* const*>(s.b + 16);
  } else {
    *len = static_cast<size_t>(s.b[0] >> 1);
    *out = reinterpret_cast<const char*>(s.b + 1);
  }
}

typedef void* (*fn_getInstance)();
typedef void* (*fn_getDsContext)(void* self);
typedef void (*fn_ctor)(void* self);
typedef int (*fn_init)(void* self);
typedef int (*fn_i_v)(void* self);
typedef int (*fn_i_i)(void* self, int a);
typedef void (*fn_v_i)(void* self, int a);
typedef void (*fn_v_b)(void* self, bool b);
typedef CxxVec24 (*fn_getParam)(void* self, int profile, int param);  // sret x8
typedef int (*fn_setParam)(void* self, int profile, int param, CxxVec24* v);
typedef CxxStr24 (*fn_getName)(void* self, int profile);  // sret x8
typedef CxxVec24 (*fn_getVecStr)(void* self, int port);  // S286: std::vector<std::string>（24B 头，元素每个 24B）
// EN: S286: std::vector<std::string> (24B header, 24B per element)
typedef CxxVec24 (*fn_getVec3)(void* self, int, int, int);  // S287: vector<int>(a,b,c) sret
typedef int (*fn_setParam4)(void* self, int a, int b, int c, CxxVec24* v);  // S293: setProfilePortParameter
// S440: DsManager::setSelectedTuning(Port, std::string) —— std::string 按值传，24B>16B ⇒ x1 为临时对象指针
// EN: S440: DsManager::setSelectedTuning(Port, std::string) — std::string passed by value, 24B>16B so x1 is a pointer to a temp object
//       返回约定经 dss.dis@0x54be4 确认：成功时 w0=1，ret 前 mov w0,#0x1
// EN:        return convention confirmed from dss.dis@0x54be4: w0=1 on success, mov w0,#0x1 before ret
typedef int (*fn_setSelTuning)(void* self, int port, CxxStr24* name);
typedef int (*fn_i_i2)(void* self, int);                    // S287
typedef void (*fn_regObs)(void* dsCtx, void* obs);

struct ALayer {
  void* h = nullptr;
  void* mgr = nullptr;
  void* dsCtx = nullptr;
  void* dm = nullptr;
  int initRc = -1;

  fn_getInstance getInstance = nullptr;
  fn_getDsContext getDsContext = nullptr;
  fn_ctor dsmCtor = nullptr;
  fn_init dsmInit = nullptr;
  fn_i_v getNumOfProfiles = nullptr;
  fn_i_v getDsOn = nullptr;
  fn_i_v getSelectedProfile = nullptr;
  fn_i_i getProfileNameLen = nullptr;
  fn_getName getProfileName = nullptr;
  fn_getParam getParameter = nullptr;
  fn_setParam setParameter = nullptr;
  fn_v_b setDsOn = nullptr;
  fn_v_i setSelectedProfile = nullptr;
  fn_regObs registerObserver = nullptr;
  fn_i_v isMonoInternalSpeaker = nullptr;        // S286: int()
  fn_i_i getAvailableTuningDevicesLen = nullptr; // S286: int(Port)
  fn_getName getSelectedTuningName = nullptr;    // S286: std::string(Port)  sret
  fn_getVecStr getAvailableTuningDevices = nullptr; // S286: vector<string>(Port) sret
  fn_getVec3 getProfilePortParameter = nullptr;   // S287
  fn_i_i2 isProfileModified = nullptr;            // S287
  fn_setParam4 setProfilePortParameter = nullptr;  // S293
  fn_setSelTuning setSelectedTuning = nullptr;     // S440
  fn_i_i2 resetProfile = nullptr;
  void (*saveDsProfile)(void*) = nullptr;            // S453
  void (*saveDsState)(void*) = nullptr;              // S453
  void (*saveDsProfileSettings)(void*) = nullptr;    // S453
                  // S293
  fn_regObs unregisterObserver = nullptr;
};
ALayer A;

// ============================================================================
// S292：事件驱动 —— 参数发生变化时唤醒 HAL 侧（替代 2s 轮询）
// EN: S292: event driven — wake the HAL side when parameters change (replaces the 2s polling)
//   原厂是"参数一变就下发"，这里用 changeCount + 条件变量复刻同样的时序语义。
// EN:    stock sends whenever a parameter changes; here changeCount + condition variable reproduces the same timing semantics.
// ============================================================================
static std::mutex g_evtMu;
static std::condition_variable g_evtCv;
static int32_t g_evtCount = 0;
static void bumpChange() {
  {
    std::lock_guard<std::mutex> lk(g_evtMu);
    g_evtCount++;
  }
  g_evtCv.notify_all();
}

// ---------------------------------------------------------------------------
// 库装载：namespace 限制下的「多路径 + 同名回退」（详见 S200_AIDL_DMS_B_LAYER §10）
// EN: Library loading: "multi-path + same-name fallback" under namespace restrictions (see S200_AIDL_DMS_B_LAYER section 10)
//   背景：进程从 /data/adb/modules/... 运行时，linker 的 (default) namespace
// EN:    Background: when the process runs from /data/adb/modules/..., the linker's (default) namespace
//   permitted_paths 含 /data 但**不含 /vendor/lib64**，所以直接 dlopen 绝对路径
// EN:    permitted_paths includes /data but **not /vendor/lib64**, so a direct dlopen of the absolute path
//   "/vendor/lib64/libdlbdsservice.so" 会报 "not accessible for the namespace"。
// EN:    "/vendor/lib64/libdlbdsservice.so" reports "not accessible for the namespace".
//   绕法：把 5 个库复制到 /data 下（模块 libs64），按 stageDir 顺序逐个 dlopen。
// EN:    Workaround: copy the 5 libs under /data (module libs64) and dlopen them one by one in stageDir order.
// ---------------------------------------------------------------------------
static const char* kMainLibName = "libdlbdsservice.so";
// 依赖预加载清单（顺序=依赖深度从底到顶；缺失不致命）
// EN: Dependency preload list (order = dependency depth bottom to top; missing is not fatal)
static const char* kPreloadLibs[] = {
    "libdapparamstorage.so",                  // 参数存储（最底层）
    // EN: parameter storage (the bottom layer)
    "libdlbpreg.so",                          // 参数注册表
    // EN: parameter registry
    "vendor.dolby.hardware.dms@1.0.so",       // HIDL DMS 接口层
    // EN: HIDL DMS interface layer
    "vendor.dolby.hardware.dms@1.0-impl.so",  // 其实现
    // EN: its implementation
};
constexpr size_t kPreloadCount = sizeof(kPreloadLibs) / sizeof(kPreloadLibs[0]);

std::string dir_of(const std::string& p) {
  size_t pos = p.rfind('/');
  return pos == std::string::npos ? std::string() : p.substr(0, pos);
}

std::string join_path(const std::string& dir, const char* name) {
  if (dir.empty()) return std::string(name);
  if (dir.back() == '/') return dir + name;
  return dir + "/" + name;
}

// stageDir 顺序：DMS_DIR → /proc/self/exe 所在目录 → /data/local/tmp/dmslibs → 模块 libs64
// EN: stageDir order: DMS_DIR -> directory of /proc/self/exe -> /data/local/tmp/dmslibs -> module libs64
std::vector<std::string> stage_dirs() {
  std::vector<std::string> cand;
  const char* env = ::getenv("DMS_DIR");
  if (env && *env) cand.push_back(env);
  char buf[4096];
  ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (n > 0) {
    buf[n] = '\0';
    std::string d = dir_of(buf);
    if (!d.empty()) cand.push_back(d);
  }
  cand.push_back("/data/local/tmp/dmslibs");
  cand.push_back("/data/adb/modules/dolby_aidl_port/libs64");
  std::vector<std::string> out;  // 去重，保留首次出现顺序
  // EN: dedupe, keeping first-seen order
  for (const auto& d : cand) {
    bool dup = false;
    for (const auto& o : out)
      if (o == d) { dup = true; break; }
    if (!dup) out.push_back(d);
  }
  return out;
}

// 依赖预加载：同目录下**存在才装**；失败/缺失都不致命（同名 so 之后按 soname 命中）
// EN: Dependency preload: load only when the file **exists** in the same dir; failure/missing is not fatal (the same-named .so will match by soname later)
void preload_deps(const std::string& dir, std::vector<std::string>& done) {
  if (dir.empty()) return;
  for (const auto& d : done)
    if (d == dir) return;  // 每个目录只预加载一次
    // EN: preload each directory only once
  done.push_back(dir);
  for (size_t i = 0; i < kPreloadCount; ++i) {
    std::string p = join_path(dir, kPreloadLibs[i]);
    if (::access(p.c_str(), R_OK) != 0) {
      LOGI("preload %s -> skip(absent)", p.c_str());
      continue;
    }
    void* ph = dlopen(p.c_str(), RTLD_NOW | RTLD_GLOBAL);
    if (ph) {
      LOGI("preload %s -> ok", p.c_str());
    } else {
      const char* e = dlerror();
      LOGI("preload %s -> fail (%s)", p.c_str(), e ? e : "?");
    }
  }
}

// 多路径 + 同名回退：a) /vendor 绝对路径 b) 裸 soname(LD_LIBRARY_PATH) c) 各 stageDir
// EN: multi-path + same-name fallback: a) /vendor absolute path b) bare soname (LD_LIBRARY_PATH) c) each stageDir
void* dlopen_mainlib() {
  std::vector<std::string> tried;
  std::vector<std::string> preloaded;
  auto attempt = [&](const std::string& path, const std::string& depsDir) -> void* {
    preload_deps(depsDir, preloaded);
    void* lh = dlopen(path.c_str(), RTLD_NOW | RTLD_GLOBAL);
    tried.push_back(path);
    if (lh) {
      LOGI("dlopen try: %s -> ok", path.c_str());
    } else {
      const char* e = dlerror();
      LOGI("dlopen try: %s -> fail (%s)", path.c_str(), e ? e : "?");
    }
    return lh;
  };

  if (void* h1 = attempt("/vendor/lib64/libdlbdsservice.so", "/vendor/lib64")) return h1;
  if (void* h2 = attempt(kMainLibName, "")) return h2;  // b) 靠 LD_LIBRARY_PATH
  // EN: b) relies on LD_LIBRARY_PATH
  for (const auto& d : stage_dirs()) {
    if (void* h3 = attempt(join_path(d, kMainLibName), d)) return h3;
  }

  std::string all;
  for (size_t i = 0; i < tried.size(); ++i) {
    if (i) all += ", ";
    all += tried[i];
  }
  LOGE("dlopen libdlbdsservice FAIL：%zu 条路径全部失败", tried.size());
  LOGE("试过的路径: %s", all.c_str());
  LOGE("提示：先跑 sh src/dms/stage_libs.sh 把 5 个库备到模块 libs64");
  return nullptr;
}

bool aload() {
  void* h = dlopen_mainlib();
  if (!h) return false;
  A.h = h;
#define SYM(field, mangled)                                  \
  do {                                                       \
    A.field = reinterpret_cast<decltype(A.field)>(dlsym(h, mangled)); \
    if (!A.field) {                                          \
      LOGE("dlsym %s FAIL", mangled);                        \
      return false;                                          \
    }                                                        \
  } while (0)
  SYM(getInstance, "_ZN7android9SingletonIN5dolby16DsContextManagerEE11getInstanceEv");
  SYM(getDsContext, "_ZN5dolby16DsContextManager12getDsContextEv");
  SYM(dsmCtor, "_ZN5dolby9DsManagerC1Ev");
  SYM(dsmInit, "_ZN5dolby9DsManager4initEv");
  SYM(getNumOfProfiles, "_ZN5dolby9DsManager16getNumOfProfilesEv");
  SYM(getDsOn, "_ZN5dolby9DsManager7getDsOnEv");
  SYM(getSelectedProfile, "_ZN5dolby9DsManager18getSelectedProfileEv");
  SYM(getProfileNameLen, "_ZN5dolby9DsManager17getProfileNameLenEi");
  SYM(getProfileName, "_ZN5dolby9DsManager14getProfileNameEi");
  SYM(getParameter, "_ZN5dolby9DsManager12getParameterEii");
  SYM(setParameter, "_ZN5dolby9DsManager12setParameterEiiNSt3__16vectorIiNS1_9allocatorIiEEEE");
  SYM(setDsOn, "_ZN5dolby9DsManager7setDsOnEb");
  SYM(setSelectedProfile, "_ZN5dolby9DsManager18setSelectedProfileEi");
  SYM(registerObserver, "_ZN5dolby9DsContext16registerObserverEPNS_17OnDsContextChangeE");
  SYM(unregisterObserver, "_ZN5dolby9DsContext18unregisterObserverEPNS_17OnDsContextChangeE");
  SYM(isMonoInternalSpeaker, "_ZN5dolby9DsManager21isMonoInternalSpeakerEv");
  SYM(getAvailableTuningDevicesLen, "_ZN5dolby9DsManager28getAvailableTuningDevicesLenENS_4PortE");
  SYM(getSelectedTuningName, "_ZN5dolby9DsManager21getSelectedTuningNameENS_4PortE");
  SYM(getAvailableTuningDevices, "_ZN5dolby9DsManager25getAvailableTuningDevicesENS_4PortE");
  SYM(getProfilePortParameter, "_ZN5dolby9DsManager23getProfilePortParameterEiii");
  SYM(isProfileModified, "_ZN5dolby9DsManager17isProfileModifiedEi");
  SYM(setProfilePortParameter, "_ZN5dolby9DsManager23setProfilePortParameterEiiiNSt3__16vectorIiNS1_9allocatorIiEEEE");
  // S440：原厂 DsManager::setSelectedTuning(Port, string)，mangled 名取自 621cd1ba 版本符号表
  // EN: S440: stock DsManager::setSelectedTuning(Port, string), mangled name taken from the 621cd1ba version symbol table
  SYM(setSelectedTuning, "_ZN5dolby9DsManager17setSelectedTuningENS_4PortENSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE");
  SYM(resetProfile, "_ZN5dolby9DsManager12resetProfileEi");
  // S453：原厂 parseAndSendParam @0x55f78 反汇编里明确调了 saveDsProfile / saveDsState，
  // EN: S453: the stock parseAndSendParam @0x55f78 disassembly explicitly calls saveDsProfile / saveDsState,
  //       dmsd 之前完全没调 → 参数只改内存不落库 → 切走再切回被 DB 旧值覆盖（滑块弹回中间）。
  // EN:        dmsd never called them before -> parameters changed only in memory, not persisted -> switching away and back gets overwritten by the old DB value (slider snaps back to the middle).
  SYM(saveDsProfile, "_ZN5dolby9DsManager13saveDsProfileEv");
  SYM(saveDsState, "_ZN5dolby9DsManager11saveDsStateEv");
  SYM(saveDsProfileSettings, "_ZN5dolby9DsManager21saveDsProfileSettingsEv");
#undef SYM

  // ---- 初始化顺序：getInstance() → getDsContext() → new(0x30) DsManager + init() ----
  // EN: ---- init order: getInstance() -> getDsContext() -> new(0x30) DsManager + init() ----
  A.mgr = A.getInstance();
  LOGI("aload getInstance=%p", A.mgr);
  A.dsCtx = A.mgr ? A.getDsContext(A.mgr) : nullptr;
  LOGI("aload getDsContext=%p", A.dsCtx);
  if (!A.dsCtx) {
    LOGE("dsCtx==nullptr（DsContextManager::init 未成功；查 /vendor/etc/dolby/dax-default.xml）");
    return false;
  }
  A.dm = calloc(1, kSizeofDsManager);
  A.dsmCtor(A.dm);
  A.initRc = A.dsmInit(A.dm);
  void* inObj = *reinterpret_cast<void**>(static_cast<char*>(A.dm) + kOffDsMgrDsContext);
  LOGI("aload DsManager=%p init rc=%d 内部DsContext=%p (==%s)", A.dm, A.initRc, inObj,
       inObj == A.dsCtx ? "YES" : "NO");
  return A.initRc == 0;
}

// ---------------------------------------------------------------------------
// 小工具：读/写 A 层参数（在读到的内存上做一次释放，避免常驻进程泄漏）
// EN: small helper: read/write A-layer parameters (free the memory once after reading, to avoid leaks in a resident process)
// ---------------------------------------------------------------------------
std::optional<std::vector<int32_t>> readParam(int profile, int param) {
  if (!A.dm || !A.getParameter) return std::nullopt;
  CxxVec24 v = A.getParameter(A.dm, profile, param);
  /* ===== S422：防止释放非法指针导致堆损坏（dmsd !!CRASH!! signal=11）=====
  // EN: ===== S422: prevent freeing invalid pointers and corrupting the heap (dmsd !!CRASH!! signal=11) =====
   * 实测崩溃序列：
   // EN: * measured crash sequence:
   *   S287 frame tag=1 getParameter(103,4) -> 0 bytes
   *   S287 frame tag=13 isMonoInternalSpeaker
   *   !!CRASH!! signal=11
   * 原因：空结果时 v.begin 可能非 NULL（野值/未初始化），
   // EN: * cause: on an empty result v.begin may be non-NULL (garbage/uninitialized),
   * 旧代码仍然无条件 ::operator delete(v.begin) → 堆被破坏 → 下一个
   // EN: * the old code still unconditionally ::operator delete(v.begin) -> heap corrupted -> the next
   * DsManager 调用踩到损坏的堆就 SIGSEGV。
   // EN: * DsManager call hits the corrupted heap and SIGSEGVs.
   * 修法：只有 end > begin 且 begin 看起来像有效堆指针时才释放；
   // EN: * fix: only free when end > begin and begin looks like a valid heap pointer;
   * 空结果一律不释放。宁可泄漏少量内存，也不破坏堆。 */
   // EN: * an empty result is never freed. Better to leak a little than to corrupt the heap. */
  if (!v.begin || !v.end || v.end <= v.begin) return std::nullopt;
  size_t cnt = (size_t)(v.end - v.begin);
  if (cnt == 0 || cnt > 4096) return std::nullopt;   // 明显不合理，不释放
  // EN: obviously unreasonable, do not free
  std::vector<int32_t> out(v.begin, v.end);
  ::operator delete(static_cast<void*>(v.begin));
  return out;
}

int writeParam(int profile, int param, const std::vector<int32_t>& vals) {
  if (!A.dm) return -1;
  std::vector<int32_t> copy = vals;
  CxxVec24 v{copy.data(), copy.data() + copy.size(), copy.data() + copy.size()};
  int rc = A.setParameter(A.dm, profile, param, &v);  // 1=成功 0=失败
  // EN: 1=success 0=failure
  return rc == 1 ? 0 : -1;
}

std::string readProfileName(int id) {
  CxxStr24 s = A.getProfileName(A.dm, id);
  const char* p = nullptr;
  size_t n = 0;
  cxxstr_read(s, &p, &n);
  std::string out(p ? std::string(p, n) : std::string());
  if (s.b[0] & 1u) ::operator delete(*reinterpret_cast<void**>(s.b + 16));
  return out;
}

// ===========================================================================
// [B] 自建 OnDsContextChange vtable（10 槽；槽位见 S199 §9.2）
// EN: [B] self-built OnDsContextChange vtable (10 slots; see S199 section 9.2)
//     槽 0/1 = 析构 D1/D0（永不被调用），2..9 = 8 个通知
// EN:      slots 0/1 = destructor D1/D0 (never called), 2..9 = 8 notifications
// ===========================================================================
enum EvKind {
  EV_ONLOAD = 0,
  EV_DAPON = 1,
  EV_PROFILE = 2,
  EV_PARAM = 3,
  EV_IEQ = 4,
  EV_GEQ = 5,
  EV_TUNING = 6,
  EV_ENDPOINT = 7,
  EV_PARAM_HINT = 8,   // S203：本进程 setDapParam 产生的「明确知道是哪个 param」的事件
  // EN: S203: event for "we definitely know which param" produced by this process's setDapParam
};
struct Event {
  EvKind kind;
  intptr_t a;
  intptr_t b;
};

std::mutex g_qmu;
std::condition_variable g_qcv;
std::deque<Event> g_q;
bool g_stop = false;
volatile int g_evCount = 0;

void push_event(EvKind k, intptr_t a, intptr_t b) {
  {
    std::lock_guard<std::mutex> lk(g_qmu);
    if (g_q.size() > 1024) {  // 背压保护：宁可丢事件也不卡住 DMS 线程
    // EN: back-pressure protection: rather drop events than block the DMS thread
      g_q.pop_front();
    }
    g_q.push_back(Event{k, a, b});
  }
  g_evCount = g_evCount + 1;
  g_qcv.notify_one();
}

// ---------------------------------------------------------------------------
// [B.1] S203：paramId hint（AIDL 回调里带上"这次到底改的是哪个 param"）
// EN: [B.1] S203: paramId hint (the AIDL callback carries "which param was actually changed this time")
//
// 为什么需要它：A 层的 +0x28 onSelectedProfileParameterChanged 只给 Profile&，
// EN: Why needed: the A-layer +0x28 onSelectedProfileParameterChanged only gives Profile&,
// 不告诉是哪个 param（S199 §9.7 纪律②），所以以前 hint 恒空，HAL 只能把
// EN: not which param (S199 section 9.7 discipline number two), so the hint was always empty and the HAL could only
// 101..111 全量回读再推引擎。现在参数的唯一入口是本服务的 setDapParam，
// EN: read back 101..111 in full and push to the engine. Now the only entry for parameters is this service's setDapParam,
// 那里**天然知道** paramId → 记进这个缓冲区，工作线程出队时带上。
// EN: which **naturally knows** the paramId -> record it in this buffer, the worker thread carries it when dequeuing.
//
// 时序（关键）：A 层 setParameter 是**同步**触发 +0x28 回调的，回调里 push_event
// EN: Timing (critical): the A-layer setParameter triggers the +0x28 callback **synchronously**, the callback's push_event
// 发生在 setDapParam 返回之前。所以必须**先登记 hint、再调 A 层写**，否则
// EN: happens before setDapParam returns. So the hint must be **registered first, then write A**: otherwise
// 工作线程先出队 EV_PARAM 时会拿到空 hint。写失败则回滚掉这条 hint。
// EN: the worker dequeues EV_PARAM first and gets an empty hint. If the write fails, roll back that hint.
// ---------------------------------------------------------------------------
// S245：4 条通信的落地状态（真正下发给 A 层的部分后续按需接；先保证语义完整）
// EN: S245: landing state of the 4 messages (the part really sent to the A layer is wired later as needed; keep the semantics complete first)
static std::atomic<int32_t> g_activeDevice{2};      // AUDIO_DEVICE_OUT_SPEAKER
static std::atomic<int32_t> g_channelCount{2};
static int32_t g_tuningPort = -1;
static std::string g_tuningName = "Speaker_portrait";

std::mutex g_hintMu;
std::vector<int32_t> g_hintIds;
int32_t g_hintProfile = -1;

void hint_add(int32_t profile, int32_t param) {
  std::lock_guard<std::mutex> lk(g_hintMu);
  if (g_hintProfile != profile) {
    g_hintProfile = profile;
    g_hintIds.clear();
  }
  for (int32_t id : g_hintIds)
    if (id == param) return;
  g_hintIds.push_back(param);
}

void hint_drop(int32_t profile, int32_t param) {
  std::lock_guard<std::mutex> lk(g_hintMu);
  if (g_hintProfile != profile) return;
  for (auto it = g_hintIds.begin(); it != g_hintIds.end(); ++it) {
    if (*it == param) {
      g_hintIds.erase(it);
      return;
    }
  }
}

// 取走本批 hint（同一批多次 setDapParam 会在这里合并成一条回调）
// EN: take this batch's hints (several setDapParam calls in a batch are merged into one callback here)
std::vector<int32_t> hint_drain(int32_t* profile) {
  std::lock_guard<std::mutex> lk(g_hintMu);
  std::vector<int32_t> out;
  out.swap(g_hintIds);
  if (profile) *profile = g_hintProfile;
  return out;
}

template <int IDX>
void cb_stub(void* self, intptr_t a0, intptr_t a1, intptr_t a2) {
  (void)self;
  (void)a2;
  switch (IDX) {
    case 2: push_event(EV_ONLOAD, a0, 0); break;      // +0x10 onLoad(DsContext&)
    case 3: push_event(EV_DAPON, a1, 0); break;       // +0x18 onDapOnChanged(ctx,bool)
    case 4: push_event(EV_PROFILE, a0, 0); break;     // +0x20 onSelectedProfileChanged(ctx)
    case 5: push_event(EV_PARAM, a1, 0); break;       // +0x28 ...ParameterChanged(ctx,Profile&)
    case 6: push_event(EV_ENDPOINT, a1, a2); break;   // +0x30 ...EndpointChanged(ctx,Port,Ep&)
    case 7: push_event(EV_IEQ, a1, 0); break;         // +0x38 ...IeqChanged(ctx,IeqPreset&)
    case 8: push_event(EV_GEQ, a1, 0); break;         // +0x40 ...GeqChanged(ctx,GeqPreset&)
    case 9: push_event(EV_TUNING, a1, a2); break;     // +0x48 ...TuningChanged(ctx,Port,Tuning&)
    default: break;                                   // 0/1 = 析构，忽略
    // EN: 0/1 = destructor, ignore
  }
}

void* g_obsVt[2 + 10] = {
    0, 0,
    reinterpret_cast<void*>(&cb_stub<0>), reinterpret_cast<void*>(&cb_stub<1>),
    reinterpret_cast<void*>(&cb_stub<2>), reinterpret_cast<void*>(&cb_stub<3>),
    reinterpret_cast<void*>(&cb_stub<4>), reinterpret_cast<void*>(&cb_stub<5>),
    reinterpret_cast<void*>(&cb_stub<6>), reinterpret_cast<void*>(&cb_stub<7>),
    reinterpret_cast<void*>(&cb_stub<8>), reinterpret_cast<void*>(&cb_stub<9>),
};
struct ObserverObj {
  void* vptr;
  uint64_t magic;
};
ObserverObj g_obs;

// ===========================================================================
// [C] 客户端登记 + 事件工作线程
// EN: [C] client registration + event worker thread
// ===========================================================================
std::mutex g_cmu;
std::vector<std::shared_ptr<::aidl::dolby::dms::IDolbyDmsClient>> g_clients;

void subscribe_snapshot(const std::shared_ptr<::aidl::dolby::dms::IDolbyDmsClient>& c) {
  int n = A.getNumOfProfiles ? A.getNumOfProfiles(A.dm) : -1;
  bool on = A.getDsOn ? (A.getDsOn(A.dm) != 0) : false;
  int sel = A.getSelectedProfile ? A.getSelectedProfile(A.dm) : -1;
  std::string name;
  if (sel >= 0 && sel < (n > 0 ? n : 0)) name = readProfileName(sel);
  int32_t r = 0;
  (void)r;
  ::ndk::ScopedAStatus st = c->onSubscribed(n, on, sel, name);
  LOGI("push onSubscribed -> %s (status=%d)", st.isOk() ? "ok" : "ERR", (int)st.getStatus());
}

// S255：推送开关（每 2 秒检查一次属性，免得开机时属性还没就绪）
// EN: S255: push switch (checks the property every 2 seconds, since properties may not be ready at boot)
static void refreshPushSwitch() {
  char v[PROP_VALUE_MAX] = {0};
  if (__system_property_get("vendor.audio.dolby.sw.dmsdpush", v) <= 0) { g_pushEnabled.store(false); return; }
  bool on = !(v[0] == '0' || v[0] == 'n' || v[0] == 'N' || v[0] == 'f' || v[0] == 'F');
  g_pushEnabled.store(on);
}

void worker_loop() {
  for (;;) {
    Event ev{};
    {
      std::unique_lock<std::mutex> lk(g_qmu);
      g_qcv.wait(lk, [] { return g_stop || !g_q.empty(); });
      if (g_stop && g_q.empty()) return;
      ev = g_q.front();
      g_q.pop_front();
    }
    // 到这里已经离开 DMS 的调用栈，可以安全地读 A 层（不会与 DsContext 内部锁打架）
    // EN: By now we have left the DMS call stack, safe to read the A layer (no fight with DsContext's internal lock)
    std::vector<std::shared_ptr<::aidl::dolby::dms::IDolbyDmsClient>> snapshot;
    {
      std::lock_guard<std::mutex> lk(g_cmu);
      snapshot = g_clients;
    }
    if (snapshot.empty()) continue;

    int n = A.getNumOfProfiles(A.dm);
    int sel = A.getSelectedProfile(A.dm);
    int prof = (sel >= 0 && sel < n) ? sel : 0;

    switch (ev.kind) {
      case EV_ONLOAD: {
        for (auto& c : snapshot) subscribe_snapshot(c);
        LOGI("cb onLoad -> onSubscribed x%zu", snapshot.size());
        // S255：客户端就绪后推一次全量 4CC（方案 A 下 HAL 没有任何 DMS，全靠这个）
        // EN: S255: push a full 4CC set once the client is ready (under plan A the HAL has no DMS at all, all from this channel)
        refreshPushSwitch();
        if (g_pushEnabled.load()) {
          int n = pushAll4cc();
          LOGI("S255 onLoad 后全量推送 %d 条", n);
        }
        break;
      }
      case EV_DAPON: {
        // S255：参数变化后重推一次（简单起见推全量，量小 ~250 条）
        // EN: S255: re-push after a parameter change (full set for simplicity, ~250 entries, small)
        refreshPushSwitch();
        if (g_pushEnabled.load()) pushAll4cc();
        bool on = ev.a != 0;
        for (auto& c : snapshot) c->onDapOnChanged(on);
        LOGI("cb onDapOnChanged(%d) -> %zu client(s)", (int)on, snapshot.size());
        break;
      }
      case EV_PROFILE: {
        std::string name = readProfileName(sel);
        for (auto& c : snapshot) c->onProfileChanged(sel, name);
        LOGI("cb onProfileChanged(sel=%d,%s) -> %zu client(s)", sel, name.c_str(), snapshot.size());
        break;
      }
      case EV_PARAM: {
        // S203：hint 不再恒空 —— 取走本批由 setDapParam 登记的 paramId（可能多条合并）。
        // EN: S203: the hint is no longer always empty — take the paramId registered by setDapParam in this batch (may be several merged).
        // 若这次变化不是本服务的 setDapParam 引起的（buffer 空），仍按老语义发空 hint，
        // EN: If this change was not caused by this service's setDapParam (buffer empty), still send an empty hint as before,
        // 让客户端知道"有参数变了但不知道是哪个"。
        // EN: letting the client know "some parameter changed but which one is unknown".
        int32_t hp = -1;
        std::vector<int32_t> hint = hint_drain(&hp);
        const int32_t pid = (hp >= 0) ? hp : (int32_t)sel;
        for (auto& c : snapshot) c->onParamChanged(pid, hint);
        if (hint.empty()) {
          LOGI("cb onParamChanged(profile=%d, hint=[]) -> %zu client(s)", (int)pid, snapshot.size());
        } else {
          std::string ids;
          for (size_t i = 0; i < hint.size(); ++i) {
            if (i) ids += ",";
            ids += std::to_string(hint[i]);
          }
          LOGI("cb onParamChanged(profile=%d, hint=[%s]) -> %zu client(s)", (int)pid, ids.c_str(),
               snapshot.size());
        }
        break;
      }
      case EV_PARAM_HINT: {
        // setDapParam 的兜底事件：正常情况下 hint 已经被上面那次 EV_PARAM 取走（那时这里是空的），
        // EN: fallback event for setDapParam: normally the hint has already been taken by the EV_PARAM above (empty here then),
        // 只有当 A 层这次写没触发任何回调时，才由本事件把 hint 单独送出去。
        // EN: only when the A-layer write triggered no callback at all is the hint sent out on its own by this event.
        int32_t hp = -1;
        std::vector<int32_t> hint = hint_drain(&hp);
        if (hint.empty()) break;
        const int32_t pid = (hp >= 0) ? hp : (int32_t)sel;
        for (auto& c : snapshot) c->onParamChanged(pid, hint);
        std::string ids;
        for (size_t i = 0; i < hint.size(); ++i) {
          if (i) ids += ",";
          ids += std::to_string(hint[i]);
        }
        LOGI("cb onParamChanged(profile=%d, hint=[%s]) via setDapParam -> %zu client(s)", (int)pid,
             ids.c_str(), snapshot.size());
        break;
      }
      case EV_IEQ: {
        int preset = -1;  // TODO(§9.8 TODO-10)：需解 Profile::getSelectedIeqPreset 才能取真实值
        // EN: TODO(section 9.8 TODO-10): need to decode Profile::getSelectedIeqPreset to get the real value
        for (auto& c : snapshot) c->onIeqChanged(sel, preset);
        LOGI("cb onIeqChanged(profile=%d,preset=%d,TODO) -> %zu client(s)", sel, preset,
             snapshot.size());
        break;
      }
      case EV_GEQ: {
        std::vector<int32_t> gains;
        if (auto g = readParam(prof, 110)) gains = *g;  // gebg 20 段
        // EN: gebg 20 bands
        for (auto& c : snapshot) c->onGeqChanged(sel, gains);
        LOGI("cb onGeqChanged(profile=%d,n=%zu) -> %zu client(s)", sel, gains.size(),
             snapshot.size());
        break;
      }
      case EV_TUNING: {
        for (auto& c : snapshot) c->onTuningChanged((int)ev.a, std::string());
        LOGI("cb onTuningChanged(port=%d) -> %zu client(s)", (int)ev.a, snapshot.size());
        break;
      }
      case EV_ENDPOINT: {
        for (auto& c : snapshot) c->onEndpointChanged(sel, (int)ev.a);
        LOGI("cb onEndpointChanged(profile=%d,port=%d) -> %zu client(s)", sel, (int)ev.a,
             snapshot.size());
        break;
      }
    }
  }
}

// ===========================================================================
// [D] IDolbyDms 服务实现
// EN: [D] IDolbyDms service implementation
// ===========================================================================
// S245：DapParamStore 整表 dump 成文本（对拍/诊断用）
// EN: S245: dump the whole DapParamStore table as text (for comparison / diagnosis)
/* ============================================================================
 * S433：按原厂 effect_param_t 帧格式序列化整张参数表
 // EN: * S433: serialize the whole parameter table in the stock effect_param_t frame format
 *
 * 帧格式来自反汇编 libdapparamstorage.so（= dps.so）：
 // EN: * Frame format from the disassembly of libdapparamstorage.so (= dps.so):
 *   EffectParamParser::validate @0x35cc：
 // EN: *   EffectParamParser::validate @0x35cc:
 *     35d8 skip(4)                    ; 跳过 +0（status）
 // EN: *     35d8 skip(4)                    ; skip +0 (status)
 *     3600 ldr w8,[x8]  → +0x10 vSize
 *     3614 ldr w8,[x8,x20] → +0x14 pSize
 *   EffectParamParser::next @0x3774：
 // EN: *   EffectParamParser::next @0x3774:
 *     37ac ldr w8,[x8,x20]   ; dev
 *     37d4 ldr w8,[x8,x20]   ; fourcc
 *     37f0 ldr w8,[x8,x20]   ; count
 *     37f8 lsl w1,w8,#2      ; count*4
 *     3810 add x8,x8,x20     ; vals 指针
 // EN: *     3810 add x8,x8,x20     ; vals pointer
 *
 * 完整布局：
 // EN: * Full layout:
 *   整帧头  [+0]=vSize(u32) [+4]=pSize(记录数,u32) [+8]=记录数组
 // EN: *   whole frame header  [+0]=vSize(u32) [+4]=pSize(record count,u32) [+8]=record array
 *   每条    [+0]=dev(u32) [+4]=fourcc(u32) [+8]=count(u32) [+12]=count*int32
 // EN: *   each record    [+0]=dev(u32) [+4]=fourcc(u32) [+8]=count(u32) [+12]=count*int32
 *
 * 为什么必须整帧（而不是 232 次 oneway）：见 S432 —— oneway 洪水会被
 // EN: * Why the whole frame (rather than 232 oneway calls): see S432 — a oneway flood is
 * binder 驱动静默丢弃；原厂 DapEffect::sendSharedStore(void*,u32) 一次解析全表。
 // EN: * silently dropped by the binder driver; the stock DapEffect::sendSharedStore(void*,u32) parses the whole table at once.
 * ========================================================================== */
static std::vector<uint8_t> buildParamFrame() {
  std::vector<uint8_t> out;
  void* hs = dlopen("libdapparamstorage.so", RTLD_NOW | RTLD_NOLOAD);
  if (!hs) hs = dlopen("libdapparamstorage.so", RTLD_NOW | RTLD_GLOBAL);
  if (!hs) return out;
  auto getInst = (void* (*)())dlsym(hs,
      "_ZN7android9SingletonIN5dolby13DapParamStoreEE11getInstanceEv");
  if (!getInst) return out;
  void* store = getInst();
  if (!store) return out;
  char* p = (char*)store;
  void* storage = *(void**)(p + 8);
  size_t count = *(size_t*)(p + 16);
  if (!storage || count == 0 || count > 64) return out;

  /* 先占 8 字节头，记录数据后续追加 */
  // EN: /* reserve the 8-byte header first, record data appended later */
  out.resize(8, 0);
  uint32_t recs = 0;
  auto push32 = [&](uint32_t v) {
    size_t o = out.size();
    out.resize(o + 4);
    memcpy(&out[o], &v, 4);
  };
  for (size_t i = 0; i < count; i++) {
    char* e = (char*)storage + i * 16;
    uint32_t key = *(uint32_t*)e;            /* dev 掩码 */
    // EN: /* dev mask */
    void* cache = *(void**)(e + 8);
    if (!cache) continue;
    char* cp = (char*)cache;
    void* cst = *(void**)(cp + 8);
    size_t cn = *(size_t*)(cp + 16);
    if (!cst || cn == 0 || cn > 160) continue;
    for (size_t k = 0; k < cn; k++) {
      char* ce = (char*)cst + k * 16;
      int32_t pid = *(int32_t*)ce;           /* 4CC */
      void* item = *(void**)(ce + 8);
      if (!item) continue;
      int32_t sz = *(int32_t*)((char*)item + 8);
      int32_t* data = *(int32_t**)((char*)item + 16);
      if (!data || sz <= 0 || sz > 64) continue;
      push32(key);
      push32((uint32_t)pid);
      push32((uint32_t)sz);
      for (int32_t vi = 0; vi < sz; vi++) push32((uint32_t)data[vi]);
      recs++;
    }
  }
  uint32_t vSize = (uint32_t)(out.size() - 8);
  memcpy(&out[0], &vSize, 4);
  memcpy(&out[4], &recs, 4);
  return out;
}

static std::string storeDumpString() {
  std::string out;
  void* hs = dlopen("libdapparamstorage.so", RTLD_NOW | RTLD_NOLOAD);
  if (!hs) hs = dlopen("libdapparamstorage.so", RTLD_NOW | RTLD_GLOBAL);
  if (!hs) return "ERR: no libdapparamstorage";
  auto getInst = (void* (*)())dlsym(hs,
      "_ZN7android9SingletonIN5dolby13DapParamStoreEE11getInstanceEv");
  if (!getInst) return "ERR: no getInstance";
  void* store = getInst();
  if (!store) return "ERR: no store";
  char* p = (char*)store;
  void* storage = *(void**)(p + 8);
  size_t count = *(size_t*)(p + 16);
  char b[128];
  snprintf(b, sizeof(b), "store=%p buckets=%zu changeCount=%u\n", store, count,
           *(uint32_t*)(p + 40));
  out += b;
  if (!storage || count == 0 || count > 64) return out;
  for (size_t i = 0; i < count; i++) {
    char* e = (char*)storage + i * 16;
    uint32_t key = *(uint32_t*)e;
    void* cache = *(void**)(e + 8);
    if (!cache) continue;
    char* cp = (char*)cache;
    void* cst = *(void**)(cp + 8);
    size_t cn = *(size_t*)(cp + 16);
    snprintf(b, sizeof(b), "dev=0x%x n=%zu:", key, cn);
    out += b;
    if (!cst || cn == 0 || cn > 160) { out += "\n"; continue; }
    for (size_t k = 0; k < cn; k++) {
      char* ce = (char*)cst + k * 16;
      int32_t pid = *(int32_t*)ce;
      void* item = *(void**)(ce + 8);
      if (!item) continue;
      int32_t sz = *(int32_t*)((char*)item + 8);
      int32_t* data = *(int32_t**)((char*)item + 16);
      char cc[5] = {0};
      memcpy(cc, &pid, 4);
      // S270: è¾åº**å®æ´å¼æ°ç»**ï¼ä¸ååªç» data[0]ã
      //   åå ï¼pushAll4cc æ¯å¸¦æ°ç»çï¼å¦ vcbf n=20ï¼ï¼
      //   è dump åªæä¸ä¸ªå¼ â HAL æå°çåæ°ç»æä¸å®æ´ã
      //   æ ¼å¼ï¼` CCCC=v0,v1,...`ï¼åå¼æ¶æ éå·ï¼ååå¼å®¹ï¼
      {
        char vb[768];
        int vp = 0;
        int vn = (data && sz > 0) ? sz : 1;
        if (vn > 48) vn = 48;   // æ¤æ 
        vp += snprintf(vb + vp, sizeof(vb) - (size_t)vp, " %s=", cc);
        for (int vi = 0; vi < vn && vp < (int)sizeof(vb) - 16; vi++) {
          vp += snprintf(vb + vp, sizeof(vb) - (size_t)vp, vi ? ",%d" : "%d",
                         (data && sz > 0) ? data[vi] : -999);
        }
        out += vb;
      }
    }
    out += "\n";
  }
  return out;
}


class DmsService : public ::aidl::dolby::dms::BnDolbyDms {
 public:
  ::ndk::ScopedAStatus registerClient(
      const std::shared_ptr<::aidl::dolby::dms::IDolbyDmsClient>& in_c) override {
    if (!in_c) {
      LOGE("registerClient: null client");
      return ::ndk::ScopedAStatus::fromStatus(STATUS_BAD_VALUE);
    }
    {
      std::lock_guard<std::mutex> lk(g_cmu);
      // S208 修复：clients 必须有上限。
      // EN: S208 fix: clients must have a cap.
      // 实测：HAL 每次重启都会 registerClient 一次，旧的从不注销 →
      // EN: Measured: every HAL restart calls registerClient once, the old ones never unregister ->
      // 累积到 86 个后 dmsd 崩（S200 !!CRASH!! signal=11，AIDL 调到已死 binder）。
      // EN: after accumulating 86 the dmsd crashes (S200 !!CRASH!! signal=11, AIDL call into a dead binder).
      // 策略：上限 8 个，超出则丢最旧（旧 client 的 binder 多半已死，留着只会崩）。
      // EN: Policy: cap 8, oldest dropped beyond that (the old client's binder is mostly dead, keeping it only crashes).
      /* ===== S413：只保留**最新**注册的 client =====
      // EN: ===== S413: keep only the **latest** registered client =====
       * 实测教训：dmsd 生命周期比 HAL 长，HAL 每重启一次旧 client 就变成死 binder，
       // EN: * Lesson measured: dmsd lives longer than the HAL, every HAL restart turns the old client into a dead binder,
       * 但 onPushParams 对死 binder 仍可能返回 ok（binder 层不报错），
       // EN: * but onPushParams to a dead binder may still return ok (the binder layer reports no error),
       * 于是 pushAll4cc 日志显示"已推 232 条"而当前 HAL 一条都收不到
       // EN: * so the pushAll4cc log shows "pushed 232 entries" while the current HAL receives none
       * （HAL 侧 S304 STORE-PUSH / S412 / S282 全为 0，pkIn==pkOut）。
       // EN: * (HAL side S304 STORE-PUSH / S412 / S282 all 0, pkIn==pkOut).
       * HAL 侧同一时刻只有一份注册，所以直接清空旧的，只留新的。 */
       // EN: * The HAL side only has one registration at a time, so clear the old ones and keep only the new one. */
      if (!g_clients.empty()) {
        LOGI("S413 registerClient: 清空 %zu 个旧 client（HAL 重启遗留）", g_clients.size());
        g_clients.clear();
      }
      g_clients.push_back(in_c);
    }
    LOGI("S411 registerClient: total=%zu  (新 client=%p)", g_clients.size(), in_c.get());
    /* ===== S411：注册即清空其余 client =====
    // EN: ===== S411: registration clears the other clients =====
     * 实测：dmsd 重启后保有的 client 可能是上一次 HAL 进程遗留的 binder 句柄，
     // EN: * Measured: after a dmsd restart the kept client may be a binder handle left over from the previous HAL process,
     * pushAll4cc 对它 onPushParams 返回 ok（binder 层不报错）但当前 HAL 的
     // EN: * pushAll4cc's onPushParams to it returns ok (the binder layer reports no error) but the current HAL's
     * ClientImpl::onPushParams 一次都没被调用（S254/S268/S304 三类日志全 0）。
     // EN: * ClientImpl::onPushParams is never called (S254/S268/S304 all three log classes are 0).
     * 修法：只保留**最新注册**的那个 client（HAL 侧同时只有一份注册）。 */
     // EN: * Fix: keep only the **latest registered** client (the HAL side has only one registration at a time). */
    subscribe_snapshot(in_c);  // 立刻回一次快照（A 层 onLoad 也是注册即回调）
    // EN: immediately return one snapshot (the A-layer onLoad also calls back on registration)
    // S256（方案 A）：注册后立刻推一次全量 4CC —— HAL 侧没有任何 DMS，
    // EN: S256 (plan A): push a full 4CC set right after registration — the HAL side has no DMS at all,
    //   引擎参数全靠这条通道。放在独立线程里做，避免阻塞 binder 回调。
    // EN:    engine parameters rely entirely on this channel. Done in a separate thread to avoid blocking the binder callback.
    refreshPushSwitch();
    if (g_pushEnabled.load()) {
      std::thread([] {
        int n = pushAll4cc();
        LOGI("S255 registerClient 后全量推送 %d 条", n);
      }).detach();
    }
    return ::ndk::ScopedAStatus::ok();
  }

  ::ndk::ScopedAStatus unregisterClient(
      const std::shared_ptr<::aidl::dolby::dms::IDolbyDmsClient>& in_c) override {
    std::lock_guard<std::mutex> lk(g_cmu);
    for (auto it = g_clients.begin(); it != g_clients.end(); ++it) {
      if (it->get() == in_c.get()) {
        g_clients.erase(it);
        LOGI("unregisterClient: total=%zu", g_clients.size());
        return ::ndk::ScopedAStatus::ok();
      }
    }
    return ::ndk::ScopedAStatus::ok();
  }

  ::ndk::ScopedAStatus getNumOfProfiles(int32_t* _aidl_return) override {
    *_aidl_return = A.getNumOfProfiles(A.dm);
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus getDapOn(bool* _aidl_return) override {
    *_aidl_return = A.getDsOn(A.dm) != 0;
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus setDapOn(bool in_on, int32_t* _aidl_return) override {
    A.setDsOn(A.dm, in_on);  // A 层无返回值
    // EN: the A layer has no return value
    // S203：A 层的 +0x18 onDapOnChanged 在"值没变"时不会触发（实测），
    // EN: S203: the A-layer +0x18 onDapOnChanged does not fire when "the value did not change" (measured),
    // 于是客户端永远等不到这次状态。这里**无条件**把本次目标状态作为事件送出去，
    // EN: so the client would never see that state. Here the target state is sent as an event **unconditionally**,
    // 保证 HAL 侧的引擎总能把状态对齐到 dmsd（dmsd = 唯一真相源）。
    // EN: so the HAL-side engine can always align to dmsd (dmsd = single source of truth).
    push_event(EV_DAPON, in_on ? 1 : 0, 0);
    LOGI("setDapOn(%d) -> rc=0 (hint event pushed)", (int)in_on);
    *_aidl_return = 0;
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus getSelectedProfile(int32_t* _aidl_return) override {
    *_aidl_return = A.getSelectedProfile(A.dm);
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus setSelectedProfile(int32_t in_id, int32_t* _aidl_return) override {
    int n = A.getNumOfProfiles(A.dm);
    if (in_id < 0 || (n > 0 && in_id >= n)) {
      LOGE("setSelectedProfile(%d): 越界 (n=%d)", in_id, n);
      *_aidl_return = -1;
      return ::ndk::ScopedAStatus::ok();
    }
    A.setSelectedProfile(A.dm, in_id);  // A 层无返回值
    // EN: the A layer has no return value
    *_aidl_return = 0;
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus getProfileName(int32_t in_id, std::string* _aidl_return) override {
    int n = A.getNumOfProfiles(A.dm);
    if (in_id < 0 || (n > 0 && in_id >= n)) {
      LOGE("getProfileName(%d): 越界 (n=%d)", in_id, n);
      *_aidl_return = std::string();
      return ::ndk::ScopedAStatus::ok();
    }
    *_aidl_return = readProfileName(in_id);
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus getDapParam(int32_t in_profile, int32_t in_paramId,
                                  std::optional<std::vector<int32_t>>* _aidl_return) override {
    /* ===== S423：入口校验（原来只有 setDapParam 有）=====
    // EN: ===== S423: entry validation (previously only setDapParam had it) =====
     * 实测崩溃序列（dmsd !!CRASH!! signal=11）：
     // EN: * Measured crash sequence (dmsd !!CRASH!! signal=11):
     *   getParameter(110,1) -> 0 bytes
     *   getParameter(102,1) -> 0 bytes
     *   !!CRASH!!
     * 110/102 显然不是 profile（实际只有 5 个，0..4），是上游把别的数值
     // EN: * 110/102 are obviously not profiles (only 5 actually exist, 0..4), upstream passed some other number
     * 当 profile 传进来了。原厂 getParameter 会拿它当数组下标 →
     // EN: * in as profile. The stock getParameter uses it as an array index ->
     * 越界读到野指针 → 后续调用踩坏堆 → SIGSEGV。
     // EN: * out-of-bounds read of a wild pointer -> later calls corrupt the heap -> SIGSEGV.
     * 修法：profile 越界直接返回 nullopt，绝不进原厂函数。 */
     // EN: * Fix: return nullopt directly when profile is out of range, never enter the stock function. */
    const int np = (A.dm && A.getNumOfProfiles) ? A.getNumOfProfiles(A.dm) : 0;
    if (in_profile < 0 || (np > 0 && in_profile >= np) || in_paramId < 0) {
      static std::atomic<int> gBad{0};
      int b = gBad.fetch_add(1);
      if (b < 10)
        LOGE("getDapParam(p=%d,id=%d) 越界，拒绝（profiles=%d）", in_profile, in_paramId, np);
      *_aidl_return = std::nullopt;
      return ::ndk::ScopedAStatus::ok();
    }
    auto v = readParam(in_profile, in_paramId);
    if (!v) {
      LOGI("getDapParam(p=%d,id=%d) -> null", in_profile, in_paramId);
      *_aidl_return = std::nullopt;
      return ::ndk::ScopedAStatus::ok();
    }
    LOGI("getDapParam(p=%d,id=%d) -> n=%zu", in_profile, in_paramId, v->size());
    *_aidl_return = *v;
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus setDapParam(int32_t in_profile, int32_t in_paramId,
                                  const std::vector<int32_t>& in_values,
                                  int32_t* _aidl_return) override {
    // S203：入参校验（不通过就不写、也不发 hint）
    // EN: S203: input validation (if it fails, neither write nor send a hint)
    const int n = A.getNumOfProfiles(A.dm);
    if (in_profile < 0 || (n > 0 && in_profile >= n) || in_paramId < 0 || in_values.empty()) {
      LOGE("setDapParam(p=%d,id=%d,n=%zu): 参数非法（profiles=%d）", in_profile, in_paramId,
           in_values.size(), n);
      *_aidl_return = -1;
      return ::ndk::ScopedAStatus::ok();
    }
    // ★ 先登记 hint、再写 A 层：A 层写是同步触发 +0x28 回调的（S199 §9.4），
    // EN: * register the hint first, then write the A layer: the A-layer write triggers the +0x28 callback synchronously (S199 section 9.4),
    //   回调入队后工作线程可能立刻出队，所以 hint 必须在这之前就位。
    // EN:    the worker thread may dequeue right after the callback enqueues, so the hint must be in place before that.
    hint_add(in_profile, in_paramId);
    int rc = writeParam(in_profile, in_paramId, in_values);
    if (rc != 0) hint_drop(in_profile, in_paramId);
    LOGI("setDapParam(p=%d,id=%d,n=%zu) -> rc=%d", in_profile, in_paramId, in_values.size(), rc);
    // 兜底：万一 A 层这次写没触发任何通知，也把 hint 送出去（否则 HAL 收不到改动）
    // EN: fallback: in case the A-layer write triggers no notification at all, still send the hint (otherwise the HAL never sees the change)
    push_event(EV_PARAM_HINT, in_profile, in_paramId);
    *_aidl_return = rc;
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus getGeqGains(int32_t in_profile,
                                  std::optional<std::vector<int32_t>>* _aidl_return) override {
    auto v = readParam(in_profile, 110);
    if (!v) {
      *_aidl_return = std::nullopt;
      return ::ndk::ScopedAStatus::ok();
    }
    *_aidl_return = *v;
    return ::ndk::ScopedAStatus::ok();
  }

  // ===== S245：补齐的 4 条通信 + 整表导出 =====
  // EN: ===== S245: the 4 added messages + whole-table export =====
  // ===== S286：补齐内置 DMS 的查询面（原厂实现见 audit/s190/DS_CALLGRAPH.txt）=====
  // EN: ===== S286: complete the query surface of the built-in DMS (stock implementation see audit/s190/DS_CALLGRAPH.txt) =====
  // S293：原厂 DsManager::setProfilePortParameter / resetProfile
  // EN: S293: stock DsManager::setProfilePortParameter / resetProfile
  ::ndk::ScopedAStatus setProfilePortParameter(int32_t in_profile, int32_t in_a, int32_t in_b,
                                              const std::vector<int32_t>& in_values,
                                              int32_t* _aidl_return) override {
    int rc = -1;
    if (A.setProfilePortParameter && A.dm) {
      CxxVec24 v{};
      v.begin = v.end = v.cap = (int*)in_values.data();
      if (!in_values.empty()) v.end = (int*)in_values.data() + in_values.size(),
                              v.cap = v.end;
      rc = A.setProfilePortParameter(A.dm, (int)in_profile, (int)in_a, (int)in_b, &v);
      bumpChange();   // S292: 参数变化 → 唤醒 HAL
      // EN: S292: parameters changed -> wake the HAL
    }
    *_aidl_return = rc;
    LOGI("S293 setProfilePortParameter(p=%d,a=%d,b=%d,n=%zu) -> %d",
         (int)in_profile, (int)in_a, (int)in_b, in_values.size(), rc);
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus resetProfile(int32_t in_profile, int32_t* _aidl_return) override {
    int rc = -1;
    if (A.resetProfile && A.dm) { rc = A.resetProfile(A.dm, (int)in_profile); bumpChange(); }
    *_aidl_return = rc;
    LOGI("S293 resetProfile(p=%d) -> %d", (int)in_profile, rc);
    return ::ndk::ScopedAStatus::ok();
  }

  // S292：事件驱动等待（HAL 侧调用；timeoutMs=0 立即返回）
  // EN: S292: event-driven wait (called by the HAL side; timeoutMs=0 returns immediately)
  ::ndk::ScopedAStatus waitForChange(int32_t in_lastChangeCount, int32_t in_timeoutMs,
                                    int32_t* _aidl_return) override {
    std::unique_lock<std::mutex> lk(g_evtMu);
    if (g_evtCount == in_lastChangeCount && in_timeoutMs > 0) {
      g_evtCv.wait_for(lk, std::chrono::milliseconds(in_timeoutMs),
                       [&] { return g_evtCount != in_lastChangeCount; });
    }
    *_aidl_return = g_evtCount;
    return ::ndk::ScopedAStatus::ok();
  }

  // S287：复刻原厂 packAndReceiveParam 的 14 命令协议（见 audit/s190/DS_CALLGRAPH + 0x580a0 反汇编）
  // EN: S287: reproduce the stock packAndReceiveParam 14-command protocol (see audit/s190/DS_CALLGRAPH + 0x580a0 disassembly)
  ::ndk::ScopedAStatus getRawParamFrame(const std::vector<uint8_t>& in_frame,
                                       std::vector<uint8_t>* _aidl_return) override {
    _aidl_return->clear();
    if (in_frame.size() < 4) return ::ndk::ScopedAStatus::ok();
    const uint8_t* f = in_frame.data();
    // 原厂解码：tag = (b0<<8)|(b1<<16)|(b2<<24)|b3
    // EN: stock decoding: tag = (b0<<8)|(b1<<16)|(b2<<24)|b3
    uint32_t tag = ((uint32_t)f[0] << 8) | ((uint32_t)f[1] << 16) | ((uint32_t)f[2] << 24) | (uint32_t)f[3];
    auto putInt = [&](int v) {
      _aidl_return->resize(4);
      (*_aidl_return)[0] = (uint8_t)(v & 0xff);
      (*_aidl_return)[1] = (uint8_t)((v >> 8) & 0xff);
      (*_aidl_return)[2] = (uint8_t)((v >> 16) & 0xff);
      (*_aidl_return)[3] = (uint8_t)((v >> 24) & 0xff);
    };
    auto putVec = [&](const CxxVec24& v) {
      if (!v.begin || !v.end) return;
      size_t bytes = (size_t)((const char*)v.end - (const char*)v.begin);
      _aidl_return->assign((const uint8_t*)v.begin, (const uint8_t*)v.begin + bytes);
    };
    switch (tag) {
      case 0:
        if (A.getDsOn && A.dm) putInt(A.getDsOn(A.dm));
        LOGI("S287 frame tag=0 getDsOn");
        break;
      case 1: {
        if (in_frame.size() < 12 || !A.getParameter || !A.dm) break;
        int profile = (int)((uint32_t)f[4] | ((uint32_t)f[5] << 8) | ((uint32_t)f[6] << 16) | ((uint32_t)f[7] << 24));
        int param = (int)((uint32_t)f[8] | ((uint32_t)f[9] << 8) | ((uint32_t)f[10] << 16) | ((uint32_t)f[11] << 24));
        /* ===== S428：必须做 profile 越界校验 =====
        // EN: ===== S428: profile range check is mandatory =====
         * 实测崩溃（dmsd !!CRASH!! signal=11，反复复现）：
         // EN: * Measured crash (dmsd !!CRASH!! signal=11, reproduced repeatedly):
         *   S287 frame tag=1 getParameter(110,1) -> 0 bytes
         *   S287 frame tag=1 getParameter(102,1) -> 0 bytes
         *   S287 frame tag=13 isMonoInternalSpeaker
         *   !!CRASH!! signal=11
         * 110/102 明显不是 profile（真实只有 5 个：0..4）。
         // EN: * 110/102 are clearly not profiles (only 5 exist in reality: 0..4).
         * 上游把别的数值当 profile 传进来，原厂 DsManager::getParameter
         // EN: * Upstream passes some other number in as profile, the stock DsManager::getParameter
         * 直接拿它当数组下标 → 越界读野指针 → 后续调用踩坏堆。
         // EN: * uses it directly as an array index -> out-of-bounds read of a wild pointer -> later calls corrupt the heap.
         * S423 只校验了 getDapParam，漏了这条 setRawParamFrame 路径。 */
         // EN: * S423 only validated getDapParam, missed this setRawParamFrame path. */
        const int np = (A.getNumOfProfiles && A.dm) ? A.getNumOfProfiles(A.dm) : 0;
        if (profile < 0 || (np > 0 && profile >= np) || param < 0) {
          static std::atomic<int> gBadF{0};
          int b = gBadF.fetch_add(1);
          if (b < 10) LOGE("S428 frame tag=1 越界拒绝 p=%d id=%d (profiles=%d)", profile, param, np);
          *_aidl_return = std::vector<uint8_t>();
          break;
        }
        CxxVec24 v = A.getParameter(A.dm, profile, param);
        putVec(v);
        LOGI("S287 frame tag=1 getParameter(%d,%d) -> %zu bytes", profile, param, _aidl_return->size());
        break;
      }
      case 2: {
        if (in_frame.size() < 9 || !A.getProfilePortParameter || !A.dm) break;
        int w3 = (int)((uint32_t)f[4] | ((uint32_t)f[5] << 8) | ((uint32_t)f[6] << 16) | ((uint32_t)f[7] << 24));
        uint8_t b8 = f[8];
        int a1 = b8 >> 4, a2 = b8 & 0xf;
        CxxVec24 v = A.getProfilePortParameter(A.dm, a1, a2, w3);
        putVec(v);
        LOGI("S287 frame tag=2 getProfilePortParameter(%d,%d,%d) -> %zu bytes", a1, a2, w3, _aidl_return->size());
        break;
      }
      case 3:
        if (A.getNumOfProfiles && A.dm) putInt(A.getNumOfProfiles(A.dm));
        LOGI("S287 frame tag=3 getNumOfProfiles");
        break;
      case 10:
        if (A.getSelectedProfile && A.dm) putInt(A.getSelectedProfile(A.dm));
        LOGI("S287 frame tag=10 getSelectedProfile");
        break;
      case 11: {
        if (in_frame.size() < 8 || !A.isProfileModified || !A.dm) break;
        int profile = (int)((uint32_t)f[4] | ((uint32_t)f[5] << 8) | ((uint32_t)f[6] << 16) | ((uint32_t)f[7] << 24));
        putInt(A.isProfileModified(A.dm, profile));
        LOGI("S287 frame tag=11 isProfileModified(%d)", profile);
        break;
      }
      case 13:
        if (A.isMonoInternalSpeaker && A.dm) putInt(A.isMonoInternalSpeaker(A.dm));
        LOGI("S287 frame tag=13 isMonoInternalSpeaker");
        break;
      default:
        LOGI("S287 frame tag=%u 不支持（原厂同样落空）", tag);
        break;
    }
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus isMonoInternalSpeaker(bool* _aidl_return) override {
    int v = (A.isMonoInternalSpeaker && A.dm) ? A.isMonoInternalSpeaker(A.dm) : 0;
    *_aidl_return = (v != 0);
    LOGI("S286 isMonoInternalSpeaker -> %d", v);
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus getAvailableTuningDevicesLen(int32_t in_port, int32_t* _aidl_return) override {
    int v = (A.getAvailableTuningDevicesLen && A.dm) ? A.getAvailableTuningDevicesLen(A.dm, (int)in_port) : 0;
    *_aidl_return = v;
    LOGI("S286 getAvailableTuningDevicesLen(port=%d) -> %d", (int)in_port, v);
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus getSelectedTuningName(int32_t in_port, std::string* _aidl_return) override {
    std::string out;
    if (A.getSelectedTuningName && A.dm) {
      CxxStr24 r = A.getSelectedTuningName(A.dm, (int)in_port);
      const char* p = nullptr; size_t n = 0;
      cxxstr_read(r, &p, &n);
      if (p && n) out.assign(p, n);
    }
    *_aidl_return = out;
    LOGI("S286 getSelectedTuningName(port=%d) -> \"%s\"", (int)in_port, out.c_str());
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus getAvailableTuningDevices(int32_t in_port, std::string* _aidl_return) override {
    std::string out;
    if (A.getAvailableTuningDevices && A.dm) {
      CxxVec24 v = A.getAvailableTuningDevices(A.dm, (int)in_port);
      // 元素是 std::__1::string（每个 24B）
      // EN: elements are std::__1::string (24B each)
      const char* it = reinterpret_cast<const char*>(v.begin);
      const char* e = reinterpret_cast<const char*>(v.end);
      for (; it && e && it < e; it += 24) {
        const char* p = nullptr; size_t n = 0;
        cxxstr_read(*reinterpret_cast<const CxxStr24*>(it), &p, &n);
        if (p && n) { if (!out.empty()) out += "\n"; out.append(p, n); }
      }
    }
    *_aidl_return = out;
    LOGI("S286 getAvailableTuningDevices(port=%d) -> %zu 个", (int)in_port, (size_t)(std::count(out.begin(), out.end(), '\n') + (out.empty() ? 0 : 1)));
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus getActiveDevice(int32_t* _aidl_return) override {
    *_aidl_return = g_activeDevice.load();
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus setActiveDevice(int32_t in_dev, int32_t* _aidl_return) override {
    g_activeDevice.store(in_dev);
    LOGI("S245 setActiveDevice(0x%x)", (unsigned)in_dev);
    *_aidl_return = 0;
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus setSelectedTuningDevice(int32_t in_port, const std::string& in_name,
                                               int32_t* _aidl_return) override {
    // S440：改为转调内置原厂 DsManager::setSelectedTuning（原来只是存变量，空实现）
    // EN: S440: changed to call the built-in stock DsManager::setSelectedTuning (previously only stored a variable, an empty stub)
    g_tuningPort = in_port;
    g_tuningName = in_name;
    int rc = -1;
    if (A.dm && A.setSelectedTuning) {
      CxxStr24 n = cxxstr_make(in_name);
      rc = A.setSelectedTuning(A.dm, (int)in_port, &n);
      if (n.b[0] & 1u) ::operator delete(*reinterpret_cast<void**>(n.b + 16));
    }
    LOGI("S440 setSelectedTuningDevice(port=%d name=%s) -> 原厂 rc=%d", in_port, in_name.c_str(), rc);
    *_aidl_return = (rc == 1) ? 0 : -1;
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus setChannelCount(int32_t in_count, int32_t* _aidl_return) override {
    g_channelCount.store(in_count);
    LOGI("S245 setChannelCount(%d)", in_count);
    *_aidl_return = 0;
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus getStoredParams(std::string* _aidl_return) override {
    *_aidl_return = storeDumpString();
    return ::ndk::ScopedAStatus::ok();
  }

  /* S433：整表按原厂 effect_param_t 帧一次性返回给 HAL，
  // EN: /* S433: the whole table is returned to the HAL in one stock effect_param_t frame,
   * HAL 侧直接喂给 DapEffect::sendSharedStore，不再走 232 次 oneway。 */
   // EN: * the HAL side feeds it straight to DapEffect::sendSharedStore, no more 232 oneway calls. */
  ::ndk::ScopedAStatus getAllParamsFrame(std::vector<uint8_t>* _aidl_return) override {
    *_aidl_return = buildParamFrame();
    static std::atomic<int> gF{0};
    int k = gF.fetch_add(1);
    if (k < 8) {
      uint32_t vSize = 0, recs = 0;
      if (_aidl_return->size() >= 8) {
        memcpy(&vSize, _aidl_return->data(), 4);
        memcpy(&recs, _aidl_return->data() + 4, 4);
      }
      LOGI("S433 getAllParamsFrame#%d bytes=%zu vSize=%u recs=%u",
           k, _aidl_return->size(), vSize, recs);
    }
    return ::ndk::ScopedAStatus::ok();
  }

  // ===== S261（方案 D）：原厂参数帧直通 =====
  // EN: ===== S261 (plan D): stock parameter frame passthrough =====
  // 逐字照原厂 EventHandler::parseAndSendParam @0x55f78 的 tag 跳表：
  // EN: verbatim from the stock EventHandler::parseAndSendParam @0x55f78 tag jump table:
  //   55fac ldr w8,[x1]                 ; tag = frame[0]
  //   0x00000000 → setDsOn
  //   0x01000000 → DsManager::setParameter(profile, param, values)
  //   0x02000000 → DsManager::setProfilePortParameter(profile, param, port, values)
  //   0x0A000000 → DsManager::setSelectedProfile(profile)
  //   0x0C000000 → DsManager::resetProfile(profile)
  ::ndk::ScopedAStatus setRawParamFrame(const std::vector<uint8_t>& frame,
                                        int32_t* _aidl_return) override {
    *_aidl_return = 0;
    if (frame.size() < 8) return ::ndk::ScopedAStatus::ok();
    int32_t tag = 0;
    memcpy(&tag, frame.data(), 4);
    const int32_t* w = (const int32_t*)frame.data();
    const int n = (int)(frame.size() / 4);

    if (tag == 0x01000000 && n >= 5) {
      // [tag][count][profile][param][values...]
      int32_t profile = w[2], param = w[3];
      std::vector<int32_t> copy(w + 4, w + n);
      CxxVec24 cv{copy.data(), copy.data() + copy.size(), copy.data() + copy.size()};
      if (A.setParameter) {
        int rc = A.setParameter(A.dm, profile, param, &cv);
        LOGI("S261 setParameter(pf=%d,param=%d,n=%zu) rc=%d", profile, param, copy.size(), rc);
      }
      if (A.setSelectedProfile) {   // 触发 DMS 重算并推给客户端
      // EN: trigger DMS to recompute and push to clients
        A.setSelectedProfile(A.dm, A.getSelectedProfile ? A.getSelectedProfile(A.dm) : profile);
      }
      /* S453：原厂 parseAndSendParam 在改参后落库（saveDsProfile / saveDsProfileSettings），
      // EN: /* S453: the stock parseAndSendParam persists after changing params (saveDsProfile / saveDsProfileSettings),
       *      否则只改内存 → 切走再切回被 DB 旧值覆盖 → 滑块弹回中间。 */
       // EN: *      otherwise memory-only -> switching away and back is overwritten by the old DB value -> slider snaps back to the middle. */
      if (A.saveDsProfileSettings) { A.saveDsProfileSettings(A.dm); }
      else if (A.saveDsProfile) { A.saveDsProfile(A.dm); }
      LOGI("S453 tag=0x01000000 已落库 saveDsProfileSettings");
      return ::ndk::ScopedAStatus::ok();
    }
    if (tag == 0x0A000000 && n >= 3) {
      int32_t profile = w[2];
      if (A.setSelectedProfile) {
        A.setSelectedProfile(A.dm, profile);
        LOGI("S261 setSelectedProfile(%d)", profile);
      }
      if (A.saveDsProfile) { A.saveDsProfile(A.dm); }   // S453：原厂同款落库
      // EN: S453: same persist as the stock lib
      LOGI("S453 tag=0x0A000000 已落库 saveDsProfile");
      return ::ndk::ScopedAStatus::ok();
    }
    if (tag == 0x00000000 && n >= 3) {
      bool on = w[2] != 0;
      if (A.setDsOn) { A.setDsOn(A.dm, on); LOGI("S261 setDsOn(%d)", (int)on); }
      if (A.saveDsState) { A.saveDsState(A.dm); }       // S453：原厂同款落库
      // EN: S453: same persist as the stock lib
      LOGI("S453 tag=0x00000000 已落库 saveDsState");
      return ::ndk::ScopedAStatus::ok();
    }
    if (tag == 0x02000000 && n >= 6) {
      // [tag][count][profile][param][port][values...]
      int32_t profile = w[2], param = w[3], port = w[4];
      int vn = n - 5;
      LOGI("S261 setProfilePortParameter(pf=%d,param=%d,port=%d,n=%d) 暂未接",
           profile, param, port, vn);
      return ::ndk::ScopedAStatus::ok();
    }
    if (tag == 0x0C000000 && n >= 3) {
      LOGI("S261 resetProfile(%d) 暂未接", w[2]);
      return ::ndk::ScopedAStatus::ok();
    }
    LOGI("S261 未知 tag=0x%08x n=%d", (unsigned)tag, n);
    return ::ndk::ScopedAStatus::ok();
  }
};

// ============================================================================
// S255（方案 A - A2）：把 dmsd 里翻译好的 4CC 推给 HAL（onPushParams）
// EN: S255 (plan A - A2): push the 4CC translated in dmsd to the HAL (onPushParams)
//   数据源：进程内 DapParamStore（S243 实测 251 条 / 7 个设备桶）
// EN:    source: in-process DapParamStore (S243 measured 251 entries / 7 device buckets)
//   触发：① 客户端注册后（初始全量）② 参数变化事件（增量）
// EN:    triggers: after a client registers (initial full set); parameter change events (incremental)
//   开关：vendor.audio.dolby.sw.dmsdpush=1
// EN:    switch: vendor.audio.dolby.sw.dmsdpush=1
// ============================================================================
// g_pushEnabled 定义（前部声明）
// EN: g_pushEnabled definition (declared earlier)
static std::atomic<long long> g_pushCount{0};

static int pushAll4cc() {
  bumpChange();   // S292: 通知 HAL 侧参数已变化
  // EN: S292: notify the HAL side that parameters changed
  if (!g_pushEnabled.load()) return 0;
  void* hs = dlopen("libdapparamstorage.so", RTLD_NOW | RTLD_NOLOAD);
  if (!hs) hs = dlopen("libdapparamstorage.so", RTLD_NOW | RTLD_GLOBAL);
  if (!hs) return 0;
  auto getInst = (void* (*)())dlsym(hs,
      "_ZN7android9SingletonIN5dolby13DapParamStoreEE11getInstanceEv");
  if (!getInst) return 0;
  void* store = getInst();
  if (!store) return 0;

  std::vector<std::shared_ptr<::aidl::dolby::dms::IDolbyDmsClient>> snapshot;
  {
    std::lock_guard<std::mutex> lk(g_cmu);
    snapshot = g_clients;
  }
  if (snapshot.empty()) return 0;

  char* p = (char*)store;
  void* storage = *(void**)(p + 8);
  size_t count = *(size_t*)(p + 16);
  if (!storage || count == 0 || count > 64) return 0;

  int sent = 0;
  std::vector<std::shared_ptr<::aidl::dolby::dms::IDolbyDmsClient>> dead;
  for (size_t i = 0; i < count; i++) {
    char* e = (char*)storage + i * 16;
    uint32_t key = *(uint32_t*)e;            // dev 掩码
    // EN: dev mask
    void* cache = *(void**)(e + 8);
    if (!cache) continue;
    char* cp = (char*)cache;
    void* cst = *(void**)(cp + 8);
    size_t cn = *(size_t*)(cp + 16);
    if (!cst || cn == 0 || cn > 160) continue;
    for (size_t k = 0; k < cn; k++) {
      char* ce = (char*)cst + k * 16;
      int32_t pid = *(int32_t*)ce;           // 4CC
      void* item = *(void**)(ce + 8);
      if (!item) continue;
      int32_t sz = *(int32_t*)((char*)item + 8);
      int32_t* data = *(int32_t**)((char*)item + 16);
      if (!data || sz <= 0 || sz > 32) continue;
      std::vector<int32_t> vals(data, data + sz);
      for (auto& c : snapshot) {
        /* ===== S410：必须检查返回值，并剔除死 binder =====
        // EN: ===== S410: must check return values and drop dead binders =====
         * 实测：dmsd 保有 6 个 client（上限 8，超出丢最旧）。
         // EN: * Measured: dmsd keeps 6 clients (cap 8, oldest dropped).
         * HAL 重启多轮后，其中多数是已失效的 binder —— onPushParams 失败
         // EN: * After several HAL restarts most are invalid binders — onPushParams fails
         * 但旧代码完全不看返回值、照样 sent++，于是日志显示"已推 232 条"
         // EN: * but the old code ignored the return value and still did sent++, so the log said "pushed 232 entries"
         * 而 HAL 侧 ONPUSH 恒为 0（参数全推给了死 binder）。
         // EN: * while the HAL side ONPUSH stayed 0 (all parameters pushed to dead binders).
         * 修法：失败即收集，循环结束后从 g_clients 剔除。 */
         // EN: * Fix: collect failures, remove them from g_clients after the loop. */
        /* ===== S432：限流，避免 oneway 洪水被 binder 丢弃 =====
        // EN: /* ===== S432: rate limit, to avoid oneway floods being dropped by binder =====
         * 根因实测：
         // EN: * Root cause measured:
         *   IDolbyDmsClient 的所有回调都是 oneway（见 IDolbyDmsClient.aidl 注释），
         // EN: *   all IDolbyDmsClient callbacks are oneway (see the IDolbyDmsClient.aidl comment),
         *   oneway 不等待返回、也不报错。dmsd 在 detached 线程里一次性连发 232 条，
         // EN: *   oneway does not wait for a reply and reports no error. dmsd fires 232 in a row in a detached thread,
         *   binder 异步缓冲区被填满后，后续事务会被**静默丢弃**——
         // EN: *   once the binder async buffer is full later transactions are **silently dropped** —
         *   dmsd 侧仍显示"已推 232 条，失败 0"，而 HAL 侧 S430 只收到 1 条
         // EN: *   the dmsd side still shows "pushed 232 entries, 0 failed" while the HAL side S430 receives only 1
         *   （多轮实测 1~20 条不等，与时序相关）。
         // EN: *   (multiple runs measured 1~20, timing dependent).
         *   这解释了"UI 能开但参数没生效、无增益、开关无效"的全部症状。
         // EN: *   This explains all the symptoms "UI can turn on but parameters do not take effect, no gain, switch does nothing".
         * 修法：每推 8 条让出 1ms，给 binder 缓冲区留出排空窗口。 */
         // EN: * Fix: yield 1ms every 8 pushes, giving the binder buffer a drain window. */
        ::ndk::ScopedAStatus st = c->onPushParams((int32_t)key, pid, vals);
        if (!st.isOk()) {
          dead.push_back(c);
          continue;
        }
        sent++;
        if ((sent % 8) == 0) {
          ::usleep(1000);   /* 1ms */
        }
      }
    }
  }
  if (!dead.empty()) {
    std::lock_guard<std::mutex> lk(g_cmu);
    for (auto& d : dead) {
      for (auto it = g_clients.begin(); it != g_clients.end(); ++it) {
        if (it->get() == d.get()) { g_clients.erase(it); break; }
      }
    }
    LOGI("S410 剔除 %zu 个失效 client，剩余 %zu", dead.size(), g_clients.size());
  }
  g_pushCount.fetch_add(sent);
  LOGI("S255 pushAll4cc: 已推 %d 条 (%zu 设备桶 x %zu 客户端, 失败 %zu) S432 限速已生效(每8条1ms)",
       sent, count, snapshot.size(), dead.size());
  return sent;
}

}  // namespace

static void on_fatal(int sig) {
  char buf[64];
  int n = snprintf(buf, sizeof(buf), "\nS200 !!CRASH!! signal=%d\n", sig);
  (void)!write(1, buf, n);
  _exit(139);
}


// ============================================================================
// S243 实验探针：dmsd 到底能不能把「DsParams 语义值」算成「引擎 4CC 参数」？
// EN: S243 experiment probe: can dmsd actually compute "DsParams semantic values" into "engine 4CC parameters"?
//
// 背景：DMS 内部链路 DapController::sendParameters → ParameterTranslator::translatePending
// EN: Background: the DMS internal chain DapController::sendParameters -> ParameterTranslator::translatePending
//       → DapEffect::send(4CC, vals) → sendSharedStore → DapParamStore::setParam + commit。
// EN:        -> DapEffect::send(4CC, vals) -> sendSharedStore -> DapParamStore::setParam + commit.
//       在 HAL 里这条链路是通的（所以双写/回灌能出声）。dmsd 里呢？
// EN:        In the HAL this chain works (that is why dual-write / back-feed makes sound). What about in dmsd?
//       关键差别：HAL 调过 DapController::setDapEffect(DapEffect&, DsContext&) 来**接线**
// EN:        Key difference: the HAL called DapController::setDapEffect(DapEffect&, DsContext&) to **wire it up**
//       （translator map 就是那时建起来的），dmsd 从来没调过 → map 可能是空的 → 一条 4CC 也产不出来。
// EN:        (the translator map is built then), dmsd never called it -> the map may be empty -> not one 4CC produced.
//
// 这个探针就是量三件事：
// EN: This probe measures three things:
//   ① DapController+0x10（translator map）是否为空
// EN:    a) whether DapController+0x10 (translator map) is empty
//   ② DsManager+0x20（DapEffect）的 vtable 哪些是真实现、哪些是空桩
// EN:    b) which of DsManager+0x20 (DapEffect)'s vtable entries are real implementations and which are empty stubs
//   ③ 补一次 setDapEffect + onLoad 之后，再触发一次「重选当前 profile」，
// EN:    c) after one setDapEffect + onLoad, trigger a "re-select current profile" again,
//      dmsd 自己的 DapParamStore 里会不会出现 4CC 条目（= 它真的算得出来）
// EN:       whether dmsd's own DapParamStore gets 4CC entries (= it really can compute them)
//
// 开关：setprop vendor.audio.dolby.sw.dprobe 1   （不带 cfg.dwire 时只做 ① ②，纯只读）
// EN: Switch: setprop vendor.audio.dolby.sw.dprobe 1   (without cfg.dwire only does a) b), purely read-only)
//       setprop vendor.audio.dolby.cfg.dwire 1   （叠加：真的接线并触发，有风险但可回滚）
// EN:        setprop vendor.audio.dolby.cfg.dwire 1   (adds: really wire and trigger, risky but rollbackable)
// ============================================================================
static void dprobeDumpStore(const char* tag) {
    void* hs = dlopen("libdapparamstorage.so", RTLD_NOW | RTLD_NOLOAD);
    if (!hs) hs = dlopen("libdapparamstorage.so", RTLD_NOW | RTLD_GLOBAL);
    if (!hs) { LOGI("DPROBE-4 [%s] 打不开 libdapparamstorage", tag); return; }
    auto getInst = (void* (*)())dlsym(hs,
        "_ZN7android9SingletonIN5dolby13DapParamStoreEE11getInstanceEv");
    if (!getInst) { LOGI("DPROBE-4 [%s] 缺 Singleton::getInstance", tag); return; }
    void* store = getInst();
    if (!store) { LOGI("DPROBE-4 [%s] store 为空", tag); return; }
    char* p = (char*)store;
    void* storage = *(void**)(p + 8);
    size_t count = *(size_t*)(p + 16);
    uint32_t chg = *(uint32_t*)(p + 40);
    LOGI("DPROBE-4 [%s] store=%p 设备桶数=%zu changeCount=%u", tag, store, count, chg);
    if (!storage || count == 0 || count > 64) return;
    int total = 0;
    for (size_t i = 0; i < count && i < 8; i++) {
        char* e = (char*)storage + i * 16;
        uint32_t key = *(uint32_t*)e;
        void* cache = *(void**)(e + 8);
        if (!cache) continue;
        char* cp = (char*)cache;
        void* cst = *(void**)(cp + 8);
        size_t cn = *(size_t*)(cp + 16);
        LOGI("DPROBE-4 [%s]  deviceKey=0x%x 参数条数=%zu", tag, key, cn);
        if (!cst || cn == 0 || cn > 128) continue;
        for (size_t k = 0; k < cn && k < 160; k++) {
            char* ce = (char*)cst + k * 16;
            int32_t pid = *(int32_t*)ce;
            void* item = *(void**)(ce + 8);
            if (!item) continue;
            int32_t sz = *(int32_t*)((char*)item + 8);
            int32_t* data = *(int32_t**)((char*)item + 16);
            char cc[5] = {0};
            memcpy(cc, &pid, 4);
            LOGI("DPROBE-4 [%s]     4CC='%s' size=%d v0=%d", tag, cc, sz,
                 (data && sz > 0) ? data[0] : -999);
            total++;
        }
    }
    LOGI("DPROBE-4 [%s] 合计 4CC 条目=%d %s", tag, total,
         total > 0 ? "★ 说明 dmsd 侧确实能产出 4CC" : "（空：dmsd 侧还没产出 4CC）");
}

static void dprobe() {
    // S307: 改用文件开关（__system_property_get 在本进程读 vendor.audio.* 恒空，实测）
    // EN: S307: switched to a file switch (__system_property_get reading vendor.audio.* always empty in this process, measured)
    if (access("/data/vendor/dolby/dprobe_on.txt", F_OK) != 0) return;
    LOGI("DPROBE-0 文件开关已触发");
    void* dm = A.dm;
    if (!dm) { LOGI("DPROBE-1 DsManager 为空，放弃"); return; }
    void* dapCtl = *(void**)((char*)dm + 0x08);
    void* dsCtx  = *(void**)((char*)dm + 0x10);
    void* dapEff = *(void**)((char*)dm + 0x20);
    void* mapRoot = dapCtl ? *(void**)((char*)dapCtl + 0x10) : nullptr;
    LOGI("DPROBE-1 dapCtl=%p translatorMapRoot=%p dsCtx=%p dapEff=%p", dapCtl, mapRoot, dsCtx, dapEff);
    LOGI("DPROBE-1 translator map %s", mapRoot ? "非空（已接线）" : "为空（没接线 → 产不出 4CC）");
    // ★ 不再解引用 dapEff 的 vtable：真机实测这一步直接 SEGV（DsManager+0x20 不是可直接当
    // EN: * no longer dereference dapEff's vtable: measured on device this step SIGSEGVs directly (DsManager+0x20 is not directly usable as a
    //   DapEffect 对象读的对象，或 vtable 指针不在此偏移）。只打印指针值，后续用行为验证。
    // EN:    DapEffect object to read, or the vtable pointer is not at this offset). Print the pointer value only, verify by behaviour afterwards.
    LOGI("DPROBE-2 dapEff=%p（不解引用 vtable，避免 SEGV）", dapEff);
    dprobeDumpStore("BEFORE");

    char w[PROP_VALUE_MAX] = {0};
    if (__system_property_get("vendor.audio.dolby.cfg.dwire", w) <= 0 || w[0] != '1') {
        LOGI("DPROBE-5 未设 cfg.dwire=1 → 只做只读检查，不接线");
        dprobeDumpStore("AFTER");
        return;
    }
    if (!dapCtl || !dapEff || !dsCtx) { LOGI("DPROBE-5 指针不全，放弃接线"); return; }
    auto setDapEffect = (int (*)(void*, void*, void*))dlsym(RTLD_DEFAULT,
        "_ZN5dolby13DapController12setDapEffectERNS_9DapEffectERNS_9DsContextE");
    auto onLoad = (void (*)(void*, void*))dlsym(RTLD_DEFAULT,
        "_ZN5dolby13DapController6onLoadERNS_9DsContextE");
    LOGI("DPROBE-5 setDapEffect=%p onLoad=%p", (void*)setDapEffect, (void*)onLoad);
    if (setDapEffect) {
        int rc = setDapEffect(dapCtl, dapEff, dsCtx);
        LOGI("DPROBE-5 setDapEffect rc=%d", rc);
    }
    if (onLoad) onLoad(dapCtl, dsCtx);
    void* root2 = *(void**)((char*)dapCtl + 0x10);
    LOGI("DPROBE-5 接线后 translatorMapRoot=%p (%s)", root2, root2 ? "已接线" : "仍空");

    int cur = A.getSelectedProfile ? A.getSelectedProfile(dm) : -1;
    LOGI("DPROBE-5 触发一次「重选当前 profile=%d」（语义不变，只让 DMS 重算全套）", cur);
    if (cur >= 0 && A.setSelectedProfile) {
        A.setSelectedProfile(dm, cur);   // A 层无返回值
        // EN: the A layer has no return value
        LOGI("DPROBE-5 setSelectedProfile(%d) 已调用（触发 DMS 重算全套）", cur);
    }
    dprobeDumpStore("AFTER");
}

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  setvbuf(stdout, nullptr, _IOLBF, 0);
  /* ===== A1（2026-11-26 14:2x，已弃用代码，只留结论）★★ dmsd 必须走 framework servicemanager ★★
  // EN: ===== A1 (2026-11-26 14:2x, deprecated code, conclusion kept only) ** dmsd must go through the framework servicemanager **
   * 实测（fd 对比）：旧启动方式 LD_LIBRARY_PATH=libs64:/vendor/lib64:/system/lib64
   // EN: * Measured (fd comparison): the old start method LD_LIBRARY_PATH=libs64:/vendor/lib64:/system/lib64
   *   → 链接器先解析到 /vendor/lib64/libbinder.so → fd 指向 /dev/binderfs/vndbinder
   // EN: *   -> the linker resolves /vendor/lib64/libbinder.so first -> fd points to /dev/binderfs/vndbinder
   *   → 注册进 vendor servicemanager，而 HAL 在 framework servicemanager 里查 →
   // EN: *   -> registers into the vendor servicemanager, while the HAL looks in the framework servicemanager ->
   *     两边是两套独立 binder 世界，addService 自报成功但 HAL 永远找不到。
   // EN: *     the two sides are two separate binder worlds, addService reports success but the HAL never finds it.
   *
   * 曾试过 dlopen("/system/lib64/libbinder.so") + ProcessState::initWithDriver("/dev/binder")：
   // EN: * Also tried dlopen("/system/lib64/libbinder.so") + ProcessState::initWithDriver("/dev/binder"):
   *   实测 SIGSEGV（#00 ProcessState::init(char const*, bool)+200，null write）——
   // EN: *   measured SIGSEGV (#00 ProcessState::init(char const*, bool)+200, null write) —
   *   因为 libbinder_ndk 在 main 之前已经把 vendor 版 libbinder 载入并初始化了 ProcessState，
   // EN: *   because libbinder_ndk already loaded the vendor libbinder and initialised ProcessState before main,
   *   为时已晚，且 initWithDriver 是成员函数，裸函数指针调用会把它当 this。
   // EN: *   too late, and initWithDriver is a member function, a bare function pointer call treats it as this.
   *   **结论：不要在进程内改 binder 域，改 LD_LIBRARY_PATH 顺序。**
   // EN: *   **Conclusion: do not change the binder domain in-process, change the LD_LIBRARY_PATH order.**
   *
   * 正解（已验证）：启动时把 /system/lib64 放在最前
   // EN: * Correct way (verified): put /system/lib64 first at startup
   *   LD_LIBRARY_PATH=/system/lib64:<moddir>/libs64:/vendor/lib64 ./dolbydmsd
   *   → maps 里只有 /system/lib64/libbinder.so，fd -> /dev/binderfs/binder
   // EN: *   -> only /system/lib64/libbinder.so in maps, fd -> /dev/binderfs/binder
   *   → `service list | grep dolby.dms` 出现 140 dolby.dms.IDolbyDms/default
   // EN: *   -> `service list | grep dolby.dms` shows 140 dolby.dms.IDolbyDms/default
   *   → HAL 侧 DolbyDapAidl: S444/S456 已注册到 dmsd、DmsShim: S454 registerClient -> dmsd OK
   // EN: *   -> HAL side DolbyDapAidl: S444/S456 registered with dmsd, DmsShim: S454 registerClient -> dmsd OK
   * （service.sh 已按此顺序拉起 dmsd） */
   // EN: * (service.sh already starts dmsd in this order) */
  {
    /* 只做一件无害的事：把实际加载的 libbinder 与 binder fd 打进日志，便于排障 */
    // EN: /* only one harmless thing: log the actually loaded libbinder and binder fd, for diagnosis */
    const char* bl = "(?)";
    FILE* mf = fopen("/proc/self/maps", "r");
    if (mf) {
      char line[512];
      while (fgets(line, sizeof(line), mf)) {
        if (strstr(line, "libbinder.so")) { bl = line + 0; LOGI("A1 libbinder: %s", line); break; }
      }
      fclose(mf);
    }
    (void)bl;
    for (int fd = 0; fd < 64; fd++) {
      char lp[64], tgt[256];
      snprintf(lp, sizeof(lp), "/proc/self/fd/%d", fd);
      ssize_t n = readlink(lp, tgt, sizeof(tgt) - 1);
      if (n > 0) { tgt[n] = 0; if (strstr(tgt, "binder")) LOGI("A1 fd%d -> %s", fd, tgt); }
    }
  }
  struct sigaction sa;
  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = on_fatal;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = SA_RESETHAND;
  sigaction(SIGSEGV, &sa, nullptr);
  sigaction(SIGABRT, &sa, nullptr);

  LOGI("=== dolbydmsd (AIDL DMS B 层) pid=%d uid=%d ===", (int)getpid(), (int)getuid());
  {
    char ctx[256] = {0};
    if (FILE* f = fopen("/proc/self/attr/current", "r")) {
      if (fgets(ctx, sizeof(ctx), f)) {
        char* nl = strchr(ctx, '\n');
        if (nl) *nl = 0;
      }
      fclose(f);
    }
    LOGI("selinux=%s", ctx);
  }
  if (access("/vendor/etc/dolby/dax-default.xml", R_OK) != 0) {
    LOGE("/vendor/etc/dolby/dax-default.xml 不可读，DsContextManager::init 会静默失败");
  }
  if (!aload()) {
    LOGE("A 层装载失败，退出");
    return 2;
  }

  // 观察者：注册即会收到一次 onLoad（S199 §9.4 意外发现①）
  // EN: observer: receives one onLoad on registration (S199 section 9.4 unexpected finding)
  memset(&g_obs, 0, sizeof(g_obs));
  g_obs.vptr = &g_obsVt[2];
  g_obs.magic = 0x533230304F425301ull;
  std::thread w(worker_loop);
  A.registerObserver(A.dsCtx, &g_obs);
  LOGI("registerObserver done (self-built vtable, 10 slots)");
  dprobe();

  auto svc = ::ndk::SharedRefBase::make<DmsService>();
  ::ndk::SpAIBinder binder = svc->asBinder();
  binder_status_t st = AServiceManager_addService(binder.get(), kServiceName);
  if (st != STATUS_OK) {
    LOGE("AServiceManager_addService(%s) FAILED status=%d (=%s)", kServiceName, (int)st,
         st == STATUS_PERMISSION_DENIED ? "PERMISSION_DENIED"
         : st == STATUS_ALREADY_EXISTS ? "ALREADY_EXISTS"
                                          : "see binder_status.h");
    LOGE("→ 这是 binder 注册环节失败，通常是 SELinux（add 权限）或 servicemanager 不可达");
    // 让调用方拿到状态：非 0 退出码区分 3
    // EN: let the caller get the state: non-zero (0 vs 3) exit code distinguishes
    g_stop = true;
    g_qcv.notify_all();
    w.join();
    return 3;
  }
  LOGI("S200 READY pid=%d service=%s", (int)getpid(), kServiceName);
  /* A2：注册后立刻自查 —— 同一进程、同一 binder 域内能否查回自己。
  // EN: /* A2: self-check right after registration — can this same process, same binder domain, look itself up.
   * 非空 → 注册真的成功，问题在对端可见性；空 → addService 返回值不可信。 */
   // EN: * non-empty -> registration really succeeded, the problem is peer visibility; empty -> addService return value is untrustworthy. */
  {
    AIBinder* selfChk = AServiceManager_checkService(kServiceName);
    LOGI("A2 self-checkService(%s) = %p %s", kServiceName, (void*)selfChk,
         selfChk ? "（注册成功）" : "（注册失败！）");
    if (selfChk) AIBinder_decStrong(selfChk);
  }

  // 关键：AIDL 服务必须把 binder 线程池跑起来，否则**收到的调用永远不会被 read**，
  // EN: Key: the AIDL service must run a binder thread pool, otherwise **received calls are never read**,
  // 调用方（客户端 / `service list`）会一直阻塞在 transaction 上。
  // EN: the caller (client / `service list`) blocks forever on the transaction.
  // 现象：注册成功（addService 只是往 servicemanager 写一条记录），但 getService 之后
  // EN: Symptom: registration succeeds (addService only writes a record into servicemanager), but after getService the
  //       第一次 transact 就挂住 —— 本轮真机就踩到了，见 S200 文档 §4。
  // EN:        first transact hangs — hit on device this round, see S200 doc section 4.
  ABinderProcess_setThreadPoolMaxThreadCount(4);
  ABinderProcess_startThreadPool();
  LOGI("binder thread pool started (max=4)，主线程 join");
  ABinderProcess_joinThreadPool();  // 主线程也进池并常驻
  // EN: main thread joins the pool too and stays resident
  return 0;
}
