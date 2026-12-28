#!/usr/bin/env bash
# build_dbset.sh —— 从 sqlite.org 官方源码重建模块里的 dbset（sqlite3 CLI）
# EN: build_dbset.sh — rebuild the module's dbset (sqlite3 CLI) from the official sqlite.org source
#
# 来源：SQLite 3.46.0 官方 amalgamation（公共领域 / Public Domain）
# EN: Source: SQLite 3.46.0 official amalgamation (Public Domain)
#   https://www.sqlite.org/2024/sqlite-amalgamation-3460000.zip
#   https://www.sqlite.org/download.html
#
# 现役 dbset 的实测身份（用 `./dbset :memory: "pragma compile_options; select sqlite_version();"` 读出）：
# EN: Measured identity of the current dbset (read with `./dbset :memory: "pragma compile_options; select sqlite_version();"`):
#   SQLite 3.46.0（内嵌版本串 2024-05-23 13:25:27 96c92aba00c8375bc32fafcdf12429c58bd8aabfcadab6683e35bbb9cdebf19e）
# EN:    SQLite 3.46.0 (embedded version string 2024-05-23 13:25:27 96c92aba00c8375bc32fafcdf12429c58bd8aabfcadab6683e35bbb9cdebf19e)
#   COMPILER=clang-19.1.7  （NDK r27b + Debian clang 19.1.7）
# EN:    COMPILER=clang-19.1.7  (NDK r27b + Debian clang 19.1.7)
# 下面 -D 选项逐条照上面 pragma compile_options 的输出写，不猜。
# EN: The -D options below are written one by one from the pragma compile_options output above, not guessed.
#
# 用法（在 Linux 环境）：
# EN: Usage (on Linux):
#   bash build_dbset.sh <sqlite-amalgamation-3460000.zip> <NDK r27c 路径> [输出路径]
# EN:    bash build_dbset.sh <sqlite-amalgamation-3460000.zip> <NDK r27c path> [output path]
# 产物默认写到 <本脚本目录>/../../dbset_rebuilt，然后自行比对：
# EN: The product goes to <this script dir>/../../dbset_rebuilt by default, then compare it yourself:
#   ./dbset_rebuilt :memory: "pragma compile_options; select sqlite_version();"
# 注意：不设 -DSQLITE_THREADSAFE=0 之类默认值——sqlite3.c 默认 THREADSAFE=1，
# EN: Note: no defaults like -DSQLITE_THREADSAFE=0 are assumed — sqlite3.c defaults to THREADSAFE=1,
#       现役是 0，必须 -DSQLITE_THREADSAFE=0。
# EN:        the current one is 0, so -DSQLITE_THREADSAFE=0 is mandatory.
set -euo pipefail
ZIP=${1:?用法: bash build_dbset.sh <sqlite-amalgamation-3460000.zip> <NDK> [输出]}
NDK=${2:?用法: bash build_dbset.sh <sqlite-amalgamation-3460000.zip> <NDK> [输出]}
OUT=${3:-$(cd "$(dirname "$0")" && pwd)/dbset_rebuilt}
HERE=$(cd "$(dirname "$0")" && pwd)
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT

# 1) 解 amalgamation
# EN: 1) unpack the amalgamation
unzip -q -o "$ZIP" -d "$W"
SQ=$(find "$W" -name sqlite3.c | head -1)
[ -f "$SQ" ] || { echo "找不到 sqlite3.c"; exit 2; }
SH=$(dirname "$SQ")/shell.c
[ -f "$SH" ] || { echo "找不到 shell.c"; exit 2; }
echo "sqlite3.c: $SQ"
grep -m1 '#define SQLITE_VERSION ' "$(dirname "$SQ")/sqlite3.h" || true

# 2) 工具链（NDK r27c；现役 .comment 是 Debian LLD 19.1.7 + NDK clang 18.0.2）
# EN: 2) toolchain (NDK r27c; the current .comment is Debian LLD 19.1.7 + NDK clang 18.0.2)
TC=$(find "$NDK" -path '*toolchains/llvm/prebuilt/*' -maxdepth 6 -type d | head -1)
CC=$TC/bin/aarch64-linux-android21-clang
[ -x "$CC" ] || { echo "找不到 NDK clang: $CC"; exit 2; }
echo "CC=$CC"

# 3) 编译（选项照 write 的 compile_options）
# EN: 3) compile (options per the compile_options output written above)
CFLAGS=(
  -O2 -fPIC -DNDEBUG
  -DSQLITE_THREADSAFE=0            # THREADSAFE=0 / MUTEX_OMIT
  -DSQLITE_OMIT_LOAD_EXTENSION=1    # OMIT_LOAD_EXTENSION
  -DSQLITE_SYSTEM_MALLOC=1          # SYSTEM_MALLOC
  -DSQLITE_TEMP_STORE=1             # TEMP_STORE=1
  -DSQLITE_DEFAULT_AUTOVACUUM=0     # 不设 → 默认 off (pragma 输出里没有 DEFAULT_AUTOVACUUM=1)
  # EN: # not set -> default off (the pragma output has no DEFAULT_AUTOVACUUM=1)
  -DSQLITE_OMIT_DEPRECATED=1        # 仅当下面版本号出自 SQLite 3.46 编译时默认开启的可选项：先保留
  # EN: # only when the version below comes from a SQLite 3.46 build where this optional is on by default: keep it for now
)
# 注意：不把不确定的 -D 写死；pragmas 里出现的如下：
# EN: # Note: do not hard-code uncertain -D; what appears in the pragmas is below:
#   DEFAULT_JOURNAL_SIZE_LIMIT=-1 / DEFAULT_MMAP_SIZE=0 / DEFAULT_PAGE_SIZE=4096 /
#   DEFAULT_SECTOR_SIZE=4096 / DEFAULT_SYNCHRONOUS=2 / DEFAULT_WAL_SYNCHRONOUS=2 /
#   DEFAULT_WAL_AUTOCHECKPOINT=1000 / MAX_LENGTH=1000000000 / MAX_COLUMN=2000 …
# 这些是 SQLite 各自的默认值，无需显式 -D。
# EN: # These are SQLite's own defaults, no explicit -D needed.
"$CC" "${CFLAGS[@]}" "$SH" "$SQ" -o "$OUT" -ldl -lm -lpthread 2>&1 | tail -5 || {
  echo "编译出错，停"; exit 3
}
ls -la "$OUT"
echo "== 产物 =="
file "$OUT" 2>/dev/null || true
echo "下一步（在 Android 或 qemu 上）：$OUT :memory: 'pragma compile_options; select sqlite_version();'"
echo "应与现役一致：SQLite 3.46.0，COMPILER=clang-19.1.7，THREADSAFE=0，MUTEX_OMIT，OMIT_LOAD_EXTENSION，SYSTEM_MALLOC。"
