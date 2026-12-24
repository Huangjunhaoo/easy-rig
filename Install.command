#!/bin/zsh
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
autoload -Uz is-at-least
die() { print -u2 -- "$*"; exit 1; }
cd "${0:A:h}"
[[ "$HOME" == /* && "$HOME" != / ]] || die "请在个人账户下安装。"
[[ "$(uname -m)" == arm64 || "$(sysctl -n hw.optional.arm64)" == 1 ]] && is-at-least 15.6 "$(sw_vers -productVersion)" || die "需要 Apple Silicon 和 macOS 15.6 或更新版本。"
shasum -a 256 -c Payload.sha256 || die "文件校验失败，请重新解压。"
codesign --verify --strict --deep ECAmp.component
base="$HOME/Library/Audio/Plug-Ins/Components"
support="$HOME/Library/Application Support/Easy Rig"
assets="$support/ECAmpDefaults"
device="$HOME/Documents/M4L 插件/ECRig.amxd"
preset="$HOME/Library/Audio/Presets/Chicken Chukka/ECAmp/ECAmp - Start Here.aupreset"
au="$base/ECAmp.component"
legacy="$base/Easy Rig.component"
factory="ECAmp.component/Contents/Resources/Factory"
check="./Tools/ecamp_check"
[[ -x "$check" ]] || die "找不到素材检查工具，请完整解压。"
codesign --verify --strict "$check"
for item in "$au" "$legacy" "$device" "$preset" "$assets"; do
  [[ ! -L "$item" ]] || die "目标是符号链接，请手动核对 $item"
done
for item in "$au" "$legacy" "/Library/Audio/Plug-Ins/Components/ECAmp.component" "/Library/Audio/Plug-Ins/Components/Easy Rig.component"; do
  [[ -e "$item" ]] || continue
  [[ "$item" == "$base/"* ]] || die "检测到系统级同名组件，请先手动处理 $item"
  plist="$item/Contents/Info.plist"
  [[ "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$plist")" == audio.chickenchukka.easyrig ]] || die "同名插件标识不符，已中止。"
  version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$plist")
  is-at-least "$version" 0.2.31 || die "已安装更新版本 $version，保留原件。"
done
for item in "$device" "$preset"; do
  [[ ! -e "$item" || -f "$item" ]] || die "目标不是文件，请手动核对 $item"
done
models=(Defaults/*.[nN][aA][mM](.N))
cabs=(Defaults/*.[wW][aA][vV](.N))
copy_pair=0
if (( $#models + $#cabs > 0 )); then
  (( $#models == 1 && $#cabs == 1 )) || die "Defaults 请放入一对 .nam 和 .wav，或留空使用现有或内置音色。"
  nam=${models[1]:t}
  ir=${cabs[1]:t}
  [[ -s "$models[1]" && -s "$cabs[1]" ]] || die "素材为空。"
  [[ ! -e "$assets" || -d "$assets" ]] || die "默认素材目录异常。"
  copy_pair=1
fi
"$check" "$factory/ECAmp Studio Clean.nam" "$factory/ECAmp Compact Cab.wav" || die "内置音色自检失败，未安装。"
mkdir -p "$support" "$base" "${device:h}" "${preset:h}"
save=$(mktemp -d "$support/ECAmp-backup-$(date +%Y%m%d-%H%M%S).XXXXXX")
stage=$(mktemp -d "$support/.ECAmp-stage.XXXXXX")
typeset -a old new
old=(); new=()
finished=0
finish() {
  local result=$? item
  set +e
  if (( !finished )); then
    for item in "${new[@]}"; do
      if [[ -e "$item" ]]; then mv "$item" "$stage/failed-${item:t}"; fi
    done
    for item in "${old[@]}"; do
      if [[ ! -e "$item" && -e "$save/${item:t}" ]]; then mv "$save/${item:t}" "$item"; fi
    done
    if (( $#old == 0 && $#new == 0 )); then
      rmdir "$save" 2>/dev/null || true
      if [[ "$stage" == "$support"/.ECAmp-stage.* && -d "$stage" && ! -L "$stage" ]]; then
        /bin/rm -rf -- "$stage"
      fi
    else
      print -u2 -- "安装中断。请核对备份 $save 和暂存目录 $stage"
    fi
  else
    rmdir "$stage" 2>/dev/null || true
    rmdir "$save" 2>/dev/null || print -- "旧文件已备份到 $save"
  fi
  return $result
}
trap finish EXIT
trap 'exit 130' INT TERM HUP
ditto ECAmp.component "$stage/ECAmp.component"
codesign --verify --deep --strict "$stage/ECAmp.component"
cp ECRig.amxd "$stage/ECRig.amxd"
cp "${preset:t}" "$stage/${preset:t}"
if (( copy_pair )); then
  pair="$stage/${assets:t}"
  mkdir "$pair"
  cp "$models[1]" "$pair/$nam"
  cp "$cabs[1]" "$pair/$ir"
  cmp "$models[1]" "$pair/$nam"
  cmp "$cabs[1]" "$pair/$ir"
  "$check" "$pair/$nam" "$factory/ECAmp Compact Cab.wav" || die "NAM 无法加载、声道不支持或无有效输出。请更换模型。旧文件保持原样。"
  "$check" "$factory/ECAmp Studio Clean.nam" "$pair/$ir" || die "IR 无法加载或无有效输出。请更换单声道或双声道 WAV。旧文件保持原样。"
  "$check" "$pair/$nam" "$pair/$ir" || die "模型和 IR 组合没有有效输出，未替换原文件。"
fi
previous=("$legacy" "$au" "$device" "$preset")
if (( copy_pair )); then previous+=("$assets"); fi
for item in "${previous[@]}"; do
  if [[ -e "$item" ]]; then
    old+=("$item")
    mv "$item" "$save/${item:t}"
  fi
done
targets=("$au" "$device" "$preset")
if (( copy_pair )); then targets+=("$assets"); fi
for item in "${targets[@]}"; do
  [[ ! -e "$item" ]] || die "目标已变动，安装中止。"
  new+=("$item")
  mv "$stage/${item:t}" "$item"
done
codesign --verify --deep --strict "$au"
diff -qr ECAmp.component "$au"
cmp ECRig.amxd "$device"
cmp "${preset:t}" "$preset"
finished=1
print -- "ECAmp 0.2.31 已安装。重开 Live，启用并重新扫描 Audio Units v2。"
print -- "调音器设备 $device"
print -- "已启用默认音色自动查找。未找到可用的本地素材时会使用内置音色。"
