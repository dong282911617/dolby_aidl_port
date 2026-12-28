#!/system/bin/sh
# ============================================================================
# audio_effects_provision.sh (v2) —— 音效配置「采集式改写」（多机型通用）
# EN: audio_effects_provision.sh (v2) — audio config "collect-and-rewrite" (works on many models)
#
# 照原厂模块 copy.sh 的思路：不随包分发固定 xml，而是采集【目标 ROM 自己的】
# EN: Following the stock module copy.sh idea: do not ship a fixed xml, instead collect the [target ROM's own]
# audio_effects*.xml 到模块里，再在模块里做最小注入。
# EN: audio_effects*.xml into the module, then do a minimal injection inside the module.
#   原厂 audio.txt = "*audio*effects*.conf -o -name *audio*effects*.xml"
# EN:    stock audio.txt = "*audio*effects*.conf -o -name *audio*effects*.xml"
#
# v2 相对 v1 的修正（v1 只扫固定目录字面量，扫不到 audio/sku_parrot/ 子目录）：
# EN: v2 changes over v1 (v1 only scanned fixed directory literals, could not find the audio/sku_parrot/ subdir):
#   1) 在候选 etc 目录下递归 -maxdepth 4 找 audio_effects.xml / audio_effects_config.xml
# EN:    1) recurse -maxdepth 4 under candidate etc dirs to find audio_effects.xml / audio_effects_config.xml
#   2) 保留相对路径映射到模块 system/ 树（magic mount 语义）
# EN:    2) keep the relative path mapped into the module system/ tree (magic mount semantics)
#   3) 幂等：已注入则跳过；库名在但 path 不对 → 就地修正 path
# EN:    3) idempotent: skip if already injected; lib name present but path wrong -> fix the path in place
#   4) 自校验：注入后行数/关键闭合标签/<library>/<effect> 计数必须符合预期，
# EN:    4) self-verify: after injection the line count / key closing tags / <library> / <effect> counts must match the expectation,
#      否则回滚 .bak 并报错（绝不让坏配置生效）
# EN:       otherwise roll back to .bak and error out (never let a bad config take effect)
#   5) --rom DIR 可指向伪 ROM 根，用于离线验收对拍
# EN:    5) --rom DIR can point to a fake ROM root, for offline acceptance comparison
#
# 用法：
# EN: Usage:
#   sh audio_effects_provision.sh                     # dry-run，只打印计划
# EN:   sh audio_effects_provision.sh                     # dry-run, prints the plan only
#   sh audio_effects_provision.sh --apply             # 真写
# EN:   sh audio_effects_provision.sh --apply             # really write
#   MODDIR=/data/local/tmp/modtest \
#   sh audio_effects_provision.sh --rom /data/local/tmp/romtest --apply
# ============================================================================
set -u
APPLY=0
ROM="/"
while [ $# -gt 0 ]; do
    case "$1" in
        --apply) APPLY=1 ;;
        --rom)   shift; ROM="${1:-/}" ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
    shift
done
MODDIR=${MODDIR:-/data/adb/modules/dolby_aidl_port}
TAG="[aeprov]"

LIB_NAME="dlbdap"
LIB_PATH="libdlbdap_aidl.so"
FX_NAME="dap"
FX_UUID="9d4921da-8225-4f29-aefa-39537a04bcaa"
FX_TYPE="46d279d9-9be7-453d-9d7c-ef937f675587"

LIB_LINE="        <library name=\"$LIB_NAME\" path=\"$LIB_PATH\"/>"
FX_LINE="        <effect name=\"$FX_NAME\" library=\"$LIB_NAME\" uuid=\"$FX_UUID\" type=\"$FX_TYPE\"/>"
AP_LINE="            <apply effect=\"$FX_NAME\"/>"

say() { echo "$TAG $*" >&2; }
[ -d "$ROM" ] || { say "FATAL ROM 根不存在: $ROM"; exit 3; }
ROMP=${ROM%/}          # 去掉尾部 /，根时为空串
# EN: strip the trailing /, empty string when it is the root

# 候选 etc 目录（目标 ROM 上音效配置可能出现的全部位置）
# EN: Candidate etc dirs (every place the audio config can live on the target ROM)
CAND_DIRS="/etc /vendor/etc /odm/etc /system_ext/etc /product/etc /my_product/etc
/system/etc /system/vendor/etc /vendor/etc/audio /odm/etc/audio /system_ext/etc/audio"

# ---------- 采集：返回 "相对路径<TAB>绝对路径" 列表 ----------
# EN: ---------- collect: return a "relpath<TAB>abspath" list ----------
harvest_list() {
    for d in $CAND_DIRS; do
        [ -d "$ROMP$d" ] || continue
        find "$ROMP$d" -maxdepth 4 -type f -name 'audio_effects*.xml' 2>/dev/null
    done | while read -r f; do
        b=${f##*/}
        case "$b" in
            audio_effects.xml|audio_effects_config.xml) ;;
            *) continue ;;            # 排除 *spatializer*.xml / 备份等
