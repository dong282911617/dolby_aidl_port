#!/usr/bin/env bash
# apply_patch.sh —— 对使用者自备的原厂 daxService.apk 应用「去 HIDL」补丁
# EN: apply_patch.sh — apply the "de-HIDL" patch to the user's own stock daxService.apk
#
# 用法:
# EN: Usage:
#   bash apply_patch.sh <原厂daxService.apk> <输出apk>
# EN:    bash apply_patch.sh <stock daxService.apk> <output apk>
#
# 需要: python3（标准库）、baksmali / smali（2.5.2 已验证；均须在 PATH 中，或用
# EN: Requires: python3 (stdlib), baksmali / smali (2.5.2 verified; both must be in PATH, or specify with
#       BAKSMALI=... SMALI=... 指定）、GNU patch（一般系统自带）
# EN:        BAKSMALI=... SMALI=...), GNU patch (usually present)
#
# 做的事:
# EN: What it does:
#   1) 校验原厂 APK 的 manifest 里有 com.dolby.daxservice，versionCode 是 50100
# EN:    1) verify the stock APK manifest has com.dolby.daxservice, versionCode is 50100
#   2) baksmali 解开 classes.dex -> 删除 smali_del.txt 里 8 个 HIDL 相关 smali
# EN:    2) baksmali to unpack classes.dex -> delete the 8 HIDL-related smali files listed in smali_del.txt
#      -> 用 patch 命令把 daxservice.diff 打到 DaxService.smali 上
# EN:       -> apply daxservice.diff to DaxService.smali with the patch command
#      -> 校验打完补丁后的 DaxService.smali 的 sha256（预期 30797cb8…，见 EXPECT_SHA）
# EN:       -> verify the sha256 of the patched DaxService.smali (expected 30797cb8..., see EXPECT_SHA)
#   3) smali 回编 dex（出错就停，绝不吞错误）
# EN:    3) smali to recompile the dex (stop on error, never swallow errors)
#   4) 重打 APK，并把 AndroidManifest.xml 的 2 个属性按名改掉：
# EN:    4) repack the APK and change 2 attributes of AndroidManifest.xml by name:
#      versionCode 50100 -> 50107；application persistent 0xFFFFFFFF -> 1
# EN:       versionCode 50100 -> 50107; application persistent 0xFFFFFFFF -> 1
#      （按属性名解析，不写死偏移；每个属性必须恰好命中 1 处，否则报错）
# EN:       (resolve by attribute name, never hard-code offsets; each attribute must match exactly 1 place, otherwise error)
#   5) 不签名 —— 使用者用 apksigner 自己签
# EN:    5) no signing — the user signs with apksigner
#
# 说明: 本目录只放「补丁文件」（daxservice.diff + smali_del.txt），不放整份 smali。
# EN: Note: this dir only holds the "patch files" (daxservice.diff + smali_del.txt), not the whole smali.
set -euo pipefail
ORIG=$(realpath "${1:?用法: bash apply_patch.sh <原厂daxService.apk> <输出apk>}")
OUT=$(realpath -m "${2:?用法: bash apply_patch.sh <原厂daxService.apk> <输出apk>}")
HERE=$(cd "$(dirname "$0")" && pwd)
BAKSMALI=${BAKSMALI:-baksmali}
SMALI=${SMALI:-smali}
# 打完补丁后 DaxService.smali 的预期 sha256（baksmali 2.5.2 输出 + daxservice.diff 的结果）
# EN: expected sha256 of DaxService.smali after the patch (baksmali 2.5.2 output + daxservice.diff result)
EXPECT_SHA=${EXPECT_SHA:-30797cb8e5f3bd1a5a97cf1f5b5b2037c779c4c5dc2f281c6bcf3651fcad9886}
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

echo "== 1) 校验原厂 APK"
echo "  md5: $(md5sum "$ORIG")"
python3 - "$ORIG" <<'PY'
import sys, zipfile
z = zipfile.ZipFile(sys.argv[1])
for n in ('AndroidManifest.xml', 'classes.dex'):
    assert n in z.namelist(), '缺少 ' + n
