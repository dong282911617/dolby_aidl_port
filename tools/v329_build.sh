#!/bin/bash
# v324(由 v295 派生，建变体树后编译):  去掉 musl 版 libunwind(会引入 bionic 没有的 __assert_fail)，_Unwind_* 与现役一致走 libc.so；link 加 --no-undefined
# EN: v324 (derived from v295, builds after making the variant tree): drop the musl libunwind (pulls in __assert_fail which bionic lacks), _Unwind_* goes via libc.so like the current build; link adds --no-undefined
# v293(修 v292 两缺陷：不依赖 tab、不依赖执行位；不再吞报错)
# EN: v293 (fixes two v292 defects: does not depend on tab, does not depend on the exec bit; no longer swallows errors)
# v292: 自包含(静态 libc++/__ndk1)全量重编 v4。linux 环境运行。
# EN: v292: self-contained (static libc++/__ndk1) full rebuild of v4. Runs on Linux.
# 只写 dolby-port/build/ndk1 与 dolby-port/v4/ndk1；不碰 build/obj、build/libdlbdap_aidl.so、模块、系统、Lunaris。可中断重跑(增量)。
# EN: Only writes dolby-port/build/ndk1 and dolby-port/v4/ndk1; touches no build/obj, build/libdlbdap_aidl.so, module, system, Lunaris. Interruptible and re-runnable (incremental).
D=/storage/emulated/0/dolby-port; [ -d $D ] || D=/sdcard/dolby-port
NAME=$1; GEN=$2
[ -n "$NAME" ] && [ -d "$GEN/include" ] && [ -d "$GEN/android" ] || { echo "用法: v324_build_variant.sh <v2|v3> <GENROOT(含 include/ 与 android/ 的目录)>"; exit 2; }
B=/workspace/v329build; N=$B/ndk1_$NAME; V=/workspace/v329out/$NAME; LOG=$V/C324_BUILD_$NAME.txt
SYS=/workspace/toolchain/android-ndk-r31-beta1/toolchains/llvm/prebuilt/linux-arm64/sysroot
NDKROOT=/workspace/toolchain/android-ndk-r31-beta1/toolchains/llvm/prebuilt/linux-arm64
API=34; LIB=$B/libs; W=$B/var_$NAME/src
mkdir -p $N/obj $V
exec > >(tee -a $LOG) 2>&1
echo "== start $(date '+%F %T') D=$D"
echo "== [0] 建变体源码树 $B/var_$NAME（顶层条目符号链接到 build/src，仅 generated 换成 $GEN 的拷贝；不动 build/src）"
rm -rf $B/var_$NAME; mkdir -p $B/var_$NAME/src
for e in $(ls $B/src); do [ "$e" = generated ] || ln -s $B/src/$e $B/var_$NAME/src/$e; done
cp -a $GEN $B/var_$NAME/src/generated
echo "generated: 头文件=$(find $B/var_$NAME/src/generated -name '*.h' | wc -l) 源文件=$(find $B/var_$NAME/src/generated -name '*.cpp' | wc -l)（v4 基准: 头=$(find $B/src/generated -name '*.h' | wc -l) 源=$(find $B/src/generated -name '*.cpp' | wc -l)）"
command -v clang++ >/dev/null || { echo "FATAL: 无 clang++"; exit 2; }
[ "$(md5sum $W/src/dolby_aidl.cpp | cut -c1-8)" = 515433a6 ] || { echo "FATAL: build/src/src/dolby_aidl.cpp 不是 v4"; exit 2; }
[ "$(md5sum $W/src/dolby_aidl.h | cut -c1-8)" = edd96f41 ] || { echo "FATAL: dolby_aidl.h 不是 edd96f41"; exit 2; }
SL=$SYS/usr/lib/aarch64-linux-android
UNW=NONE_use_libc
BLT=$(find $NDKROOT -name 'libclang_rt.builtins-aarch64-android.a' | head -1)
echo "UNW=$UNW"; echo "BLT=$BLT"; ls $SL/libc++_static.a $SL/libc++abi.a || exit 2
[ -n "$BLT" ] || { echo "FATAL: 缺 libunwind.a 或 builtins"; exit 2; }
INC="-I$W/generated/include -I$W/src -I$W/src/aidl -I$W/external/fwnative/binder_include -I$W/external/fwnative/nativebase_include -I$W/external/core/libutils/include -I$W/external/core/libutils/binder/include -I$W/external/core/include -I$W/external/core/libsystem/include -I$W/external/ndk_headers -I$W/external/libbase/include -I$W/external/logging -I$W/external/libfmq/include -I$W/external/libfmq/base"
# 注意：没有 -I/tmp/ndkpatch/cxx，也没有 -D_LIBCPP_ABI_NAMESPACE —— 用 NDK 默认 libc++ 头(__ndk1)
# EN: Note: no -I/tmp/ndkpatch/cxx, no -D_LIBCPP_ABI_NAMESPACE — uses the NDK default libc++ headers (__ndk1)
CF="--target=aarch64-linux-android$API --sysroot=$SYS -fPIC -O2 -Wno-unused-parameter -Wno-unused-variable -Wno-deprecated-declarations -Wno-unused-function -Wno-invalid-offsetof -Wno-c99-designator"
echo "$CF $INC" | md5sum | cut -c1-12 > $N/flags.stamp.new
if ! cmp -s $N/flags.stamp $N/flags.stamp.new; then echo "编译参数变了/首次：全量"; rm -f $N/obj/*.o; fi
mv -f $N/flags.stamp.new $N/flags.stamp
echo "== [1] 任务清单：以 v4 成功构建的 $B/ndk1/jobs.txt 为准；generated 下的源码改指向变体树；变体树里多出来的 generated/*.cpp 追加"
OLDJ=$B/ndk1/jobs.txt; [ -s $OLDJ ] || { echo "FATAL: 找不到 $OLDJ（v4 静态构建的任务清单）"; exit 3; }
JOBS=$N/jobs.txt; : > $JOBS; DROP=0
while IFS='|' read -r s o; do
  s2=$(echo "$s" | sed "s#^$B/src/#$W/#")
  if [ -f "$s2" ]; then echo "$s2|$N/obj/$(basename $o)" >> $JOBS; else echo "变体树无此源码，丢弃: $s2"; DROP=$((DROP+1)); fi
done < $OLDJ
ADD=0
for p in $(find $W/generated -type f \( -name '*.cpp' -o -name '*.cc' \)); do
  grep -q "^$p|" $JOBS && continue
  on="_data_local_tmp_dolby-aidl_$(echo ${p#$B/var_$NAME/} | tr '/' '_').o"
  echo "$p|$N/obj/$on" >> $JOBS; ADD=$((ADD+1)); echo "变体树新增源码: $p"
done
echo "任务数=$(wc -l < $JOBS) 丢弃=$DROP 新增=$ADD（丢弃/新增数请原样汇报，不要自己判断对错）"
cat > $N/cc1.sh <<EOS
#!/bin/bash
line="\$1"; s="\${line%%|*}"; o="\${line#*|}"
[ -n "\$s" ] && [ -n "\$o" ] && [ "\$s" != "\$o" ] || { echo "COMPILE_FAIL 参数异常: \$line" >> $N/fail.txt; exit 1; }
[ "\$o" -nt "\$s" ] && exit 0
case "\$s" in
 *.c) nice -n 19 clang --target=aarch64-linux-android$API --sysroot=$SYS -fPIC -O2 -w $INC -c "\$s" -o "\$o" ;;
 *)   nice -n 19 clang++ $CF -std=c++20 $INC -c "\$s" -o "\$o" ;;
esac || { echo "COMPILE_FAIL \$s" >> $N/fail.txt; exit 1; }
EOS
rm -f $N/fail.txt $N/cc.log
echo "== [2] 编译 $(date '+%T')（JOBS=2）"
[ -s $JOBS ] || { echo "FATAL: jobs 为空"; exit 3; }
xargs -d '\n' -n 1 -P 2 bash $N/cc1.sh < $JOBS > $N/cc.log 2>&1
grep -E "error:|denied|No such|not found|COMPILE_FAIL|FATAL" $N/cc.log | head -40
if [ -s $N/fail.txt ]; then echo "!! 有编译失败:"; cat $N/fail.txt | head; exit 4; fi
NOBJ=$(ls $N/obj/*.o 2>/dev/null | wc -l); echo "编译完成 $(date '+%T') obj=$NOBJ / 期望 $(wc -l < $JOBS)"
[ "$NOBJ" -eq "$(wc -l < $JOBS)" ] || { echo "FATAL: 目标文件数不符，中止"; tail -20 $N/cc.log; exit 4; }
echo "== [3] 链接（静态 libc++/libc++abi/libunwind；不链 libc++.so/libbase.so；隐藏静态库符号）"
OUT=$V/libdlbdap_aidl_${NAME}_static.so
dolink() {
  rm -f $OUT
  clang++ --target=aarch64-linux-android$API --sysroot=$SYS -fuse-ld=lld -shared -o $OUT \
    $N/obj/*.o -L$LIB -lbinder_ndk -lcutils -llog \
    -Wl,--start-group $SL/libc++_static.a $SL/libc++abi.a $1 $BLT -Wl,--end-group \
    -lc -ldl -lm -nostdlib++ -L/tmp/ndkstub -lgcc \
    -Wl,--no-undefined -Wl,--exclude-libs,ALL -Wl,-z,max-page-size=16384 -Wl,-z,noexecstack -Wl,--build-id=sha1 2>&1 | head -30
}
dolink ""
if [ ! -f $OUT ]; then
  AUNW=$(find $NDKROOT -name libunwind.a | grep -v musl | grep -i android | head -1); [ -n "$AUNW" ] || AUNW=$(find $NDKROOT -name libunwind.a | grep -v musl | head -1)
  echo "!! 不带 libunwind 链接失败，改用 Android 版 libunwind: $AUNW"
  [ -n "$AUNW" ] && dolink "$AUNW"
fi
[ -f $OUT ] || { echo "FATAL: 链接失败"; exit 5; }
echo "== [4] 产物验收"
ls -l $OUT; md5sum $OUT
echo "NEEDED:"; readelf -d $OUT | grep NEEDED
NN=$(readelf -d $OUT | grep -c NEEDED); echo "NEEDED 数=$NN（期望 6: libbinder_ndk liblog libc libm libcutils libdl）"
echo "含 libc++.so/libbase.so: $(readelf -d $OUT | grep -cE 'libc\+\+\.so|libbase\.so')（期望0）"
echo "未定义符号中 NSt3__1: $(nm -D --undefined-only $OUT | grep -c 'St3__1')（期望0）"
echo "定义的 __ndk1 符号数: $(nm -D --defined-only $OUT | grep -c __ndk1) （内部静态 libc++，已 exclude-libs，期望很小）"
echo "无版本(可能未解析)的未定义符号 —— 只应是 libcutils 的 ashmem_/native_handle_："
nm -D --undefined-only $OUT | awk '{print $2}' | grep -v '@' | sort -u | tee $V/undef_unversioned.txt
echo "其中非 ashmem_/native_handle_ 的数量: $(grep -vcE '^(ashmem_|native_handle_)' $V/undef_unversioned.txt)（期望0）"
echo "EffectContext|EffectDap 字符串: $(strings $OUT | grep -cE 'EffectContext|EffectDap')（期望0）"
echo "AELI: $(strings $OUT | grep -c 'v4 engine')"
echo "入口: $(readelf --dyn-syms $OUT | grep -cE ' (createEffect|destroyEffect|queryEffect)$')（期望 ≥3）"
echo "== end $(date '+%F %T')"
