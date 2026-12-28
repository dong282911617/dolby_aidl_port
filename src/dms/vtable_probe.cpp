// S208-P0：运行时 dump 原厂 implementation::Dms 的 vtable 槽位表
// EN: S208-P0: runtime dump of the stock implementation::Dms vtable slot table
// 目的：给出「vtable 第 N 槽 = 哪个方法」的**真机实证**，作为 AIDL DMS 合一（方案 A）
// EN: Goal: provide a **device-measured proof** of "vtable slot N = which method", as the authoritative basis for vtable takeover
// 里 vtable 接管的权威依据（静态解析 .so 的 RELR/RELA 太绕且易错）。
// EN: in the AIDL DMS merge (plan A) (static RELR/RELA parsing of the .so is tedious and error-prone).
//
// 用法（root）：
// EN: Usage (root):
//   DMS_IMPL=/data/adb/modules/dolby_aidl_port/libs64/vendor.dolby.hardware.dms@1.0-impl.so \
//   LD_LIBRARY_PATH=/data/adb/modules/dolby_aidl_port/libs64 \
//   /data/local/tmp/vtable_probe
// 说明：impl 是 HIDL 类，vtable 在加载时由动态链接器完成重定位，所以直接读内存即可；
// EN: Note: impl is a HIDL class, its vtable is relocated by the dynamic linker at load time, so reading memory directly works;
// 槽位名用 dladdr 解析（impl 的方法都是 GLOBAL DEFAULT 导出）。
// EN: slot names are resolved with dladdr (impl's methods are all GLOBAL DEFAULT exported).
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <android/log.h>

#define TAG "S208"
#define LOG(...) do { __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__); } while (0)

int main() {
    const char* path = getenv("DMS_IMPL");
    if (!path) path = "vendor.dolby.hardware.dms@1.0-impl.so";
    LOG("probe start, impl=%s", path);

    void* h = dlopen(path, RTLD_NOW | RTLD_GLOBAL);
    if (!h) { LOG("dlopen fail: %s", dlerror()); return 1; }
    LOG("dlopen ok");

    void* vt = dlsym(h, "_ZTVN6vendor5dolby8hardware3dms4V1_014implementation3DmsE");
    if (!vt) { LOG("no _ZTV symbol"); return 1; }
    LOG("vtable base=%p", vt);

    // ensureDms() 里把主 vtable 指到 vt+0x18（前面 0x18 是 offset-to-top + typeinfo + 其它子表）
    // EN: ensureDms() points the main vtable to vt+0x18 (the 0x18 before it is offset-to-top + typeinfo + other sub-tables)
    uintptr_t* t = (uintptr_t*)((char*)vt + 0x18);
    const int kSlots = 46;   // vtable 对象 392B，扣掉 0x18 头 = 368B = 46 槽
    // EN: vtable object 392B, minus the 0x18 header = 368B = 46 slots
    for (int i = 0; i < kSlots; i++) {
        uintptr_t a = t[i];
        Dl_info info;
        const char* nm = "?";
        if (a && dladdr((void*)a, &info) && info.dli_sname) nm = info.dli_sname;
        // 只做短名化，便于阅读
        // EN: shorten names only, for readability
        char shortName[160];
        const char* p = nm;
        const char* k = "implementation3Dms";
        const char* hit = NULL;
        for (const char* q = nm; *q; q++) {
            int m = 0;
            while (k[m] && q[m] == k[m]) m++;
            if (!k[m]) { hit = q; break; }
        }
        if (hit) snprintf(shortName, sizeof(shortName), "Dms::%s", hit + 19);
        else snprintf(shortName, sizeof(shortName), "%s", nm);
        LOG("slot %2d  %016lx  %s", i, (unsigned long)a, shortName);
    }
    LOG("probe done");
    return 0;
}
