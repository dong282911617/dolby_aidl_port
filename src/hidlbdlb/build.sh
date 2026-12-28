#!/bin/sh
# 在 Linux 上复现构建 libhidlbdlb.y.so（需要 clang 带 aarch64 目标 + ld.lld；不需要 NDK/sysroot）
# EN: reproduce the build of libhidlbdlb.y.so on Linux (needs clang with an aarch64 target + ld.lld; no NDK/sysroot)
# 用法：python3 gen_shim.py（读取 /tmp/u122.txt 和原库，见 gen_shim.py 注释）→ 本脚本
# EN: usage: python3 gen_shim.py (reads /tmp/u122.txt and the original lib, see the gen_shim.py comments) -> then this script
set -e
T="--target=aarch64-linux-android29"
cd "$(dirname "$0")"; mkdir -p b && cd b
cp ../shim.c .
# 1) 链接期空壳（只为让产物 NEEDED 正确，不部署）
# EN: 1) link-time empty shell (only so the product's NEEDED is right, not deployed)
echo 'long malloc(long n){return 0;} void free(void*p){} long strlen(const char*s){return 0;} void* memcpy(void*d,const void*s,long n){return d;} int getpid(void){return 0;}' > stubs.c
echo 'int __android_log_write(int p,const char*t,const char*m){return 0;}' > stub_log.c
echo 'void _ZdlPvm(void*p,unsigned long n){}' > stub_cxx.c
for p in "stubs:libc" "stub_log:liblog" "stub_cxx:libc++"; do s=${p%%:*}; l=${p##*:}
  clang $T -nostdlib -ffreestanding -fPIC -fno-builtin -fno-stack-protector -c $s.c -o $s.o && ld.lld -shared -soname=$l.so -o $l.so $s.o; done
# 2) 垫片本体
# EN: 2) the shim itself
clang $T -O2 -fPIC -ffreestanding -fno-builtin -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -fvisibility=hidden -fno-exceptions -Wall -Wno-unused-parameter -c shim.c -o shim.o
ld.lld -shared -soname=libhidlbdlb.so --hash-style=gnu -z max-page-size=16384 -z noexecstack -z relro -z now --build-id=sha1 --no-as-needed --no-undefined -o libhidlbdlb.y.so shim.o -L. -l:libc.so -l:liblog.so -l:libc++.so
md5sum libhidlbdlb.y.so
