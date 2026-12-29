# Changelog

## 0.4.6 — 2026-12-30

- 用 MIDI 保存预设后立即恢复工程，保存的槽位会保留发出保存指令时的参数和名称。
- 从 Manual 依次切到旧版预设和带路由的预设，再用 PC 127 返回，湿声比例和输出模式可以一起恢复。
- 开启 Global Time 后，保留的 Time 和 Tap 时间不会让刚加载的预设出现编辑星号。其他参数的改动仍会标记。

保留 0.4.5 的音频算法、界面、AU 身份与预设格式。支持 Apple Silicon Mac 和 macOS 15.6 或更高版本，含 Standalone 与 AU。应用采用本地临时签名，未经过 Apple 公证。

## 0.4.5 — 2026-12-02

- Fixed AU parameter text ownership.

## 0.4.4 — 2026-11-28

- Freeze the accepted yellow panel and current magnetic echo / Spring DSP baseline.
- Add a fixed zero reference to the four head Pan sliders.
- Preserve stereo-only AU output negotiation, host state, MIDI and preset behaviour.
- Verify actual stereo head output by recording Ableton Live Resampling; place mono Gateway processing before Volante.
