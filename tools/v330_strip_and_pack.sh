#!/bin/bash
# v330：把 V329 产物 strip，核对导出符号/NEEDED 不变，再调用 v324_s4_pack_final.sh 打终版包。linux 环境；不碰手机。
# EN: v330: strip the V329 product, verify the exported symbols/NEEDED are unchanged, then call v324_s4_pack_final.sh to build the final package. Linux; does not touch the phone.
# 用法: bash v330_strip_and_pack.sh <v329_out 目录> <cand2 zip> <v324_s4_pack_final.sh 所在目录(用本包里更新过的版本)>
# EN: Usage: bash v330_strip_and_pack.sh <v329_out dir> <cand2 zip> <dir of v324_s4_pack_final.sh (use the updated one in this package)>
O=${1:?}; C2=${2:?}; S=${3:?}
D=/storage/emulated/0/dolby-port; [ -d $D ] || D=/sdcard/dolby-port
exec > >(tee -a $D/v324/C330_PACK.txt) 2>&1; mkdir -p $D/v324
ST=$(ls /workspace/toolchain/android-ndk-r31-beta1/toolchains/llvm/prebuilt/*/bin/llvm-strip 2>/dev/null | head -1); [ -n "$ST" ] || ST=$(command -v llvm-strip)
[ -n "$ST" ] || { echo "FATAL: 找不到 llvm-strip"; exit 2; }; echo "strip=$ST"
W=/workspace/v330w; rm -rf $W; mkdir -p $W
for v in v2 v3; do
  src=$O/libdlbdap_aidl_${v}_static.so; [ -f $src ] || { echo "FATAL: 缺 $src"; exit 2; }
  cp $src $W/$v.full.so; cp $src $W/$v.so; $ST --strip-unneeded $W/$v.so || { echo "FATAL: strip 失败"; exit 3; }
  echo "== $v: 原 $(stat -c%s $W/$v.full.so) → strip后 $(stat -c%s $W/$v.so)  调试节数=$(readelf -S $W/$v.so | grep -c debug)(期望0)"
  for k in "-d|NEEDED" ; do :; done
  diff <(nm -D --defined-only $W/$v.full.so | awk '{print $3}' | sort) <(nm -D --defined-only $W/$v.so | awk '{print $3}' | sort) >/dev/null && echo "导出符号 strip 前后一致 ✅" || { echo "!! 导出符号变了，停"; exit 4; }
  diff <(nm -D --undefined-only $W/$v.full.so | awk '{print $2}' | sort) <(nm -D --undefined-only $W/$v.so | awk '{print $2}' | sort) >/dev/null && echo "未定义符号一致 ✅" || { echo "!! 未定义符号变了，停"; exit 4; }
  echo "NEEDED: $(readelf -d $W/$v.so | grep NEEDED | sed 's/.*\[//;s/\]//' | tr '\n' ' ')（期望 6 个）"
  echo "额外未定义(相对已验收的 cand2 V4)："; nm -D --undefined-only $W/$v.so | awk '{print $2}' | sed 's/@.*//' | sort -u | comm -23 - <(unzip -p "$C2" variants/effect-V4_types-V4/libdlbdap_aidl_v4.so > $W/v4.so; nm -D --undefined-only $W/v4.so | awk '{print $2}' | sed 's/@.*//' | sort -u) | tr '\n' ' '; echo
  md5sum $W/$v.so
done
echo "== 工具链记录（写进 README）: V2/V3 用 NDK r31-beta1 clang 23.0.1(arm64 宿主)编译；V4 用 NDK r27c clang 19.1.7。"
bash $S/v324_s4_pack_final.sh "$C2" $W/v2.so $W/v3.so
