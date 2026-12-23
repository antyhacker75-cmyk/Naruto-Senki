#!/bin/bash
# 编译 Mac 版，结果放在 dist/。
#   ./build-mac.sh         正式版
#   ./build-mac.sh asan    带内存检查的测试版，运行较慢，只用来找崩溃
set -euo pipefail
cd "$(dirname "$0")"

mode="${1:-release}"
lib="scripting/lua/luajit/mac/libluajit.a"
[ -f "$lib" ] || { echo "Missing $lib. Follow the macOS LuaJIT build steps in README.md."; exit 1; }

case "$mode" in
  # 工程里的 Release 没有开优化；后两个选项让老引擎代码在优化后行为不变
  release) config=Release; name="火影战绩"; extra=(GCC_OPTIMIZATION_LEVEL=2 "OTHER_CFLAGS=-fno-strict-aliasing -fno-delete-null-pointer-checks") ;;
  asan)    config=Debug;   name="火影战绩-内存检查"; extra=(-enableAddressSanitizer YES "OTHER_CFLAGS=-O1 -fsanitize-recover=address") ;;
  *) echo "用法：$0 [release|asan]"; exit 1 ;;
esac

derived="$PWD/.derived/$mode"
xcodebuild -project projects/NarutoSenki/proj.mac/hello.xcodeproj -scheme hello -configuration "$config" \
  -derivedDataPath "$derived" -destination "platform=macOS,arch=arm64" \
  MACOSX_DEPLOYMENT_TARGET=13.3 COMPILER_INDEX_STORE_ENABLE=NO ${extra[@]+"${extra[@]}"} build

built="$derived/Build/Products/$config/hello.app"
app="dist/$name.app"
mkdir -p dist
rm -rf "$app"
cp -Rc "$built" "$app"
cp scripting/lua/luajit/COPYRIGHT "$app/Contents/Resources/LuaJIT-COPYRIGHT.txt"
if [ "$mode" = asan ]; then
  # 换一个标识，测试时不会读写正式版的设置
  /usr/libexec/PlistBuddy -c "Set :CFBundleIdentifier re.naruto.game.test" "$app/Contents/Info.plist"
fi
codesign --force --deep --sign - "$app"
codesign --verify --deep "$app"
echo "完成：$app"
