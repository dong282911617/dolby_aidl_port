#!/system/bin/sh
# aef_merge.sh —— audio_effects*.xml 幂等标记式合并（替代整文件覆盖）
# EN: aef_merge.sh — idempotent marker-based merge of audio_effects*.xml (replaces whole-file overwrite)
#
#   sh aef_merge.sh --check  <file>   只报状态（有/无我们的标记块）
# EN:   sh aef_merge.sh --check  <file>   report status only (has / lacks our marker block)
#   sh aef_merge.sh --apply  <file>   合并（幂等：重复执行结果一致）
# EN:   sh aef_merge.sh --apply  <file>   merge (idempotent: repeated runs give the same result)
#   sh aef_merge.sh --remove <file>   按标记删除，还原成原样
# EN:   sh aef_merge.sh --remove <file>   delete by marker, restoring the original
#
# 设计要点：
# EN: Design points:
#   - 用 <!-- eta-dolby-begin --> ... <!-- eta-dolby-end --> 包住新增行，卸载只删这段；
# EN:   - wrap the added lines in <!-- eta-dolby-begin --> ... <!-- eta-dolby-end -->; uninstall deletes only this block;
#   - 已存在同名 library/effect/apply 时不重复插入；
# EN:   - if a library/effect/apply of the same name exists, do not insert again;
#   - 什么都不缺时不写文件（幂等且不再产生 diff）。
# EN:   - when nothing is missing, do not write the file (idempotent, no further diff).
set -u
TAG="[aef-merge]"
B_BEGIN='<!-- eta-dolby-begin -->'
B_END='<!-- eta-dolby-end -->'
# v3.6：deviceEffects 块独立标记（没有它，DAP 建了 effect 也不参与任何输出）
# EN: v3.6: the deviceEffects block has its own marker (without it, a DAP effect is created but does not take part in any output)
D_BEGIN='<!-- eta-dolby-device-begin -->'
D_END='<!-- eta-dolby-device-end -->'

LIB_NAME="dlbdap"
LIB_PATH="libdlbdap_aidl.so"
FX_NAME="dap"
FX_UUID="9d4921da-8225-4f29-aefa-39537a04bcaa"
FX_TYPE="46d279d9-9be7-453d-9d7c-ef937f675587"

say() { echo "$TAG $*" >&2; }
has_block() { grep -q "eta-dolby-begin" "$1" 2>/dev/null; }

# v3.9.8 隔离模式：ROM 自带杜比的 dap（同 uuid）与其库条目必须从「叠加版」配置里去掉，否则 uuid 冲突。
# EN: v3.9.8 isolation mode: the ROM's own Dolby dap (same uuid) and its library entry must be removed from the 'stacked' config, otherwise the uuid conflicts.
# 只去 uuid=$FX_UUID 的 effect（及其不再被引用的杜比 library）与引用 dap 的 apply；其它杜比条目（dvl 监听器、gamedap）原样保留。
# EN: Remove only the effect with uuid=$FX_UUID (and its now-unreferenced Dolby library) and the apply referencing dap; other Dolby entries (dvl listener, gamedap) are kept as is.
# 原件不改：处理的是写进模块目录的叠加副本。
# EN: The original file is not changed: what is processed is the stacked copy written into the module directory.
#
# 【CAND3/4/5 的真实根因（the tester 实测定位）】安装时合并的源不是 ROM 原件，而是 customize 先用 `aef_merge.sh --strip`
# EN: [real root cause of CAND3/4/5 (located by the tester's measurements)] The source merged at install time is not the ROM original but the 'clean snapshot'
# 做出的「干净快照」；--strip 里有一条历史清理会删掉所有 `<effect name="dap"` 行——Lunaris 的 dap 也被它删了。
# EN: that customize makes first with `aef_merge.sh --strip`; a historical cleanup inside --strip deletes every `<effect name="dap"` line — Lunaris' dap was deleted by it too.
# 于是走到这里时配置里已经没有 uuid 命中的 effect，「按被删 effect 反推 library」得到空集，library dap 残留。
# EN: So on arriving here the config no longer has a uuid-matching effect, 'deducing the library from the deleted effect' yields an empty set, and the dap library remains.
# 所以 library 的判定不再依赖「找到被删的 effect」，而是：
# EN: So the library decision no longer depends on 'finding the deleted effect', but on:
#   一个 library 若 (a) 没有任何 effect 引用它，且 (b) path 里含 dap / dlb / dolby（即杜比相关库），就删。
# EN:   a library is deleted if (a) no effect references it and (b) its path contains dap / dlb / dolby (i.e. a Dolby-related library).
# 这是纯 shell（read/case/参数展开）实现；引号用变量 _q 承载，不在 ${…} 里写 \"。
# EN: This is pure shell (read/case/parameter expansion); quotes are carried by the variable _q, no \" inside ${...}.
foreign_strip() {
    _f="$1"; _q='"'; _refs=""
    # 第一遍：删 effect（uuid 命中，若还在）与 <apply effect="dap">；同时收集「保留下来的 effect 仍引用的 library」
    # EN:   first pass: delete the effect (uuid match, if still there) and <apply effect="dap">; also collect libraries still referenced by the kept effects
    : > "$_f.fs" || return 1
    while IFS= read -r _ln || [ -n "$_ln" ]; do
        _skip=0
        case "$_ln" in
            *"<effect "*"$FX_UUID"*|*"$FX_UUID"*"<effect "*) _skip=1 ;;
            *"<apply effect=${_q}dap${_q}"*) _skip=1 ;;
            *"<effect "*)
                _l=${_ln#*library=$_q}; _l=${_l%%$_q*}
                _refs="$_refs $_l" ;;
        esac
        [ "$_skip" = 1 ] || printf '%s\n' "$_ln" >> "$_f.fs"
    done < "$_f"
    [ -s "$_f.fs" ] || { rm -f "$_f.fs"; return 1; }
    # 第二遍：删「没人引用的杜比 library」
    # EN:   second pass: delete 'Dolby libraries nobody references'
    : > "$_f.fs2" || return 1
    _dropped=""
    while IFS= read -r _ln || [ -n "$_ln" ]; do
        _skip=0
        case "$_ln" in
            *"<library name=${_q}"*"path=${_q}"*)
                _n=${_ln#*name=$_q}; _n=${_n%%$_q*}
                _p=${_ln#*path=$_q}; _p=${_p%%$_q*}
                case " $_refs " in
                    *" $_n "*) ;;
                    *) case "$_p" in *dap*|*dlb*|*dolby*) _skip=1; _dropped="$_dropped $_n($_p)" ;; esac ;;
                esac ;;
        esac
        [ "$_skip" = 1 ] || printf '%s\n' "$_ln" >> "$_f.fs2"
    done < "$_f.fs"
    [ -s "$_f.fs2" ] || { rm -f "$_f.fs" "$_f.fs2"; return 1; }
    cat "$_f.fs2" > "$_f"; rm -f "$_f.fs" "$_f.fs2"
    say "隔离模式：去掉 ROM 自带 dap 的 effect/apply；去掉未被引用的杜比 library:${_dropped:- 无}"
}