# EN: exclude *spatializer*.xml / backups etc.
        esac
        # 符号链接归一化：/system/vendor → /vendor 这类别名必须合并，否则会算错相对路径
        # EN: symlink normalisation: aliases like /system/vendor -> /vendor must be merged, otherwise the relative path is wrong
        cf=$(readlink -f "$f" 2>/dev/null) || cf=$f
        [ -n "${cf:-}" ] || cf=$f
        case "$cf" in */"${MODDIR#/}"/*) continue ;; esac
        rel=${cf#"$ROMP"/}
        [ "$rel" = "$cf" ] && rel=${cf#/}
        printf '%s\t%s\t%s\n' "$rel" "$f" "$cf"
    done | sort -u -t'	' -k1,1 | awk -F'\t' '
        # 分区优先级：与 AOSP 的 audio_effects 生效顺序一致
        # /vendor/etc 覆盖 /system/etc；odm/product 视为 vendor 同级
        { b = $1; sub(/.*\//, "", b); cls = $1; sub(/\/.*/, "", cls);
          rank = 9
          if (cls == "vendor") rank = 0
          else if (cls == "system_ext") rank = 1
          else if (cls == "odm") rank = 2
          else if (cls == "product") rank = 3
          else if (cls == "my_product") rank = 4
          else if (cls == "system") rank = 6
          key = b
          if (!(key in best) || rank < best[key]) best[key] = rank
          line[NR] = $0; lk[NR] = key; lr[NR] = rank
        }
        END { for (i = 1; i <= NR; i++) if (lr[i] == best[lk[i]]) print line[i] }'
}

# ---------- 统计工具 ----------
# EN: ---------- counting tools ----------
cnt() { grep -c -- "$2" "$1" 2>/dev/null || true; }   # cnt file pattern

