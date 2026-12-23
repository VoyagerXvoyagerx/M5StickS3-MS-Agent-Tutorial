# 用自然语言开发单片机：把开发板变成口袋游戏机

**硬件也能 Vibe Coding 吗？**

假如你想做一款《超级马里奥》风格的复古横版跳跃游戏，和 AI 聊几句就能在电脑上玩起来。可要是想把它装进一台能揣进口袋、按着实体按键玩的游戏机呢？

这次，我们就用 MS-Agent 和一块自带彩屏、按键的 M5StickS3 开发板试一试。哪怕从没写过单片机程序，你也可以从一句话开始。

> 让一只橘猫沿着屋顶自动往前跑，按 A 跳过缺口，沿路收集小鱼，把信送到红邮筒就算赢。

这就是我们要做的《橘猫快递》。手边没有开发板，也可以[在魔搭创空间先玩一局](https://modelscope.cn/studios/VoyagerX/CatMail-M5StickS3)。

![魔搭创空间里，橘猫跑过屋顶，左上角显示已收集一条鱼](images/gameplay.png)

*按 A 出发，看到猫头顶亮起黄色箭头，再按 A 跳跃。按 B 可以暂停或继续。*

试玩时觉得箭头出现得太晚？把这句话告诉 MS-Agent，让它改完再试一局。接下来，我们就从搭好开发环境开始，一路做到把游戏装进掌机，再分享给朋友。

## 1. 准备工作

准备一台 Windows 电脑、一个魔搭账号、一块 M5StickS3 开发板和一根 USB-C 数据线。板上的 ESP32-S3 就是单片机。玩《橘猫快递》时，它负责检测你有没有按下按键、计算小猫的位置，再更新屏幕上的画面。

![M5StickS3 的屏幕、A 键、B 键、电源键和 USB-C 接口](images/M5Stick-S3-Labels.png)

*正面蓝键是 A，侧面长键是 B。*

### 从一句话到按键起跳

从告诉 MS-Agent「按 A 让小猫跳起来」，到真正按下掌机上的 A 键，中间要经过三步。

1. **写程序**。MS-Agent 把玩法写成代码，保存在电脑上。比如，游戏要能判断你有没有按下 A，还要算出小猫跳多高、什么时候落地。
2. **编译**。MS-Agent 调用电脑上的编译工具，把代码转换成这块单片机能执行的程序，生成的文件叫固件。此时固件还在电脑上，掌机里的程序没有变。
3. **烧录**。用 USB 数据线把开发板连到电脑，MS-Agent 就能把固件写进板上的闪存。开发板重启后，单片机会自己运行游戏，即使拔掉数据线也能用电池继续玩。

以后想让小猫跳高一点，也要先改代码，再编译、烧录，才能在掌机上试出区别。

### 安装 MS-Agent

先安装 Anaconda 或 Miniconda，再安装 Node.js 22（含 npm）。打开 **Anaconda PowerShell Prompt**，逐行运行下面的命令，为 MS-Agent 创建一个独立的 Python 环境。

```powershell
conda create -n msagent-m5 python=3.13 pip -y
conda activate msagent-m5
```

接下来依次运行下面三行命令。第一行安装 pnpm，它负责下载和管理 MS-Agent 网页界面用到的软件包。第二行安装带网页界面的 MS-Agent 和串口工具 pyserial，电脑可以通过这个工具接收开发板发来的消息。第三行启动 MS-Agent 服务。

```powershell
npm.cmd install -g pnpm@10.17.1
python -m pip install "ms-agent[webui]==1.7.0" pyserial
ms-agent ui --port 8025
```

让这个窗口保持打开。首次启动时，MS-Agent 需要下载一些软件包。等服务启动后，在浏览器中打开[本机工作台](http://127.0.0.1:8025)。

![MS-Agent 首页和左下角的设置入口](images/home.png)

*英文界面可在 Settings → Appearance → Language 里选「中文」。*

### 接入魔搭模型，设置思考强度

通过魔搭的 API Inference 服务，MS-Agent 可以调用魔搭上的开源模型。登录魔搭，打开[访问令牌](https://modelscope.cn/my/access/token)，点击「新建访问令牌」，创建一个仅用于 API Inference 的细粒度令牌。点击小眼睛左边的双页图标，复制令牌。

![令牌页的复制图标在小眼睛左侧，名称已遮挡](images/token.png)

回到 MS-Agent，打开 **设置 → 模型设置 → ModelScope**。

![ModelScope 提供方的编辑位置和下方添加模型入口](images/provider.png)

点提供方右上角的「编辑」。保留默认地址和协议，向下滚动到 API Key。

![配置 ModelScope 的 API Key 输入框与保存按钮](images/key.png)

*粘贴到 API Key，点「保存」。图中为再次打开时的状态。*

保存后，确认 ModelScope 显示「已配置」。如果模型列表里还没有 `Qwen/Qwen3.8-Flash-Next`，点击「添加模型」，输入这个名称，选中模型后点「确定」。

![在模型 ID 中填入完整名称并选择匹配项](images/model.png)

*在页面上方，将 Qwen3.8-Flash-Next 设为默认模型。*

MS-Agent 1.7.0 的思考菜单没有 `xhigh`。点模型行的编辑图标，滚动到 **高级参数（JSON）**，填入下方配置，点「确定」。

```json
{
  "extra_body": {
    "enable_thinking": true,
    "reasoning_effort": "xhigh"
  }
}
```

![高级参数中开启思考并指定 xhigh](images/xhigh.png)

配置完成后即可和 MS-Agent 开始对话。

## 2. 为 MS-Agent 安装单片机开发 Skills

### 把离线包链接发给 MS-Agent

给 M5StickS3 写程序要用到 Arduino CLI、ESP32 编译工具和驱动屏幕、按键的代码库。逐个安装时，有些文件需要从 GitHub 下载，在国内可能比较慢。我把这些依赖和五个开发技能打包上传到了魔搭，整个 [Windows 离线包](https://modelscope.cn/models/AI-ModelScope/M5StickS3-Windows-Offline-Kit) 约 2 GB。

![魔搭离线包中包含的五个开发技能](images/kit.png)

在 MS-Agent 左侧点「项目」旁的加号，给项目起个名字，比如 `PocketLab`，点「创建」。在这个项目里新建对话，把链接和需求一起发给 MS-Agent。

> 请把 https://modelscope.cn/models/AI-ModelScope/M5StickS3-Windows-Offline-Kit 里的完整离线包下载到当前项目，再帮我安装里面的五个 M5Stack 技能。

![把离线包网址发给 MS-Agent](images/install.png)

这次共下载了 45 个文件。MS-Agent 逐一核对了这些文件与魔搭仓库中的记录，45 个文件都通过了校验。

![MS-Agent 确认 2.04 GB 离线包的 45 个文件全部通过校验](images/download.png)

### 安装并启用五个技能

MS-Agent 会自己找到离线包里的技能。如果它询问安装范围，选「仅当前项目」，点「提交」。安装目录由它自动选择。

![选择仅当前项目](images/scope.png)

![MS-Agent 报告五个技能已安装](images/installed.png)

离线包提供开发工具，Skill 则告诉 MS-Agent 怎么用这些工具。打开 **PocketLab → Skills → 项目 Skills**，确认五个开关都已打开。

![项目技能列表中的五个 m5stack 技能](images/projects.png)

| 技能 | 什么时候用 |
| --- | --- |
| `m5stack-setup` | 第一次准备开发工具 |
| `m5stack-compile` | 把代码编译成开发板能执行的程序 |
| `m5stack-flash` | 把程序写进开发板 |
| `m5stack-monitor` | 在电脑上读开发板发来的消息 |
| `m5stack-reset` | 需要恢复默认程序时 |

### 初始化开发环境

在同一个项目里新建对话，让 MS-Agent 加载刚装好的技能。先用工具包自带的示例试一次编译，看看开发工具能否正常工作。

> 请用刚下载的离线包初始化 M5StickS3 开发环境，再编译包里的 m5_hello 示例，告诉我编译结果。

![MS-Agent 收到初始化请求并加载 m5stack-setup](images/setup.png)

![MS-Agent 报告离线安装脚本运行结束，开始编译示例](images/hello.png)

*「退出码 0」表示安装脚本正常结束。这台电脑已装好 ESP32 开发工具，脚本跳过了这部分，重新安装了两个代码库。第一次安装会更久。*

![m5_hello 编译结果，程序占 16%，全局变量占 8%](images/example.png)

*第一行显示，示例固件占了可用程序空间的 16%。第二行显示，全局变量占了可用内存的 8%。编译通过后，电脑上就可以生成固件。

## 3. 用一句话开发小游戏

小猫自己做什么？玩家按哪个键？怎样算赢？把答案连成一句话。

> 帮我给 M5StickS3 做个像素小游戏《橘猫快递》，小猫自动往前跑，按 A 跳过屋顶缺口、收集小鱼，把信送到红邮筒就过关，按 B 可以暂停。做好后先帮我编译。

![用一句话描述小猫、按键和过关条件](images/prompt.png)

点开「使用 1 个工具」，可以看到 MS-Agent 写了两个文件。一个负责处理小猫的跳跃，另一个负责绘制游戏画面。

![MS-Agent 写入游戏逻辑和像素绘图文件](images/code.png)

*「已写入」表示代码已保存。等 MS-Agent 回复「编译成功」，就可以检查游戏规则了。*

### 烧录前，先让 MS-Agent 在电脑上测试

AI 写的单片机游戏能编译通过，玩法就一定符合预期吗？比如，小猫跑到屋顶边缘时，如果你不按 A，它会掉下去吗？烧录前，先在刚才的对话里请 MS-Agent 测两局。

> 先别烧录。请在电脑上帮我测两局。第一局只按一次 A 开始，之后什么都不按。第二局遇到缺口就按 A 跳。告诉我每局小猫跑到了哪里、收集了几条鱼、有没有过关。

这次，MS-Agent 在电脑上运行了游戏中负责跑跳和计分的代码。需要按 A 时，测试程序就向游戏发出一次按键信号，相当于你按了一下 A 键。测试过程中没有显示游戏画面，但从程序记录的小猫位置和得分，也能看出小猫有没有掉下去。

我们测第一版时，发现小猫一次都没跳，居然也把信送到了！查看位置记录才发现，它掉进缺口后又自动回到了屋顶。遇到这种情况，就把实际结果和你希望的玩法一起告诉 MS-Agent。

> 小猫不跳也能过关。请改成掉进缺口就结束这一局，等我按 A 才重新开始。改完再测一遍这两种玩法，然后重新编译。

修好后，第一局小猫捡到 1 条鱼就掉进了第一个缺口。第二局跟着箭头跳了 5 次，收齐 10 条鱼，送信成功，拿到 200 分。

![游戏编译结果中程序占 16%，全局变量占 28%](images/compile.png)

*游戏编译通过了。下面两个百分比，一个告诉你游戏能不能装进开发板，另一个告诉你全局变量占了多少内存。*

- **游戏装得下吗？** 板上的闪存（Flash）断电后也能保存游戏。留给程序的空间，这次用了 16%。
- **全局变量占了多少内存？** 小猫的位置和得分会不断变化，游戏用运行内存（RAM）保存这些数据。编译报告显示，全局变量占用了 28% 的内存，还剩 235,676 字节可供绘图等操作使用。

## 4. 将游戏烧录到开发板

现在可以把电脑上编译好的游戏固件写进开发板了。**烧录会覆盖开发板上的原程序。**

用 USB-C 数据线把开发板连到电脑，然后把下面这句话发给 MS-Agent。

> M5StickS3 已经接好了，请把《橘猫快递》烧录进去，看看游戏有没有启动。

![四段数据写入均通过校验，开发板自动复位](images/flash.png)

*四段数据均通过校验。「自动复位」表示板子重启，开始执行新程序。*

这个版本的游戏每两秒向电脑发送一次游戏状态。MS-Agent 通过**串口**接收这些消息。你可以把串口理解成电脑和开发板之间传递消息的通道。看到 `CATMAIL st=TITLE`，说明游戏已经启动，正停在标题画面等你按 A。

![串口连续两次输出 TITLE、frame=0 和 fish=0/10](images/serial.png)

*如果你的游戏没发送状态消息，就看屏幕和按键是否有反应。*

看掌机屏幕。按 A 出发，按 B 暂停，再按 B 继续。第一局故意不跳，第二局跟着箭头跳。

![网页版掉下屋顶后显示 MISSING 和 PRESS A RETRY](images/retry.png)

*网页版失败画面。按 A 就能再试一次。*

<!-- 作者实拍图预留位，建议拍下掌机上小猫起跳时的屏幕和按键。 -->

总跳不过去？把你看到箭头、按下 A 键时的情况告诉 MS-Agent。

> 我看到箭头再按 A 就晚了。能让箭头早点出现，保留现在的跑速吗？

改好后重新编译、烧录，再试同一道缺口。

## 5. 让更多人玩到你的游戏

想把自己的游戏分享给其他人，甚至让别人不用买单片机就能体验这个小游戏？用 [ai-hardware-demo](https://modelscope.cn/skills/VoyagerX/ai-hardware-demo) 这个技能，就能请 MS-Agent 把游戏源码和可直接试玩的网页版一起发布到魔搭创空间。

想改游戏的朋友可以从「空间文件」下载源码，修改后重新编译，再烧录到自己的开发板上。手边没有开发板的朋友也能打开「内容」页，直接在浏览器里控制小猫。

![硬件创空间技能的功能说明](images/skill.png)

*技能指导 MS-Agent 根据固件还原屏幕、按键和游戏规则。*

### 用链接安装创空间技能

1. 打开[技能页](https://modelscope.cn/skills/VoyagerX/ai-hardware-demo)，确认作者是 **VoyagerX**，复制网址。
2. 回到 **PocketLab → Skills → 项目 Skills**，点「添加 skill」，选「从链接安装」。

   ![项目 Skills 页的添加菜单](images/menu.png)

3. 「来源链接」填下面的网址，「安装到」选 **PocketLab**，点「继续」。

   ```text
   https://modelscope.cn/skills/VoyagerX/ai-hardware-demo
   ```

   ![来源链接和安装目标 PocketLab](images/link.png)

4. 核对来源 `VoyagerX/ai-hardware-demo`，勾选技能，点「安装」。返回项目，确认开关已打开。

   ![确认来源，勾选 ai-hardware-demo 并安装](images/confirm.png)

   ![项目中已启用 ai-hardware-demo 和五个开发技能](images/active.png)

*若提示「任务运行中」，等对话结束后点「重试失败项」。显示「同名已存在」时，直接检查开关即可。*

### 从掌机到浏览器

回到游戏对话。找不到新技能时，刷新后在 PocketLab 新建对话。

> 请用 ai-hardware-demo 把《橘猫快递》分享到魔搭创空间。既能下载掌机源码，也能直接在网页上玩，画面和按键跟掌机一样。

新版技能会在创空间根目录的 `README.md` 顶部加入 `ai-hardware` 标签，方便大家找到同类项目。已有的标签会保留。

在[成品目录](game/README.md)里，`firmware` 存放掌机源码，`demo` 存放网页版源码。两个版本共用同一套游戏逻辑和绘图代码。你在网页上点击按钮或按下键盘上的按键，网页版就会把这些操作转换成游戏能识别的 A、B 键信号。

发布前，先让 MS-Agent 列出待上传文件，排除令牌、聊天记录和离线包。确认要公开的内容后，再发下一句。

> 请帮我建一个公开的 Docker 创空间，选免费的 CPU 规格，上传刚才确认的文件。等它运行起来，把试玩链接发给我。

本次通过魔搭 SDK 发布。打开「空间文件」，第一层就能看到 `README.md`、`Dockerfile`、`firmware` 和 `demo`。

![橘猫快递创空间的标题画面和 A、B 按键](images/studio.png)

*打开[橘猫快递创空间](https://modelscope.cn/studios/VoyagerX/CatMail-M5StickS3)，试试开始、暂停和失败重来。*

## 小结

「只按一次 A，小猫就自己赢了。」还记得第一版里的这个问题吗？我们告诉 MS-Agent，小猫掉进缺口就该结束这一局，再用同样的两种玩法验证修改结果。下一关，你想让小猫把信送到哪里？
