# MyVoip — 基于 PJSIP 的 SIP 视频电话（Qt · 浅色界面）

> 课程：计算机网络实验 · 第四章 VoIP
> 位置：`pjproject-master\pjsip-apps\src\myvoip`
> 参考：`vidgui`（只借鉴 pjsua 调用方式，界面完全重写）

---

## 一、已实现的功能

| 功能 | 说明 |
|---|---|
| 注册 / 点对点 | 服务器留空即点对点；填 SIP 服务器则发 REGISTER |
| 呼叫 / 接听 / 拒接 / 挂断 | 按钮 + 回车呼叫 + 联系人双击呼叫 |
| 静音 | 断开麦克风到通话的音频通道 |
| 本地预览 | 摄像头画面嵌到右下角小窗（DirectShow + libyuv） |
| 远端视频 | 通话建立后把远端视频窗口嵌入大窗 |
| **通话记录** | 呼入/呼出、已接听/未接/拒接、通话时长；存 `callhistory.json` |
| **来电铃声 + 弹窗** | 自动生成铃声 WAV 循环播放；弹窗可接听/拒接 |
| **分辨率切换** | 320×240 / 640×480 / 1280×720；通话中通过视频编码器参数 + re-INVITE，空闲时同时切换本地预览 |
| 全屏 | 隐藏侧栏/表头，Esc 退出 |
| 日志 | 侧栏“日志”页显示 pjsua 原始日志 |

---

## 二、目录与文件

| 文件 | 作用 |
|---|---|
| `myvoip.pro` | qmake 工程（Qt 5.12 + pjproject Release 静态库 + SDL2） |
| `main.cpp` | 入口，加载浅色 QSS，DPI 感知 |
| `MainWindow.*` | 主界面、通话状态机、通话记录、来电调度 |
| `VoiPEngine.*` | pjsua 封装（初始化/注册/呼叫/预览/分辨率） |
| `IncomingCallDialog.*` | 来电弹窗 |
| `RingTone.*` | 生成铃声 WAV + Win32 PlaySound 循环 |
| `CallHistory.*` | 通话记录 JSON 读写（exe 同目录 `callhistory.json`） |
| `VideoHost.*` | 把 pjsua 原生视频窗口 SetParent 到 Qt 控件 |
| `app.qss` | 浅色主题样式 |

---

## 三、编译

```bat
call "D:\sweet\VS2017\VC\Auxiliary\Build\vcvars32.bat"
set PATH=D:\Qt\5.12.12\msvc2017\bin;%PATH%
cd /d "D:\course\计算机网络\大报告\pjproject-master\pjsip-apps\src\myvoip"
qmake -tp vc myvoip.pro
```

VS2017 打开 `myvoip.vcxproj` → **Release | x86** → 生成。

依赖：
- `lib\libpjproject-i386-Win32-vc14-Release.lib`（已重新编译，含 `PJMEDIA_HAS_VIDEO`、`PJMEDIA_VIDEO_DEV_HAS_DSHOW`、`PJMEDIA_HAS_LIBYUV`）
- Qt 5.12.12 msvc2017 32-bit
- SDL2（`D:\sdl2`）

---

## 四、运行

```bat
cd /d "...\pjsip-apps\src\myvoip\release"
windeployqt MyVoip.exe
copy D:\sdl2\lib\x86\SDL2.dll .
MyVoip.exe
```

或直接双击 `release\MyVoip.exe`（Qt DLL、SDL2.dll 已部署在旁）。

---

## 五、使用说明

1. 启动后自动在 **5060** 监听；若被占用会自动顺延（5062、5064…），日志里会显示实际端口。
2. 服务器/账号/密码 → 点“注册”。服务器留空 = 点对点模式（用本机 IP 生成 SIP URI）。
3. 底部输入 `sip:bob@192.168.1.101` 点“呼叫”，或双击左侧联系人。
4. 来电：弹出窗口 + 响铃 → 接听 / 拒接。
5. “通话记录”页查看历史，红色为未接。
6. “分辨率”下拉：空闲时切换本地预览尺寸；通话中会尝试切换编码尺寸。
7. 全屏按钮隐藏侧栏，Esc 退出。

---

## 六、关于视频编码器（重要）

当前 pjproject 只编了视频采集/显示（DSHOW + libyuv），**没有 H264/VP8 编码器**：

- 本地预览、视频窗口嵌入：✅ 可用
- 视频**流**（对端看到你）：需要 openh264 或 libvpx，否则 SDP 协商不出视频编码，远端画面为空

补 openh264 的步骤：
1. 下载 openh264 源码到 `third_party/openh264`
2. `config_site.h` 增加 `#define PJMEDIA_HAS_OPENH264_CODEC 1`
3. 重编 `libpjproject`（Release|Win32）→ 重链 MyVoip

在此之前，“分辨率”下拉会提示“视频流分辨率未能切换”，但仍会切换本地预览尺寸。
