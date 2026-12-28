#!/usr/bin/env python3
"""pack.py — assemble the dolby_aidl_port module zip from files YOU supply.

This repository contains NO Dolby/Motorola/Lunaris binaries. You must provide:
  --orig105  original "Dolby Audio Moto G Pro" module 1.0.5 zip   (reiryuki)
  --orig106  original module 1.0.6 zip (optional but needed for ~9 small files)
  --src      any extra zip/directory holding original files (repeatable). 14 files used by v4final are
             NOT in reiryuki's 1.0.5/1.0.6 packages; they come from a Moto stock ROM that ships Dolby 1.0.5
             (vendor partition: libdmsiface.so, impl_p.so, libdlbdap.so, libswdap.so, ...). They are
             found purely by SHA-256 (docs/FILE_ORIGINS.md), so any directory layout works.
and the outputs of our own build steps:
  --built    directory with files built from this repo (see README):
               libdlbdap_aidl_v2.so libdlbdap_aidl_v3.so libdlbdap_aidl_v4.so
               libhidlbdlb.so (src/hidlbdlb/build.sh)   dbset (tools/build_dbset.sh)
               daxService.apk (patch/apply_patch.sh + your signature)
               MotoDolbyV3.apk (patch/patch_ui_version.py + your signature)
               dolbyprovider.apk (built from src/provider + your signature)
  --repo     this repository root (module/ scripts, docs/FILE_ORIGINS.md)
Usage:  python3 pack.py [--orig105 A.zip] [--orig106 B.zip] [--src ZIP_OR_DIR ...] --built DIR --repo . --out out.zip [--check]
--check : only verify inputs, write nothing.
Every original file is looked up by SHA-256 against docs/FILE_ORIGINS.md, so a wrong
package/version is reported before anything is written. Rebuilt binaries/APKs will not
match the reference SHA-256 (different toolchain/signature); that is expected and reported as INFO.
"""
import argparse, hashlib, os, re, sys, zipfile

R = {  # equal-length whole-string replacements (docs/B_RECIPES.md)
 'R1': (b'libdapparamstorage.so', b'libgpro_paramstore.so'),
 'R2': (b'libdlbdsservice.so',    b'libgpro_ds_serv.so'),
 'R3': (b'libdlbpreg.so',         b'libgpro_pg.so'),
 'R4': (b'/data/vendor/dolby/',   b'/data/vendor/gprod/'),
}
B = {  # target path -> rules (b class)
 'iso/system/vendor/lib64/impl_p.so': 'R1 R2',
 'iso/system/vendor/lib64/libgpro_ds_serv.so': 'R1 R2 R4',
 'iso/system/vendor/lib64/libgpro_paramstore.so': 'R1',
 'iso/system/vendor/lib64/libgpro_pg.so': 'R1 R3',
 'iso/system/vendor/lib64/libswdap.so': 'R1 R3',
 'iso/system/vendor/lib64/soundfx/libdlbvol.so': 'R1 R3',
 'iso/system/vendor/lib64/soundfx/libswdap.so': 'R1 R3',
 'iso/system/vendor/lib64/vendor.dolby.hardware.dms@1.0-impl.so': 'R1 R2',
}
BUILT = {  # target path -> file name in --built (ours: c/e classes + own tools)
 'variants/effect-V2_types-V3/libdlbdap_aidl_v2.so': 'libdlbdap_aidl_v2.so',
 'variants/effect-V3_types-V4/libdlbdap_aidl_v3.so': 'libdlbdap_aidl_v3.so',
 'variants/effect-V4_types-V4/libdlbdap_aidl_v4.so': 'libdlbdap_aidl_v4.so',
 'system/vendor/lib64/soundfx/libdlbdap_aidl.so': 'libdlbdap_aidl_default.so',  # default lib (reference 3,259,456 B); installer overrides it
 'apk/daxService_update.apk': 'daxService.apk', 'apk/daxService_v108_signed.apk': 'daxService.apk',
 'system/priv-app/daxService/daxService.apk': 'daxService.apk',
 'apk/dolbyui_update.apk': 'MotoDolbyV3.apk', 'system/priv-app/MotoDolbyV3/MotoDolbyV3.apk': 'MotoDolbyV3.apk',
 'apk/dolbyprovider.apk': 'dolbyprovider.apk',
 'system/vendor/lib64/libhidlbdlb.so': 'libhidlbdlb.so', 'iso/system/vendor/lib64/libhidlbdlb.so': 'libhidlbdlb.so',
 'dbset': 'dbset',
}
ISO_V = {'iso/variants/effect-V2_types-V3/libdlbdap_aidl_v2.so': 'variants/effect-V2_types-V3/libdlbdap_aidl_v2.so',
         'iso/variants/effect-V3_types-V4/libdlbdap_aidl_v3.so': 'variants/effect-V3_types-V4/libdlbdap_aidl_v3.so',
         'iso/variants/effect-V4_types-V4/libdlbdap_aidl_v4.so': 'variants/effect-V4_types-V4/libdlbdap_aidl_v4.so'}
