#!/usr/bin/env python3
# 生成 libhidlbdlb 垫片 C 源码：122 个符号 = 手写真实语义 + 其余统一"打日志后返回 0"的桩
# EN: generate the libhidlbdlb shim C source: 122 symbols = hand-written real semantics + the rest uniform "log then return 0" stubs
import dsym, re
u=dsym.u; dm=dsym.dm
def idx(sub, nth=0):
    hits=[i for i,d in enumerate(dm) if sub in d]
    return hits[nth]
real={}   # 索引 -> C 代码（已含函数定义）
# EN: index -> C code (function definitions already included)
def sym(i): return u[i]
def short(d): return re.sub(r'[^A-Za-z0-9_:<>~=&*, .()\-]','?',d)[:90].replace('"',"'")

HEAD = r'''
/* 自动生成 —— libhidlbdlb 垫片（Y 形态）。目标：aarch64 Android，freestanding，仅依赖 libc/liblog/libc++。
 * 约定：Status = 32 字节 {int32 exception; int32 errorCode; std::string(libc++ 24B)}；
 *       return_status = Status + 1 字节 mCheckedStatus(偏移 0x20)；Return<bool>/Return<void> 均 40 字节，bool 值在偏移 0x21。
 * 以上布局来自对原 libhidlbdlb（Moto 1.0.5/本机现役 md5 8afa7209…）的反汇编，见 original_functions_disasm.txt。 */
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
'''
out=[HEAD]
def add(i, code): real[i]=code

# ---- 数据符号 ----
# EN: # ---- data symbols ----
i=idx('IBase::descriptor')
add(i, 'EXPORT const char *const d_%d __asm__("%s") = "android.hidl.base@1.0::IBase";'%(i,sym(i)))
i=idx('details::gBnMap')
# ConcurrentMap = mutex(40B) + std::map(24B: begin=&end_node, root=0, size=0)；静态初始化，布局与原库一致
# EN: # ConcurrentMap = mutex(40B) + std::map(24B: begin=&end_node, root=0, size=0); static initialised, layout identical to the original lib
add(i, '''EXPORT struct CMap gBnMap_ __asm__("%s") = { {0}, &gBnMap_.root, 0, 0 };'''%sym(i))
for nm,var in (('getBnConstructorMap','gBnCtorMap'),('getBsConstructorMap','gBsCtorMap')):
    i=idx('details::'+nm)
    add(i, '''static struct CMap %s = { {0}, &%s.root, 0, 0 };
EXPORT void *f_%d(void) __asm__("%s");
void *f_%d(void){ return &%s; }'''%(var,var,i,sym(i),i,var))

# ---- IBase 默认实现 ----
# EN: # ---- IBase default implementation ----
for nm in ('getDebugInfo','getHashChain','interfaceChain','interfaceDescriptor','notifySyspropsChanged','setHALInstrumentation','ping','debug'):
    i=idx('IBase::'+nm+'(')
    add(i,'EXPORT Ret40 f_%d(void) __asm__("%s");\nRet40 f_%d(void){ Ret40 r = {{0}}; return r; }'%(i,sym(i),i))
for nm in ('linkToDeath','unlinkToDeath'):
    i=idx('IBase::'+nm+'(')
    add(i,'EXPORT Ret40 f_%d(void *self, void *const *rec, u64 cookie) __asm__("%s");\nRet40 f_%d(void *self, void *const *rec, u64 cookie){ Ret40 r = {{0}}; r.b[0x21] = (*rec != 0); return r; }'%(i,sym(i),i))

# ---- Status ----
i=idx('Status::ok()')
add(i,'EXPORT Status32 f_%d(void) __asm__("%s");\nStatus32 f_%d(void){ Status32 r = {{0}}; return r; }'%(i,sym(i),i))
i=idx('Status::fromExceptionCode(int)')
add(i,'''EXPORT Status32 f_%d(i32 code) __asm__("%s");
Status32 f_%d(i32 code){ Status32 r = {{0}}; *(i32*)&r.b[0] = code; *(i32*)&r.b[4] = (code == -129) ? (i32)0x80000002 : 0; return r; }'''%(i,sym(i),i))
i=idx('Status::fromExceptionCode(int, char const*)')
add(i,'''EXPORT Status32 f_%d(i32 code, const char *msg) __asm__("%s");
Status32 f_%d(i32 code, const char *msg){
  Status32 r = {{0}}; *(i32*)&r.b[0] = code; *(i32*)&r.b[4] = (code == -129) ? (i32)0x80000002 : 0;
  if (msg) { u64 n = strlen(msg); if (n > 22) n = 22; r.b[8] = (u8)(n << 1); for (u64 k = 0; k < n; k++) r.b[9 + k] = (u8)msg[k]; r.b[9 + n] = 0; } /* libc++ 短字符串；错误路径，截断到 22 字节 */
  return r; }'''%(i,sym(i),i))
