#!/bin/sh
# v349_repo_scan.sh —— 发布前扫描（只读，不删不改任何文件）。用法: sh v349_repo_scan.sh <待发布目录>
# EN: v349_repo_scan.sh — pre-release scan (read-only, deletes and changes nothing). Usage: sh v349_repo_scan.sh <dir to release>
# 目的：找出不该上传到 GitHub 的东西：专有二进制、签名密钥、个人路径/账号、日志转储。输出到标准输出，请 the tester 原样保存。
# EN: Goal: find things that must not be uploaded to GitHub: proprietary binaries, signing keys, personal paths/accounts, log dumps. Output goes to stdout, save it verbatim.
D=${1:?用法: sh v349_repo_scan.sh <目录>}
echo "=== 1) 二进制/压缩包/密钥库（专有二进制与密钥不得上传）==="
find "$D" -type f 2>/dev/null | while read f; do
  case "$f" in *.jks|*.keystore|*.p12|*.pem|*.key) echo "[密钥] $f"; continue;; esac
  m=$(head -c 4 "$f" 2>/dev/null | od -An -tx1 | tr -d ' ')
  case "$m" in 7f454c46) echo "[ELF] $f";; 504b0304) echo "[ZIP/APK] $f";; 64657800*|6465780a) echo "[DEX] $f";; esac
done
echo "=== 2) 超过 2 MB 的文件 ==="
find "$D" -type f -size +2M 2>/dev/null | while read f; do echo "$f $(wc -c < "$f")"; done
echo "=== 3) 敏感字符串 ==="
grep -rIn -E 'eta_v108|storepass|keypass|password|passwd|secret|token|BEGIN (RSA|PRIVATE)' "$D" 2>/dev/null | head -50
grep -rIn -E 'ro\.serialno|ro\.boot\.serialno|android_id|IMEI|imsi|MAC:|[0-9a-f]{2}(:[0-9a-f]{2}){5}' "$D" 2>/dev/null | head -30
grep -rIn -E '/home/[a-z]|/root/|C:\\Users|@[A-Za-z0-9.-]+\.(com|cn|net)' "$D" 2>/dev/null | head -30
echo "=== 4) 日志/转储类文件（可能含个人数据）==="
find "$D" -type f \( -name '*.log' -o -name 'tombstone*' -o -name '*.pb' -o -name 'af_*.txt' -o -name 'audio_service.txt' -o -name 'policy.txt' -o -name '*.db' -o -name '*.sqlite*' -o -name '*.m4a' -o -name '*.wav' \) 2>/dev/null
echo "=== 5) 专有厂商字样（需人工判断是否为版权声明文件）==="
grep -rIl -i -E 'Dolby Laboratories|Motorola Mobility|Lunaris' "$D" 2>/dev/null | head -30
echo "=== 完成（本脚本不修改任何文件）==="