m = z.read('AndroidManifest.xml')
u16 = lambda s: s.encode('utf-16le')
assert (u16('com.dolby.daxservice') in m) or (b'com.dolby.daxservice' in m), '不是 daxService 的 manifest'
print('  manifest 大小', len(m))
PY

echo "== 2) baksmali 解包 + 打补丁"
unzip -o -q "$ORIG" classes.dex -d "$WORK/unz"
"$BAKSMALI" d -o "$WORK/smali" "$WORK/unz/classes.dex"

while IFS= read -r rel; do
  [ -n "$rel" ] || continue
  if [ -f "$WORK/smali/$rel" ]; then
    rm -f "$WORK/smali/$rel"
    echo "  删除 $rel"
  else
    echo "  [跳过] 原厂没有 $rel"
  fi
done < "$HERE/smali_del.txt"

cd "$WORK/smali"
patch -p1 --no-backup-if-mismatch < "$HERE/daxservice.diff"
GOT=$(sha256sum com/dolby/daxservice/DaxService.smali | awk '{print $1}')
echo "  补丁后 DaxService.smali sha256 = $GOT"
if [ "$GOT" != "$EXPECT_SHA" ]; then
  echo "  !! sha256 与预期不符（baksmali 版本不同会这样）。"
  echo "     预期 $EXPECT_SHA"
  echo "     若你也用 baksmali/smali 2.5.2 仍不符，请停下来报告，不要继续打包。"
  exit 4
fi
cd "$HERE"

# 2b) 看门狗广播权限串修正（v3.9.9）：原厂 AudioServerWatchDog 发 audio_server_restarted 时要求接收方持有
#     com.dolby.permission.DAXSERVICE，但该权限在本机无人声明（daxservice 自己声明并持有的是 dolby.permission.DAXSERVICE），
#     广播被系统静默丢弃，原厂的"audioserver 重启后重建 DAP"从未执行。这里把权限串改成 daxservice 自己声明的那个。
#     必须恰好命中 1 处，否则报错停下。
# EN: 2b) watchdog broadcast permission fix (v3.9.9): the stock AudioServerWatchDog sends audio_server_restarted requiring receivers to hold
# EN:     com.dolby.permission.DAXSERVICE, but nobody declares it on the device (daxservice declares and holds dolby.permission.DAXSERVICE),
# EN:     so the system silently drops the broadcast and the stock "rebuild DAP after audioserver restart" never runs. Change the string to the one daxservice declares.
# EN:     Must match exactly 1 place, otherwise stop with an error.
echo "== 2b) 修正看门狗广播权限串"
python3 - "$WORK/smali/com/dolby/daxservice/AudioServerWatchDog.smali" <<'PY'
import sys
p = sys.argv[1]
t = open(p, encoding='utf-8').read()
old = '"com.dolby.permission.DAXSERVICE"'
new = '"dolby.permission.DAXSERVICE"'
n = t.count(old)
assert n == 1, '期望恰好 1 处 %s，实际 %d 处' % (old, n)
open(p, 'w', encoding='utf-8').write(t.replace(old, new))
print('  AudioServerWatchDog.smali: %s -> %s' % (old, new))
PY

echo "== 3) smali 回编 dex（不吞错误）"
"$SMALI" a -o "$WORK/classes.dex" "$WORK/smali"

echo "== 4) 重打 APK + 按属性名改 manifest"
python3 - "$ORIG" "$OUT" "$WORK/classes.dex" <<'PY'
import sys, zipfile, struct

src, out, dexpath = sys.argv[1], sys.argv[2], sys.argv[3]
zin = zipfile.ZipFile(src)
m = bytearray(zin.read('AndroidManifest.xml'))

# --- 轻量 AXML 解析：只为了按属性名定位 (dtype, data) 的偏移 ---
def u16(s, o): return struct.unpack_from('<H', m, o)[0]
def u32(s, o): return struct.unpack_from('<I', m, o)[0]