i=idx('Status::setFromStatusT')
add(i,'''EXPORT void f_%d(u8 *self, i32 s) __asm__("%s");
void f_%d(u8 *self, i32 s){
  *(i32*)&self[0] = (s == 0) ? 0 : -129; *(i32*)&self[4] = s;
  if (self[8] & 1) { **(char**)&self[0x18] = 0; *(u64*)&self[0x10] = 0; } else { self[8] = 0; self[9] = 0; } }'''%(i,sym(i),i))

# ---- return_status ----
i=idx('return_status::onValueRetrieval')
add(i,'''EXPORT void f_%d(u8 *self) __asm__("%s");
void f_%d(u8 *self){ self[0x20] = 1; if (*(i32*)self != 0) { static u8 once; logonce(&once, "return_status: 非 OK 状态被读取（只记一次）"); } }'''%(i,sym(i),i))
i=idx('return_status::assertOk')
add(i,'EXPORT void f_%d(void *self) __asm__("%s");\nvoid f_%d(void *self){ (void)self; }'%(i,sym(i),i))
i=idx('return_status::~return_status')
add(i,'''EXPORT void f_%d(u8 *self) __asm__("%s");
void f_%d(u8 *self){ if (self[8] & 1) _ZdlPvm(*(void**)&self[0x18], *(u64*)&self[8] & ~(u64)1); }'''%(i,sym(i),i))
i=idx('return_status::operator=')
add(i,'''EXPORT void *f_%d(u8 *self, u8 *o) __asm__("%s");
void *f_%d(u8 *self, u8 *o){ for (int k = 0; k < 32; k++) { u8 t = self[k]; self[k] = o[k]; o[k] = t; } u8 f = self[0x20]; self[0x20] = o[0x20]; o[0x20] = f; return self; }'''%(i,sym(i),i))

# ---- hidl_string（16B：char* buf; u32 size; u8 owns; …）----
# EN: # ---- hidl_string (16B: char* buf; u32 size; u8 owns; ...) ----
add(idx('hidl_string::hidl_string()'),None)  # 占位，真正代码在下面统一生成
# EN: # placeholder, the real code is generated uniformly below
HS='''static const char kEmpty[1] = "";
typedef struct { const char *buf; u32 size; u8 owns; u8 pad[3]; } HS;
static void hs_init(HS *h){ h->buf = kEmpty; h->size = 0; h->owns = 0; h->pad[0]=h->pad[1]=h->pad[2]=0; }
static void hs_free(HS *h){ if (h->owns == 1 && h->buf != kEmpty) free((void*)h->buf); h->buf = kEmpty; h->size = 0; h->owns = 0; }
static void hs_copy(HS *h, const char *d, u64 n){
  hs_free(h); if (!d || n == 0) return;
  char *p = (char*)malloc(n + 1); if (!p) return;
  memcpy(p, d, n); p[n] = 0; h->buf = p; h->size = (u32)n; h->owns = 1; }'''
out.append(HS)
i=idx('hidl_string::hidl_string()')
real[i]='EXPORT void f_%d(HS *h) __asm__("%s");\nvoid f_%d(HS *h){ hs_init(h); }'%(i,sym(i),i)
i=idx('hidl_string::hidl_string(char const*)')
real[i]='EXPORT void f_%d(HS *h, const char *s) __asm__("%s");\nvoid f_%d(HS *h, const char *s){ hs_init(h); if (s) { u64 n = strlen(s); if (n < 0xffffffffUL) hs_copy(h, s, n); } }'%(i,sym(i),i)
i=idx('hidl_string::hidl_string(std')
real[i]='''EXPORT void f_%d(HS *h, const u8 *s) __asm__("%s");
void f_%d(HS *h, const u8 *s){ hs_init(h); u64 n, d; if (s[0] & 1) { n = *(const u64*)(s + 8); d = *(const u64*)(s + 16); } else { n = s[0] >> 1; d = (u64)(s + 1); } hs_copy(h, (const char*)d, n); }'''%(i,sym(i),i)
i=idx('hidl_string::~hidl_string')
real[i]='EXPORT void f_%d(HS *h) __asm__("%s");\nvoid f_%d(HS *h){ hs_free(h); }'%(i,sym(i),i)
i=idx('hidl_string::operator=')
real[i]='EXPORT HS *f_%d(HS *h, const HS *o) __asm__("%s");\nHS *f_%d(HS *h, const HS *o){ if (h != o) hs_copy(h, o->buf, o->size); return h; }'%(i,sym(i),i)

