---
title: 橘猫快递 · M5StickS3
sdk: docker
app_port: 7860
---

# 橘猫快递 · Cat Mail

一只橘猫要把信送到红色邮筒。按 **A** 开始，看到猫头顶的黄色箭头就按 **A** 跳过屋顶缺口。按 **B** 暂停或继续。掉下去或送达后按 **A** 重玩。送到一封信得 100 分，每条鱼加 10 分，一共有 10 条。浏览器支持键盘 A / B 和画面旁的按键。

## 在 M5StickS3 上玩

使用 M5StickS3 的本机屏幕和 A、B 键。通过支持数据的 USB-C 线接入电脑，无需外接模块。用 [Windows 离线工具包](https://modelscope.cn/models/AI-ModelScope/M5StickS3-Windows-Offline-Kit) 的 m5stack-setup 完成安装。本次编译使用 Arduino CLI 1.5.1、esp32:esp32 3.3.11、M5Unified 0.3.1 和 M5GFX 0.3.1。

从仓库根目录打开 PowerShell，运行以下命令。确认端口对应接入的开发板并关闭其他串口工具。烧录会覆盖原程序。

```powershell
$kit = "$HOME\.qoder-m5stack-dev"
$cli = "$kit\bin\arduino-cli.exe"
$cfg = "$kit\arduino-cli.yaml"
$fqbn = "esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB,PSRAM=opi"
& $cli compile --fqbn $fqbn --output-dir build\CatMail --config-file $cfg firmware\CatMail
if ($LASTEXITCODE -ne 0) { throw "编译失败" }
& $cli board list --config-file $cfg
$port = Read-Host "输入刚核对的串口号"
& $cli upload -p $port --fqbn $fqbn --input-dir build\CatMail --config-file $cfg firmware\CatMail
```

本次写入四段数据，四次校验均通过。115200 波特率下，串口每两秒重复输出 `CATMAIL st=TITLE frame=0 fish=0/10` 开头的状态行，等待玩家开始。未对真板屏幕和实体按键做人工验收。

## 在浏览器里玩

为避免创空间构建时只拿到 Git LFS 指针，编译好的 WebAssembly 以 Base64 文本保存在 `demo/public/catmail.b64`。浏览器会自动解码。用 Python 3 在本机从仓库根目录运行以下命令，然后访问 [本地游戏](http://127.0.0.1:7860/)。

```powershell
python -m http.server 7860 --bind 127.0.0.1 --directory demo
```

创空间采用 Docker，容器只复制网页、浏览器适配脚本和 public 下的资源，监听 0.0.0.0 的 7860 端口。网页没有外部模型调用，也不需要用户提供令牌。

## 改动源码后验证

[固件入口](firmware/CatMail/CatMail.ino) 负责设备初始化、双键采样、显示和串口。网页版通过 [core.cpp](demo/src/core.cpp) 直接包含同一份 [绘图](firmware/CatMail/catmail_pixel.h) 和 [游戏逻辑](firmware/CatMail/catmail_game.h)，在 [browser.js](demo/adapters/browser.js) 里适配显示和按键。开发环境使用 Python 3.13、Zig 0.14.1 和 Node.js 22，将 zig 和 node 放在 PATH 中。

```powershell
python build.py --test
```

命令会重建 WebAssembly，并运行 [逐帧对照](tests/fidelity/check.mjs)。原生程序和网页核心接收相同的按键序列，每帧核对状态、帧数、位置、收鱼数、得分和 240 × 135 个 RGB565 像素的校验值。对照依据是固件源码。浏览器不会访问物理串口，显示器色差、实际按键防抖、网络加载和后台标签页调度可能影响体验。详见 [行为映射与验证记录](hardware-demo.json)。
