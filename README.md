# Hotkey Sound Feedback for OBS（obs-hotkey-sound）

一个 OBS Studio 插件：**每当你按下并触发任意 OBS 热键时，播放一声提示音**，同时**不改变原有热键绑定和功能**。

适合用来确认「热键到底有没有按到」——比如切场景、静音麦克风、开始/停止录制、回放缓存保存等操作。

## 工作原理

OBS 的热键系统没有「任意热键被触发」的全局信号，但 libobs 提供了全局回调路由接口：

```c
obs_hotkey_enable_callback_rerouting(true);
obs_hotkey_set_callback_routing_func(router, data);
```

插件在 `OBS_FRONTEND_EVENT_FINISHED_LOADING`（OBS 前端安装好自己的路由之后）接管路由：

1. 收到热键事件且 `pressed == true` 时，异步播放提示音（带 30ms 节流，避免同一按键绑定多个热键时叠音）；
2. 通过 `QMetaObject::invokeMethod(mainWindow, "ProcessHotkey", Qt::QueuedConnection, ...)` 把事件原样交还给 OBS 前端，由前端在 UI 线程调用 `obs_hotkey_trigger_routed_callback()` 执行原有热键功能。

因此**不需要重新绑定任何热键**，也不需要修改 OBS 本体。该思路与插件 [obs-midi-mg](https://github.com/nhielost/obs-midi-mg) 相同。

## 功能

- 任意已绑定的 OBS 热键（内置功能、来源/滤镜热键、其他插件注册的热键）触发时播放提示音
- 可在「工具 → 热键提示音设置…」中启用/禁用、选择自定义 WAV 文件、试听
- 未配置音效时使用插件自带的 `beep.wav`（0.15 秒双音短提示）
- 配置保存在 OBS 的 `plugin_config/obs-hotkey-sound/config.json`

## 安装

### 方式一：GitHub Actions 构建产物

推送到 GitHub 后，`Build Project` workflow 会生成 Windows 安装包 / zip（见 Actions 页面的 Artifacts），下载后按压缩包内说明安装即可。

### 方式二：本地编译并安装

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64
cmake --install build_x64 --prefix "$env:ProgramData/obs-studio/plugins"
```

安装后的目录结构（OBS 33 的插件布局）：

```
%ProgramData%\obs-studio\plugins\obs-hotkey-sound\
├── obs-hotkey-sound.dll
└── data\
    ├── beep.wav
    └── locale\{en-US,zh-CN}.ini
```

> OBS 31.1–32 使用旧布局：把 `obs-hotkey-sound.dll` 放到
> `%ProgramData%\obs-studio\plugins\obs-hotkey-sound\bin\64bit\` 即可（`data` 目录不变）；
> OBS 30 及更早则使用 `obs-plugins\64bit\` 与 `data\obs-plugins\obs-hotkey-sound\`。

重启 OBS 后，在「工具」菜单中应能看到「热键提示音设置…」。

## 使用

1. 打开「工具 → 热键提示音设置…」
2. 勾选「按下 OBS 热键时播放提示音」
3. 需要自定义音效时点「浏览…」选择 `.wav` 文件（留空则使用内置 `beep.wav`），可点「试听」确认
4. 点「确定」保存，立即生效，无需重启

## 构建环境要求

- Windows 10/11 x64
- Visual Studio 2022（MSVC v143，含 C++ 桌面工作负载）
- Windows 10 SDK ≥ 10.0.20348
- CMake ≥ 3.28

首次执行 `cmake --preset windows-x64` 时，构建系统会自动把 OBS 31.1.1 源码、obs-deps 与 Qt6 依赖下载到 `.deps/`（约几百 MB），并编译 `libobs` 与 `obs-frontend-api`，需要几分钟。之后的增量编译很快。

## 已知限制

- **「触发」不等于「成功」**：路由只能知道热键被按下并命中绑定。例如「开始录制」热键按下但录制因配置问题没有启动时，提示音仍会响。
- **与其他接管路由的插件冲突**：全局路由同一时刻只有一个接管者，若同时使用同样调用 `obs_hotkey_set_callback_routing_func()` 的插件（如 obs-midi-mg），后加载者会覆盖先加载者。
- **依赖 OBS 前端私有槽** `OBSBasic::ProcessHotkey`（截至 OBS 33 仍存在）。若未来 OBS 改名，插件会退回直接调用原始回调，热键仍可用，但回调可能不在 UI 线程执行。
- **仅支持 WAV**：Windows 上通过 Win32 `PlaySoundW` 播放；macOS/Linux 仅用 `QApplication::beep()` 兜底，未实测。
- **可能被录入直播/录制**：提示音从系统默认播放设备播放；如果 OBS 采集了「桌面音频」，提示音会一起被采集。
- **无音量调节**：需要调整响度时请直接处理音频文件，或调整系统音量。

## 目录结构

```
obs-hotkey-sound/
├── CMakeLists.txt / CMakePresets.json / buildspec.json   构建配置（基于 obs-plugintemplate）
├── cmake/                                                官方模板的构建辅助模块
├── src/
│   ├── plugin-main.cpp          模块入口、菜单项、前端事件
│   ├── hotkey-router.{h,cpp}    全局热键路由：播提示音 + 转发给前端
│   ├── sound-player.{h,cpp}     Win32 PlaySoundW 播放
│   ├── settings.{h,cpp}         配置读写（plugin_config/config.json）
│   ├── settings-dialog.{h,cpp}  Qt 设置对话框
│   └── plugin-support.{h,c.in}  日志辅助
├── data/
│   ├── beep.wav                 内置默认提示音
│   └── locale/{en-US,zh-CN}.ini 界面文本
├── tools/make_beep.py           重新生成 beep.wav
└── .github/                     GitHub Actions 构建/打包 workflow
```

## 许可证

GPL-2.0-or-later（与 OBS Studio 插件生态及 obs-plugintemplate 保持一致）。详见 [LICENSE](LICENSE)。