# ---- 其它真实语义 ----
# EN: # ---- other real semantics ----
i=idx('details::debuggable')
real[i]='EXPORT i32 f_%d(void) __asm__("%s");\ni32 f_%d(void){ return 0; }'%(i,sym(i),i)
i=idx('details::getPidIfSharable')
real[i]='EXPORT i32 f_%d(void) __asm__("%s");\ni32 f_%d(void){ return getpid(); }'%(i,sym(i),i)
i=idx('details::logAlwaysFatal')
real[i]='EXPORT void f_%d(const char *m) __asm__("%s");\nvoid f_%d(const char *m){ __android_log_write(6, TAG, m ? m : "logAlwaysFatal"); }'%(i,sym(i),i)
i=idx('details::canCastInterface')
real[i]='''EXPORT Ret40 f_%d(void *iface, const char *to, u8 emit) __asm__("%s");
Ret40 f_%d(void *iface, const char *to, u8 emit){ static u8 once; logonce(&once, "canCastInterface 被调用（恒返回 true，只记一次）"); Ret40 r = {{0}}; r.b[0x21] = 1; return r; }'''%(i,sym(i),i)
i=idx('details::getRawServiceInternal')
real[i]='''EXPORT Ret48 f_%d(void) __asm__("%s");
Ret48 f_%d(void){ static u8 once; logonce(&once, "getRawServiceInternal 被调用（返回空，只记一次）"); Ret48 r = {{0}}; return r; }'''%(i,sym(i),i)
i=idx('TaskRunner::TaskRunner()')
real[i]='EXPORT void f_%d(u64 *self) __asm__("%s");\nvoid f_%d(u64 *self){ self[0] = 0; self[1] = 0; }'%(i,sym(i),i)
i=idx('TaskRunner::~TaskRunner')
real[i]='EXPORT void f_%d(u64 *self) __asm__("%s");\nvoid f_%d(u64 *self){ (void)self; }'%(i,sym(i),i)
# 返回 sp<> 的函数：sret(x8) 写 null
# EN: # functions returning sp<>: sret (x8) writes null
asm_null=[]
for nm in ('ProcessState::self()','defaultServiceManager()','getOrCreateCachedBinder('):
    i=idx(nm); asm_null.append(i)
    real[i]='#ifdef __aarch64__\n__asm__(".globl %s\\n.type %s,%%function\\n%s:\\n str xzr,[x8]\\n ret\\n.size %s,.-%s");\n#endif'%(sym(i),sym(i),sym(i),sym(i),sym(i))
i=idx('wrapPassthroughInternal')
real[i]='#ifdef __aarch64__\n__asm__(".globl %s\\n.type %s,%%function\\n%s:\\n ldr x9,[x0]\\n str x9,[x8]\\n str xzr,[x0]\\n ret\\n.size %s,.-%s");\n#endif'%(sym(i),sym(i),sym(i),sym(i),sym(i))

# ---- 其余：桩 ----
# EN: # ---- the rest: stubs ----
nstub=0
for i,(m,d) in enumerate(zip(u,dm)):
    if i in real:
        if real[i]: out.append('/* [%d] 真实语义: %s */'%(i,short(d))); out.append(real[i])
        continue
    nstub+=1
    out.append('/* [%d] 桩: %s */\nEXPORT long s_%d(void) __asm__("%s");\nlong s_%d(void){ static u8 once; logonce(&once, "unexpected call: %s"); return 0; }'%(i,short(d),i,m,i,short(d)))
open('build/shim.c','w').write('\n'.join(out)+'\n')
print('real=%d stub=%d total=%d'%(len([k for k,v in real.items() if v]),nstub,len(u)))
