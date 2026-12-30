# 依赖和许可证

ECAmp 0.2.33 · 2026-12-30

| 组件 | 使用范围 / 许可 |
|---|---|
| Easy Rig 自有代码 | 参数、状态、单旋钮界面、线程与模型管理、调音算法、专用验证工具；AGPL-3.0-only |
| Easy Spring 0.1.0 | 本次对话已构建和验证的原创色散弹簧核心，复制其原始 `Spring.h`；AGPL-3.0-only |
| JUCE 8.0.6 | AU 和图形框架，选择 AGPLv3 开源许可，保留其 LICENSE.md 及内含依赖声明 |
| NeuralAmpModelerCore | 官方提交 `91d7a1391d01f7081c055560393658828ba825ce`（官方 v0.6.1；Plugin v0.8.1 gitlink），MIT，版权 Steven Atkinson；实际 NAM 推理和 WAV IR / FFT 卷积 |
| Eigen | NAM Core 指定提交 `bc3b39870ecb690a623a3f49149a358b95c5781d`，主要为 MPL2；其他 notices 见 COPYING 文件 |
| nlohmann/json | NAM Core 附带的 JSON 解析库，MIT，声明在其头文件中 |
| AudioDSPTools | 指定提交 `0827c6c2fc0deced568536142ea86f189e0b98a1`，项目为 MIT；本版使用其 ResamplingContainer / LanczosResampler，文件还保留 iPlug2 / Cockos WDL / Surge 的许可与来源说明。Lanczos 文件说明 GPL-3.0-or-later，并附 MIT/BSD 使用许可的特别说明。完整保留全部文件声明。整体仍按 AGPLv3 发行。 |

ECAmp 0.2.33 在原有 Slim 补丁基础上，为 NAM Core v0.6.1 添加了预热状态的保存和恢复，为 AudioDSPTools 的门限检测器、滤波器和重采样器添加了复位方法。修改文件见 NAM-LOCK.json 的 core_patches，路径相对于 third_party/NeuralAmpModelerCore。Eigen 源码未修改。本版另外编译 AudioDSPTools 的 NoiseGate.cpp、RecursiveLinearFilter.cpp 和 dsp.cpp；EQ 频率、Q 和增益映射由 NAM 插件 MIT 源码 ToneStack.cpp 移植至 src/GatewayControls.h，并保留来源声明。`src/Engine.h` 提供重采样头文件预期的 PI / DEFAULT_BLOCK_SIZE 常量，没有引入 Gateway 的品牌图形或拷贝其可执行插件。

官方 NAM 插件仓库说明 Gateway 是作者提供的预编译 fork；不能据此把整个 Gateway 发行物一概视作本项目可重分发的 MIT 代码。本项目直接使用经核对的官方 NAM Core MIT 源码，另写 AU 和界面，不依赖 Gateway 安装来处理音频。

## 私人素材

用户选择的 Legacy ARCHER 模型及 York Audio YA DXVB 112 Mix 01 IR 从本机原始路径读取，不打入开源包。这里的开源代码许可证不授予第三方模型和商业 IR 的转发权。默认路径、文件摘要和验证记录只用于识别本机所测素材。

## 来源

- https://github.com/sdatkinson/NeuralAmpModelerCore
- https://github.com/sdatkinson/NeuralAmpModelerCore/blob/main/LICENSE
- https://github.com/sdatkinson/NeuralAmpModelerPlugin/blob/main/README.md
- https://github.com/sdatkinson/AudioDSPTools
- https://github.com/juce-framework/JUCE/blob/8.0.6/LICENSE.md
- https://gitlab.com/libeigen/eigen

Easy Rig 是新制作的非官方整合插件，不是 Gateway 或 Fender 的官方发行版本。

## 0.2.0 的官方插件参考文件

`third_party/NAMPluginReference` 保留取得的官方 NeuralAmpModeler.cpp/.h、ToneStack.cpp/.h 及 MIT LICENSE，来源为 https://github.com/sdatkinson/NeuralAmpModelerPlugin 。这些参考文件不整体编译进插件；噪声门和滤波器实际使用随 NAM Core 固定版本附带的 AudioDSPTools 实现。新增 Offset 表由用户提供，实现代码属于本项目。

## 0.2.2 外观参考

旋钮外观参考 Fender Pure Vintage Black/Silver Skirted Amplifier Knobs：
https://www.fender.com/products/pure-vintage-black-silver-skirted-amplifier-knobs

所有旋钮均用本项目原创矢量绘图实现，未嵌入产品照片或 Fender 商标。

## Noise 发生器

`src/Noise.h` 的均匀噪声相加及一阶低通结构改编自 Jatin Chowdhury 的 CHOW Tape Model `DegradeNoise.h` / `DegradeFilter.h`，上游固定提交 `604372e4ffd9690c3e283362e4598cb43edbb475`，GPL-3.0。原始文件、DegradeProcessor.cpp 参考、完整 GPLv3 和文件 SHA-256 均保留在 `third_party/CHOWTapeNoise`。源仓库：https://github.com/jatinchowdhury18/AnalogTapeModel 。改编部分保留 GPLv3；与本项目 AGPLv3 部分的结合依 GPLv3 第 13 节，保留两种许可全文。

本项目增加 80 Hz 高通与 6 kHz 低通、采样率补偿、每实例生成器和 20 ms 旋钮音量平滑。0.2.6 增加跟随原始吉他的包络，噪声在弹簧之后、箱体之前混入。Tune / Mute 在最终输出同时静音吉他与噪声。

0.2.7 的噪声颗粒调制、Tone 与可调演奏包络由 Easy Rig 在上述噪声发生器上实现。

0.2.8 在现有 Texture 中加入拨弦起音检测和短颗粒包络。

0.2.9 新增 Easy Rig 自有的合成 Whisper。气声、共振和时间变化全部在插件中生成，无附带语音样本或额外依赖。

## ECAmp 0.2.30 的人声

本次分享已获录音提供者确认，保留插件内嵌的原有人声及对应的 WhisperVoiceData.h。该文件开头的本机使用备注来自制作时的版本。分享确认适用于本包。录音没有另行声明为 CC0。旧 Easy Rig 0.2.10 的 CC0 素材说明不适用于本版。没有附带原始录音文件。

## 源码构建

见根目录 README.md。NAM-LOCK.json 记录源码制作时的依赖和补丁，installed 指构建时的状态。

## ECAmp 0.2.31

内嵌人声沿用上一版，内容未更改。Studio Clean 线性模型与 Compact Cab 合成脉冲由 tools/make_factory.py 生成，和本项目代码一并提供。没有打包第三方默认模型、箱体或用户的自选素材。
