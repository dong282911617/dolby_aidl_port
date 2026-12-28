
/* 自动生成 —— libhidlbdlb 垫片（Y 形态）。目标：aarch64 Android，freestanding，仅依赖 libc/liblog/libc++。
// EN: auto-generated — libhidlbdlb shim (form Y). Target: aarch64 Android, freestanding, depends only on libc/liblog/libc++.
 * 约定：Status = 32 字节 {int32 exception; int32 errorCode; std::string(libc++ 24B)}；
 // EN:  * Convention: Status = 32 bytes {int32 exception; int32 errorCode; std::string(libc++ 24B)};
 *       return_status = Status + 1 字节 mCheckedStatus(偏移 0x20)；Return<bool>/Return<void> 均 40 字节，bool 值在偏移 0x21。
 // EN:  *       return_status = Status + 1 byte mCheckedStatus (offset 0x20); Return<bool>/Return<void> are both 40 bytes, bool value at offset 0x21.
 * 以上布局来自对原 libhidlbdlb（Moto 1.0.5/本机现役 md5 8afa7209…）的反汇编，见 original_functions_disasm.txt。 */
 // EN:  * The layout above comes from the disassembly of the original libhidlbdlb (Moto 1.0.5/current device md5 8afa7209...), see original_functions_disasm.txt. */
typedef unsigned long u64; typedef unsigned int u32; typedef unsigned char u8; typedef int i32;
typedef struct { u8 b[40]; } Ret40;
typedef struct { u8 b[48]; } Ret48;
typedef struct { u8 b[32]; } Status32;
extern void *malloc(u64); extern void free(void*); extern u64 strlen(const char*); extern void *memcpy(void*,const void*,u64);
extern i32 getpid(void);
extern i32 __android_log_write(i32, const char*, const char*);
extern void _ZdlPvm(void*, u64);
struct CMap { u8 mtx[40]; void *begin; void *root; u64 size; };
#define EXPORT __attribute__((visibility("default"), used))
#define TAG "DlbHidlMin"
static void logonce(u8 *flag, const char *msg){ if(!*flag){ *flag=1; __android_log_write(6 /*ERROR*/, TAG, msg);} }

static const char kEmpty[1] = "";
typedef struct { const char *buf; u32 size; u8 owns; u8 pad[3]; } HS;
static void hs_init(HS *h){ h->buf = kEmpty; h->size = 0; h->owns = 0; h->pad[0]=h->pad[1]=h->pad[2]=0; }
static void hs_free(HS *h){ if (h->owns == 1 && h->buf != kEmpty) free((void*)h->buf); h->buf = kEmpty; h->size = 0; h->owns = 0; }
static void hs_copy(HS *h, const char *d, u64 n){
  hs_free(h); if (!d || n == 0) return;
  char *p = (char*)malloc(n + 1); if (!p) return;
  memcpy(p, d, n); p[n] = 0; h->buf = p; h->size = (u32)n; h->owns = 1; }
