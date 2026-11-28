# Soda直播调色

<img src="assets/branding/soda-live-color.png" width="120" alt="Soda直播调色 Logo">

Soda直播调色是一个 Windows x64 OBS Studio 插件，支持对视频来源或整个场景应用实时调色。可在 OBS 停靠面板调整曝光、曲线、色轮、色彩混合和细节，也可以导入 `.cube` 或 PNG LUT，以及保存和导入调色预设。

[下载 Windows 安装包](https://github.com/SodaWuzhichao/soda-live-color/releases/latest)

## 安装与使用

1. 关闭 OBS Studio。运行 `Soda-Live-Color-0.3.2-Setup.exe`，选择包含 `bin\64bit\obs64.exe` 的 OBS 安装根目录。
2. 启动 OBS，打开「停靠窗口 → Soda直播调色」。选择有画面的视频来源或场景，点击「添加调色滤镜」。也可以从 OBS 效果滤镜列表添加「Soda直播调色」。
3. 在停靠面板调整参数。按住「查看调色前」可临时查看原画面，此时预览、直播和录制均使用旁路画面。需要持续停用时，在 OBS 滤镜列表点击眼睛。
4. 从 Windows「已安装的应用」卸载 Soda直播调色，或运行 OBS 安装目录下的 `赛夫调色插件\unins000.exe`。卸载会保留场景集合、预设及 LUT。

同一个 OBS 来源被多个场景引用时，各场景共用该来源的调色参数。将场景本身选为调色目标，可对整个合成画面调色。同一画面经过多个启用的调色滤镜时，效果会叠加。HDR 输入会旁路。

### 版本与升级

安装包支持 Windows 10/11 x64 和 OBS Studio 30–33。

| OBS 版本与模式 | 插件位置 |
| --- | --- |
| 30–32 | OBS 根目录的 `obs-plugins\64bit\seif-color.dll` |
| 33 普通安装 | `%ProgramData%\obs-studio\plugins\seif-color\seif-color.dll` |
| 33 便携版 | OBS 根目录的 `plugins\seif-color\seif-color.dll` |

OBS 33 安装器会识别便携标记文件。若使用 `--portable` 启动，且安装根目录没有标记文件，请在安装向导中勾选便携版。OBS 33 普通安装的共享插件目录由所选 OBS 安装管理。要改用另一套普通安装管理，可先从 Windows「已安装的应用」卸载插件。 [OBS 插件目录说明](https://obsproject.com/kb/legacy-plugin-developer-info)

此前安装了独立版「赛夫调色插件」的用户，可以选择原 OBS 根目录直接覆盖安装。新版沿用原来的滤镜 ID、预设和 LUT 目录，以及卸载记录位置，便于保留已配置的场景和参数。场景中手动命名或从旧版保存的滤镜实例会保留原名称。

## 构建

需要 CMake 3.24+、Visual Studio 2022 的 MSVC x64 工具链、Qt 6.4+ Widgets、OBS Studio 开发库和 Inno Setup 6。发布版使用 OBS 30.0.2 的头文件和导入库作为构建基线。OBS 与 Qt 由 OBS Studio 提供运行时。 [OBS Windows 构建说明](https://obsproject.com/eu/wiki/build-instructions-for-windows)

若已经安装导出 CMake 包的 OBS 开发库，将 OBS 和 Qt SDK 根目录加入 `CMAKE_PREFIX_PATH` 即可。也可从 OBS 的 Windows x64 构建中取得 `obs.lib` 和 `obs-frontend-api.lib`，并用下面的命令显式提供路径。将示例中的路径替换为实际位置。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
  "-DCMAKE_PREFIX_PATH=C:/SDK/Qt" `
  "-DSODA_OBS_SOURCE=C:/SDK/obs-studio" `
  "-DSODA_OBS_LIBRARY=C:/SDK/lib/obs.lib" `
  "-DSODA_OBS_FRONTEND_LIBRARY=C:/SDK/lib/obs-frontend-api.lib" `
  -DSODA_BUILD_UI_TESTS=OFF
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure

New-Item -ItemType Directory -Force dist | Out-Null
$module = (Resolve-Path build/Release/seif-color.dll).Path
$output = (Resolve-Path dist).Path
& "C:/Program Files (x86)/Inno Setup 6/ISCC.exe" "/DColorDll=$module" "/O$output" "installer/ColorOnly.iss"
```

如果 Qt SDK 包含 Qt Test，可移除 `-DSODA_BUILD_UI_TESTS=OFF` 并将 Qt 的 `bin` 目录加入 `PATH`，以运行面板测试。在 macOS 上可构建并测试调色核心和面板。

```sh
cmake -S . -B build -DSODA_BUILD_OBS_PLUGIN=OFF -DCMAKE_PREFIX_PATH="$(brew --prefix qtbase)"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## 许可证

源码以 [GPL-3.0](LICENSE) 开源。色彩算法源自 Veyra Live。详见 [第三方声明](THIRD_PARTY_NOTICES.md)。
