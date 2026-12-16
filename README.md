# 雪栖 Snowrest

让 Windows 桌面飘雪。雪会落在桌面和图标上，可以晃掉，也可以拿起扫帚画出一条路。四只冬装桌宠可以单独选择或一起出现。

**[下载 Windows 版（大多数电脑选这个）](https://github.com/addddg/Snowrest/releases/download/v1.1.0/Snowrest-1.1.0-Windows-x64.zip)**　·　[三步图解](docs/images/quickstart.png)　·　[演示视频](https://github.com/addddg/Snowrest/releases/download/v1.1.0/Snowrest-1.1.0-Demo.mp4)　·　[所有版本](https://github.com/addddg/Snowrest/releases)

![用扫帚在积雪中扫出爱心，四只冬装桌宠站在桌面下方](docs/images/broom.png)

## 下载与启动

点上方的「下载 Windows 版」，等压缩包下载完成。ARM 电脑和 32 位电脑可在下方选择对应版本。

1. 右键点压缩包，选「全部解压缩」，再点「提取」。
2. 打开解压后的文件夹，双击蓝色雪花图标 **Snowrest**，有些电脑会显示 **Snowrest.exe**。
3. 按 **Windows 键 + D** 回桌面看雪。想在浏览器上也看到雪，打开「窗口前飘雪」。

右上角 **×** 只会收起面板。再双击 **Snowrest** 就能找回来。要完全关闭，点面板左下角的「退出」。

[看三步图解](docs/images/quickstart.png) · [更多用法](docs/详细使用说明.md) · [English guide](docs/Guide.en.md)

<details>
<summary>其他 Windows 版本怎么选？</summary>

| 电脑类型 | 下载文件 |
| --- | --- |
| 常见的 Intel 或 AMD 电脑，Windows 10 / 11 | [下载 x64 版](https://github.com/addddg/Snowrest/releases/download/v1.1.0/Snowrest-1.1.0-Windows-x64.zip) |
| ARM 处理器的 Windows 电脑 | [下载 ARM64 版](https://github.com/addddg/Snowrest/releases/download/v1.1.0/Snowrest-1.1.0-Windows-arm64.zip) |
| 32 位 Windows 10 | [下载 x86 版](https://github.com/addddg/Snowrest/releases/download/v1.1.0/Snowrest-1.1.0-Windows-x86.zip) |

在系统「设置 → 系统 → 关于 → 系统类型」里可以查看电脑类型。只需下载一个版本。

</details>

## 可以怎么玩

- **调节雪量**　拖动滑块选择 1% 至 100%。60% 为大暴雪，进入高雪量区间会提示资源开销。
- **扫雪**　右击右下角的托盘雪花，选「立即堆满积雪」。点「扫帚扫雪」，在桌面按住鼠标左键拖动。按 Esc 收起扫帚。
- **图标积雪**　默认可以照常双击。开启「积满后冻结图标」后，按住结冰的图标左右晃动，或用扫帚解冻。
- **冬日桌宠**　点角色卡片即可选择。单击桌宠打招呼，按住拖动，松手抛起。

<details>
<summary>查看设置面板与桌宠</summary>

<img src="docs/images/panel.png" alt="雪景设置" width="330"> <img src="docs/images/pets.png" alt="冬日桌宠" width="330">

</details>

程序离线运行，不需要安装或管理员权限。图标积雪依赖 Windows 资源管理器提供的位置，不读取桌面文件内容。桌宠为原创非官方形象，不连接聊天服务。

## 构建与验证

使用 Zig 0.14.1，在 Windows PowerShell 或 PowerShell 7 中运行以下命令。将 Zig 加进 PATH 或设置环境变量 `ZIG` 指向 `zig.exe`。

```powershell
./build-windows.ps1 -Architecture x64 -Test
```

输出位于 `dist/1.1.0/Windows-x64/Snowrest.exe`。详情见[开发与打包](docs/Windows开发说明-1.1.0.md)、[测试记录](docs/验证记录-1.1.0.md)和[第三方许可](licenses/)。

当前 Windows 包未使用发布者证书签名。x64 与 x86 已在 Windows 11 x64 上测试，Windows 10 和原生 ARM64 仍待真机验证。
