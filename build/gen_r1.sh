#!/bin/bash
AIDL="/tmp/bt35/android-15/aidl"; LIB="/tmp/bt35/android-15/lib64"
HI="/tmp/hi17r1"; SH="/tmp/sh17r1"
run() { LD_LIBRARY_PATH=$LIB qemu-x86_64 -L / "$AIDL" "$@"; }
gen() {
  n=$1; en=$2; tm=$3; O=/tmp/genr1_$n
  rm -rf $O; mkdir -p $O/include
  M="$HI/audio/aidl/aidl_api/android.hardware.audio.effect/$en
$HI/audio/aidl/aidl_api/android.hardware.audio.common/4
$HI/common/aidl/aidl_api/android.hardware.common/2
$HI/common/fmq/aidl/aidl_api/android.hardware.common.fmq/1
$SH/media/aidl_api/android.media.audio.common.types/$tm
$SH/media/aidl_api/android.media.audio.eraser.types/2"
  I=""; SRC=""
  for m in $M; do
    [ -d "$m" ] || { echo "  MISSING $m"; return 1; }
    I="$I -I $m"; SRC="$SRC $(find $m -name '*.aidl')"
  done
  echo "== gen $n (effect=$en types=$tm)"
  run --lang=ndk -o $O -h $O/include --structured --stability=vintf --min_sdk_version=31 $I $SRC 2>&1 | tail -3
  echo "   头=$(find $O -name '*.h'|wc -l) cpp=$(find $O -name '*.cpp'|wc -l)"
}
gen v4 4 4
