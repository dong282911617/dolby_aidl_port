#!/system/bin/sh
# iso_lib.sh —— 「隔离模式」公共函数（v3.9.8；被 source，不单独运行）
# EN: iso_lib.sh — shared functions of "isolation mode" (v3.9.8; sourced, not run standalone)
# 隔离模式 = ROM 自带原生杜比栈（如 PixelOS+Lunaris）。本模块的库改用私有名字、数据目录改用
# EN: isolation mode = the ROM ships its own native Dolby stack (e.g. PixelOS+Lunaris). Our libs use private names, the data dir uses
# /data/vendor/gprod，绝不覆盖/改写 ROM 自带杜比的任何文件。
# EN: /data/vendor/gprod, never overwrite/rewrite any file of the ROM's own Dolby.
GPRO_STATE=/data/adb/gpro
ISO_REC=$GPRO_STATE/iso_state.tsv          # 每行：<包名><TAB><原始 enabled 值><TAB><时间>
# EN: one line: <package><TAB><original enabled value><TAB><time>
ISO_VROOT=${ISO_VROOT:-}                   # 仅测试用：给下面的绝对路径加前缀
# EN: test only: prefix the absolute paths below

# 本模块自家的包，绝不碰
# EN: this module's own packages, never touched
ISO_OWN_PKGS="com.motorola.dolby.dolbyui com.dolby.daxservice com.dolby.daxservice.dolbyprovider"

# ROM 自带原生杜比栈的判据：只用「本模块从不安装」的文件名，所以升级/重装时不会把自己误判成 ROM 自带
# EN: Criterion for the ROM having its own native Dolby stack: only file names [this module never installs], so on upgrade/reinstall it cannot misjudge itself as ROM-native
iso_wanted() {
    [ -f "$GPRO_STATE/force_classic" ] && return 1
    [ -f "$GPRO_STATE/force_iso" ] && return 0
    for f in /vendor/bin/hw/vendor.dolby.dms.service /vendor/lib64/libdmshal.so \
             /vendor/lib64/soundfx/libswdapaidl.so /vendor/lib64/soundfx/libdlbvolaidl.so \
             /vendor/lib64/vendor.dolby.dms-V1-ndk.so; do
        [ -e "$ISO_VROOT$f" ] && return 0
    done
    return 1
}

# 内置 DMS 的 init 服务名（空 = 没有）。按二进制路径在 rc 里查，不硬编码名字。
# EN: init service name of the built-in DMS (empty = none). Looked up in rc by binary path, not hard-coded by name.
iso_detect_dms() {
    for rc in "$ISO_VROOT"/vendor/etc/init/*.rc "$ISO_VROOT"/system/etc/init/*.rc \
              "$ISO_VROOT"/system_ext/etc/init/*.rc "$ISO_VROOT"/odm/etc/init/*.rc; do
        [ -f "$rc" ] || continue
        awk '/^service[ \t]/ { if (index($0,"vendor.dolby.dms.service")) { print $2; exit } }' "$rc"
    done | head -1
}

# 镜像 ROM 自带杜比效果库的 AIDL 链接版本（effect-V<N> + types-V<M>）→ 变体目录名
# EN: AIDL link version mirroring the ROM's own Dolby effect lib (effect-V<N> + types-V<M>) -> variant directory name
iso_mirror_variant() {
    for l in /vendor/lib64/soundfx/libswdapaidl.so /vendor/lib64/soundfx/libdlbvolaidl.so; do
        [ -f "$ISO_VROOT$l" ] || continue
        e=$(grep -a -o 'android\.hardware\.audio\.effect-V[0-9]*-ndk' "$ISO_VROOT$l" 2>/dev/null | head -1 | sed 's/.*-V\([0-9]*\)-ndk/\1/')
        t=$(grep -a -o 'android\.media\.audio\.common\.types-V[0-9]*-ndk' "$ISO_VROOT$l" 2>/dev/null | head -1 | sed 's/.*-V\([0-9]*\)-ndk/\1/')
        if [ -n "$e" ] && [ -n "$t" ]; then echo "effect-V${e}_types-V${t}"; return 0; fi
    done
    return 1
}

# 系统分区里的其它杜比包（排除自家包）。pm list 在个别 ROM 上会 binder 事务失败（实测 -d 失败过），
# EN: other Dolby packages in the system partition (excluding our own). pm list may fail with a binder transaction error on some ROMs (measured -d failed),
# 所以：pm list -s → cmd package list -s → 已知包名兜底（用 dumpsys 读 enabled 确认存在；本机 pm path 也会失败）。
# EN: so: pm list -s -> cmd package list -s -> known package names fallback (use dumpsys to read enabled to confirm existence; pm path also fails on this device).
ISO_FALLBACK_PKGS="org.lunaris.dolby"
iso_list_pkgs() {
    _l=$(pm </dev/null list packages -s 2>/dev/null | sed 's/^package://' | grep -i -E 'dolby|dax')
    [ -n "$_l" ] || _l=$(cmd </dev/null package list packages -s 2>/dev/null | sed 's/^package://' | grep -i -E 'dolby|dax')
    if [ -z "$_l" ]; then
        for _p in $ISO_FALLBACK_PKGS; do [ -n "$(iso_pkg_enabled "$_p")" ] && _l="$_l $_p"; done   # 不用 pm path（本机该事务会失败）
# EN: do not use pm path (that transaction fails on this device)
    fi
    for p in $_l; do
        skip=0
        for o in $ISO_OWN_PKGS; do [ "$p" = "$o" ] && skip=1; done
        [ "$skip" = 0 ] && echo "$p"
    done
}

# user 0 的 enabled 值（0=默认 1=启用 2=禁用 3=用户禁用 4=禁用直到使用；空=取不到）
# EN: enabled value for user 0 (0=default 1=enabled 2=disabled 3=user disabled 4=disabled until used; empty=unavailable)
iso_pkg_enabled() {
    dumpsys package "$1" 2>/dev/null | sed -n 's/.*User 0:.*[ ]enabled=\([0-9]*\).*/\1/p' | head -1
}

# pm/package 服务是否可用：用「能列出系统包」判断，不用 pm path（本机 pm path 会 binder 事务失败）
# EN: whether the pm/package service is usable: judged by "can list system packages", not pm path (pm path fails with binder transaction on this device)
iso_pm_ready() {
    [ -n "$(pm </dev/null list packages -s 2>/dev/null | head -1)" ] && return 0
    [ -n "$(cmd </dev/null package list packages -s 2>/dev/null | head -1)" ] && return 0
    return 1
}