apply_merge() {
    f="$1"
    [ -f "$f" ] || { say "跳过（不存在）: $f"; return 1; }
    tmp="$f.eta-tmp"

    need_lib=1; need_fx=1; need_ap=1

    # 先清掉已有块（保证幂等）
    # EN:   first clear an existing block (to guarantee idempotence)
    awk -v b="$B_BEGIN" -v e="$B_END" '
        index($0,b){skip=1}
        !skip{print}
        index($0,e){skip=0}
    ' "$f" > "$tmp" || { rm -f "$tmp"; return 1; }

    if [ -f "${0%/*}/iso_mode" ] || [ -n "${AEF_ISO:-}" ]; then foreign_strip "$tmp" || { rm -f "$tmp"; return 1; }; fi

    # 再在「已去掉我们块」的副本上判断缺什么（否则第二次会因为看到自己的行而不插入）
    # EN:   then judge what is missing on the copy 'with our block removed' (otherwise a second run would see its own lines and not insert)
    grep -q "name=\"$LIB_NAME\"" "$tmp" 2>/dev/null && need_lib=0
    grep -q "<effect [^>]*name=\"$FX_NAME\"" "$tmp" 2>/dev/null && need_fx=0   # 只看 effect 行（v3.9.8：不再被 <library name=\"dap\"> 误导）
    # EN:   look at effect lines only (v3.9.8: no longer misled by a library named dap)
    if awk -v n="$FX_NAME" '/<stream type="music">/{m=1} m&&/<\/stream>/{exit} m&&index($0,"effect=\""n"\""){f=1} END{exit !f}' "$tmp"; then
        need_ap=0
    fi

    need_ap=0   # v2.8.1 方案A：不插 <apply effect="dap"/>，避免与 dolbyd 的 session-0 实例串联
    # EN:   v2.8.1 plan A: do not insert an apply for dap, avoiding chaining with the dolbyd session-0 instance
    # 按需插入 library / effect
    # EN:   insert library / effect on demand
    awk -v b="$B_BEGIN" -v e="$B_END" -v nl="$need_lib" -v nf="$need_fx" \
        -v lib="        <library name=\"$LIB_NAME\" path=\"$LIB_PATH\"/>" \
        -v fx="        <effect name=\"$FX_NAME\" library=\"$LIB_NAME\" uuid=\"$FX_UUID\" type=\"$FX_TYPE\"/>" '
        /<\/libraries>/ && nl==1 && !dl { print "    " b; print lib; print "    " e; dl=1 }
        /<\/effects>/   && nf==1 && !de { print "    " b; print fx;  print "    " e; de=1 }
        { print }
    ' "$tmp" > "$tmp.2" || { rm -f "$tmp" "$tmp.2"; return 1; }

    if [ "$need_ap" = "1" ]; then
        awk -v b="$B_BEGIN" -v e="$B_END" -v ap="            <apply effect=\"$FX_NAME\"/>" '
            /<stream type="music">/{m=1}
            m && /<\/stream>/ && !d { print "    " b; print ap; print "    " e; d=1; m=0 }
            { print }
        ' "$tmp.2" > "$tmp" || { rm -f "$tmp" "$tmp.2"; return 1; }
        rm -f "$tmp.2"
    else
        mv -f "$tmp.2" "$tmp"
    fi

    # F3（v79）：不再生成 deviceEffects/devicePort —— 原厂打包里没有，
    # EN:   F3 (v79): no longer generate deviceEffects/devicePort — the stock package has none,
    # 加了会与 dolbyd 的 session-0 实例形成双引用。
    # EN:   adding them would create a double reference with the dolbyd session-0 instance.

    if cmp -s "$f" "$tmp"; then
        rm -f "$tmp"; say "无需改动（已合并）: $f"
        return 0
    fi

    # 自校验：结构必须完整、条目不能比原件少（失败就不写回，不报致命）
    # EN:   self-check: structure must be complete, entries must not be fewer than the original (on failure do not write back, not fatal)
    if ! grep -q "</libraries>" "$tmp" 2>/dev/null || ! grep -q "</effects>" "$tmp" 2>/dev/null; then
        say "自校验失败（缺闭合标签），不写回: $f"; rm -f "$tmp"; return 1
    fi
    n_lib_new=$(grep -c '<library ' "$tmp" 2>/dev/null); n_lib_old=$(grep -c '<library ' "$f" 2>/dev/null)
    n_fx_new=$(grep -c '<effect ' "$tmp" 2>/dev/null); n_fx_old=$(grep -c '<effect ' "$f" 2>/dev/null)
    if [ -f "${0%/*}/iso_mode" ] || [ -n "${AEF_ISO:-}" ]; then n_lib_old=$((n_lib_old-1)); n_fx_old=$((n_fx_old-1)); fi   # 隔离模式：允许去掉 ROM 的 dap 与其库
    # EN:   isolation mode: removing the ROM dap is allowed here
    if [ "${n_lib_new:-0}" -lt "${n_lib_old:-0}" ] || [ "${n_fx_new:-0}" -lt "${n_fx_old:-0}" ]; then
        say "自校验失败（条目变少 lib $n_lib_old→$n_lib_new fx $n_fx_old→$n_fx_new），不写回: $f"
        rm -f "$tmp"; return 1
    fi
    mv -f "$tmp" "$f" || { say "写回失败: $f"; return 1; }
    say "已合并: $f (lib=$need_lib fx=$need_fx apply=$need_ap)"
    return 0
}