hdr_size = u16(0, 2)
sp_pos = hdr_size
assert u16(0, sp_pos) == 1, 'manifest 不是 AXML（没有 string pool）'
sp_size = u32(0, sp_pos + 4); sp_count = u32(0, sp_pos + 8)
flags = u32(0, sp_pos + 16); str_start = u32(0, sp_pos + 20)
utf8 = bool(flags & 0x100)
offs = [u32(0, sp_pos + 28 + 4*i) for i in range(sp_count)]
def rstr(i):
    if i < 0 or i >= len(offs): return None
    p = sp_pos + str_start + offs[i]
    if utf8:
        n = m[p]; p += 1
        if n & 0x80: p += 1
        n2 = m[p]; p += 1
        if n2 & 0x80: p += 1
        return bytes(m[p:p+n2]).decode('utf-8', 'ignore')
    n = struct.unpack_from('<H', m, p)[0]; p += 2
    if n & 0x8000:
        n = ((n & 0x7fff) << 16) | struct.unpack_from('<H', m, p)[0]; p += 2
    return bytes(m[p:p+2*n]).decode('utf-16le', 'ignore')

hits = {'versionCode': [], 'persistent': []}
pos = sp_pos + sp_size
while pos + 8 <= len(m):
    ctype, chdr, csize = struct.unpack_from('<HHI', m, pos)
    if csize == 0 or pos + csize > len(m): break
    if ctype == 0x0102:  # START_TAG
        ext = pos + chdr
        ns, name, a_start, a_size, a_count = struct.unpack_from('<IIHHH', m, ext)
        apos = ext + a_start
        a_step = a_size or 20
        for _ in range(a_count):
            a_name = struct.unpack_from('<I', m, apos + 4)[0]
            if a_step >= 20:
                a_dtype = m[apos + 15]; a_data = struct.unpack_from('<I', m, apos + 16)[0]; doff = apos + 16
            else:
                a_dtype = m[apos + 11]; a_data = struct.unpack_from('<I', m, apos + 12)[0]; doff = apos + 12
            nm = rstr(a_name)
            if nm in hits:
                hits[nm].append((doff, a_dtype, a_data))
            apos += a_step
    pos += csize

# 断言：每个属性必须恰好 1 处
for k in ('versionCode', 'persistent'):
    if len(hits[k]) != 1:
        raise SystemExit(f'!! {k} 命中 {len(hits[k])} 处（要求恰好 1 处），拒绝修改')
    print(f'  {k}: {hits[k]}')
vc_pos, vc_dt, vc_val = hits['versionCode'][0]
pe_pos, pe_dt, pe_val = hits['persistent'][0]
print(f'  versionCode 现 {vc_val} (dtype {vc_dt:#x}) -> 50107')
print(f'  persistent  现 {pe_val:#x} (dtype {pe_dt:#x}) -> 1')
if vc_val != 50100:
    raise SystemExit(f'!! versionCode 不是 50100（是 {vc_val}），可能不是原厂 1.0.6')
struct.pack_into('<I', m, vc_pos, 50107)
struct.pack_into('<I', m, pe_pos, 1)

zo = zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED)
for it in zin.infolist():
    buf = zin.read(it.filename)
    if it.filename == 'AndroidManifest.xml':
        buf = bytes(m)
    elif it.filename == 'classes.dex':
        buf = open(dexpath, 'rb').read()
    zi = zipfile.ZipInfo(it.filename, it.date_time)
    zi.external_attr = it.external_attr
    zo.writestr(zi, buf)
zo.close()
print('  打包完成（未签名）:', out)
PY

echo "== 5) 下一步：请用你自己的 key 签名"
echo "   apksigner sign --ks <你的.jks> --ks-pass pass:<口令> --out <签名后.apk> \"$OUT\""
echo "   （仓库不提供任何密钥，请用你自己的密钥签名）"
