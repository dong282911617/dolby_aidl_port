#!/bin/bash
# v324_s4_pack_final：用 cand2 包 + 新编的 V2/V3 变体，组装 v4 终版包。linux 环境运行。不碰手机、不碰活动目录。
# EN: v324_s4_pack_final: assemble the v4 final package from the cand2 package + newly built V2/V3 variants. Runs on Linux. Does not touch the phone or the active dir.
# 用法：bash v324_s4_pack_final.sh <cand2包路径> <v2.so路径> <v3.so路径>
# EN: Usage: bash v324_s4_pack_final.sh <cand2 package path> <v2.so path> <v3.so path>
set -e
C2=$1; V2=$2; V3=$3
D=/storage/emulated/0/dolby-port; [ -d $D ] || D=/sdcard/dolby-port
[ -f "$C2" ] && [ -f "$V2" ] && [ -f "$V3" ] || { echo "用法: bash v324_s4_pack_final.sh cand2.zip v2.so v3.so"; exit 2; }
[ "$(md5sum "$C2" | cut -c1-32)" = dac1d577f18e5cf7fa9b9fb6898273f2 ] || { echo "FATAL: 不是 cand2 包(md5 应为 dac1d577f18e5cf7fa9b9fb6898273f2)"; exit 2; }
W=/workspace/v324_pack; rm -rf $W; mkdir -p $W/z; cd $W/z; unzip -q "$C2"
cp "$V2" variants/effect-V2_types-V3/libdlbdap_aidl_v2.so
cp "$V3" variants/effect-V3_types-V4/libdlbdap_aidl_v3.so
python3 - <<'PY'
import sys
for n,d in (("v2","effect-V2_types-V3"),("v3","effect-V3_types-V4")):
    b=open(f"variants/{d}/libdlbdap_aidl_{n}.so","rb").read()
    a=b"/data/vendor/dolby"; g=b"/data/vendor/gprod"; assert len(a)==len(g)
    c=b.count(a); print(n,"出现 /data/vendor/dolby 次数=",c); assert c>0, "变体里没有 /data/vendor/dolby 字符串，iso 变体无法同长度替换，停手汇报"
    open(f"iso/variants/{d}/libdlbdap_aidl_{n}.so","wb").write(b.replace(a,g))
    assert open(f"iso/variants/{d}/libdlbdap_aidl_{n}.so","rb").read().count(a)==0
PY
sed -i 's/^version=.*/version=v3.9.8-v4final/; s/^versionCode=.*/versionCode=30822/' module.prop
printf '\nv4final：仅替换 V2/V3 变体为 v4 源码重编版(静态 __ndk1、6 个 NEEDED)；V4 变体与安装脚本和 cand2 字节相同。V2/V3 变体仅构建级验证，未在对应 HAL 版本的机器上实测。\n' >> README.txt
OUTZ=$D/v324/dolby_aidl_port_v3.9.8_V4FINAL_$(date +%Y%m%d).zip; mkdir -p $D/v324; rm -f $OUTZ
if command -v zip >/dev/null; then zip -qr -X $OUTZ . ; else python3 -m zipfile -c $OUTZ $(ls -A); fi
echo "== 自检"; unzip -tq $OUTZ | tail -1; md5sum $OUTZ; ls -l $OUTZ
echo "与 cand2 的差异文件(应只有 README.txt module.prop 与 4 个 V2/V3 .so):"
mkdir -p $W/c2 && cd $W/c2 && unzip -q "$C2" && cd $W && diff -rq c2 z | sed 's#^#  #'