remove_merge() {
    f="$1"
    [ -f "$f" ] || return 1
    tmp="$f.eta-tmp"
    awk -v b="$B_BEGIN" -v e="$B_END" '
        index($0,b){skip=1}
        !skip{print}
        index($0,e){skip=0}
    ' "$f" > "$tmp" || return 1
    mv -f "$tmp" "$f"
    say "已移除标记块: $f"
    return 0
}

# strip：还原成"原厂内容"——除了删标记块，还要删标记块之外的历史残条
# EN: strip: restore to 'stock content' — besides deleting the marker block, also delete legacy leftovers outside the block
# （老版本整文件覆盖留下的 library dlbdap / effect dap / apply dap）。
# EN: (library dlbdap / effect dap / apply dap left by the old whole-file overwrite).
strip_merge() {
    f="$1"
    [ -f "$f" ] || return 1
    tmp="$f.eta-tmp"
    awk -v b="$B_BEGIN" -v e="$B_END" '
        index($0,b){skip=1}
        !skip{
            if ($0 ~ /<library name="dlbdap"/) next
            if ($0 ~ /<effect name="dap"/)    next
            if ($0 ~ /<apply effect="dap"/)   next
            if (index($0,"eta-dolby-begin") || index($0,"eta-dolby-end")) next
            print
        }
        index($0,e){skip=0}
    ' "$f" > "$tmp" || return 1
    mv -f "$tmp" "$f"
    say "已还原为原厂内容(strip): $f"
    return 0
}

ACTION=""; FILE=""
case "${1:-}" in
    --check|--apply|--remove|--strip) ACTION="${1#--}"; FILE="${2:-}" ;;
    *) echo "用法: sh aef_merge.sh --check|--apply|--remove|--strip <file>" >&2; exit 2 ;;
esac
[ -n "$FILE" ] || { echo "缺文件名" >&2; exit 2; }

case "$ACTION" in
    check)  if has_block "$FILE"; then echo "HAS_BLOCK $FILE"; else echo "NO_BLOCK $FILE"; fi ;;
    apply)  apply_merge "$FILE" ;;
    remove) remove_merge "$FILE" ;;
    strip)  strip_merge "$FILE" ;;
esac
