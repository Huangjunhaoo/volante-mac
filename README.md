# Volante 0.4.6

[下载 Mac 安装包](https://github.com/Huangjunhaoo/volante-mac/releases/download/v0.4.6/Volante-0.4.6-Mac.zip) · [SHA-256](https://github.com/Huangjunhaoo/volante-mac/releases/download/v0.4.6/Volante-0.4.6-Mac.zip.sha256) · [发布说明](https://github.com/Huangjunhaoo/volante-mac/releases/tag/v0.4.6)

Chicken Chukka · Four-head magnetic echo for macOS.

Apple Silicon standalone application and AU v2 effect. Requires macOS 15.6 or later. Download the Mac package from [Releases](https://github.com/Huangjunhaoo/volante-mac/releases/tag/v0.4.6).

![Volante panel](preview/Panel.png)

## 主要功能

- Studio / Drum / Tape 三种介质、四个播放磁头及独立反馈开关。
- Mechanics、Wear、Rec Level、Low Cut、Spacing、Spring / Decay、三档 Speed。
- 每个磁头独立 Pan / Level，Pan 增加固定中央零点线，双击回中。
- SOS、Reverse、Pause、Hold、Splice 和 Clear tails。
- 300 个预设位置，含 004 Drum 200 ms、005 Tape Stereo Spring、006 Warm Tape，127 为 Manual。
- AU 提供单声道或双声道输入、固定双声道输出、Host sync、MIDI CC / PC 与工程状态保存。
- 亮黄色机身与同色系图标，顶栏 IN / WET / OUT 电平表，右侧 Live edit 和 Presets。无 EXP 控制。

![Head pan controls](preview/Head-pans.png)

## 安装与使用

1. 退出音频宿主，将 `Volante.component` 复制到 `~/Library/Audio/Plug-Ins/Components/`。
2. 将 `Volante.app` 复制到 `~/Applications/`，单独使用时选择音频接口和吉他输入。
3. 重开 Live / Logic，在 **Chicken Chukka → Volante** 中加载 AU。AU 使用宿主轨道输入。
4. 需要独立磁头声像时，将 **Live edit → I/O → Output mode** 设为 **Stereo**。Warm Tape 原机预设保存的是 Mono Sum。
5. 单声道音箱 / 箱体插件应放在 Volante 前面。历史 Live 实测表明，`Volante → Gateway` 会被 Gateway 合并，`Gateway → Volante` 保留磁头左右声像。

应用和 AU 采用本地 ad hoc 签名，未作 Apple 公证。预设存在用户目录，替换插件不会清除它们。SOS 音频缓冲和未衰减完的尾音不会随工程恢复。

## 本次修复和验证

MIDI 保存后立即恢复宿主工程仍能正确写入刚保存的预设。连续切换不同类型的预设再返回 Manual 时，程序会恢复湿声比例与输出模式。Global Time 已开启时，保留时间不会误触发编辑星号。

15 组 AU 离线测试的 3,762,000 个浮点采样值与 0.4.5 一致。详见[本版测试说明](validation/0.4.6.md)。此前的原机测量和 Live 验证属于历史结果。

## 从源码构建

请使用 JUCE 8.0.6 并应用随附的 AU 内存修复补丁。具体命令见[构建与回归测试](BUILD.md)。

本项目为独立的非官方研究，与 Strymon 无隶属或背书关系。第三方依赖见 [THIRD-PARTY.md](THIRD-PARTY.md)。