/* [0] 真实语义: android::hidl::base::V1_0::IBase::descriptor */
// EN: [0] real semantics: android::hidl::base::V1_0::IBase::descriptor
EXPORT const char *const d_0 __asm__("_ZN7android4hidl4base4V1_05IBase10descriptorE") = "android.hidl.base@1.0::IBase";
/* [1] 真实语义: android::hidl::base::V1_0::IBase::linkToDeath(android::sp<android::hardware::hidl_death_re */
// EN: [1] real semantics: android::hidl::base::V1_0::IBase::linkToDeath(android::sp<android::hardware::hidl_death_re
EXPORT Ret40 f_1(void *self, void *const *rec, u64 cookie) __asm__("_ZN7android4hidl4base4V1_05IBase11linkToDeathERKNS_2spINS_8hardware20hidl_death_recipientEEEm");
Ret40 f_1(void *self, void *const *rec, u64 cookie){ Ret40 r = {{0}}; r.b[0x21] = (*rec != 0); return r; }
/* [2] 真实语义: android::hidl::base::V1_0::IBase::getDebugInfo(std::__1::function<void (android::hidl::bas */
// EN: [2] real semantics: android::hidl::base::V1_0::IBase::getDebugInfo(std::__1::function<void (android::hidl::bas
EXPORT Ret40 f_2(void) __asm__("_ZN7android4hidl4base4V1_05IBase12getDebugInfoENSt3__18functionIFvRKNS2_9DebugInfoEEEE");
Ret40 f_2(void){ Ret40 r = {{0}}; return r; }
/* [3] 真实语义: android::hidl::base::V1_0::IBase::getHashChain(std::__1::function<void (android::hardware: */
// EN: [3] real semantics: android::hidl::base::V1_0::IBase::getHashChain(std::__1::function<void (android::hardware:
EXPORT Ret40 f_3(void) __asm__("_ZN7android4hidl4base4V1_05IBase12getHashChainENSt3__18functionIFvRKNS_8hardware8hidl_vecINS6_10hidl_arrayIhLm32EJEEEEEEEE");
Ret40 f_3(void){ Ret40 r = {{0}}; return r; }
/* [4] 真实语义: android::hidl::base::V1_0::IBase::unlinkToDeath(android::sp<android::hardware::hidl_death_ */
// EN: [4] real semantics: android::hidl::base::V1_0::IBase::unlinkToDeath(android::sp<android::hardware::hidl_death_
EXPORT Ret40 f_4(void *self, void *const *rec, u64 cookie) __asm__("_ZN7android4hidl4base4V1_05IBase13unlinkToDeathERKNS_2spINS_8hardware20hidl_death_recipientEEE");
Ret40 f_4(void *self, void *const *rec, u64 cookie){ Ret40 r = {{0}}; r.b[0x21] = (*rec != 0); return r; }
/* [5] 真实语义: android::hidl::base::V1_0::IBase::interfaceChain(std::__1::function<void (android::hardwar */
// EN: [5] real semantics: android::hidl::base::V1_0::IBase::interfaceChain(std::__1::function<void (android::hardwar
EXPORT Ret40 f_5(void) __asm__("_ZN7android4hidl4base4V1_05IBase14interfaceChainENSt3__18functionIFvRKNS_8hardware8hidl_vecINS6_11hidl_stringEEEEEE");
Ret40 f_5(void){ Ret40 r = {{0}}; return r; }
/* [6] 真实语义: android::hidl::base::V1_0::IBase::interfaceDescriptor(std::__1::function<void (android::ha */
// EN: [6] real semantics: android::hidl::base::V1_0::IBase::interfaceDescriptor(std::__1::function<void (android::ha
EXPORT Ret40 f_6(void) __asm__("_ZN7android4hidl4base4V1_05IBase19interfaceDescriptorENSt3__18functionIFvRKNS_8hardware11hidl_stringEEEE");
Ret40 f_6(void){ Ret40 r = {{0}}; return r; }
/* [7] 真实语义: android::hidl::base::V1_0::IBase::notifySyspropsChanged() */
// EN: [7] real semantics: android::hidl::base::V1_0::IBase::notifySyspropsChanged()
EXPORT Ret40 f_7(void) __asm__("_ZN7android4hidl4base4V1_05IBase21notifySyspropsChangedEv");
Ret40 f_7(void){ Ret40 r = {{0}}; return r; }
/* [8] 真实语义: android::hidl::base::V1_0::IBase::setHALInstrumentation() */
// EN: [8] real semantics: android::hidl::base::V1_0::IBase::setHALInstrumentation()
EXPORT Ret40 f_8(void) __asm__("_ZN7android4hidl4base4V1_05IBase21setHALInstrumentationEv");
Ret40 f_8(void){ Ret40 r = {{0}}; return r; }
/* [9] 真实语义: android::hidl::base::V1_0::IBase::ping() */
// EN: [9] real semantics: android::hidl::base::V1_0::IBase::ping()
EXPORT Ret40 f_9(void) __asm__("_ZN7android4hidl4base4V1_05IBase4pingEv");
Ret40 f_9(void){ Ret40 r = {{0}}; return r; }
/* [10] 真实语义: android::hidl::base::V1_0::IBase::debug(android::hardware::hidl_handle const&, android::ha */
// EN: [10] real semantics: android::hidl::base::V1_0::IBase::debug(android::hardware::hidl_handle const&, android::ha
EXPORT Ret40 f_10(void) __asm__("_ZN7android4hidl4base4V1_05IBase5debugERKNS_8hardware11hidl_handleERKNS4_8hidl_vecINS4_11hidl_stringEEE");
Ret40 f_10(void){ Ret40 r = {{0}}; return r; }
/* [11] 桩: android::hidl::base::V1_0::BnHwBase::onTransact(unsigned int, android::hardware::Parcel co */
// EN: [11] stub: android::hidl::base::V1_0::BnHwBase::onTransact(unsigned int, android::hardware::Parcel co
EXPORT long s_11(void) __asm__("_ZN7android4hidl4base4V1_08BnHwBase10onTransactEjRKNS_8hardware6ParcelEPS5_jNSt3__18functionIFvRS5_EEE");
long s_11(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BnHwBase::onTransact(unsigned int, android::hardware::Parcel co"); return 0; }
/* [12] 桩: android::hidl::base::V1_0::BnHwBase::BnHwBase(android::sp<android::hidl::base::V1_0::IBase */
// EN: [12] stub: android::hidl::base::V1_0::BnHwBase::BnHwBase(android::sp<android::hidl::base::V1_0::IBase
EXPORT long s_12(void) __asm__("_ZN7android4hidl4base4V1_08BnHwBaseC2ERKNS_2spINS2_5IBaseEEERKNSt3__112basic_stringIcNS9_11char_traitsIcEENS9_9allocatorIcEEEESH_");
long s_12(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BnHwBase::BnHwBase(android::sp<android::hidl::base::V1_0::IBase"); return 0; }
/* [13] 桩: android::hidl::base::V1_0::BnHwBase::~BnHwBase() */
// EN: [13] stub: android::hidl::base::V1_0::BnHwBase::~BnHwBase()
EXPORT long s_13(void) __asm__("_ZN7android4hidl4base4V1_08BnHwBaseD0Ev");
long s_13(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BnHwBase::~BnHwBase()"); return 0; }
/* [14] 桩: android::hidl::base::V1_0::BnHwBase::~BnHwBase() */
// EN: [14] stub: android::hidl::base::V1_0::BnHwBase::~BnHwBase()
EXPORT long s_14(void) __asm__("_ZN7android4hidl4base4V1_08BnHwBaseD1Ev");
long s_14(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BnHwBase::~BnHwBase()"); return 0; }
/* [15] 桩: android::hidl::base::V1_0::BnHwBase::~BnHwBase() */
// EN: [15] stub: android::hidl::base::V1_0::BnHwBase::~BnHwBase()
EXPORT long s_15(void) __asm__("_ZN7android4hidl4base4V1_08BnHwBaseD2Ev");
long s_15(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BnHwBase::~BnHwBase()"); return 0; }
/* [16] 桩: android::hidl::base::V1_0::BpHwBase::_hidl_ping(android::hardware::IInterface*, android::h */
// EN: [16] stub: android::hidl::base::V1_0::BpHwBase::_hidl_ping(android::hardware::IInterface*, android::h
EXPORT long s_16(void) __asm__("_ZN7android4hidl4base4V1_08BpHwBase10_hidl_pingEPNS_8hardware10IInterfaceEPNS4_7details16HidlInstrumentorE");
long s_16(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BpHwBase::_hidl_ping(android::hardware::IInterface*, android::h"); return 0; }
/* [17] 桩: android::hidl::base::V1_0::BpHwBase::_hidl_debug(android::hardware::IInterface*, android:: */
// EN: [17] stub: android::hidl::base::V1_0::BpHwBase::_hidl_debug(android::hardware::IInterface*, android::
EXPORT long s_17(void) __asm__("_ZN7android4hidl4base4V1_08BpHwBase11_hidl_debugEPNS_8hardware10IInterfaceEPNS4_7details16HidlInstrumentorERKNS4_11hidl_handleERKNS4_8hidl_vecINS4_11hidl_stringEEE");
long s_17(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BpHwBase::_hidl_debug(android::hardware::IInterface*, android::"); return 0; }
/* [18] 桩: android::hidl::base::V1_0::BpHwBase::_hidl_getDebugInfo(android::hardware::IInterface*, an */
// EN: [18] stub: android::hidl::base::V1_0::BpHwBase::_hidl_getDebugInfo(android::hardware::IInterface*, an
EXPORT long s_18(void) __asm__("_ZN7android4hidl4base4V1_08BpHwBase18_hidl_getDebugInfoEPNS_8hardware10IInterfaceEPNS4_7details16HidlInstrumentorENSt3__18functionIFvRKNS2_9DebugInfoEEEE");
long s_18(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BpHwBase::_hidl_getDebugInfo(android::hardware::IInterface*, an"); return 0; }
/* [19] 桩: android::hidl::base::V1_0::BpHwBase::_hidl_getHashChain(android::hardware::IInterface*, an */
// EN: [19] stub: android::hidl::base::V1_0::BpHwBase::_hidl_getHashChain(android::hardware::IInterface*, an
EXPORT long s_19(void) __asm__("_ZN7android4hidl4base4V1_08BpHwBase18_hidl_getHashChainEPNS_8hardware10IInterfaceEPNS4_7details16HidlInstrumentorENSt3__18functionIFvRKNS4_8hidl_vecINS4_10hidl_arrayIhLm32EJEEEEEEEE");
long s_19(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BpHwBase::_hidl_getHashChain(android::hardware::IInterface*, an"); return 0; }
/* [20] 桩: android::hidl::base::V1_0::BpHwBase::_hidl_interfaceChain(android::hardware::IInterface*,  */
// EN: [20] stub: android::hidl::base::V1_0::BpHwBase::_hidl_interfaceChain(android::hardware::IInterface*, 
EXPORT long s_20(void) __asm__("_ZN7android4hidl4base4V1_08BpHwBase20_hidl_interfaceChainEPNS_8hardware10IInterfaceEPNS4_7details16HidlInstrumentorENSt3__18functionIFvRKNS4_8hidl_vecINS4_11hidl_stringEEEEEE");
long s_20(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BpHwBase::_hidl_interfaceChain(android::hardware::IInterface*, "); return 0; }
/* [21] 桩: android::hidl::base::V1_0::BpHwBase::_hidl_interfaceDescriptor(android::hardware::IInterfa */
// EN: [21] stub: android::hidl::base::V1_0::BpHwBase::_hidl_interfaceDescriptor(android::hardware::IInterfa
EXPORT long s_21(void) __asm__("_ZN7android4hidl4base4V1_08BpHwBase25_hidl_interfaceDescriptorEPNS_8hardware10IInterfaceEPNS4_7details16HidlInstrumentorENSt3__18functionIFvRKNS4_11hidl_stringEEEE");
long s_21(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BpHwBase::_hidl_interfaceDescriptor(android::hardware::IInterfa"); return 0; }
/* [22] 桩: android::hidl::base::V1_0::BpHwBase::_hidl_notifySyspropsChanged(android::hardware::IInter */
// EN: [22] stub: android::hidl::base::V1_0::BpHwBase::_hidl_notifySyspropsChanged(android::hardware::IInter
EXPORT long s_22(void) __asm__("_ZN7android4hidl4base4V1_08BpHwBase27_hidl_notifySyspropsChangedEPNS_8hardware10IInterfaceEPNS4_7details16HidlInstrumentorE");
long s_22(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BpHwBase::_hidl_notifySyspropsChanged(android::hardware::IInter"); return 0; }
/* [23] 桩: android::hidl::base::V1_0::BpHwBase::_hidl_setHALInstrumentation(android::hardware::IInter */
// EN: [23] stub: android::hidl::base::V1_0::BpHwBase::_hidl_setHALInstrumentation(android::hardware::IInter
EXPORT long s_23(void) __asm__("_ZN7android4hidl4base4V1_08BpHwBase27_hidl_setHALInstrumentationEPNS_8hardware10IInterfaceEPNS4_7details16HidlInstrumentorE");
long s_23(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BpHwBase::_hidl_setHALInstrumentation(android::hardware::IInter"); return 0; }
/* [24] 桩: android::hardware::IInterface::asBinder(android::hardware::IInterface const*) */
// EN: [24] stub: android::hardware::IInterface::asBinder(android::hardware::IInterface const*)
EXPORT long s_24(void) __asm__("_ZN7android8hardware10IInterface8asBinderEPKS1_");
long s_24(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::IInterface::asBinder(android::hardware::IInterface const*)"); return 0; }
/* [25] 桩: android::hardware::IInterface::IInterface() */
// EN: [25] stub: android::hardware::IInterface::IInterface()
EXPORT long s_25(void) __asm__("_ZN7android8hardware10IInterfaceC2Ev");
long s_25(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::IInterface::IInterface()"); return 0; }
/* [26] 桩: android::hardware::IInterface::~IInterface() */
// EN: [26] stub: android::hardware::IInterface::~IInterface()
EXPORT long s_26(void) __asm__("_ZN7android8hardware10IInterfaceD0Ev");
long s_26(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::IInterface::~IInterface()"); return 0; }
/* [27] 桩: android::hardware::IInterface::~IInterface() */
// EN: [27] stub: android::hardware::IInterface::~IInterface()
EXPORT long s_27(void) __asm__("_ZN7android8hardware10IInterfaceD1Ev");
long s_27(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::IInterface::~IInterface()"); return 0; }
/* [28] 桩: android::hardware::IInterface::~IInterface() */
// EN: [28] stub: android::hardware::IInterface::~IInterface()
EXPORT long s_28(void) __asm__("_ZN7android8hardware10IInterfaceD2Ev");
long s_28(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::IInterface::~IInterface()"); return 0; }
/* [29] 桩: android::hardware::BpHwRefBase::onFirstRef() */
// EN: [29] stub: android::hardware::BpHwRefBase::onFirstRef()
EXPORT long s_29(void) __asm__("_ZN7android8hardware11BpHwRefBase10onFirstRefEv");
long s_29(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BpHwRefBase::onFirstRef()"); return 0; }
/* [30] 桩: android::hardware::BpHwRefBase::onLastStrongRef(void const*) */
// EN: [30] stub: android::hardware::BpHwRefBase::onLastStrongRef(void const*)
EXPORT long s_30(void) __asm__("_ZN7android8hardware11BpHwRefBase15onLastStrongRefEPKv");
long s_30(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BpHwRefBase::onLastStrongRef(void const*)"); return 0; }
/* [31] 桩: android::hardware::BpHwRefBase::onIncStrongAttempted(unsigned int, void const*) */
// EN: [31] stub: android::hardware::BpHwRefBase::onIncStrongAttempted(unsigned int, void const*)
EXPORT long s_31(void) __asm__("_ZN7android8hardware11BpHwRefBase20onIncStrongAttemptedEjPKv");
long s_31(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BpHwRefBase::onIncStrongAttempted(unsigned int, void const*)"); return 0; }
/* [32] 桩: android::hardware::BpHwRefBase::BpHwRefBase(android::sp<android::hardware::IBinder> const& */
// EN: [32] stub: android::hardware::BpHwRefBase::BpHwRefBase(android::sp<android::hardware::IBinder> const&
EXPORT long s_32(void) __asm__("_ZN7android8hardware11BpHwRefBaseC2ERKNS_2spINS0_7IBinderEEE");
long s_32(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BpHwRefBase::BpHwRefBase(android::sp<android::hardware::IBinder> const&"); return 0; }
/* [33] 桩: android::hardware::BpHwRefBase::~BpHwRefBase() */
// EN: [33] stub: android::hardware::BpHwRefBase::~BpHwRefBase()
EXPORT long s_33(void) __asm__("_ZN7android8hardware11BpHwRefBaseD0Ev");
long s_33(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BpHwRefBase::~BpHwRefBase()"); return 0; }
/* [34] 桩: android::hardware::BpHwRefBase::~BpHwRefBase() */
// EN: [34] stub: android::hardware::BpHwRefBase::~BpHwRefBase()
EXPORT long s_34(void) __asm__("_ZN7android8hardware11BpHwRefBaseD1Ev");
long s_34(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BpHwRefBase::~BpHwRefBase()"); return 0; }
/* [35] 桩: android::hardware::BpHwRefBase::~BpHwRefBase() */
// EN: [35] stub: android::hardware::BpHwRefBase::~BpHwRefBase()
EXPORT long s_35(void) __asm__("_ZN7android8hardware11BpHwRefBaseD2Ev");
long s_35(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BpHwRefBase::~BpHwRefBase()"); return 0; }
/* [36] 真实语义: android::hardware::hidl_string::hidl_string(char const*) */
// EN: [36] real semantics: android::hardware::hidl_string::hidl_string(char const*)
EXPORT void f_36(HS *h, const char *s) __asm__("_ZN7android8hardware11hidl_stringC1EPKc");
void f_36(HS *h, const char *s){ hs_init(h); if (s) { u64 n = strlen(s); if (n < 0xffffffffUL) hs_copy(h, s, n); } }
/* [37] 真实语义: android::hardware::hidl_string::hidl_string(std::__1::basic_string<char, std::__1::char_tr */
// EN: [37] real semantics: android::hardware::hidl_string::hidl_string(std::__1::basic_string<char, std::__1::char_tr
EXPORT void f_37(HS *h, const u8 *s) __asm__("_ZN7android8hardware11hidl_stringC1ERKNSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE");
void f_37(HS *h, const u8 *s){ hs_init(h); u64 n, d; if (s[0] & 1) { n = *(const u64*)(s + 8); d = *(const u64*)(s + 16); } else { n = s[0] >> 1; d = (u64)(s + 1); } hs_copy(h, (const char*)d, n); }
/* [38] 真实语义: android::hardware::hidl_string::hidl_string() */
// EN: [38] real semantics: android::hardware::hidl_string::hidl_string()
EXPORT void f_38(HS *h) __asm__("_ZN7android8hardware11hidl_stringC1Ev");
void f_38(HS *h){ hs_init(h); }
/* [39] 真实语义: android::hardware::hidl_string::~hidl_string() */
// EN: [39] real semantics: android::hardware::hidl_string::~hidl_string()
EXPORT void f_39(HS *h) __asm__("_ZN7android8hardware11hidl_stringD1Ev");
void f_39(HS *h){ hs_free(h); }
/* [40] 真实语义: android::hardware::hidl_string::operator=(android::hardware::hidl_string const&) */
// EN: [40] real semantics: android::hardware::hidl_string::operator=(android::hardware::hidl_string const&)
EXPORT HS *f_40(HS *h, const HS *o) __asm__("_ZN7android8hardware11hidl_stringaSERKS1_");
HS *f_40(HS *h, const HS *o){ if (h != o) hs_copy(h, o->buf, o->size); return h; }
/* [41] 桩: android::hardware::ProcessState::startThreadPool() */
// EN: [41] stub: android::hardware::ProcessState::startThreadPool()
EXPORT long s_41(void) __asm__("_ZN7android8hardware12ProcessState15startThreadPoolEv");
long s_41(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::ProcessState::startThreadPool()"); return 0; }
/* [42] 真实语义: android::hardware::ProcessState::self() */
// EN: [42] real semantics: android::hardware::ProcessState::self()
#ifdef __aarch64__
__asm__(".globl _ZN7android8hardware12ProcessState4selfEv\n.type _ZN7android8hardware12ProcessState4selfEv,%function\n_ZN7android8hardware12ProcessState4selfEv:\n str xzr,[x8]\n ret\n.size _ZN7android8hardware12ProcessState4selfEv,.-_ZN7android8hardware12ProcessState4selfEv");
#endif
/* [43] 桩: android::hardware::writeToParcel(android::hardware::Status const&, android::hardware::Parc */
// EN: [43] stub: android::hardware::writeToParcel(android::hardware::Status const&, android::hardware::Parc
EXPORT long s_43(void) __asm__("_ZN7android8hardware13writeToParcelERKNS0_6StatusEPNS0_6ParcelE");
long s_43(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::writeToParcel(android::hardware::Status const&, android::hardware::Parc"); return 0; }
/* [44] 桩: android::hardware::readFromParcel(android::hardware::Status*, android::hardware::Parcel co */
// EN: [44] stub: android::hardware::readFromParcel(android::hardware::Status*, android::hardware::Parcel co
EXPORT long s_44(void) __asm__("_ZN7android8hardware14readFromParcelEPNS0_6StatusERKNS0_6ParcelE");
long s_44(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::readFromParcel(android::hardware::Status*, android::hardware::Parcel co"); return 0; }
/* [45] 桩: android::hardware::getRequestingSid(android::sp<android::hidl::base::V1_0::IBase> const&) */
// EN: [45] stub: android::hardware::getRequestingSid(android::sp<android::hidl::base::V1_0::IBase> const&)
EXPORT long s_45(void) __asm__("_ZN7android8hardware16getRequestingSidERKNS_2spINS_4hidl4base4V1_05IBaseEEE");
long s_45(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::getRequestingSid(android::sp<android::hidl::base::V1_0::IBase> const&)"); return 0; }
/* [46] 真实语义: android::hardware::defaultServiceManager() */
// EN: [46] real semantics: android::hardware::defaultServiceManager()
#ifdef __aarch64__
__asm__(".globl _ZN7android8hardware21defaultServiceManagerEv\n.type _ZN7android8hardware21defaultServiceManagerEv,%function\n_ZN7android8hardware21defaultServiceManagerEv:\n str xzr,[x8]\n ret\n.size _ZN7android8hardware21defaultServiceManagerEv,.-_ZN7android8hardware21defaultServiceManagerEv");
#endif
/* [47] 桩: android::hardware::getMinSchedulerPolicy(android::sp<android::hidl::base::V1_0::IBase> con */
// EN: [47] stub: android::hardware::getMinSchedulerPolicy(android::sp<android::hidl::base::V1_0::IBase> con
EXPORT long s_47(void) __asm__("_ZN7android8hardware21getMinSchedulerPolicyERKNS_2spINS_4hidl4base4V1_05IBaseEEE");
long s_47(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::getMinSchedulerPolicy(android::sp<android::hidl::base::V1_0::IBase> con"); return 0; }
/* [48] 真实语义: android::hardware::getOrCreateCachedBinder(android::hidl::base::V1_0::IBase*) */
// EN: [48] real semantics: android::hardware::getOrCreateCachedBinder(android::hidl::base::V1_0::IBase*)
#ifdef __aarch64__
__asm__(".globl _ZN7android8hardware23getOrCreateCachedBinderEPNS_4hidl4base4V1_05IBaseE\n.type _ZN7android8hardware23getOrCreateCachedBinderEPNS_4hidl4base4V1_05IBaseE,%function\n_ZN7android8hardware23getOrCreateCachedBinderEPNS_4hidl4base4V1_05IBaseE:\n str xzr,[x8]\n ret\n.size _ZN7android8hardware23getOrCreateCachedBinderEPNS_4hidl4base4V1_05IBaseE,.-_ZN7android8hardware23getOrCreateCachedBinderEPNS_4hidl4base4V1_05IBaseE");
#endif
/* [49] 桩: android::hardware::hidl_binder_death_recipient::getRecipient() */
// EN: [49] stub: android::hardware::hidl_binder_death_recipient::getRecipient()
EXPORT long s_49(void) __asm__("_ZN7android8hardware27hidl_binder_death_recipient12getRecipientEv");
long s_49(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::hidl_binder_death_recipient::getRecipient()"); return 0; }
/* [50] 桩: android::hardware::hidl_binder_death_recipient::hidl_binder_death_recipient(android::sp<an */
// EN: [50] stub: android::hardware::hidl_binder_death_recipient::hidl_binder_death_recipient(android::sp<an
EXPORT long s_50(void) __asm__("_ZN7android8hardware27hidl_binder_death_recipientC1ERKNS_2spINS0_20hidl_death_recipientEEEmRKNS2_INS_4hidl4base4V1_05IBaseEEE");
long s_50(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::hidl_binder_death_recipient::hidl_binder_death_recipient(android::sp<an"); return 0; }
/* [51] 桩: android::hardware::Parcel::writeInt32(int) */
// EN: [51] stub: android::hardware::Parcel::writeInt32(int)
EXPORT long s_51(void) __asm__("_ZN7android8hardware6Parcel10writeInt32Ei");
long s_51(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::writeInt32(int)"); return 0; }
/* [52] 桩: android::hardware::Parcel::writeBuffer(void const*, unsigned long, unsigned long*) */
// EN: [52] stub: android::hardware::Parcel::writeBuffer(void const*, unsigned long, unsigned long*)
EXPORT long s_52(void) __asm__("_ZN7android8hardware6Parcel11writeBufferEPKvmPm");
long s_52(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::writeBuffer(void const*, unsigned long, unsigned long*)"); return 0; }
/* [53] 桩: android::hardware::Parcel::writeUint32(unsigned int) */
// EN: [53] stub: android::hardware::Parcel::writeUint32(unsigned int)
EXPORT long s_53(void) __asm__("_ZN7android8hardware6Parcel11writeUint32Ej");
long s_53(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::writeUint32(unsigned int)"); return 0; }
/* [54] 桩: android::hardware::Parcel::writeStrongBinder(android::sp<android::hardware::IBinder> const */
// EN: [54] stub: android::hardware::Parcel::writeStrongBinder(android::sp<android::hardware::IBinder> const
EXPORT long s_54(void) __asm__("_ZN7android8hardware6Parcel17writeStrongBinderERKNS_2spINS0_7IBinderEEE");
long s_54(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::writeStrongBinder(android::sp<android::hardware::IBinder> const"); return 0; }
/* [55] 桩: android::hardware::Parcel::writeEmbeddedBuffer(void const*, unsigned long, unsigned long*, */
// EN: [55] stub: android::hardware::Parcel::writeEmbeddedBuffer(void const*, unsigned long, unsigned long*,
EXPORT long s_55(void) __asm__("_ZN7android8hardware6Parcel19writeEmbeddedBufferEPKvmPmmm");
long s_55(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::writeEmbeddedBuffer(void const*, unsigned long, unsigned long*,"); return 0; }
/* [56] 桩: android::hardware::Parcel::writeInterfaceToken(char const*) */
// EN: [56] stub: android::hardware::Parcel::writeInterfaceToken(char const*)
EXPORT long s_56(void) __asm__("_ZN7android8hardware6Parcel19writeInterfaceTokenEPKc");
long s_56(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::writeInterfaceToken(char const*)"); return 0; }
/* [57] 桩: android::hardware::Parcel::writeBool(bool) */
// EN: [57] stub: android::hardware::Parcel::writeBool(bool)
EXPORT long s_57(void) __asm__("_ZN7android8hardware6Parcel9writeBoolEb");
long s_57(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::writeBool(bool)"); return 0; }
/* [58] 桩: android::hardware::Parcel::Parcel() */
// EN: [58] stub: android::hardware::Parcel::Parcel()
EXPORT long s_58(void) __asm__("_ZN7android8hardware6ParcelC1Ev");
long s_58(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::Parcel()"); return 0; }
/* [59] 桩: android::hardware::Parcel::~Parcel() */
// EN: [59] stub: android::hardware::Parcel::~Parcel()
EXPORT long s_59(void) __asm__("_ZN7android8hardware6ParcelD1Ev");
long s_59(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::~Parcel()"); return 0; }
/* [60] 真实语义: android::hardware::Status::setFromStatusT(int) */
// EN: [60] real semantics: android::hardware::Status::setFromStatusT(int)
EXPORT void f_60(u8 *self, i32 s) __asm__("_ZN7android8hardware6Status14setFromStatusTEi");
void f_60(u8 *self, i32 s){
  *(i32*)&self[0] = (s == 0) ? 0 : -129; *(i32*)&self[4] = s;
  if (self[8] & 1) { **(char**)&self[0x18] = 0; *(u64*)&self[0x10] = 0; } else { self[8] = 0; self[9] = 0; } }
/* [61] 真实语义: android::hardware::Status::fromExceptionCode(int) */
// EN: [61] real semantics: android::hardware::Status::fromExceptionCode(int)
EXPORT Status32 f_61(i32 code) __asm__("_ZN7android8hardware6Status17fromExceptionCodeEi");
Status32 f_61(i32 code){ Status32 r = {{0}}; *(i32*)&r.b[0] = code; *(i32*)&r.b[4] = (code == -129) ? (i32)0x80000002 : 0; return r; }
/* [62] 真实语义: android::hardware::Status::fromExceptionCode(int, char const*) */
// EN: [62] real semantics: android::hardware::Status::fromExceptionCode(int, char const*)
EXPORT Status32 f_62(i32 code, const char *msg) __asm__("_ZN7android8hardware6Status17fromExceptionCodeEiPKc");
Status32 f_62(i32 code, const char *msg){
  Status32 r = {{0}}; *(i32*)&r.b[0] = code; *(i32*)&r.b[4] = (code == -129) ? (i32)0x80000002 : 0;
  if (msg) { u64 n = strlen(msg); if (n > 22) n = 22; r.b[8] = (u8)(n << 1); for (u64 k = 0; k < n; k++) r.b[9 + k] = (u8)msg[k]; r.b[9 + n] = 0; } /* libc++ 短字符串；错误路径，截断到 22 字节 */
  // EN: /* libc++ short string; error path, truncated to 22 bytes */
  return r; }
/* [63] 真实语义: android::hardware::Status::ok() */
// EN: [63] real semantics: android::hardware::Status::ok()
EXPORT Status32 f_63(void) __asm__("_ZN7android8hardware6Status2okEv");
Status32 f_63(void){ Status32 r = {{0}}; return r; }
/* [64] 桩: android::hardware::IBinder::localBinder() */
// EN: [64] stub: android::hardware::IBinder::localBinder()
EXPORT long s_64(void) __asm__("_ZN7android8hardware7IBinder11localBinderEv");
long s_64(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::IBinder::localBinder()"); return 0; }
/* [65] 桩: android::hardware::IBinder::remoteBinder() */
// EN: [65] stub: android::hardware::IBinder::remoteBinder()
EXPORT long s_65(void) __asm__("_ZN7android8hardware7IBinder12remoteBinderEv");
long s_65(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::IBinder::remoteBinder()"); return 0; }
/* [66] 桩: android::hardware::IBinder::~IBinder() */
// EN: [66] stub: android::hardware::IBinder::~IBinder()
EXPORT long s_66(void) __asm__("_ZN7android8hardware7IBinderD0Ev");
long s_66(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::IBinder::~IBinder()"); return 0; }
/* [67] 桩: android::hardware::IBinder::~IBinder() */
// EN: [67] stub: android::hardware::IBinder::~IBinder()
EXPORT long s_67(void) __asm__("_ZN7android8hardware7IBinderD1Ev");
long s_67(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::IBinder::~IBinder()"); return 0; }
/* [68] 桩: android::hardware::details::TaskRunner::push(std::__1::function<void ()> const&) */
// EN: [68] stub: android::hardware::details::TaskRunner::push(std::__1::function<void ()> const&)
EXPORT long s_68(void) __asm__("_ZN7android8hardware7details10TaskRunner4pushERKNSt3__18functionIFvvEEE");
long s_68(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::details::TaskRunner::push(std::__1::function<void ()> const&)"); return 0; }
/* [69] 桩: android::hardware::details::TaskRunner::start(unsigned long) */
// EN: [69] stub: android::hardware::details::TaskRunner::start(unsigned long)
EXPORT long s_69(void) __asm__("_ZN7android8hardware7details10TaskRunner5startEm");
long s_69(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::details::TaskRunner::start(unsigned long)"); return 0; }
/* [70] 真实语义: android::hardware::details::TaskRunner::TaskRunner() */
// EN: [70] real semantics: android::hardware::details::TaskRunner::TaskRunner()
EXPORT void f_70(u64 *self) __asm__("_ZN7android8hardware7details10TaskRunnerC1Ev");
void f_70(u64 *self){ self[0] = 0; self[1] = 0; }
/* [71] 真实语义: android::hardware::details::TaskRunner::~TaskRunner() */
// EN: [71] real semantics: android::hardware::details::TaskRunner::~TaskRunner()
EXPORT void f_71(u64 *self) __asm__("_ZN7android8hardware7details10TaskRunnerD1Ev");
void f_71(u64 *self){ (void)self; }
/* [72] 真实语义: android::hardware::details::debuggable() */
// EN: [72] real semantics: android::hardware::details::debuggable()
EXPORT i32 f_72(void) __asm__("_ZN7android8hardware7details10debuggableEv");
i32 f_72(void){ return 0; }
/* [73] 真实语义: android::hardware::details::return_status::~return_status() */
// EN: [73] real semantics: android::hardware::details::return_status::~return_status()
EXPORT void f_73(u8 *self) __asm__("_ZN7android8hardware7details13return_statusD2Ev");
void f_73(u8 *self){ if (self[8] & 1) _ZdlPvm(*(void**)&self[0x18], *(u64*)&self[8] & ~(u64)1); }
/* [74] 真实语义: android::hardware::details::return_status::operator=(android::hardware::details::return_st */
// EN: [74] real semantics: android::hardware::details::return_status::operator=(android::hardware::details::return_st
EXPORT void *f_74(u8 *self, u8 *o) __asm__("_ZN7android8hardware7details13return_statusaSEOS2_");
void *f_74(u8 *self, u8 *o){ for (int k = 0; k < 32; k++) { u8 t = self[k]; self[k] = o[k]; o[k] = t; } u8 f = self[0x20]; self[0x20] = o[0x20]; o[0x20] = f; return self; }
/* [75] 真实语义: android::hardware::details::logAlwaysFatal(char const*) */
// EN: [75] real semantics: android::hardware::details::logAlwaysFatal(char const*)
EXPORT void f_75(const char *m) __asm__("_ZN7android8hardware7details14logAlwaysFatalEPKc");
void f_75(const char *m){ __android_log_write(6, TAG, m ? m : "logAlwaysFatal"); }
/* [76] 桩: android::hardware::details::HidlInstrumentor::configureInstrumentation(bool) */
// EN: [76] stub: android::hardware::details::HidlInstrumentor::configureInstrumentation(bool)
EXPORT long s_76(void) __asm__("_ZN7android8hardware7details16HidlInstrumentor24configureInstrumentationEb");
long s_76(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::details::HidlInstrumentor::configureInstrumentation(bool)"); return 0; }
/* [77] 桩: android::hardware::details::HidlInstrumentor::HidlInstrumentor(std::__1::basic_string<char */
// EN: [77] stub: android::hardware::details::HidlInstrumentor::HidlInstrumentor(std::__1::basic_string<char
EXPORT long s_77(void) __asm__("_ZN7android8hardware7details16HidlInstrumentorC2ERKNSt3__112basic_stringIcNS3_11char_traitsIcEENS3_9allocatorIcEEEESB_");
long s_77(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::details::HidlInstrumentor::HidlInstrumentor(std::__1::basic_string<char"); return 0; }
/* [78] 桩: android::hardware::details::HidlInstrumentor::~HidlInstrumentor() */
// EN: [78] stub: android::hardware::details::HidlInstrumentor::~HidlInstrumentor()
EXPORT long s_78(void) __asm__("_ZN7android8hardware7details16HidlInstrumentorD2Ev");
long s_78(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::details::HidlInstrumentor::~HidlInstrumentor()"); return 0; }
/* [79] 真实语义: android::hardware::details::canCastInterface(android::hidl::base::V1_0::IBase*, char const */
// EN: [79] real semantics: android::hardware::details::canCastInterface(android::hidl::base::V1_0::IBase*, char const
EXPORT Ret40 f_79(void *iface, const char *to, u8 emit) __asm__("_ZN7android8hardware7details16canCastInterfaceEPNS_4hidl4base4V1_05IBaseEPKcb");
Ret40 f_79(void *iface, const char *to, u8 emit){ static u8 once; logonce(&once, "canCastInterface 被调用（恒返回 true，只记一次）"); Ret40 r = {{0}}; r.b[0x21] = 1; return r; }
/* [80] 真实语义: android::hardware::details::getPidIfSharable() */
// EN: [80] real semantics: android::hardware::details::getPidIfSharable()
EXPORT i32 f_80(void) __asm__("_ZN7android8hardware7details16getPidIfSharableEv");
i32 f_80(void){ return getpid(); }
/* [81] 真实语义: android::hardware::details::getBnConstructorMap() */
// EN: [81] real semantics: android::hardware::details::getBnConstructorMap()
static struct CMap gBnCtorMap = { {0}, &gBnCtorMap.root, 0, 0 };
EXPORT void *f_81(void) __asm__("_ZN7android8hardware7details19getBnConstructorMapEv");
void *f_81(void){ return &gBnCtorMap; }
/* [82] 真实语义: android::hardware::details::getBsConstructorMap() */
// EN: [82] real semantics: android::hardware::details::getBsConstructorMap()
static struct CMap gBsCtorMap = { {0}, &gBsCtorMap.root, 0, 0 };
EXPORT void *f_82(void) __asm__("_ZN7android8hardware7details19getBsConstructorMapEv");
void *f_82(void){ return &gBsCtorMap; }
/* [83] 真实语义: android::hardware::details::getRawServiceInternal(std::__1::basic_string<char, std::__1::c */
// EN: [83] real semantics: android::hardware::details::getRawServiceInternal(std::__1::basic_string<char, std::__1::c
EXPORT Ret48 f_83(void) __asm__("_ZN7android8hardware7details21getRawServiceInternalERKNSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEESA_bb");
Ret48 f_83(void){ static u8 once; logonce(&once, "getRawServiceInternal 被调用（返回空，只记一次）"); Ret48 r = {{0}}; return r; }
/* [84] 真实语义: android::hardware::details::wrapPassthroughInternal(android::sp<android::hidl::base::V1_0: */
// EN: [84] real semantics: android::hardware::details::wrapPassthroughInternal(android::sp<android::hidl::base::V1_0:
#ifdef __aarch64__
__asm__(".globl _ZN7android8hardware7details23wrapPassthroughInternalENS_2spINS_4hidl4base4V1_05IBaseEEE\n.type _ZN7android8hardware7details23wrapPassthroughInternalENS_2spINS_4hidl4base4V1_05IBaseEEE,%function\n_ZN7android8hardware7details23wrapPassthroughInternalENS_2spINS_4hidl4base4V1_05IBaseEEE:\n ldr x9,[x0]\n str x9,[x8]\n str xzr,[x0]\n ret\n.size _ZN7android8hardware7details23wrapPassthroughInternalENS_2spINS_4hidl4base4V1_05IBaseEEE,.-_ZN7android8hardware7details23wrapPassthroughInternalENS_2spINS_4hidl4base4V1_05IBaseEEE");
#endif
/* [85] 桩: android::hardware::details::registerAsServiceInternal(android::sp<android::hidl::base::V1_ */
// EN: [85] stub: android::hardware::details::registerAsServiceInternal(android::sp<android::hidl::base::V1_
EXPORT long s_85(void) __asm__("_ZN7android8hardware7details25registerAsServiceInternalERKNS_2spINS_4hidl4base4V1_05IBaseEEERKNSt3__112basic_stringIcNSA_11char_traitsIcEENSA_9allocatorIcEEEE");
long s_85(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::details::registerAsServiceInternal(android::sp<android::hidl::base::V1_"); return 0; }
/* [86] 真实语义: android::hardware::details::gBnMap */
// EN: [86] real semantics: android::hardware::details::gBnMap
EXPORT struct CMap gBnMap_ __asm__("_ZN7android8hardware7details6gBnMapE") = { {0}, &gBnMap_.root, 0, 0 };
/* [87] 桩: android::hardware::BHwBinder::onTransact(unsigned int, android::hardware::Parcel const&, a */
// EN: [87] stub: android::hardware::BHwBinder::onTransact(unsigned int, android::hardware::Parcel const&, a
EXPORT long s_87(void) __asm__("_ZN7android8hardware9BHwBinder10onTransactEjRKNS0_6ParcelEPS2_jNSt3__18functionIFvRS2_EEE");
long s_87(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BHwBinder::onTransact(unsigned int, android::hardware::Parcel const&, a"); return 0; }
/* [88] 桩: android::hardware::BHwBinder::linkToDeath(android::sp<android::hardware::IBinder::DeathRec */
// EN: [88] stub: android::hardware::BHwBinder::linkToDeath(android::sp<android::hardware::IBinder::DeathRec
EXPORT long s_88(void) __asm__("_ZN7android8hardware9BHwBinder11linkToDeathERKNS_2spINS0_7IBinder14DeathRecipientEEEPvj");
long s_88(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BHwBinder::linkToDeath(android::sp<android::hardware::IBinder::DeathRec"); return 0; }
/* [89] 桩: android::hardware::BHwBinder::localBinder() */
// EN: [89] stub: android::hardware::BHwBinder::localBinder()
EXPORT long s_89(void) __asm__("_ZN7android8hardware9BHwBinder11localBinderEv");
long s_89(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BHwBinder::localBinder()"); return 0; }
/* [90] 桩: android::hardware::BHwBinder::attachObject(void const*, void*, void*, void (*)(void const* */
// EN: [90] stub: android::hardware::BHwBinder::attachObject(void const*, void*, void*, void (*)(void const*
EXPORT long s_90(void) __asm__("_ZN7android8hardware9BHwBinder12attachObjectEPKvPvS4_PFvS3_S4_S4_E");
long s_90(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BHwBinder::attachObject(void const*, void*, void*, void (*)(void const*"); return 0; }
/* [91] 桩: android::hardware::BHwBinder::detachObject(void const*) */
// EN: [91] stub: android::hardware::BHwBinder::detachObject(void const*)
EXPORT long s_91(void) __asm__("_ZN7android8hardware9BHwBinder12detachObjectEPKv");
long s_91(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BHwBinder::detachObject(void const*)"); return 0; }
/* [92] 桩: android::hardware::BHwBinder::unlinkToDeath(android::wp<android::hardware::IBinder::DeathR */
// EN: [92] stub: android::hardware::BHwBinder::unlinkToDeath(android::wp<android::hardware::IBinder::DeathR
EXPORT long s_92(void) __asm__("_ZN7android8hardware9BHwBinder13unlinkToDeathERKNS_2wpINS0_7IBinder14DeathRecipientEEEPvjPS5_");
long s_92(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BHwBinder::unlinkToDeath(android::wp<android::hardware::IBinder::DeathR"); return 0; }
/* [93] 桩: android::hardware::BHwBinder::setRequestingSid(bool) */
// EN: [93] stub: android::hardware::BHwBinder::setRequestingSid(bool)
EXPORT long s_93(void) __asm__("_ZN7android8hardware9BHwBinder16setRequestingSidEb");
long s_93(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BHwBinder::setRequestingSid(bool)"); return 0; }
/* [94] 桩: android::hardware::BHwBinder::transact(unsigned int, android::hardware::Parcel const&, and */
// EN: [94] stub: android::hardware::BHwBinder::transact(unsigned int, android::hardware::Parcel const&, and
EXPORT long s_94(void) __asm__("_ZN7android8hardware9BHwBinder8transactEjRKNS0_6ParcelEPS2_jNSt3__18functionIFvRS2_EEE");
long s_94(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BHwBinder::transact(unsigned int, android::hardware::Parcel const&, and"); return 0; }
/* [95] 桩: android::hardware::BHwBinder::~BHwBinder() */
// EN: [95] stub: android::hardware::BHwBinder::~BHwBinder()
EXPORT long s_95(void) __asm__("_ZN7android8hardware9BHwBinderD0Ev");
long s_95(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BHwBinder::~BHwBinder()"); return 0; }
/* [96] 桩: android::hardware::BHwBinder::~BHwBinder() */
// EN: [96] stub: android::hardware::BHwBinder::~BHwBinder()
EXPORT long s_96(void) __asm__("_ZN7android8hardware9BHwBinderD1Ev");
long s_96(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BHwBinder::~BHwBinder()"); return 0; }
/* [97] 桩: android::hidl::base::V1_0::BnHwBase::checkSubclass(void const*) const */
// EN: [97] stub: android::hidl::base::V1_0::BnHwBase::checkSubclass(void const*) const
EXPORT long s_97(void) __asm__("_ZNK7android4hidl4base4V1_08BnHwBase13checkSubclassEPKv");
long s_97(void){ static u8 once; logonce(&once, "unexpected call: android::hidl::base::V1_0::BnHwBase::checkSubclass(void const*) const"); return 0; }
/* [98] 桩: android::hardware::Parcel::readBuffer(unsigned long, unsigned long*, void const**) const */
// EN: [98] stub: android::hardware::Parcel::readBuffer(unsigned long, unsigned long*, void const**) const
EXPORT long s_98(void) __asm__("_ZNK7android8hardware6Parcel10readBufferEmPmPPKv");
long s_98(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::readBuffer(unsigned long, unsigned long*, void const**) const"); return 0; }
/* [99] 桩: android::hardware::Parcel::readUint32(unsigned int*) const */
// EN: [99] stub: android::hardware::Parcel::readUint32(unsigned int*) const
EXPORT long s_99(void) __asm__("_ZNK7android8hardware6Parcel10readUint32EPj");
long s_99(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::readUint32(unsigned int*) const"); return 0; }
/* [100] 桩: android::hardware::Parcel::enforceInterface(char const*) const */
// EN: [100] stub: android::hardware::Parcel::enforceInterface(char const*) const
EXPORT long s_100(void) __asm__("_ZNK7android8hardware6Parcel16enforceInterfaceEPKc");
long s_100(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::enforceInterface(char const*) const"); return 0; }
/* [101] 桩: android::hardware::Parcel::readNullableStrongBinder(android::sp<android::hardware::IBinder */
// EN: [101] stub: android::hardware::Parcel::readNullableStrongBinder(android::sp<android::hardware::IBinder
EXPORT long s_101(void) __asm__("_ZNK7android8hardware6Parcel24readNullableStrongBinderEPNS_2spINS0_7IBinderEEE");
long s_101(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::readNullableStrongBinder(android::sp<android::hardware::IBinder"); return 0; }
/* [102] 桩: android::hardware::Parcel::readNullableEmbeddedBuffer(unsigned long, unsigned long*, unsig */
// EN: [102] stub: android::hardware::Parcel::readNullableEmbeddedBuffer(unsigned long, unsigned long*, unsig
EXPORT long s_102(void) __asm__("_ZNK7android8hardware6Parcel26readNullableEmbeddedBufferEmPmmmPPKv");
long s_102(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::readNullableEmbeddedBuffer(unsigned long, unsigned long*, unsig"); return 0; }
/* [103] 桩: android::hardware::Parcel::readBool(bool*) const */
// EN: [103] stub: android::hardware::Parcel::readBool(bool*) const
EXPORT long s_103(void) __asm__("_ZNK7android8hardware6Parcel8readBoolEPb");
long s_103(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::readBool(bool*) const"); return 0; }
/* [104] 桩: android::hardware::Parcel::readInt32(int*) const */
// EN: [104] stub: android::hardware::Parcel::readInt32(int*) const
EXPORT long s_104(void) __asm__("_ZNK7android8hardware6Parcel9readInt32EPi");
long s_104(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::Parcel::readInt32(int*) const"); return 0; }
/* [105] 桩: android::hardware::IBinder::checkSubclass(void const*) const */
// EN: [105] stub: android::hardware::IBinder::checkSubclass(void const*) const
EXPORT long s_105(void) __asm__("_ZNK7android8hardware7IBinder13checkSubclassEPKv");
long s_105(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::IBinder::checkSubclass(void const*) const"); return 0; }
/* [106] 真实语义: android::hardware::details::return_status::onValueRetrieval() const */
// EN: [106] real semantics: android::hardware::details::return_status::onValueRetrieval() const
EXPORT void f_106(u8 *self) __asm__("_ZNK7android8hardware7details13return_status16onValueRetrievalEv");
void f_106(u8 *self){ self[0x20] = 1; if (*(i32*)self != 0) { static u8 once; logonce(&once, "return_status: 非 OK 状态被读取（只记一次）"); } }
/* [107] 真实语义: android::hardware::details::return_status::assertOk() const */
// EN: [107] real semantics: android::hardware::details::return_status::assertOk() const
EXPORT void f_107(void *self) __asm__("_ZNK7android8hardware7details13return_status8assertOkEv");
void f_107(void *self){ (void)self; }
/* [108] 桩: android::hardware::BHwBinder::findObject(void const*) const */
// EN: [108] stub: android::hardware::BHwBinder::findObject(void const*) const
EXPORT long s_108(void) __asm__("_ZNK7android8hardware9BHwBinder10findObjectEPKv");
long s_108(void){ static u8 once; logonce(&once, "unexpected call: android::hardware::BHwBinder::findObject(void const*) const"); return 0; }
/* [109] 桩: virtual thunk to android::hidl::base::V1_0::BnHwBase::~BnHwBase() */
// EN: [109] stub: virtual thunk to android::hidl::base::V1_0::BnHwBase::~BnHwBase()
EXPORT long s_109(void) __asm__("_ZTv0_n24_N7android4hidl4base4V1_08BnHwBaseD0Ev");
long s_109(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hidl::base::V1_0::BnHwBase::~BnHwBase()"); return 0; }
/* [110] 桩: virtual thunk to android::hidl::base::V1_0::BnHwBase::~BnHwBase() */
// EN: [110] stub: virtual thunk to android::hidl::base::V1_0::BnHwBase::~BnHwBase()
EXPORT long s_110(void) __asm__("_ZTv0_n24_N7android4hidl4base4V1_08BnHwBaseD1Ev");
long s_110(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hidl::base::V1_0::BnHwBase::~BnHwBase()"); return 0; }
/* [111] 桩: virtual thunk to android::hardware::IInterface::~IInterface() */
// EN: [111] stub: virtual thunk to android::hardware::IInterface::~IInterface()
EXPORT long s_111(void) __asm__("_ZTv0_n24_N7android8hardware10IInterfaceD0Ev");
long s_111(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hardware::IInterface::~IInterface()"); return 0; }
/* [112] 桩: virtual thunk to android::hardware::IInterface::~IInterface() */
// EN: [112] stub: virtual thunk to android::hardware::IInterface::~IInterface()
EXPORT long s_112(void) __asm__("_ZTv0_n24_N7android8hardware10IInterfaceD1Ev");
long s_112(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hardware::IInterface::~IInterface()"); return 0; }
/* [113] 桩: virtual thunk to android::hardware::BpHwRefBase::~BpHwRefBase() */
// EN: [113] stub: virtual thunk to android::hardware::BpHwRefBase::~BpHwRefBase()
EXPORT long s_113(void) __asm__("_ZTv0_n24_N7android8hardware11BpHwRefBaseD0Ev");
long s_113(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hardware::BpHwRefBase::~BpHwRefBase()"); return 0; }
/* [114] 桩: virtual thunk to android::hardware::BpHwRefBase::~BpHwRefBase() */
// EN: [114] stub: virtual thunk to android::hardware::BpHwRefBase::~BpHwRefBase()
EXPORT long s_114(void) __asm__("_ZTv0_n24_N7android8hardware11BpHwRefBaseD1Ev");
long s_114(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hardware::BpHwRefBase::~BpHwRefBase()"); return 0; }
/* [115] 桩: virtual thunk to android::hardware::IBinder::~IBinder() */
// EN: [115] stub: virtual thunk to android::hardware::IBinder::~IBinder()
EXPORT long s_115(void) __asm__("_ZTv0_n24_N7android8hardware7IBinderD0Ev");
long s_115(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hardware::IBinder::~IBinder()"); return 0; }
/* [116] 桩: virtual thunk to android::hardware::IBinder::~IBinder() */
// EN: [116] stub: virtual thunk to android::hardware::IBinder::~IBinder()
EXPORT long s_116(void) __asm__("_ZTv0_n24_N7android8hardware7IBinderD1Ev");
long s_116(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hardware::IBinder::~IBinder()"); return 0; }
/* [117] 桩: virtual thunk to android::hardware::BHwBinder::~BHwBinder() */
// EN: [117] stub: virtual thunk to android::hardware::BHwBinder::~BHwBinder()
EXPORT long s_117(void) __asm__("_ZTv0_n24_N7android8hardware9BHwBinderD0Ev");
long s_117(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hardware::BHwBinder::~BHwBinder()"); return 0; }
/* [118] 桩: virtual thunk to android::hardware::BHwBinder::~BHwBinder() */
// EN: [118] stub: virtual thunk to android::hardware::BHwBinder::~BHwBinder()
EXPORT long s_118(void) __asm__("_ZTv0_n24_N7android8hardware9BHwBinderD1Ev");
long s_118(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hardware::BHwBinder::~BHwBinder()"); return 0; }
/* [119] 桩: virtual thunk to android::hardware::BpHwRefBase::onFirstRef() */
// EN: [119] stub: virtual thunk to android::hardware::BpHwRefBase::onFirstRef()
EXPORT long s_119(void) __asm__("_ZTv0_n32_N7android8hardware11BpHwRefBase10onFirstRefEv");
long s_119(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hardware::BpHwRefBase::onFirstRef()"); return 0; }
/* [120] 桩: virtual thunk to android::hardware::BpHwRefBase::onLastStrongRef(void const*) */
// EN: [120] stub: virtual thunk to android::hardware::BpHwRefBase::onLastStrongRef(void const*)
EXPORT long s_120(void) __asm__("_ZTv0_n40_N7android8hardware11BpHwRefBase15onLastStrongRefEPKv");
long s_120(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hardware::BpHwRefBase::onLastStrongRef(void const*)"); return 0; }
/* [121] 桩: virtual thunk to android::hardware::BpHwRefBase::onIncStrongAttempted(unsigned int, void c */
// EN: [121] stub: virtual thunk to android::hardware::BpHwRefBase::onIncStrongAttempted(unsigned int, void c
EXPORT long s_121(void) __asm__("_ZTv0_n48_N7android8hardware11BpHwRefBase20onIncStrongAttemptedEjPKv");
long s_121(void){ static u8 once; logonce(&once, "unexpected call: virtual thunk to android::hardware::BpHwRefBase::onIncStrongAttempted(unsigned int, void c"); return 0; }
