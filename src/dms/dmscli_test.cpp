// ============================================================================
// dmscli_test.cpp —— S200｜AIDL DMS B 层客户端（跨进程调用 + 回调验证）
// EN: dmscli_test.cpp — S200 | AIDL DMS B-layer client (cross-process call + callback verification)
//
// 流程：getService("dolby.dms.IDolbyDms/default") → registerClient →
// EN: Flow: getService("dolby.dms.IDolbyDms/default") -> registerClient ->
//       读 profiles/dapOn/selected/profileName/getDapParam(1,104) →
// EN:       read profiles/dapOn/selected/profileName/getDapParam(1,104) ->
//       setDapParam(1,104,{1}) → 读回 → setSelectedProfile(2) 再切回 →
// EN:       setDapParam(1,104,{1}) -> read back -> setSelectedProfile(2) then switch back ->
//       看 AIDL 回调是否到达 → 打印 S200 CLI RESULT
// EN:       see whether the AIDL callback arrives -> print S200 CLI RESULT
//
// 注意：A 层回调在服务端是"只入队 + 工作线程扇出"，全部 oneway，
// EN: Note: the A-layer callback on the server side is "enqueue only + worker thread fan-out", all oneway,
//       所以这里要等一小会儿再统计回调（不是同步返回的）。
// EN:       so we must wait a little before counting callbacks (they are not synchronous returns).
// ============================================================================

#include <android/binder_ibinder.h>
#include <android/binder_status.h>
#include <android/log.h>
#include <unistd.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "aidl/dolby/dms/IDolbyDms.h"
#include "aidl/dolby/dms/IDolbyDmsClient.h"

extern "C" {
AIBinder* AServiceManager_getService(const char* instance);
// NDK r27c sysroot 缺 android/binder_process.h → 按 AOSP 原型声明（设备库导出）
// EN: NDK r27c sysroot lacks android/binder_process.h -> declare per the AOSP prototype (the device lib exports it)
void ABinderProcess_setThreadPoolMaxThreadCount(uint32_t numThreads);
void ABinderProcess_startThreadPool();
}

#define TAG "S200-CLI"
#define LOGI(...)                                                              \
  do {                                                                        \
    fprintf(stdout, "S200 CLI " __VA_ARGS__);                                  \
    fputc('\n', stdout);                                                       \
    fflush(stdout);                                                            \
    __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__);                    \
  } while (0)

