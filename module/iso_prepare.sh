#!/system/bin/sh
# iso_prepare.sh <MODPATH> <VARIANT> —— 安装期：把包内「经典」载荷换成「隔离」载荷（v3.9.8）
# EN: iso_prepare.sh <MODPATH> <VARIANT> — install time: swap the bundled "classic" payload for the "isolation" payload (v3.9.8)
#   · system/vendor/{lib64,bin,lib} 整体换成 iso/ 里的私有名字库（不覆盖 ROM 任何库）
# EN:   - system/vendor/{lib64,bin,lib} is replaced as a whole by the private-name libs in iso/ (overwrites no ROM lib)
#   · 不安装 media_codecs_dolby_audio.xml（ROM 的 c2 解码声明原样保留）
# EN:   - media_codecs_dolby_audio.xml is not installed (the ROM's c2 decode declaration is kept as is)
#   · 模块脚本里的数据目录 /data/vendor/dolby → /data/vendor/gprod，库名按私有名替换
# EN:   - data dir /data/vendor/dolby -> /data/vendor/gprod in the module scripts, lib names replaced by private names
#   · 写 iso_mode 标志（aef_merge / post-fs-data / service.sh / uninstall.sh 据此走隔离分支）
# EN:   - writes the iso_mode flag (aef_merge / post-fs-data / service.sh / uninstall.sh take the isolation branch accordingly)
MP=${1:-}; VAR=${2:-}
[ -d "$MP" ] || { echo "ISO_FAIL no_modpath"; exit 1; }
[ -d "$MP/iso/system/vendor/lib64" ] || { echo "ISO_FAIL no_iso_payload"; exit 1; }
VSRC=$(ls "$MP/iso/variants/$VAR"/libdlbdap_aidl*.so 2>/dev/null | head -1)
[ -f "$VSRC" ] || { echo "ISO_FAIL no_iso_variant:$VAR"; exit 1; }
V="$MP/system/vendor"
rm -rf "$V/lib64" "$V/lib" "$V/bin" "$V/etc/media_codecs_dolby_audio.xml"
mkdir -p "$V" || { echo "ISO_FAIL mkdir"; exit 1; }
cp -rf "$MP/iso/system/vendor/lib64" "$V/lib64" || { echo "ISO_FAIL cp_lib64"; exit 1; }
mkdir -p "$V/lib64/soundfx"
cp -f "$VSRC" "$V/lib64/soundfx/libdlbdap_aidl.so" || { echo "ISO_FAIL cp_variant"; exit 1; }
chmod 0644 "$V/lib64/soundfx/libdlbdap_aidl.so"
for f in "$MP"/*.sh; do
    b=${f##*/}
    case "$b" in iso_*.sh|customize.sh|hal_gate.sh) continue ;; esac
    sed -e 's|/data/vendor/dolby|/data/vendor/gprod|g' \
        -e 's/libdlbdsservice/libgpro_ds_serv/g' \
        -e 's/libdapparamstorage/libgpro_paramstore/g' \
        -e 's/libdlbpreg/libgpro_pg/g' "$f" > "$f.isotmp" || { rm -f "$f.isotmp"; echo "ISO_FAIL sed:$b"; exit 1; }
    cat "$f.isotmp" > "$f"; rm -f "$f.isotmp"
done
: > "$MP/iso_mode"
echo "$VAR" > "$MP/iso_variant"
rm -rf "$MP/iso"
echo "ISO_OK $VAR"
exit 0
