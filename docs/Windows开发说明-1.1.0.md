# 雪栖 Snowrest 1.1.0 for Windows

原生 Win32 桌面降雪、扫雪与冬日桌宠。面向 Windows 10 和 11。运行不需要管理员权限、网络、账号或额外运行库。分发时请保留第三方许可说明。

## 上手

多数 Windows 电脑下载 `Snowrest-1.1.0-Windows-x64.zip`。解压后双击 `Snowrest.exe`。首次使用默认 35% 雪量，开启节能和一只 GPT 机器人。旧版与新版各自使用独立的本地设置，升级前请先从托盘退出旧版。

- 拖动雪量滑块，松手应用。1% 小雪，7% 中雪，20% 大雪，60% 原版大暴雪，100% 是原版大暴雪的 1.7 倍。进入高强度区间时需要确认。
- “窗口前飘雪”只将雪花叠到普通应用窗口上方。“积雪铺满屏幕”让桌面积雪从底部升到顶部。“积雪盖满图标”从上至下盖住图案。三种效果可以独立开启。
- 想立即扫雪，右击托盘雪花选择“立即堆满积雪”，再选“扫帚扫雪”。回到桌面按住左键拖动。右键或 Esc 收起。
- 图标默认仍可双击和拖动。可在图标上左右晃动鼠标抖雪。启用冻结后，按住被冻住的图案左右摇晃，或用扫帚解冻。
- “冬日桌宠”页支持多选、调节大小、置顶和召回主屏。单击打招呼，按住拖动，松手抛起。卡片形象均为原创非官方设计，与各品牌没有合作或背书关系。
- “清空积雪”保留功能开关。“暂停降雪”隐藏各层并停止动画，恢复后继续。“退出”关闭程序。

## 从源码构建

源码包中所有 Windows 资源都已备好。使用 Windows PowerShell 或 PowerShell 7，搭配 Zig 0.14.1。可以将 Zig 放到 PATH 中，或将环境变量 `ZIG` 设为 zig.exe 的路径。有 Python 时也可以使用下面的方式取得已验证的本地构建工具。

```powershell
python -m pip install --target .tools ziglang==0.14.1
./build-windows.ps1 -Architecture x64 -Test
```

输出在 `dist/1.1.0/Windows-x64/Snowrest.exe`。选择 `x86`、`arm64` 或 `all` 可构建其他架构。测试程序按 x64 构建。无需 Python 即可使用现有 Zig 编译应用。重新生成演示视频需 Python 3 和在 PATH 中可用的 FFmpeg。

在项目根目录完整构建、生成演示和打包可使用以下命令。打包及校验脚本使用 Python 3.10 或更新版本的标准库。

```powershell
./build-windows.ps1 -Architecture all -Test
./tools/build-preview.ps1
python tools/package_windows.py
python tests/verify_delivery.py
```

发行包在 `release`。脚本还会生成 `交付/01-发给用户` 和 `交付/02-GitHub`。前者包含一个适用于大多数电脑的 x64 压缩包、独立图解和一段可转发的文字。后者的 `Snowrest` 目录可作为仓库根目录，`Release` 只放三个架构的程序包、视频和校验文件。发布说明见 `docs/Release-1.1.0.md`。打包脚本只在本地运行。

图解使用随项目提供的图标、冬景和演示面板排版。已包含生成好的 PNG。需要重新排版时，可以在装有 .NET Framework 4 与微软雅黑的 Windows 上，从仓库根目录执行以下命令。

```powershell
New-Item -ItemType Directory -Force .build | Out-Null
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /codepage:65001 /optimize+ /r:System.Drawing.dll /out:.build\quickstart.exe tools\quickstart.cs
./.build/quickstart.exe
```

若软件面板有改动，先用重新生成的 `dist/1.1.0/Preview/Snowrest.png` 更新 `docs/images/panel.png`，再检查标注与按钮是否对齐。

如需复现实机测试，选择没有其他雪栖实例运行的用户桌面。测试会短暂显示自己的窗口和效果，读取当前资源管理器报告的桌面布局，并向测试自身发送鼠标消息。

```powershell
./.build/windows.exe live 8
./.build/windows.exe layout
./.build/windows.exe endurance
./tests/packaged.ps1
```

## 设计和限制

- `src/core/snow.hpp` 根据可用面积、缩放、节能和旧版限额计算粒子数，在五个节点之间插值。100% 对每屏原版大暴雪的实际数量乘 1.7 后四舍五入。默认 35% 在 1920×1080 的可用区域、100% 缩放、节能模式下为 1,036 片。任务栏会改变实际可用面积。
- `src/win/desktop.hpp` 通过 Explorer 的 Shell COM 接口在后台查询真实图标位置，使用临时标识匹配移动的图标。仅缓存绘制所需的数据，不读取桌面文件内容。显示器原点允许负值，同一位置的图标共用雪层。部分第三方桌面或特殊图标模式可能不报告位置。
- `src/core/drifts.hpp` 在第一次扫过厚雪时分配低分辨率遮罩，把连续鼠标点连接成笔画并逐渐回填。`src/core/paint.hpp` 使用预乘透明度、局部重画和移动像素还原来减少整屏开销。
- `src/win/overlay.hpp` 分离桌面雪层与可选的前景飘雪。仅在明确开启冻结或扫帚时使用桌面交互窗口。扫帚使用程序自己的光标，不替换系统光标。图标冻结是互动效果，无法限制通过名称、键盘或其他程序打开文件。
- `src/win/companions.hpp` 与 `pet_window.hpp` 负责动作、重力、投掷、碰撞和移动。角色由内置图像生成工具绘制，五张透明图集共二十个造型。素材和提示词在 `assets/pets/manifest.json` 中。应用内置处理好的 PNG，不需要图片生成服务。
- 手动暂停、系统锁屏与休眠停止动画。普通窗口遮满某屏时会尝试暂停该屏桌面的绘制。悬浮飘雪和置顶桌宠可以继续显示。独占全屏和部分置顶窗口可能盖住特效。
- 偏好保存在 `%LOCALAPPDATA%\Snowrest\preferences-1.1.ini`。不写入图标位置、文件名或鼠标轨迹。退出后可删除解压目录及该文件。
- 应用未使用发布者证书签名。仅在 Windows 11 x64 真机上运行验证。ARM64 的二进制检查与模拟高分屏测试不能代替原生设备验收。

Windows 发布包及校验值在 `release`，各含中英文上手说明和依赖许可。项目保留的 1.0 版本与本版独立。
