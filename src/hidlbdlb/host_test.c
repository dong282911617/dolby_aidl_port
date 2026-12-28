#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
int __android_log_write(int p,const char*t,const char*m){ printf("[LOG %s] %s\n",t,m); return 0; }
void _ZdlPvm(void*p,unsigned long n){ free(p); }
typedef struct{unsigned char b[40];} Ret40; typedef struct{unsigned char b[32];} S32;
typedef struct{const char*buf;unsigned size;unsigned char owns;unsigned char pad[3];} HS;
extern S32 ok(void) __asm__("_ZN7android8hardware6Status2okEv");
extern S32 fec(int) __asm__("_ZN7android8hardware6Status17fromExceptionCodeEi");
extern S32 fecm(int,const char*) __asm__("_ZN7android8hardware6Status17fromExceptionCodeEiPKc");
extern void sft(unsigned char*,int) __asm__("_ZN7android8hardware6Status14setFromStatusTEi");
extern void hs0(HS*) __asm__("_ZN7android8hardware11hidl_stringC1Ev");
extern void hs1(HS*,const char*) __asm__("_ZN7android8hardware11hidl_stringC1EPKc");
extern void hsd(HS*) __asm__("_ZN7android8hardware11hidl_stringD1Ev");
extern HS* hsa(HS*,const HS*) __asm__("_ZN7android8hardware11hidl_stringaSERKS1_");
extern void ovr(unsigned char*) __asm__("_ZNK7android8hardware7details13return_status16onValueRetrievalEv");
extern void rsd(unsigned char*) __asm__("_ZN7android8hardware7details13return_statusD2Ev");
extern void* rsm(unsigned char*,unsigned char*) __asm__("_ZN7android8hardware7details13return_statusaSEOS2_");
extern Ret40 ping(void*) __asm__("_ZN7android4hidl4base4V1_05IBase4pingEv");
extern Ret40 ltd(void*,void*const*,unsigned long) __asm__("_ZN7android4hidl4base4V1_05IBase11linkToDeathERKNS_2spINS_8hardware20hidl_death_recipientEEEm");
extern int dbg(void) __asm__("_ZN7android8hardware7details10debuggableEv");
extern const char* const desc __asm__("_ZN7android4hidl4base4V1_05IBase10descriptorE");
extern unsigned char gbn[64] __asm__("_ZN7android8hardware7details6gBnMapE");
extern void* gbnc(void) __asm__("_ZN7android8hardware7details19getBnConstructorMapEv");
int main(void){
  S32 s=ok(); for(int i=0;i<32;i++) assert(s.b[i]==0);
  s=fec(-129); assert(*(int*)&s.b[0]==-129 && *(unsigned*)&s.b[4]==0x80000002u);
  s=fec(-3); assert(*(int*)&s.b[0]==-3 && *(int*)&s.b[4]==0);
  s=fecm(-1,"hello"); assert((s.b[8]>>1)==5 && !memcmp(&s.b[9],"hello",6));
  unsigned char st[32]={0}; st[0]=-129&0xff; sft(st,0); assert(*(int*)st==0 && *(int*)(st+4)==0);
  sft(st,-22); assert(*(int*)st==-129 && *(int*)(st+4)==-22);
  HS a,b; hs0(&a); assert(a.size==0 && a.owns==0 && a.buf[0]==0);
  hs1(&b,"android.hidl.base@1.0::IBase"); assert(b.size==28 && b.owns==1 && !strcmp(b.buf,"android.hidl.base@1.0::IBase"));
  hsa(&a,&b); assert(a.size==28 && a.buf!=b.buf && !strcmp(a.buf,b.buf));
  hsa(&a,&a); assert(a.size==28);
  hs1(&b,""); assert(b.size==0 && b.owns==0);
  hs1(&b,0);  assert(b.size==0);
  hsd(&a); hsd(&b); assert(a.size==0 && a.owns==0);
  hsd(&a);   /* 重复析构安全 */
  // EN: repeated destruction is safe
  unsigned char r[48]={0}; ovr(r); assert(r[0x20]==1);
  unsigned char x[48]={0}, y[48]={0}; x[0x20]=0; y[0x20]=1; y[0]=7;
  rsm(x,y); assert(x[0]==7 && x[0x20]==1 && y[0x20]==0);
  /* 长字符串的释放：伪造 libc++ 长串 */
  // EN: releasing a long string: forge a libc++ long string
  unsigned char L[48]={0}; char*h=malloc(64); *(unsigned long*)&L[8]=(64UL)|1; *(unsigned long*)&L[0x10]=5; *(char**)&L[0x18]=h; rsd(L);
  Ret40 p=ping(0); for(int i=0;i<40;i++) assert(p.b[i]==0);
  int dummy=1; void* rec=&dummy; p=ltd(0,&rec,0); assert(p.b[0x21]==1); rec=0; p=ltd(0,&rec,0); assert(p.b[0x21]==0);
  assert(dbg()==0); assert(!strcmp(desc,"android.hidl.base@1.0::IBase"));
  /* 静态映射表布局：偏移0x28 指向 0x30、其余为 0 */
  // EN: static map table layout: offset 0x28 points to 0x30, the rest 0
  assert(*(void**)(gbn+0x28)==gbn+0x30 && *(void**)(gbn+0x30)==0 && *(long*)(gbn+0x38)==0);
  unsigned char*m=gbnc(); assert(*(void**)(m+0x28)==m+0x30 && *(long*)(m+0x38)==0);
  puts("HOST_TEST_ALL_OK"); return 0; }
