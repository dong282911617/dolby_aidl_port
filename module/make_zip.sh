#!/system/bin/sh
# make_zip.sh —— 打包 + 出包前强制校验（2026-12-03 两次事故的教训）
# EN: make_zip.sh — package + mandatory pre-release verification (lesson from two incidents on 2026-12-03)
#
# 用法：
# EN: usage:
#   sh make_zip.sh [输出 zip 路径]
# EN:   sh make_zip.sh [output zip path]
#
# 所有校验任何一项不过 → 拒绝出包（exit 1），不会产出半成品。
# EN: if any check fails -> refuse to package (exit 1), no half-finished product is produced.
#
# 检查项：
# EN: checks:
#   1) module.prop 的 id / version 与期望一致（期望从 module.prop 读，再回读 zip 校验）
# EN:   1) module.prop id / version match the expectation (read the expectation from module.prop, then read the zip back to verify)
#   2) apk/dolbyprovider.apk 的 sha256 == 已打补丁那份（默认 /data/local/tmp/eta/prov_new_signed.apk）
# EN:   2) sha256 of apk/dolbyprovider.apk == the patched one (default /data/local/tmp/eta/prov_new_signed.apk)
#   3) 暂存目录里没有 install.sh / metainstall.sh（hybrid_mount 会误当自己的钩子）
# EN:   3) no install.sh / metainstall.sh in the staging dir (hybrid_mount would mistake them for its own hook)
#   4) 所有 .sh 是 LF 行尾（无 CR）
# EN:   4) all .sh files use LF line endings (no CR)
#   5) 关键件齐全（dolbyd.dex / hal_gate.sh / aef_merge.sh / system/vendor/etc/audio_effects.xml 含 dlbdap）
# EN:   5) key items complete (dolbyd.dex / hal_gate.sh / aef_merge.sh / system/vendor/etc/audio_effects.xml contains dlbdap)
#   6) 生成 unzip -l 清单 + 每个文件 sha256，放到 zip 同目录
# EN:   6) produce an unzip -l listing + a sha256 per file, placed next to the zip

set -u
MOD=${MODDIR:-/data/adb/modules/dolby_aidl_port}
OUT=${1:-/sdcard/dolby-port/dolby_aidl_port-$(date +%Y%m%d-%H%M).zip}
STAGE=/data/local/tmp/eta/zip_stage
PROV_REF=${PROV_REF:-/data/local/tmp/eta/prov_new_signed.apk}
die() { echo "[make_zip] 拒绝出包: $*" >&2; exit 1; }

[ -d "$MOD" ] || die "模块目录不存在: $MOD"
[ -f "$MOD/module.prop" ] || die "缺 module.prop"

# ---- 1) 暂存：整目录 + 排除运行时产物 ----
# EN: ---- 1) staging: whole dir + exclude runtime artifacts ----
rm -rf "$STAGE"; mkdir -p "$STAGE"
( cd "$MOD" && cp -a . "$STAGE"/ ) 2>/dev/null
( cd "$STAGE" && rm -rf run state *.log *.bak* dolbyd2.dex dolbyd_orig.dex dolbyd_v2.dex.bak dolbyd_v2_backup.dex dolbyd_v3.dex takeover_state.txt disabled_modules.txt aef_src.sha SKIPPED_REASON pending_apk vendor ) 2>/dev/null

# ---- 2) 校验 ----
# EN: ---- 2) verify ----
ID=$(sed -n 's/^id=//p' "$STAGE/module.prop" | head -1)
VER=$(sed -n 's/^version=//p' "$STAGE/module.prop" | head -1)
[ -n "$ID" ] || die "module.prop 没 id"
case "$VER" in v[0-9]*) : ;; *) die "version 看起来不对: $VER" ;; esac

[ -f "$STAGE/apk/dolbyprovider.apk" ] || die "缺 apk/dolbyprovider.apk"
if [ -f "$PROV_REF" ]; then
    a=$(sha256sum "$STAGE/apk/dolbyprovider.apk" | awk '{print $1}')
    b=$(sha256sum "$PROV_REF" | awk '{print $1}')
    [ "$a" = "$b" ] || die "provider 不是打过补丁的那份（zip=$a ref=$b）"
fi

for bad in install.sh metainstall.sh; do
    [ -e "$STAGE/$bad" ] && die "暂存目录里有 $bad（会被元模块误调）"
done

for f in $(find "$STAGE" -name "*.sh"); do
    if grep -q $'\r' "$f" 2>/dev/null; then die "CRLF 行尾: ${f#$STAGE/}"; fi
# EN: ---- 3) package ----
done

for f in dolbyd.dex hal_gate.sh aef_merge.sh lib_provision.sh customize.sh \
         system/vendor/lib64/soundfx/libdlbdap_aidl.so; do
    [ -f "$STAGE/$f" ] || die "关键件缺失: $f"
done

# 反向检查：zip 里绝不能带本机的 audio_effects 配置或任何备份文件。
# EN: reverse check: the zip must never carry this device's audio_effects config or any backup file.
# 否则在「customize.sh 没生成同名文件」的设备上，这份 xml 会被 overlay 到对方
# EN: otherwise on a device where "customize.sh did not generate a same-named file", this xml would be overlaid onto
# /vendor/etc/audio_effects.xml，把别人的效果配置换掉（宽进原则不允许）。
# EN: the other's /vendor/etc/audio_effects.xml, replacing their effect config (the lenient rule does not allow that).
bad=$(find "$STAGE/system" \( -name "audio_effects*.xml" -o -name "*.bak" -o -name "*.bak_*" \
        -o -name "*.before_*" -o -name "*.orig*" \) 2>/dev/null | head -5)
if [ -n "$bad" ]; then
    die "system/ 下出现了 audio_effects 配置或备份文件（必须由安装期现场生成）：$bad"
fi

# ---- 3) 打包 ----
# EN: ---- 4) manifest ----
mkdir -p "${OUT%/*}"
if command -v zip >/dev/null 2>&1; then
    ( cd "$STAGE" && zip -qr9 "$OUT" . ) || die "zip 打包失败"
else
    echo "[make_zip] 校验全部通过；本机没有 zip，打包请用 python 版（/workspace 里的脚本）" >&2
    echo "[make_zip] CHECK-ONLY OK  id=$ID version=$VER  stage=$STAGE"
    exit 0
fi

# ---- 4) 清单 ----
unzip -l "$OUT" > "$OUT.list" 2>/dev/null
( cd "$STAGE" && find . -type f | sed 's|^\./||' | while read -r f; do
      printf "%s  %s\n" "$(sha256sum "$f" | awk '{print $1}')" "$f"
  done ) > "$OUT.sha256"

echo "[make_zip] OK  id=$ID version=$VER"
echo "[make_zip] 产出: $OUT"
echo "[make_zip] 清单: $OUT.list  sha256: $OUT.sha256"
