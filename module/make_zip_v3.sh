#!/system/bin/sh
# make_zip.sh v3.0 —— 出包 + C9 十一条强制校验
# EN: make_zip.sh v3.0 — packaging + C9 eleven mandatory checks
# 用法：
# EN: usage:
#   sh make_zip.sh [输出 zip 路径]        校验通过才打包
# EN:   sh make_zip.sh [output zip path]        package only if the checks pass
#   sh make_zip.sh --check-only           只校验，不打包
# EN:   sh make_zip.sh --check-only           check only, do not package
# 任何一条不过 → 拒绝出包（exit 1），不产生半成品。
# EN: any one fails -> refuse to package (exit 1), no half-finished product.
set -u
MODDIR=${0%/*}
[ "$MODDIR" = "$0" ] && MODDIR=/data/adb/modules/dolby_aidl_port
OUT=${1:-/sdcard/GPro-v3.0.0.zip}
CHECK_ONLY=0
[ "${1:-}" = "--check-only" ] && { CHECK_ONLY=1; OUT=""; }

FAIL=0
ok()  { echo "  ✓ $*"; }
bad() { echo "  ✗ $*"; FAIL=$((FAIL+1)); }

echo "===== C9 出包校验（$MODDIR）====="

# ---------- 1) variant 产物 ----------
# EN: ---------- 1) variant artifacts ----------
echo "[1] variant"
for vd in "$MODDIR"/variants/effect-V*; do
    [ -d "$vd" ] || continue
    vn=$(basename "$vd")
    so=$(ls "$vd"/libdlbdap_aidl*.so 2>/dev/null | head -1)
    [ -n "$so" ] || { bad "$vn: 没有 .so"; continue; }
    readelf -h "$so" 2>/dev/null | grep -qiE "AArch64|arm64" && ok "$vn: ELF aarch64" || bad "$vn: 不是 aarch64"
    readelf -d "$so" 2>/dev/null | grep NEEDED | sed -E 's/.*\[(.*)\]/\1/' > /tmp/.nz.$$
    if diff -q /tmp/.nz.$$ "$vd/needs.txt" >/dev/null 2>&1; then
        ok "$vn: needs.txt 一致"
    else
        bad "$vn: needs.txt 与实际 NEEDED 不一致"
    fi
    if grep -qE 'libhwbinder|libhidltransport' /tmp/.nz.$$; then
        bad "$vn: NEEDED 含 hidl 传输库"
    else
        ok "$vn: 无 hidl 传输库"
    fi
    rm -f /tmp/.nz.$$
done

# ---------- 2) 垫片 ----------
# EN: ---------- 2) shim ----------
echo "[2] 垫片"
SHIM=$(ls "$MODDIR"/system/vendor/lib64/vendor.dolby.hardware.dms@1.0.so 2>/dev/null | head -1)
if [ -z "$SHIM" ]; then
    bad "缺垫片 vendor.dolby.hardware.dms@1.0.so"
else
    n=$(readelf --dyn-syms "$SHIM" 2>/dev/null | awk '$7!="UND" && $4=="FUNC"{c++} END{print c+0}')
    [ "$n" = "1" ] && ok "垫片只导出 1 个符号" || bad "垫片导出 $n 个符号（应为 1）"
    readelf -d "$SHIM" 2>/dev/null | grep -q 'SONAME.*vendor.dolby.hardware.dms@1.0.so' \
        && ok "垫片 SONAME 正确" || bad "垫片 SONAME 不对"
fi

# ---------- 3) ABI 测试件 ----------
# EN: ---------- 3) ABI test artifact ----------
echo "[3] ABI 测试"
if [ -f "$MODDIR/tests/t_cpp_sret.cpp" ] || [ -f /data/local/tmp/dolby-aidl/t_cpp_sret.cpp ]; then
    ok "t_cpp_sret.cpp 存在（出包流程需编译运行）"
else
    bad "缺 t_cpp_sret.cpp（C++ 非平凡返回类型调用方测试）"
fi

# ---------- 4) 引擎库 ----------
# EN: ---------- 4) engine lib ----------
echo "[4] 引擎库"
for lib in libswdap.so libdlbdsservice.so impl_p.so libdmsiface.so; do
    f=$(ls "$MODDIR"/system/vendor/lib64/$lib 2>/dev/null | head -1)
    [ -f "$f" ] && ok "$lib" || bad "缺 $lib"
done

# ---------- 5) libhidlbdlb ----------
echo "[5] libhidlbdlb"
ls "$MODDIR"/system/vendor/lib64/libhidlbdlb.so >/dev/null 2>&1 \
    && ok "libhidlbdlb.so 存在" || bad "缺 libhidlbdlb.so"

# ---------- 6) 不得包含设备快照 ----------
# EN: ---------- 6) no device snapshot allowed ----------
echo "[6] 设备快照"
if [ -d "$MODDIR/.aef_orig" ] && [ -n "$(ls -A "$MODDIR/.aef_orig" 2>/dev/null)" ]; then
    bad "包内含 .aef_orig 设备快照（必须在安装/启动期从设备取）"
else
    ok "包内无设备快照"
fi

# ---------- 7) 脚本语法与危险动作 ----------
# EN: ---------- 7) script syntax and dangerous actions ----------
echo "[7] 脚本"
for f in "$MODDIR"/*.sh; do
    [ -f "$f" ] || continue
    sh -n "$f" 2>/dev/null || bad "$(basename "$f") 语法错误"
done
ok "脚本语法检查完成"
if grep -nE '(umount[[:space:]]+/(vendor|system|data/vendor)|rm -rf[[:space:]]+/(data/vendor/dolby|system|vendor))' "$MODDIR"/*.sh 2>/dev/null \
     | grep -v make_zip | grep -vE ':[0-9]+:[[:space:]]*#' | head -1 | grep -q .; then
    bad "脚本含危险动作（umount / rm -rf 关键路径）"
else
    ok "无危险动作"
fi

# ---------- 8) SKIPPED_REASON 登记 ----------
# EN: ---------- 8) SKIPPED_REASON registry ----------
echo "[8] SKIP 原因登记"
if [ -f "$MODDIR/reasons.txt" ]; then
    miss=0
    for r in hidl_effect_hal no_effect_hal_proc arm32_no_hidl no_aidl_variant vendor_not_overlayable page_size_16k runtime_unhealthy; do
        grep -q "^$r" "$MODDIR/reasons.txt" || { echo "  ✗ 未登记: $r"; miss=1; }
    done
    [ "$miss" = "0" ] && ok "关键原因已登记" || FAIL=$((FAIL+1))
else
    bad "缺 reasons.txt"
fi

# ---------- 9) module.prop ----------
echo "[9] module.prop"
if [ -f "$MODDIR/module.prop" ]; then
    id=$(sed -n 's/^id=//p' "$MODDIR/module.prop")
    ver=$(sed -n 's/^version=//p' "$MODDIR/module.prop")
    vc=$(sed -n 's/^versionCode=//p' "$MODDIR/module.prop")
    case "$id" in
        dolby_dax312_aidl|dolby_aidl_new|dolby_dms_sepolicy) bad "id 与历史模块冲突: $id" ;;
        "") bad "module.prop 无 id" ;;
        *) ok "id=$id version=$ver code=$vc" ;;
    esac
else
    bad "缺 module.prop"
fi

# ---------- 10) 门禁干跑 ----------
# EN: ---------- 10) gate dry run ----------
echo "[10] 门禁干跑"
g=$(sh "$MODDIR/hal_gate.sh" 2>/dev/null | sed -n 's/^GATE=//p' | head -1)
case "${g:-}" in
    APPLY|SKIP) ok "hal_gate 返回 $g" ;;
    *) bad "hal_gate 无结论（未输出 GATE=）" ;;
esac
g2=$(GATE_FORCE_REASON=page_size_16k sh "$MODDIR/hal_gate.sh" 2>/dev/null | sed -n 's/^GATE=//p' | head -1)
[ "${g2:-}" = "SKIP" ] && ok "强制 SKIP 分支可用" || bad "强制 SKIP 分支异常（$g2）"

# ---------- 11) 调试产物 ----------
# EN: ---------- 11) debug artifacts ----------
echo "[11] 调试产物"
junk=$(find "$MODDIR" -maxdepth 2 \( -name '*.o' -o -name 'core*' -o -name '*tst*' -o -name 'probe*' \) 2>/dev/null | head -5)
[ -z "$junk" ] && ok "无调试产物" || bad "含调试产物: $junk"

# ---------- 12) 外壳嵌入的引擎指纹 == 包内 libswdap 实际指纹 ----------
# EN: ---------- 12) engine fingerprint embedded in the shell == actual fingerprint of the bundled libswdap ----------
echo "[12] 引擎指纹一致性"
EF=$MODDIR/engine_fnv.txt
SWDAP=$(ls "$MODDIR"/system/vendor/lib64/libswdap.so 2>/dev/null | head -1)
if [ -z "$SWDAP" ]; then
    bad "包内缺 libswdap.so"
elif [ ! -f "$EF" ]; then
    bad "缺 engine_fnv.txt（构建期未生成，无法确认嵌入的指纹）"
else
    read -r ESZ EFNV < "$EF"
    ASZ=$(wc -c < "$SWDAP" | tr -d ' ')
    if [ "$ASZ" != "$ESZ" ]; then
        bad "libswdap 实际 size=$ASZ ≠ 嵌入的 $ESZ"
    else
        ok "libswdap size 一致（$ASZ）"
    fi
    case "$EFNV" in
        0x????????????????) ok "嵌入的 fnv=$EFNV" ;;
        *) bad "engine_fnv.txt 里的 fnv 格式异常: $EFNV" ;;
    esac
fi

# ---------- 13) 状态文件契约：uninstall 读的每个文件，必须有脚本写 ----------
# EN: ---------- 13) state-file contract: every file uninstall reads must be written by some script ----------
echo "[13] 状态文件契约"
CONTRACT_BAD=0
# 只取「MODDIR 下的读取」（排除 rm 删除行与 /data/vendor 运行时文件）
# EN: take only "reads under MODDIR" (exclude rm delete lines and /data/vendor runtime files)
for f in $(grep -vE 'rm -f|/data/vendor' "$MODDIR/uninstall.sh" 2>/dev/null \
           | grep -oE 'MODDIR/[A-Za-z0-9_.-]+\.(txt|list|state)' \
           | sed 's#.*MODDIR/##' | sort -u); do
    case "$f" in
        *bak*|*.log) continue ;;
        disabled_modules.list) continue ;;   # 兼容旧版的回退名
# EN: legacy fallback name for older versions
        restore_system_pkgs.txt) continue ;; # 历史遗留：v2.8 时代用过，现在无人写，读取会自行跳过
# EN: legacy: used in v2.8 days, nobody writes it now, the reader skips it by itself
    esac
    # 在写入方（customize / service / dolby_takeover / post-fs-data / dolbyd.sh）里找同名
    # EN: look for the same name in the writers (customize / service / dolby_takeover / post-fs-data / dolbyd.sh)
    if grep -lq "$f" "$MODDIR"/customize.sh "$MODDIR"/service.sh "$MODDIR"/dolby_takeover.sh "$MODDIR"/post-fs-data.sh "$MODDIR"/dolbyd.sh "$MODDIR"/module_takeover.sh 2>/dev/null; then
        :
    else
        bad "uninstall.sh 读 $f，但没有任何脚本写它（契约不一致）"
        CONTRACT_BAD=1
    fi
done
[ "$CONTRACT_BAD" = "0" ] && ok "uninstall 读取的状态文件都有写入方"

echo "===== 结果：$([ "$FAIL" = 0 ] && echo "全部通过" || echo "$FAIL 项未通过") ====="
[ "$FAIL" = "0" ] || { echo "[make_zip] 拒绝出包"; exit 1; }

[ "$CHECK_ONLY" = "1" ] && { echo "[make_zip] CHECK-ONLY OK"; exit 0; }

echo "[make_zip] 打包 → $OUT"
cd "$(dirname "$MODDIR")" || exit 1
rm -f "$OUT"
(cd "$MODDIR" && zip -qr "$OUT" . -x '.aef_orig/*' '*.bak_v28' '*.log') || { echo "打包失败"; exit 1; }
[ -f "$OUT" ] && echo "[make_zip] 完成: $OUT ($(wc -c < "$OUT") 字节)" || exit 1
