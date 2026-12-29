#!/bin/bash
# 官方 SDK 太大，不进仓库。仓库里存两样东西：
#   firmware/src/xh_lua   我们写的固件源码
#   firmware/sdk.patch    对 SDK 其他文件的改动
# 用法: tools/sdk.sh save     SDK -> 仓库（build.sh 编译成功后会自动做）
#       tools/sdk.sh restore  仓库 -> 刚克隆下来的 SDK
#       tools/sdk.sh check    两边是否一致
set -euo pipefail; cd "$(dirname "$0")/.."
SDK=xiaohong-fbb_ws63; SUB=src/application/samples/peripheral/xh_lua; SRC=firmware/src/xh_lua; PATCH=firmware/sdk.patch
URL=https://atomgit.com/xiaohong-ai/xiaohong-fbb_ws63.git; COMMIT=151ec5c22657cd7d9b5f328f7867a3f71a6fddc5
rest() { (cd $SDK; I="$(mktemp)"; cp .git/index "$I"; export GIT_INDEX_FILE="$I"; git add -N .; git diff --binary -- . ":(exclude)$SUB"; rm -f "$GIT_INDEX_FILE"); }
[ -d $SDK/.git ] || { echo "没有 SDK，先运行："; echo "  git clone $URL && git -C $SDK checkout $COMMIT"; exit 1; }
case "${1:-}" in
  save) mkdir -p $SRC; rsync -a --delete --exclude __pycache__ --exclude .DS_Store $SDK/$SUB/ $SRC/; rest > $PATCH; echo "源码已同步到 firmware/";;
  restore) [ -z "$(git -C $SDK status --porcelain)" ] || { echo "SDK 里已有改动，不覆盖"; exit 1; }
    git -C $SDK apply "$PWD/$PATCH"; rsync -a $SRC/ $SDK/$SUB/; echo "SDK 已还原，可以 ./build.sh";;
  check) A="$(rsync -rcn --delete --out-format='%n' --exclude __pycache__ --exclude .DS_Store $SDK/$SUB/ $SRC/ | grep -v '/$' || true)"; B="$(rest | git hash-object --stdin)"
    [ -z "$A" ] || { echo "源码不一致："; echo "$A"; exit 1; }; [ "$B" = "$(git hash-object $PATCH)" ] || { echo "补丁不一致"; exit 1; }; echo "一致";;
  *) sed -n 2,8p "$0"; exit 1;;
esac