namespace {

struct CbStats {
  std::atomic<int> onSubscribed{0};
  std::atomic<int> onDapOnChanged{0};
  std::atomic<int> onProfileChanged{0};
  std::atomic<int> onParamChanged{0};
  std::atomic<int> onIeqChanged{0};
  std::atomic<int> onGeqChanged{0};
  std::atomic<int> onTuningChanged{0};
  std::atomic<int> onEndpointChanged{0};
};
CbStats S;

class ClientImpl : public ::aidl::dolby::dms::BnDolbyDmsClient {
 public:
  ::ndk::ScopedAStatus onSubscribed(int32_t profileCount, bool dapOn, int32_t selectedProfile,
                                    const std::string& profileName) override {
    S.onSubscribed++;
    LOGI("CB onSubscribed(profileCount=%d, dapOn=%d, selected=%d, name=\"%s\")", profileCount,
         (int)dapOn, selectedProfile, profileName.c_str());
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus onDapOnChanged(bool on) override {
    S.onDapOnChanged++;
    LOGI("CB onDapOnChanged(on=%d)", (int)on);
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus onProfileChanged(int32_t selectedProfile,
                                        const std::string& profileName) override {
    S.onProfileChanged++;
    LOGI("CB onProfileChanged(selected=%d, name=\"%s\")", selectedProfile, profileName.c_str());
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus onParamChanged(int32_t profileId,
                                      const std::vector<int32_t>& paramIdsHint) override {
    S.onParamChanged++;
    LOGI("CB onParamChanged(profileId=%d, hint.size=%zu)", profileId, paramIdsHint.size());
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus onIeqChanged(int32_t profileId, int32_t preset) override {
    S.onIeqChanged++;
    LOGI("CB onIeqChanged(profileId=%d, preset=%d)", profileId, preset);
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus onGeqChanged(int32_t profileId,
                                    const std::vector<int32_t>& gains) override {
    S.onGeqChanged++;
    LOGI("CB onGeqChanged(profileId=%d, gains.size=%zu)", profileId, gains.size());
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus onTuningChanged(int32_t port, const std::string& name) override {
    S.onTuningChanged++;
    LOGI("CB onTuningChanged(port=%d, name=\"%s\")", port, name.c_str());
    return ::ndk::ScopedAStatus::ok();
  }
  ::ndk::ScopedAStatus onEndpointChanged(int32_t profileId, int32_t port) override {
    S.onEndpointChanged++;
    LOGI("CB onEndpointChanged(profileId=%d, port=%d)", profileId, port);
    return ::ndk::ScopedAStatus::ok();
  }
  // S245：dmsd 推来的 4CC 参数（测试工具只打印）
  // EN: S245: 4CC parameters pushed by dmsd (this test tool only prints)
  ::ndk::ScopedAStatus onPushParams(int32_t dev, int32_t fourcc,
                                   const std::vector<int32_t>& vals) override {
    char cc[5] = {0};
    memcpy(cc, &fourcc, 4);
    LOGI("CB onPushParams(dev=0x%x 4CC='%s' n=%zu v0=%d)", (unsigned)dev, cc, vals.size(),
         vals.empty() ? -999 : vals[0]);
    return ::ndk::ScopedAStatus::ok();
  }
};

std::string joinInts(const std::vector<int32_t>& v, size_t maxn = 8) {
  std::string s;
  for (size_t i = 0; i < v.size() && i < maxn; i++) {
    if (!s.empty()) s += ",";
    s += std::to_string(v[i]);
  }
  if (v.size() > maxn) s += ",...";
  return s;
}

}  // namespace

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  const char* kN = "dolby.dms.IDolbyDms/default";
  LOGI("=== dmscli_test pid=%d uid=%d ===", (int)getpid(), (int)getuid());

  // **关键**：客户端自己也是一个 binder 服务端（要实现 IDolbyDmsClient 收 oneway 回调），
  // EN: **Key**: the client is itself a binder server (must implement IDolbyDmsClient to receive oneway callbacks),
  // 不跑线程池的话，服务端发来的回调会一直躺在内核队列里，counters 永远是 0。
  // EN: without a thread pool the callbacks sent by the server sit in the kernel queue forever, counters always 0.
  // 本轮真机就踩到了（服务端日志明明 push 成功，客户端却 0 回调），见 S200 文档 §4。
  // EN: Hit on a real device this round (the server log clearly shows push success, the client has 0 callbacks), see S200 doc section 4.
  ABinderProcess_setThreadPoolMaxThreadCount(2);
  ABinderProcess_startThreadPool();
  LOGI("binder thread pool started（收回调用）");

  bool ok = true;
  AIBinder* raw = AServiceManager_getService(kN);
  if (!raw) {
    LOGI("getService(%s) -> NULL", kN);
    LOGI("RESULT FAIL (service not found / SELinux find 被拒)");
    return 3;
  }
  ::ndk::SpAIBinder binder(raw);
  auto svc = ::aidl::dolby::dms::IDolbyDms::fromBinder(binder);
  if (!svc) {
    LOGI("fromBinder -> null（描述符不匹配？）");
    LOGI("RESULT FAIL");
    return 4;
  }
  LOGI("getService ok, proxy=%p", svc.get());

  // ===== S245：命令行模式（给验证/对拍用，不跑内置自检）=====
  // EN: ===== S245: command-line mode (for verification/comparison, does not run the built-in self-test) =====
  if (argc > 1) {
    std::string cmd = argv[1];
    int rc = 0;
    if (cmd == "getstored") {
      std::string t;
      auto st = svc->getStoredParams(&t);
      LOGI("getStoredParams ok=%d len=%zu", (int)st.isOk(), t.size());
      printf("%s", t.c_str());
    } else if (cmd == "getdev") {
      int32_t d = -1;
      auto st = svc->getActiveDevice(&d);
      LOGI("getActiveDevice ok=%d -> 0x%x", (int)st.isOk(), (unsigned)d);
    } else if (cmd == "setdev" && argc > 2) {
      int32_t r = -1;
      auto st = svc->setActiveDevice((int32_t)strtol(argv[2], nullptr, 0), &r);
      LOGI("setActiveDevice ok=%d rc=%d", (int)st.isOk(), r);
    } else if (cmd == "settuning" && argc > 3) {
      int32_t r = -1;
      auto st = svc->setSelectedTuningDevice((int32_t)atoi(argv[2]), std::string(argv[3]), &r);
      LOGI("setSelectedTuningDevice ok=%d rc=%d", (int)st.isOk(), r);
    } else if (cmd == "setch" && argc > 2) {
      int32_t r = -1;
      auto st = svc->setChannelCount((int32_t)atoi(argv[2]), &r);
      LOGI("setChannelCount ok=%d rc=%d", (int)st.isOk(), r);
    } else if (cmd == "set" && argc > 4) {
      std::vector<int32_t> v;
      for (int i = 4; i < argc; i++) v.push_back((int32_t)strtol(argv[i], nullptr, 0));
      int32_t r = -1;
      auto st = svc->setDapParam((int32_t)atoi(argv[2]), (int32_t)atoi(argv[3]), v, &r);
      LOGI("setDapParam(%s,%s,[%zu]) ok=%d rc=%d", argv[2], argv[3], v.size(), (int)st.isOk(), r);
    } else if (cmd == "get" && argc > 3) {
      std::optional<std::vector<int32_t>> v;
      auto st = svc->getDapParam((int32_t)atoi(argv[2]), (int32_t)atoi(argv[3]), &v);
      if (st.isOk() && v.has_value()) {
        std::string acc;
        for (auto x : *v) { char b[16]; snprintf(b, sizeof(b), "%d ", x); acc += b; }
        LOGI("getDapParam(%s,%s) -> [%s]", argv[2], argv[3], acc.c_str());
      } else {
        LOGI("getDapParam(%s,%s) -> null", argv[2], argv[3]);
      }
    } else {
      LOGI("用法: cli getstored | getdev | setdev <d> | settuning <port> <name> | setch <n> | set <prof> <param> <v..> | get <prof> <param>");
      rc = 2;
    }
    return rc;
  }

  auto cli = ::ndk::SharedRefBase::make<ClientImpl>();
  if (!svc->registerClient(cli).isOk()) {
    LOGI("registerClient -> ERROR");
    LOGI("RESULT FAIL");
    return 5;
  }
  LOGI("registerClient ok");

  // ---- 1) 读 ----
  // EN: ---- 1) read ----
  int32_t n = -1;
  if (!svc->getNumOfProfiles(&n).isOk()) ok = false;
  LOGI("getNumOfProfiles -> %d", n);

  bool on = false;
  if (!svc->getDapOn(&on).isOk()) ok = false;
  LOGI("getDapOn -> %d", (int)on);

  int32_t sel = -1;
  if (!svc->getSelectedProfile(&sel).isOk()) ok = false;
  LOGI("getSelectedProfile -> %d", sel);

  std::string nm;
  if (!svc->getProfileName(1, &nm).isOk()) ok = false;
  LOGI("getProfileName(1) -> \"%s\"", nm.c_str());

  std::optional<std::vector<int32_t>> base;
  // 被测 profile：A 层观察者的槽 +0x28 是 onSelectedProfileParameterChanged，
  // EN: Profile under test: the A-layer observer's slot +0x28 is onSelectedProfileParameterChanged,
  // **库只对"当前选中 profile"的参数改动发通知**（S199 §9.2 / S200 §10.3）。
  // EN: **the lib only notifies parameter changes of the "currently selected profile"** (S199 section 9.2 / S200 section 10.3).
  // 故这里必须打在被选中的 profile 上，硬编码 1 在 selected!=1 的机器上永远等不到回调。
  // EN: So here it must hit the selected profile; hard-coding 1 never gets a callback on a machine where selected!=1.
  int pp = (sel >= 0 && sel < (n > 0 ? n : 0)) ? sel : 1;
  LOGI("被测 profile = %d（= 当前选中 profile，参数改动才可能触发 onParamChanged）", pp);

  if (!svc->getDapParam(pp, 104, &base).isOk()) ok = false;
  LOGI("getDapParam(%d,104=ieid) -> %s n=%zu [%s]", pp, base ? "ok" : "NULL",
       base ? base->size() : 0, base ? joinInts(*base).c_str() : "");
  int baseVal = (base && !base->empty()) ? (*base)[0] : 0;
  int target = baseVal ? 0 : 1;

  // ---- 2) 写 + 读回 ----
  // EN: ---- 2) write + read back ----
  int32_t rc = -1;
  if (!svc->setDapParam(pp, 104, {target}, &rc).isOk()) ok = false;
  LOGI("setDapParam(%d,104,{%d}) -> rc=%d", pp, target, rc);

  std::optional<std::vector<int32_t>> back;
  if (!svc->getDapParam(pp, 104, &back).isOk()) ok = false;
  int backVal = (back && !back->empty()) ? (*back)[0] : -999;
  LOGI("readback getDapParam(%d,104) -> %s n=%zu val=%d (expect %d)", pp,
       back ? "ok" : "NULL", back ? back->size() : 0, backVal, target);
  if (rc != 0 || backVal != target) ok = false;

  // 还原
  // EN: restore
  int32_t rc2 = -1;
  svc->setDapParam(pp, 104, {baseVal}, &rc2);
  LOGI("restore setDapParam(%d,104,{%d}) -> rc=%d", pp, baseVal, rc2);

  // ---- 3) 切 profile 再切回 ----
  // EN: ---- 3) switch profile then switch back ----
  if (n > 1) {
    int other = (sel + 1) % n;
    int32_t r = -1;
    svc->setSelectedProfile(other, &r);
    int32_t now = -1;
    svc->getSelectedProfile(&now);
    LOGI("setSelectedProfile(%d) -> rc=%d, now=%d", other, r, now);
    if (now != other) ok = false;
    svc->setSelectedProfile(sel, &r);
    svc->getSelectedProfile(&now);
    LOGI("setSelectedProfile(%d) 还原 -> rc=%d, now=%d", sel, r, now);
    if (now != sel) ok = false;
  }

  // ---- 4) 总开关（顺带验证 onDapOnChanged 回调），立即还原 ----
  // EN: ---- 4) master switch (also verifies the onDapOnChanged callback), restore immediately ----
  {
    int32_t r = -1;
    svc->setDapOn(!on, &r);
    bool now = on;
    svc->getDapOn(&now);
    LOGI("setDapOn(%d) -> rc=%d, now=%d", (int)!on, r, (int)now);
    svc->setDapOn(on, &r);
    svc->getDapOn(&now);
    LOGI("setDapOn(%d) 还原 -> rc=%d, now=%d", (int)on, r, (int)now);
    if (now != on) ok = false;
  }

  // ---- 5) GEQ 读（顺带覆盖 getGeqGains） ----
  // EN: ---- 5) GEQ read (also covers getGeqGains) ----
  {
    std::optional<std::vector<int32_t>> g;
    svc->getGeqGains(1, &g);
    LOGI("getGeqGains(1) -> %s n=%zu [%s]", g ? "ok" : "NULL", g ? g->size() : 0,
         g ? joinInts(*g).c_str() : "");
  }

  // ---- 6) 等 oneway 回调落地 ----
  // EN: ---- 6) wait for oneway callbacks to land ----
  std::this_thread::sleep_for(std::chrono::milliseconds(800));

  LOGI("--- callback counts ---");
  LOGI("onSubscribed=%d onDapOnChanged=%d onProfileChanged=%d onParamChanged=%d",
       S.onSubscribed.load(), S.onDapOnChanged.load(), S.onProfileChanged.load(),
       S.onParamChanged.load());
  LOGI("onIeqChanged=%d onGeqChanged=%d onTuningChanged=%d onEndpointChanged=%d",
       S.onIeqChanged.load(), S.onGeqChanged.load(), S.onTuningChanged.load(),
       S.onEndpointChanged.load());

  bool cbOk = (S.onSubscribed.load() >= 1) && (S.onDapOnChanged.load() >= 2) &&
              (S.onProfileChanged.load() >= 2) && (S.onParamChanged.load() >= 2);
  if (!cbOk) ok = false;

  svc->unregisterClient(cli);
  LOGI("unregisterClient ok");

  LOGI("RESULT %s (vals: %s; callbacks: onSubscribed=%d dapOn=%d profile=%d param=%d ieq=%d geq=%d)",
       ok ? "PASS" : "FAIL", cbOk ? "cb-ok" : "cb-missing", S.onSubscribed.load(),
       S.onDapOnChanged.load(), S.onProfileChanged.load(), S.onParamChanged.load(),
       S.onIeqChanged.load(), S.onGeqChanged.load());
  return ok ? 0 : 1;
}
