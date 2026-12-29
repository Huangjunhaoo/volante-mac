# Volante 0.4.6 构建与预设回归

在 Apple Silicon Mac 上安装 Xcode Command Line Tools 和 CMake 3.22 或更高版本。以下命令在源码根目录执行。使用专门的 JUCE 8.0.6 副本，补丁保留 0.4.5 的 AU 参数文本内存修复。Python 仅用于统一官方文件的换行格式。

```sh
git clone --depth 1 --branch 8.0.6 https://github.com/juce-framework/JUCE.git deps/JUCE
python3 - <<'PY'
from pathlib import Path
p = Path('deps/JUCE/modules/juce_audio_plugin_client/juce_audio_plugin_client_AU_1.mm')
p.write_bytes(p.read_bytes().replace(b'\r\n', b'\n'))
PY
patch -d deps/JUCE/modules/juce_audio_plugin_client -p1 < JUCE-AU-memory-fix.patch
sh tools/build.sh VolanteStudy_AU
sh tools/build.sh VolanteStudy_Standalone
sh tools/build.sh volante_preset_test
test_home=$(mktemp -d)
HOME="$test_home" CFFIXED_USER_HOME="$test_home" VOLANTE_TEST_LIBRARY="$test_home/Programs" build/volante_preset_test
```

构建输出在 `build/VolanteStudy_artefacts/Release/`。编译和回归测试都不会安装程序。测试使用临时目录和两种处理器模式，不向音频接口或 MIDI 设备输出。正式构建目标为 arm64，最低系统版本为 macOS 15.6。