SKIP = ('backup/', 'apk/daxService.apk.bak_v107', 'system_support/lib64/libhidlbase.so')  # not reproducible / taken from the device

sha = lambda b: hashlib.sha256(b).hexdigest()

def rows(md):
    for ln in open(md, encoding='utf-8'):
        m = re.match(r'\|\s*\d+[a-z]?\s*\|\s*`([^`]+)`\s*\|\s*([a-e])\s*\|\s*(\d+)\s*\|\s*`([0-9a-f]{64})`', ln)
        if m: yield m.group(1), m.group(2), int(m.group(3)), m.group(4)

class _Dir:
    def __init__(s, root): s.root = root
    def read(s, n): return open(os.path.join(s.root, n), 'rb').read()

def index(src):
    """src: a zip file or a directory (e.g. files dumped from a Moto stock ROM). Indexed by size."""
    d = {}
    if not src: return d
    if os.path.isdir(src):
        h = _Dir(src)
        for root, _, fs in os.walk(src):
            for f in fs:
                p = os.path.join(root, f); d.setdefault(os.path.getsize(p), []).append((os.path.relpath(p, src), h))
    else:
        z = zipfile.ZipFile(src)
        for i in z.infolist():
            if not i.is_dir(): d.setdefault(i.file_size, []).append((i.filename, z))
    return d

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--orig105'); ap.add_argument('--orig106')
    ap.add_argument('--src', action='append', default=[], help='extra source: zip or directory (repeatable)')
    ap.add_argument('--built', required=True); ap.add_argument('--repo', required=True)
    ap.add_argument('--out'); ap.add_argument('--check', action='store_true')
    a = ap.parse_args()
    idx = [index(x) for x in [a.orig105, a.orig106] + a.src if x]
    if not idx: ap.error('give at least one of --orig105/--orig106/--src')
    def find(size, shav=None, rules=None):
        for ix in idx:
            for n, z in ix.get(size, []):
                b = z.read(n)
                if rules:
                    for r in rules.split(): b = b.replace(*R[r])
                if shav is None or sha(b) == shav: return b
        return None
    mod = os.path.join(a.repo, 'module')
    local = {}
    for root, _, fs in os.walk(mod):
        for f in fs: local[os.path.relpath(os.path.join(root, f), mod)] = os.path.join(root, f)
    byname = {}
    for k, v in local.items(): byname.setdefault(os.path.basename(k), []).append(v)
    out, bad, info = {}, [], []
    for path, cls, size, h in rows(os.path.join(a.repo, 'docs', 'FILE_ORIGINS.md')):
        if path.startswith(SKIP): continue
        if cls == 'a':
            b = find(size, h)
            if b is None: bad.append(f'MISSING original (class a): {path}  sha256={h[:12]}…  (wrong package/version?)')
            else: out[path] = b
        elif path in B:
            # base is an original file of the same size (rules keep length); verify by result hash
            b = find(size, h, B[path])
            if b is None: bad.append(f'MISSING base for (class b): {path}')
            else: out[path] = b
        elif path in ISO_V:
            src = os.path.join(a.built, os.path.basename(path))
            if not os.path.isfile(src): bad.append(f'MISSING built file: {os.path.basename(path)}')
            else:
                b = open(src, 'rb').read(); assert b.count(b'/data/vendor/dolby') > 0, 'variant has no /data/vendor/dolby string'
                out[path] = b.replace(b'/data/vendor/dolby', b'/data/vendor/gprod')
        elif path in BUILT:
            src = os.path.join(a.built, BUILT[path])
            if not os.path.isfile(src): bad.append(f'MISSING built file: {BUILT[path]} (for {path})')
            else:
                out[path] = open(src, 'rb').read()
                if sha(out[path]) != h: info.append(f'INFO rebuilt, hash differs from reference (expected): {path}')
        else:  # d class: our own scripts/config from repo module/
            src = local.get(path)
            if src is None:
                c = [p for p in byname.get(os.path.basename(path), []) if sha(open(p, 'rb').read()) == h]
                src = c[0] if c else None
            if src is None: bad.append(f'MISSING repo file (class d): {path}')
            else:
                b = open(src, 'rb').read(); out[path] = b
                if sha(b) != h: info.append(f'INFO differs from v4final reference: {path}')
    for m in info: print(m)
    if bad:
        print('\n'.join(bad)); print(f'\nFAILED: {len(bad)} problem(s). Nothing written.'); sys.exit(1)
    print(f'OK: {len(out)} files resolved.' + ('  (--check: nothing written)' if a.check else ''))
    if a.check or not a.out: return
    with zipfile.ZipFile(a.out, 'w', zipfile.ZIP_DEFLATED) as z:
        for p in sorted(out): z.writestr(p, out[p])
    print('written', a.out)
    print('NOTE: system_support/lib64/libhidlbase.so is not packed; the installer uses the device copy (lib_provision.sh).')
    print('NOTE: APKs must be signed with YOUR key before packing; see README.')
if __name__ == '__main__': main()
