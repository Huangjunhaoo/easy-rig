# ECRig 0.1.5 + ECAmp 0.2.33

[下载 Mac 安装包](https://github.com/Huangjunhaoo/easy-rig/releases/download/v0.2.33/ECRig-0.1.5-ECAmp-0.2.33-macOS-arm64.zip) · [SHA-256](https://github.com/Huangjunhaoo/easy-rig/releases/download/v0.2.33/ECRig-0.1.5-ECAmp-0.2.33-macOS-arm64.zip.sha256) · [发布说明](https://github.com/Huangjunhaoo/easy-rig/releases/tag/v0.2.33)

Apple Silicon · macOS 15.6 或更新 · AUv2 · NAM Core 0.6.1

## 0.2.33 更新

修复了 Live 连续快速开关 ECAmp 时偶发的短暂静音。宿主要求重置时，插件直接恢复已预热的模型和滤波器状态，清空卷积、混响等历史。处理新输入无需等待后台重建。

单次重置沿用原有的 15 毫秒淡入。连续重置之间的效果处理时间小于 100 毫秒时，淡入和噪声门检测继续推进，避免电平反复降到接近静音。原有 Swell、重采样延迟和旁通干声补偿保持不变。音色算法、参数、界面、预设格式和 ECRig 0.1.5 均未更改。

[查看 Live 实录对比和验证范围](Validation.md)

## 安装

请下载上方 Mac 安装包。GitHub 自动生成的源码归档用于构建，不含发布程序和完整安装资源。

1. 解压完整分享包，退出 Live 和其他音频宿主。第一次使用可直接保留 Defaults 文件夹原样。
2. 运行 Install.command。安装器会验证插件、设备和音色，备份被替换的文件。本包为本地签名，未经 Apple 公证。如果系统阻止运行，请核实来源和校验值，可按下表手动安装。
3. 重开 Live，在设置的 Plug-Ins 页面启用 Audio Units v2 并重新扫描。只用 AU 时，在 Audio Units → Chicken Chukka 中加载 ECAmp。使用设备栏调音器时，把“文稿 / M4L 插件”中的 ECRig.amxd 拖到有输入的音频轨，需要 Max for Live。
4. 调低监听音量，打开 Open Amp，确认 NAM 和 IR 两栏显示所需文件。需要恢复默认音色时，可在支持 AU 预设的宿主加载 ECAmp - Start Here.aupreset。该操作还会重置参数，请先保存当前音色。

## 默认音色

首次加载和召回使用旧默认路径的工程时，模型和箱体各自查找。依次尝试本账户的 ECAmpDefaults 文件夹、原文稿目录中的历史默认文件、FactoryDefaults-20261210 本地副本和插件包内的备用文件。同一栏有多个候选文件时会跳过 ECAmpDefaults 中有歧义的那类文件。未下载的云端占位文件、空文件和加载失败的默认文件会跳过。插件显示实际选中的文件名。修复素材后重新加载实例，默认栏会再次查找。

内置的 **ECAmp Studio Clean.nam** 为线性干净前级，**ECAmp Compact Cab.wav** 为合成箱体脉冲。这套备用音色与 ARCHER Fender Deluxe Reverb 1965 和 York Audio DXVB 的声音不同，包内不含这两份第三方素材。需要原音色时，请在安装前把自己有权使用的原模型和 IR 各一份放进 Defaults 再运行安装器。支持单输入单输出 NAM 和单声道或双声道 WAV。文件需已下载到本地。安装器保留自备文件名，验证两项及组合能出声后，备份并替换 ECAmpDefaults。留空则保留原目录。

点击文件夹图标可为当前实例自选文件。自选文件随工程保留路径，移机时应一并复制并重新定位。手动清空的栏位会保持空白。调音器下方的路径文字已移除，选取失败会在文件栏提示，已有可用音色继续工作。

## ECRig 和 MIDI 映射

旧名 Easy Rig。面板尺寸 380 × 169。顶栏从左至右为 Noise 和 Whisper 两个 0–10 小旋钮、Swell 开关及 Open Amp。调音表恢复全宽。三个控件与 Open Amp 打开的 ECAmp 双向同步。本次修复位于 AU 内，其他电脑也需要更新 ECAmp 才能得到相同的旁通和重置行为。

在 Live 中按 ⌘M，选中 Swell 并踩下踏板，然后分别选中 Noise 和 Whisper，转动所需的 MIDI 旋钮。再按 ⌘M 退出映射模式。控制器的 MIDI 输入需启用 Remote。没有预设固定 CC。请保存自己的 Live Set 以保留映射。打开旧工程时，保留其原有的 Easy Rig.amxd 或 ECAmp.amxd 文件。旧实例不会自动升级。

## 调音器

`ECRig.amxd` 内部已经运行一个 ECAmp AU，请勿再串联第二个音箱。它不会自动接管旁边已有 AU 的设置。设备栏显示音名、频率、偏差音分和指针。监听设为 In，或 Auto 并预备录制，逐根拨弦。Offset 提供五种补偿，Tune / Mute 静音音箱输出，同时继续分析原始输入。Live 设备旁路会放行干声。Open Amp 打开完整音箱面板。

## 手动安装与回退

退出音频宿主，先将同标识的旧版 Easy Rig.component 或 ECAmp.component 移到插件目录外备份。请复制整个组件，保留其中的 Resources 文件夹。下表中 ~ 代表当前用户。

| 项目 | 目标目录 |
|---|---|
| ECAmp.component | `~/Library/Audio/Plug-Ins/Components/` |
| ECRig.amxd | `~/Documents/M4L 插件/` |
| ECAmp - Start Here.aupreset | `~/Library/Audio/Presets/Chicken Chukka/ECAmp/` |
| 可选自备默认素材 | `~/Library/Application Support/Easy Rig/ECAmpDefaults/` |

自动备份位于 `~/Library/Application Support/Easy Rig/ECAmp-backup-日期时间.随机字符/`。回退时退出宿主，移出本次安装的对应项目，将备份放回原位并重新扫描。旧工程升级后建议另存副本，旧版本无法识别新版的默认标记。

## 构建与许可

项目代码见 LICENSE 和 Source/AU/THIRD_PARTY.md。源文件位于 Source/AU，包含构建所需依赖。Source/Wrapper 内含 Max 补丁、脚本和测试。运行 python3 Source/Wrapper/build.py 可重新封装设备。使用 CMake 3.22+、Apple 开发工具与 macOS SDK，从包根目录构建。

```sh
cmake -S Source/AU -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.6
cmake --build build --target EasyRig_AU ecamp_check -j 4
```

编译不会自动安装。完整性核对可在解压根目录运行 `shasum -a 256 -c SHA256SUMS.txt`。版本测试范围见 Validation.md。
