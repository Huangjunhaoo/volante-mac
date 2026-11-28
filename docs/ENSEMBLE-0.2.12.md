# Volante Echo Study 0.2.12

试弹独立版走 828 的吉他输入 1，保存档为 Drum、常速 200 ms、Mechanics 76%、Repeats 76%、Low Cut 35%、Stereo、Spring 56%、Decay 78%、Wet Mix 43%。发行目录附有这个 Drum 档和先前的 Tape 档。

## Drum 停弦与弹簧

在原机 1.71 上以同一段扫频区分吉他直接送入弹簧的声音和第四磁头的送声。Spring 56%、Decay 78%、Rec Level 居中时，原有 Drum 直送在 125–500 Hz 比原机轻 3.60 dB。以 110 Hz–8.8 kHz 的扫频拟合直送的低频和高频增益，转折频率约 3.95 kHz。新版本在 125–500 Hz 的差为 +0.01 dB。固件 DSP 1.70 的 0B0D5A–0B0D7E 和 0B0F48–0B0F74 支持分别处理直送和磁头送声；滤波系数取自实测。

用同一文件中预留的吉他停弦验证，按 20 ms 分窗计算有效尾音的平均绝对电平误差。Drum 单独 Spring 由 3.63 降至 0.06 dB；再打开第四头播放、关闭反馈，由 0.63 降至 0.33 dB。以上前后对照使用同一套已经校正的 MIDI 刻度，专门衡量弹簧直送的修改。另两档衰减、Rec Level 高低档及第四头强反馈分别用独立回录核对。[Spring 基线](evidence/ensemble/springs/old.json) · [本版](evidence/ensemble/springs/new.json) · [其他衰减](evidence/ensemble/spring-check/new.json)

三种介质单独开启 Spring，Rec Level 在 MIDI 0、64、96、127 时的相对电平约为 +2.00、0、−0.15、+2.50 dB。独立版在实测位置之间按 dB 插值，磁头的录音增益沿用独立路径。保存的 Tape 档使用中位 Rec Level，九个 Tape Stereo 与 Spring 的既有离线渲染和 0.2.11 逐字节一致。[Rec Level 交叉对照](evidence/ensemble/spring-rec/new.json) · [保留项的指纹](evidence/ensemble/verification.json)

## 四头反馈

USER 1.70 的 080195E8 与从 08026C3C 装载的分派表，把常规连续 MIDI CC 左移一位。原独立版在上半程将其中一些值多算了一个内部步进。修正覆盖时间、间距、录音、磁头播放音量与反馈等控制。软件面板及已存音色继续使用原来的 8 位刻度。以同样的四头设置比较新旧处理器，旧版单独补偿 CC85 极性，使比较双方实际输出模式一致。

下表使用 Golden 附近的间距、第四头约 326 ms、反馈约 76%、四头播放及反馈全开、Mono Sum。数字是软件相对原机在闷弦后 **600–800 ms** 的有符号平均电平差，取两段新吉他及两路输出。这里的 200 ms 分析窗与 200 ms 单第四头试弹档是两项不同测量。

| 介质 | 0.2.11 | 0.2.12 |
|---|---:|---:|
| Studio | +5.43 dB | −0.63 dB |
| Drum | +5.75 dB | −0.71 dB |
| Tape | +5.52 dB | −1.04 dB |

Tape 这一窗口逐段取绝对值后平均为 1.79 dB。关闭反馈、三档输入测四头到达时刻，最大绝对偏差分别为 Studio 0.06 ms、Drum 0.06 ms、Tape 0.21 ms。抖动开启时，另用四个马达起始相位、实际分声像的 Stereo 与 Spring 复核。[旧版四头数据](evidence/ensemble/routed/prior.json) · [新版四头数据](evidence/ensemble/routed/final.json)

在用户的 200 ms 单第四头档，另录两次原机重拨闷弦，保留 Spring 和抖动。自由运行的两台马达不会同步。以 55–220 Hz 衡量三次停弦的第四圈，软件相位中位数与个别原机回放仍可相差约 5 dB；第一圈各段相差约 0.0–1.8 dB。磁头读写和反馈 DSP 与 0.2.11 相同，改动集中在收到 MIDI 时的参数换算和吉他直送弹簧。[200 ms 实际双声道数据](evidence/ensemble/audition/audition.json) · [两段停弦试听，每段先原机后独立版](evidence/ensemble/audition/audition-stops-AB.wav)

## 路由与演奏操作

第 4 头拨到最左时，CC85=0 的原机左右相差 −0.009 dB，CC85=127 的左路高 44.45 dB。1.71 实机在这条连接上的响应与 Rev E 手册第 19 页相反。前十二条探索记录的模式名按手册命名，受此影响；正式比较全部采用核对硬左分离度后重录的 routed 目录。应用中的 Stereo 与 Mono Sum 由选择器直接指定。[实测合声](evidence/ensemble/routed/TestSum-route.json) · [实测分声像](evidence/ensemble/routed/TestStereo-route.json) · [Strymon 手册](https://www.strymon.net/manuals/Volante_UserManual_RevE.pdf)

长按 TAP 在按住时切换 SOS，SOS 中长按 ON 一秒锁定 Infinite。普通回声的 Infinite 会记住捕获时的循环长度，拨动 Time 后仍可从同一位置倒放。长按 Favorite 进入待保存状态，再按 Favorite 或发目的地 Program Change 完成保存，TAP 可取消。关闭 Spillover 旁路时清除普通回声的演奏历史。上述脚踏行为通过软件回归检查，实体演奏脚踏时序的逐项回录尚待验证。[面板与状态测试](evidence/ensemble/paneltest.log) · [三采样率吉他与反馈测试](evidence/ensemble/playtest.log)

## 复核

本轮 49 条原机双声道回录均为 48 kHz、每条 13 秒，经 828 的 9/10。吉他峰值最高 −18 dBFS，弹簧扫频峰值 −30 dBFS。每次回执均为完整录制，无削波或设备过载。最后发回原机现场的 Tape、Mono Sum、Manual 127 和旁路。试弹软件使用 Stereo。校准范围覆盖报告和原始数据中列出的设置。

已有回录可直接离线复算。构建 `volante_paneltest` 后运行 `tools/ensemble_report.py build/volante_paneltest final`；弹簧扫频和用户试弹档分别使用 `tools/ensemble_spring.py` 与 `tools/ensemble_audition.py`。源码包保留输入、原机回录、MIDI 与测量回执。
