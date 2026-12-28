#!/bin/bash
# v327_gen_aidl：在 linux 环境里，用 AOSP 公开的"冻结版 aidl_api"重新生成各版本 AIDL NDK 头/源，并用 V4 做还原校验。
# EN: v327 : on Linux, regenerate each version's AIDL NDK headers/sources from AOSP's public "frozen aidl_api", and use V4 for a round-trip verification.
# 只写 dolby-port/v327/ 与 /tmp；不碰手机、不碰 build/src、不碰模块。可中断重跑。
# EN: Only writes dolby-port/v327/ and /tmp; touches no phone, no build/src, no module. Interruptible and re-runnable.
D=/storage/emulated/0/dolby-port; [ -d $D ] || D=/sdcard/dolby-port
X=$D/v327; mkdir -p $X; exec > >(tee -a $X/C327_GEN.txt) 2>&1
echo "== start $(date '+%F %T')"
W=/tmp/v327w; mkdir -p $W; cd $W || exit 2
echo "-- [1] 网络/工具探测"
for h in android.googlesource.com dl.google.com; do printf '%s: ' $h; curl -sS -m 15 -o /dev/null -w '%{http_code}\n' https://$h/ 2>&1 | tail -1; done
command -v git curl unzip python3 | tr '\n' ' '; echo
AIDL=$(command -v aidl)
if [ -z "$AIDL" ]; then
  echo "-- [2] 无 aidl，取 SDK build-tools（只下载官方清单里的 linux 包）"
  curl -sS -m 60 -o repo.xml https://dl.google.com/android/repository/repository2-3.xml || { echo "FATAL: 取不到 repository2-3.xml（环境无外网？）把本文件贴回"; exit 3; }
  # 找 35.0.1 的 linux 包名
  # EN: find the linux package name of 35.0.1
  python3 - <<'PY' > bt.url
import re
t=open('repo.xml',encoding='utf8').read()
for m in re.finditer(r'<remotePackage path="build-tools;35\.0\.1".*?</remotePackage>',t,re.S):
    for u in re.findall(r'<url>([^<]*linux[^<]*)</url>',m.group(0)): print(u)
PY
  U=$(head -1 bt.url); echo "build-tools url: $U"; [ -n "$U" ] || { echo "FATAL: 清单里没找到 build-tools;35.0.1 linux"; exit 3; }
  curl -sS -m 600 -o bt.zip https://dl.google.com/android/repository/$U && unzip -qo bt.zip -d bt || { echo "FATAL: 下载/解压失败"; exit 3; }
  AIDL=$(find bt -name aidl -type f | head -1); chmod +x $AIDL; export LD_LIBRARY_PATH=$(dirname $AIDL)/lib64:$LD_LIBRARY_PATH
fi
echo "AIDL=$AIDL"; $AIDL --version 2>&1 | head -2
echo "-- [3] 取 AOSP 冻结接口（git 稀疏克隆 main，只要 aidl 目录）"
[ -d hi/.git ] || git clone -q --depth 1 --filter=blob:none --sparse https://android.googlesource.com/platform/hardware/interfaces hi || { echo "FATAL: clone hardware/interfaces 失败"; exit 3; }
(cd hi && git sparse-checkout set audio/aidl common/aidl common/fmq/aidl >/dev/null 2>&1; git log -1 --format='hardware/interfaces @ %h %cd')
[ -d sh/.git ] || git clone -q --depth 1 --filter=blob:none --sparse https://android.googlesource.com/platform/system/hardware/interfaces sh || { echo "FATAL: clone system/hardware/interfaces 失败"; exit 3; }
(cd sh && git sparse-checkout set media/aidl >/dev/null 2>&1; git log -1 --format='system/hardware/interfaces @ %h %cd')
E=hi/audio/aidl/aidl_api/android.hardware.audio.effect
echo "effect 已冻结版本目录:"; ls $E
echo "types 已冻结版本目录:"; ls sh/media/aidl/aidl_api/android.media.audio.common.types
lat() { ls $1 | grep -E '^[0-9]+$' | sort -n | tail -1; }   # 其余依赖取最新冻结版
# EN: the other dependencies take the latest frozen version
gen() { # name effN typesM
  n=$1; en=$2; tm=$3; O=$X/gen_$n; rm -rf $O; mkdir -p $O/include
  M="hi/audio/aidl/aidl_api/android.hardware.audio.effect/$en
hi/audio/aidl/aidl_api/android.hardware.audio.common/$(lat hi/audio/aidl/aidl_api/android.hardware.audio.common)
hi/common/aidl/aidl_api/android.hardware.common/$(lat hi/common/aidl/aidl_api/android.hardware.common)
hi/common/fmq/aidl/aidl_api/android.hardware.common.fmq/$(lat hi/common/fmq/aidl/aidl_api/android.hardware.common.fmq)
sh/media/aidl/aidl_api/android.media.audio.common.types/$tm
sh/media/aidl/aidl_api/android.media.audio.eraser.types/$(lat sh/media/aidl/aidl_api/android.media.audio.eraser.types)"
  echo "== gen $n  effect=$en types=$tm"; echo "$M" | sed 's/^/   模块目录: /'
  I=""; SRC=""; for m in $M; do [ -d $m ] || { echo "FATAL: 缺 $m"; return 1; }; I="$I -I $m"; SRC="$SRC $(find $m -name '*.aidl')"; done
  $AIDL --lang=ndk -o $O -h $O/include --structured --stability=vintf --min_sdk_version=31 $I $SRC 2>&1 | tail -5
  echo "   产出: 头=$(find $O -name '*.h' | wc -l) cpp=$(find $O -name '*.cpp' | wc -l)"
}
gen v4 4 4; gen v3 3 4; gen v2 2 3
echo "-- [4] 还原校验：用 V4 生成物对比现役 build/src/generated（忽略 'Using:' 注释行）"
R=$D/build/src/generated; echo "现役: 头=$(find $R -name '*.h' | wc -l) cpp=$(find $R -name '*.cpp' | wc -l)"
echo "文件名差异(仅一侧有):"; diff <(cd $R && find . -type f | sort) <(cd $X/gen_v4 && find . -type f | sort) | head -30
echo "同名文件内容差异数:"; diff -rq -I 'Using:' $R $X/gen_v4 2>/dev/null | grep -c '^Files'
echo "前 10 个差异文件:"; diff -rq -I 'Using:' $R $X/gen_v4 2>/dev/null | grep '^Files' | head -10
echo "-- [5] V2/V3 与 V4 的接口差异（头文件名/大小）"
for v in v3 v2; do echo "$v vs v4: 仅一侧有的文件=$(diff <(cd $X/gen_v4 && find . -type f | sort) <(cd $X/gen_$v && find . -type f | sort) | grep -c '^[<>]')"; done
echo "IEffect.h 方法数: v4=$(grep -c 'ScopedAStatus ' $(find $X/gen_v4 -name IEffect.h)) v3=$(grep -c 'ScopedAStatus ' $(find $X/gen_v3 -name IEffect.h)) v2=$(grep -c 'ScopedAStatus ' $(find $X/gen_v2 -name IEffect.h))"
echo "== end $(date '+%F %T')"
