# volante-mac — 0.4.5

当前分享版：**0.4.5**（2026-12-02）。[下载 Mac 分享包](https://github.com/Huangjunhaoo/volante-mac/releases/download/v0.4.5/Volante-0.4.5-Mac.zip) · [发布页与 SHA-256 校验](https://github.com/Huangjunhaoo/volante-mac/releases/tag/v0.4.5)

修复 AU 离散参数文本的 CoreFoundation 所有权泄漏。DSP、界面和预设格式保持兼容。

先退出音频宿主，再运行 ZIP 内的 `Install.command`。安装器备份旧程序，只替换软件，不复制或覆盖现有用户预设、槽位或设置。包内工厂预设仅供手动参考。

本次完整项目源码、构建说明和第三方授权在分享 ZIP 的 **Source** 目录；GitHub 标签自动生成的 Source code 压缩包不是本次修复源码。AU 已在本机安装并通过 auval、签名及二进制核验；51 个已有预设/设置文件核对无变化。未完成所有 DAW、多小时真实演奏验收。

<details>
<summary>历史项目说明（其中的版本及下载链接可能已过期）</summary>

# Volante 0.4.4

Chicken Chukka · Four-head magnetic echo for macOS.

Apple Silicon standalone application and AU v2 effect. Requires macOS 12 or later. Download the Mac package from [Releases](https://github.com/Huangjunhaoo/volante-mac/releases/tag/v0.4.4).

![Volante panel](preview/Panel.png)

## 定档内容

- Studio / Drum / Tape 三种介质、四个播放磁头及独立反馈开关。
- Mechanics、Wear、Rec Level、Low Cut、Spacing、Spring / Decay、三档 Speed。
- 每个磁头独立 Pan / Level；Pan 增加固定中央零点线，双击回中。
- SOS、Reverse、Pause、Hold、Splice 和 Clear tails。
- 300 个预设位置，含 004 Drum 200 ms、005 Tape Stereo Spring、006 Warm Tape；127 为 Manual。
- AU 提供单声道或双声道输入、固定双声道输出、Host sync、MIDI CC / PC 与工程状态保存。
- 亮黄色机身与同色系图标，顶栏 IN / WET / OUT 电平表，右侧 Live edit 和 Presets。无 EXP 控制。

![Head pan controls](preview/Head-pans.png)

## 安装与使用

1. 退出音频宿主，将 `Volante.component` 复制到 `~/Library/Audio/Plug-Ins/Components/`。
2. 将 `Volante.app` 复制到 `~/Applications/`；单独使用时选择音频接口和吉他输入。
3. 重开 Live / Logic，在 **Chicken Chukka → Volante** 中加载 AU。AU 使用宿主轨道输入。
4. 需要独立磁头声像时，将 **Live edit → I/O → Output mode** 设为 **Stereo**。Warm Tape 原机预设保存的是 Mono Sum。
5. 单声道音箱 / 箱体插件应放在 Volante 前面。本机 Live 实录确认：`Volante → Gateway` 会被 Gateway 合并；`Gateway → Volante` 保留磁头左右声像。

应用和 AU 采用本地 ad hoc 签名，未作 Apple 公证。预设存在用户目录，替换插件不会清除它们。SOS 音频缓冲和未衰减完的尾音不会随工程恢复。

## 验证范围

0.4.4 的改动为 Pan 零点线。面板预览和 AU 加载检查通过；AU 检查日志中的组件版本可能保留注册缓存，发布清单和 bundle plist 记录实际二进制版本。

48 kHz Live 实时立体声 Resampling 已逐个验证四个磁头左右声像：全左时 R 数字静音，全右时 R/L 差约 24.04 dB。修正效果链后，原参数吉他回录的 L/R 相关度为 0.612。测量记录见 `validation/` 和 [Live 路由记录](docs/LIVE-STEREO-0.4.3.md)。

声音基线来自固件静态分析、原机受控测量与吉他 A/B。测过的设置见 [Drum 马达与反馈](docs/DRUM-PHASE-0.2.13.md)、[三介质 / 四头 / Spring](docs/ENSEMBLE-0.2.12.md)。这些结果不代表全部旋钮组合都已与原机等同。

## 从源码构建

安装 Xcode Command Line Tools 和 CMake 3.22+。源码依赖 JUCE 8.0.6：

```sh
git clone --depth 1 --branch 8.0.6 https://github.com/juce-framework/JUCE.git deps/JUCE
sh tools/build.sh VolanteStudy_AU
sh tools/build.sh VolanteStudy_Standalone
```

也可通过 `JUCE_DIR` / `CMAKE_BIN` 指定依赖。构建目标为 arm64，产物位于 `build/VolanteStudy_artefacts/Release/`。定档包的 `Source/` 与本仓库代码一致。

独立、非官方研究项目；与 Strymon 无隶属或背书关系。第三方依赖见 [THIRD-PARTY.md](THIRD-PARTY.md)。


</details>
