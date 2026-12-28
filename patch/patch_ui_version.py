#!/usr/bin/env python3
# patch_ui_version.py —— 按属性名修改 APK 的 AndroidManifest.xml（AXML）里的
# EN: # patch_ui_version.py — edit an APK's AndroidManifest.xml (AXML) by attribute name:
#                        versionCode / persistent，不写死偏移量。
# EN: #                        versionCode / persistent, no hard-coded offsets.
#
# 用法:
# EN: # usage:
#   python3 patch_ui_version.py <输入.apk> <输出.apk> --version 5011152 [--persistent 1]
# EN: #   python3 patch_ui_version.py <in.apk> <out.apk> --version 5011152 [--persistent 1]
#   python3 patch_ui_version.py <输入.apk> <输出.apk> --check
# EN: #   python3 patch_ui_version.py <in.apk> <out.apk> --check
#
# 规则（与 the reviewer V368 要求一致）：
# EN: # rules (matching the reviewer V368 request):
#   · 只改 attribute 的 data 4 字节，不动字符串池/资源表。
# EN: #   - only the attribute's data 4 bytes are changed, the string pool / resource table are untouched.
#   · 每个要改的属性必须**恰好命中 1 处**，命中 0 处或 >1 处 → 报错停，不写输出。
# EN: #   - each attribute to change must match **exactly 1 place**; 0 or >1 matches -> stop with error, write no output.
#   · 只修改 manifest 里对应 attribute 的 data；其余 zip 条目原样复制。
# EN: #   - only the matching attribute's data in the manifest is modified; all other zip entries copied as is.
#   · 不签名（使用者自己 apksigner）。
# EN: #   - no signing (the user runs apksigner).
#
# 已验证：原厂 1.0.6 MotoDolbyV3.apk 的 manifest: versionCode 5011149 -> 5011152，
# EN: # verified: the stock 1.0.6 MotoDolbyV3.apk manifest: versionCode 5011149 -> 5011152,
#         persistent 0xFFFFFFFF -> 1，结果与 v4final 的 dolbyui_update.apk 的
# EN: #         persistent 0xFFFFFFFF -> 1, the result is byte-identical to the AndroidManifest.xml of v4final's
#         AndroidManifest.xml 逐字节相同（见 V368 报告）。
# EN: #         dolbyui_update.apk (see V368 report).
import sys, zipfile, struct, argparse

def parse_strings(m):
    """AXML string pool -> (sp_pos, sp_size, utf8, offs)"""
    sp = struct.unpack_from('<H', m, 2)[0]
    if struct.unpack_from('<H', m, sp)[0] != 1:
        raise SystemExit('manifest 不是 AXML（没有 string pool）')
    sp_size = struct.unpack_from('<I', m, sp + 4)[0]
    sp_count = struct.unpack_from('<I', m, sp + 8)[0]
    flags = struct.unpack_from('<I', m, sp + 16)[0]
    str_start = struct.unpack_from('<I', m, sp + 20)[0]
    offs = [struct.unpack_from('<I', m, sp + 28 + 4 * i)[0] for i in range(sp_count)]
    return sp, sp_size, bool(flags & 0x100), str_start, offs

def read_str(m, sp, str_start, offs, utf8, idx):
    if idx < 0 or idx >= len(offs):
        return None
    p = sp + str_start + offs[idx]
    if utf8:
        n = m[p]; p += 1
        if n & 0x80: p += 1
        n2 = m[p]; p += 1
        if n2 & 0x80: p += 1
        return bytes(m[p:p + n2]).decode('utf-8', 'ignore')
    n = struct.unpack_from('<H', m, p)[0]; p += 2
    if n & 0x8000:
        n = ((n & 0x7fff) << 16) | struct.unpack_from('<H', m, p)[0]; p += 2
    return bytes(m[p:p + 2 * n]).decode('utf-16le', 'ignore')

def find_attrs(m, names):
    """返回 {name: [(data_offset, dtype, data), ...]}，按名全量扫（不写死偏移）"""
    sp, sp_size, utf8, str_start, offs = parse_strings(m)
    hits = {n: [] for n in names}
    pos = sp + sp_size
    while pos + 8 <= len(m):
        ctype, chdr, csize = struct.unpack_from('<HHI', m, pos)
        if csize == 0 or pos + csize > len(m):
            break
        if ctype == 0x0102:  # START_TAG
            ext = pos + chdr
            ns, name = struct.unpack_from('<II', m, ext)
            a_start, a_size, a_count = struct.unpack_from('<HHH', m, ext + 8)
            apos = ext + a_start
            # AXML attribute 本机实测为 20 字节步长：ns@0 name@4 (skip 7) dtype@15 data@16
            # EN: # AXML attribute is 20-byte stride on this device: ns@0 name@4 (skip 7) dtype@15 data@16
            # （标准 16 字节布局的 dtype@11 data@12 也兼容：按 a_size 步长读 name/dtype/data 位置）
            # EN: # (the standard 16-byte layout dtype@11 data@12 is also supported: read name/dtype/data positions by the a_size stride)
            a_step = a_size or 20
            for _ in range(a_count):
                a_name = struct.unpack_from('<I', m, apos + 4)[0]
                if a_step >= 20:
                    a_dtype = m[apos + 15]
                    a_data = struct.unpack_from('<I', m, apos + 16)[0]
                    doff = apos + 16
                else:
                    a_dtype = m[apos + 11]
                    a_data = struct.unpack_from('<I', m, apos + 12)[0]
                    doff = apos + 12
                nm = read_str(m, sp, str_start, offs, utf8, a_name)
                if nm in hits:
                    hits[nm].append((doff, a_dtype, a_data))
                apos += a_step
        pos += csize
    return hits

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src'); ap.add_argument('dst')
    ap.add_argument('--version', type=int, default=None, help='要写入的 versionCode')
    ap.add_argument('--persistent', type=int, default=None, help='要写入的 persistent 值（1 或 0）')
    ap.add_argument('--check', action='store_true', help='只打印现状，不写输出')
    a = ap.parse_args()

    zin = zipfile.ZipFile(a.src)
    m = bytearray(zin.read('AndroidManifest.xml'))
    want = {}
    if a.version is not None: want['versionCode'] = a.version
    if a.persistent is not None: want['persistent'] = a.persistent
    hits = find_attrs(m, set(want) | {'versionCode', 'persistent'})
    for k, v in hits.items():
        for (off, dt, dv) in v:
            print(f'  {k}: dtype={dt:#x} data={dv} (0x{dv:x}) @ {off}')
    if a.check:
        return
    for k, val in want.items():
        h = hits[k]
        if len(h) != 1:
            raise SystemExit(f'!! {k} 命中 {len(h)} 处（必须恰好 1 处）→ 拒绝修改')
        off, dt, dv = h[0]
        struct.pack_into('<I', m, off, val)

    zo = zipfile.ZipFile(a.dst, 'w', zipfile.ZIP_DEFLATED)
    for it in zin.infolist():
        buf = zin.read(it.filename)
        if it.filename == 'AndroidManifest.xml':
            buf = bytes(m)
        zi = zipfile.ZipInfo(it.filename, it.date_time)
        zi.external_attr = it.external_attr
        zo.writestr(zi, buf)
    zo.close()
    print('  已写', a.dst, '（未签名）')

if __name__ == '__main__':
    main()