# ---------- 单文件注入 ----------
# EN: ---------- single-file injection ----------
# inject <绝对源文件> <模块目标文件>
# EN: inject <absolute source file> <module target file>
inject() {
    SRC=$1; DST=$2
    say "FOUND ${SRC}"
    nb=$(wc -l < "$SRC" 2>/dev/null || echo 0)
    libs_before=$(grep -c '<library ' "$SRC" 2>/dev/null || echo 0)
    fx_before=$(grep -c '<effect ' "$SRC" 2>/dev/null || echo 0)

    # 冲突项（原厂 copy.sh 会剔除 spatializer/haptic 条目）
    # EN: conflicts (the stock copy.sh removes spatializer/haptic entries)
    if grep -q -e spatializer -e haptic "$SRC" 2>/dev/null; then
        say "  CLEAN 含 spatializer/haptic 条目 → 剔除"
    fi

    if [ $APPLY = 0 ]; then
        say "  WOULD → $DST（剔除冲突项 + 注入 $LIB_NAME/$FX_NAME + music 流 apply）"
        return 0
    fi

    mkdir -p "${DST%/*}" || { say "  ERROR 建目录失败 ${DST%/*}"; return 1; }
    sed -e '/spatializer/d' -e '/haptic/d' "$SRC" > "$DST.tmp" || {
        say "  ERROR 采集失败"; rm -f "$DST.tmp"; return 1; }

    # 1) <library>：有就校 path，没有就插到 </libraries> 前
    # EN: 1) <library>: fix path if present, else insert before </libraries>
    if grep -q "name=\"$LIB_NAME\"" "$DST.tmp"; then
        sed -i "s|<library name=\"$LIB_NAME\" path=\"[^\"]*\"|<library name=\"$LIB_NAME\" path=\"$LIB_PATH\"|g" "$DST.tmp"
        say "  LIB    已存在 → 校正 path=$LIB_PATH"
    else
        awk -v lib="$LIB_LINE" '/<\/libraries>/ && !d { print lib; d=1 } { print }' "$DST.tmp" > "$DST.tmp2"
        mv -f "$DST.tmp2" "$DST.tmp"
        say "  LIB    注入 $LIB_NAME"
    fi

    # 2) <effect>：有就整行改成我们的定义，没有就插到 </effects> 前
    # EN: 2) <effect>: rewrite the whole line to our definition if present, else insert before </effects>
    if grep -q "<effect name=\"$FX_NAME\"" "$DST.tmp"; then
        awk -v fx="$FX_LINE" -v name="$FX_NAME" '
            $0 ~ "<effect name=\"" name "\"" { print fx; next } { print }' "$DST.tmp" > "$DST.tmp2"
        mv -f "$DST.tmp2" "$DST.tmp"
        say "  FX     已存在 → 覆盖为 uuid=$FX_UUID"
    else
        awk -v fx="$FX_LINE" '/<\/effects>/ && !d { print fx; d=1 } { print }' "$DST.tmp" > "$DST.tmp2"
        mv -f "$DST.tmp2" "$DST.tmp"
        say "  FX     注入 $FX_NAME"
    fi

    # 3) music 流 <apply>：仅当文件里有 postprocess/music 流时才加
    # EN: 3) music stream <apply>: added only when the file has a postprocess/music stream
    if grep -q '<stream type="music">' "$DST.tmp"; then
        if awk '/<stream type="music">/{m=1} m&&/<\/stream>/{exit} m&&/effect="'"$FX_NAME"'"/{found=1} END{exit !found}' "$DST.tmp"; then
            say "  APPLY  music 流已有 $FX_NAME"
        else
            awk -v ap="$AP_LINE" '
                /<stream type="music">/ { m=1 }
                m && /<\/stream>/ && !d { print ap; d=1; m=0 }
                { print }' "$DST.tmp" > "$DST.tmp2"
            mv -f "$DST.tmp2" "$DST.tmp"
            say "  APPLY  music 流已加 $FX_NAME"
        fi
    else
        say "  APPLY  无 music 流（sku 级配置），跳过"
    fi

    # 4) 自校验
    # EN: 4) self-verify
    na=$(wc -l < "$DST.tmp" 2>/dev/null || echo 0)
    libs_after=$(grep -c '<library ' "$DST.tmp" 2>/dev/null || echo 0)
    fx_after=$(grep -c '<effect ' "$DST.tmp" 2>/dev/null || echo 0)
    ok=1
    [ "$na" -ge "$nb" ] || { say "  CHECK 行数变少（$nb→$na）"; ok=0; }
    grep -q '</libraries>' "$DST.tmp" 2>/dev/null || { say "  CHECK 缺 </libraries>"; ok=0; }
    grep -q '</effects>'   "$DST.tmp" 2>/dev/null || { say "  CHECK 缺 </effects>";   ok=0; }
    grep -q "name=\"$LIB_NAME\"" "$DST.tmp" 2>/dev/null || { say "  CHECK 缺库 $LIB_NAME"; ok=0; }
    grep -q "<effect name=\"$FX_NAME\"" "$DST.tmp" 2>/dev/null || { say "  CHECK 缺效果 $FX_NAME"; ok=0; }
    # 只允许 +1（或不变），防止重复插入
    # EN: only +1 (or unchanged) is allowed, to prevent duplicate insertion
    if [ "$libs_after" -gt $((libs_before + 1)) ] || [ "$fx_after" -gt $((fx_before + 1)) ]; then
        say "  CHECK 疑似重复注入（lib $libs_before→$libs_after, fx $fx_before→$fx_after）"; ok=0
    fi
    if [ $ok = 0 ]; then
        say "  FAIL   自校验未通过，不落盘（临时文件保留 $DST.tmp）"
        return 1
    fi

    [ -f "$DST" ] && cp -f "$DST" "$DST.bak"

    # 落盘：目标是 bind mount 的活文件时 mv 会 EBUSY，必须退回原地写同一 inode
    # EN: persist: when the target is a bind-mounted live file mv gives EBUSY, must fall back to writing the same inode in place
    want=$(md5sum "$DST.tmp" 2>/dev/null | cut -d' ' -f1)
    if mv -f "$DST.tmp" "$DST" 2>/dev/null; then
        :
    else
        if cat "$DST.tmp" > "$DST" 2>/dev/null; then
            rm -f "$DST.tmp"
            say "  NOTE   目标处于挂载态(EBUSY)，已原地写入同一 inode"
        else
            say "  ERROR  落盘失败（mv 与原地写都不可行）"
            return 1
        fi
    fi
    got=$(md5sum "$DST" 2>/dev/null | cut -d' ' -f1)
    if [ -n "${want:-}" ] && [ "$want" != "$got" ]; then
        say "  ERROR  落盘校验失败（期望 ${want} 实际 ${got}），尝试回滚"
        [ -f "$DST.bak" ] && cat "$DST.bak" > "$DST" 2>/dev/null
        return 1
    fi
    say "  DONE   → $DST（lib $libs_before→$libs_after, fx $fx_before→$fx_after）"
    return 0
}

echo "===== audio_effects 采集式改写 v2（$( [ $APPLY = 1 ] && echo 执行 || echo dry-run )）=====" >&2
say "ROM 根 : $ROM"
say "模块目录: $MODDIR"

LIST=$(harvest_list)
if [ -z "$LIST" ]; then
    say "MISS  目标 ROM 未找到任何 audio_effects.xml / audio_effects_config.xml"
    exit 4
fi

# 用临时文件而不是管道：子 shell 里无法把失败次数带回父进程
# EN: use a temp file rather than a pipe: a subshell cannot carry the failure count back to the parent
TMPL=/data/local/tmp/.aeprov_list.$$
printf '%s\n' "$LIST" > "$TMPL"
FAILN=0; OKN=0
while IFS='	' read -r rel src canon; do
    [ -n "${rel:-}" ] || continue
    if inject "${canon:-$src}" "$MODDIR/system/$rel"; then
        OKN=$((OKN+1))
    else
        FAILN=$((FAILN+1))
        say "  ^^ 失败：$src"
    fi
done < "$TMPL"
rm -f "$TMPL"

say "汇总：成功 $OKN，失败 $FAILN$( [ $APPLY = 1 ] || echo '（dry-run，未落盘）')"
echo "===== 完成 =====" >&2
[ "$FAILN" = 0 ] || exit 5
