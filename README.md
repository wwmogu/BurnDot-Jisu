# BurnDot 极速版

**这是 [BurnDot](https://github.com/wwmogu/BurnDot) 的极速版，开发也是极速完成，不保证功能与原项目一致。**

英文仓库名：`BurnDot-Jisu`。版本：`0.6.0-jisu1`。

本版基于 BurnDot 0.6.0，界面**纯中文**，还加入了一堆**国产软件风格的假广告**。广告不上网、不跟踪、不扣费、没有真的付款入口，也可以随时关掉。本体仍然只是读取本机已有的编程助手日志（Claude Code、Codex、Grok Build、Pi、DeepSeek Harness、Google Antigravity），统计 Token 用量和**估计**费用。

数据文件夹、设置文件和可执行文件名都和正式版 BurnDot 错开，两套可以同时安装，互不影响。

## 使用体验

<a href="https://wwmogu.github.io/BurnDot-Jisu/#experience"><img src="https://wwmogu.github.io/BurnDot-Jisu/media/poster.webp" width="220" alt="观看 22 秒旧版实录，桌面悬浮球旁的用量面板正在派发虾仁炒饭券"></a>

[播放 22 秒旧版实录](https://wwmogu.github.io/BurnDot-Jisu/#experience) · [逛逛 BurnDot 极速营业厅](https://wwmogu.github.io/BurnDot-Jisu/) · [极速入口 · 下载 Windows 版](https://github.com/wwmogu/BurnDot-Jisu/releases/latest)

## 它会做什么、不会做什么

- 只读本机日志，不会上传用量。
- 不会写入 AppData 或 `~/.config`。只有在你选择了数据文件夹（或便携模式）之后，才会在该文件夹里写入缓存、设置、价格表和广告开关（`ads.json`）。
- 唯一会访问网络的功能是你主动点的「更新价格表」，而且只发送 HTTPS GET。
- 假广告全部写死在程序里，没有真实品牌仿冒，也没有能用的收款码或链接。每则广告都标着「广告 · 仅为讽刺」。
- 费用是估计值，可能与账单不同。没有价格的模型会单独标出，不会被当成免费。

## 安装（Windows x64）

1. 从[极速版发布页](https://github.com/wwmogu/BurnDot-Jisu/releases/latest)下载 Windows x64 压缩包和 `SHA256SUMS.txt`。本版压缩包名为 `BurnDot-Jisu-0.6.0-jisu1-windows-x64.zip`。
2. 用 PowerShell 校验：`Get-FileHash <zip> -Algorithm SHA256`，对照校验和。
3. 解压到任意目录，双击 `burndot-jisu.exe` 打开悬浮球。这是 Windows 发布包里唯一的程序。
4. 程序没有数字签名，SmartScreen 可能会提示，这是预期情况。若缺少 `VCRUNTIME140.dll`，请安装 Microsoft Visual C++ 可再发行组件（x64）。

数据指针是程序旁边的 `burndot-jisu-home.txt`，便携数据目录是 `burndot-jisu-data`。请不要覆盖正式版 BurnDot 的 `burndot.exe` 或 `burndot-data`。

## 从 0.5.1 极速版升级

退出旧版，将新的 `burndot-jisu.exe` 复制到原目录，替换同名文件即可。已有便携数据、广告开关和悬浮球来源选择会继续使用。想把新版支持的 Google Antigravity 加到球上，可以在设置中勾选。

- 悬浮球和面板支持跟随系统、深色与浅色主题。打开「设置 → 悬浮球与外观」可以切换 BITE 和像素皮肤，也可从所选数据目录下的 `skins/<名称>/skin.json` 读取自定义皮肤。见[皮肤格式](docs/skins.md)。
- 面板会保持打开，拖动标题可以带着悬浮球一起移动。「设置 → 来源」承接旧版详情，「设置 → 价格」提供按价格表重算的选项。设置改动即时生效。
- 统计支持超过 512 MB 的 Codex 日志。打开「设置 → 关于」可以查看版本，点「查看报告…」可以复制排查问题用的文字，也可以保存到选定的数据目录。报告会隐去路径和用户名，分享前请再读一遍。

## 第一次使用

启动后会先询问数据文件夹：

- **选择文件夹…**：设置和缓存写到你指定的目录。
- **便携模式（放在程序旁边）**：使用 `burndot-jisu-data`。
- **不保存，仅本次使用**：这次不写设置和缓存；广告开关也不会被记住。

然后会出现一张约 5 秒的炒饭开屏。等它自动收起、点右上角的叉，或领张虚构餐券都可以。点屏幕边缘的悬浮球打开用量面板。

用量面板顶部的广告横幅可以直接点开。默认「烦人」档约每 10 秒换一张。把鼠标停在横幅上，或用 Tab 把焦点移到横幅及其关闭按钮，画面就会停在当前这张。点横幅上的 **立即关闭广告**，面板横幅和桌面广告会一起收起。

## 广告放映室

右键悬浮球，打开 **广告放映室**，就能点播四条广告。定时弹窗也从这里轮换：

| 广告 | 点进去会发生什么 |
| --- | --- |
| 虾仁蛋炒饭 | 领一张 0 元餐券，看看「桌面自取」究竟在哪取，还可以拿券去玩凑单。 |
| 总裁，周报退回了 | 她把辞职信发进了周报群。点「下一集」翻看三段图文短剧。 |
| 需求盲盒 | 拆一个「改个颜色」的需求盲盒，揭晓隐藏款，再去驿站签收。 |
| 下班膨胀券 | 把 8 分钟膨胀成 88 分钟，领取后记得看使用时段。 |

点进广告后可以慢慢看，程序会暂停其他投放。图片和剧情都随 Windows 程序打包，领券、拆盒和追剧都在本机完成。

定时广告由极速版自己画在桌面工作区右下角，避开任务栏和悬浮球。两条同时出现时会向上叠放。默认「烦人」档的首条通知在开屏收起后约 6–10 秒出现。点开通知上的活动按钮就能继续领券、追剧或拆盒。右上角的叉只收起当前这条。

## 摸鱼营业厅

右键悬浮球选 **摸鱼营业厅** 可以直接玩，也可以从餐券、下班券或盲盒的结果页进入：

- **凑单刚刚好**。从六件商品里挑几件，合计刚好等于本轮门槛就过关。点已选商品可撤下，每局都有解。
- **驿站翻翻牌**。每次翻两个包裹，配齐三对就下班。配错会短暂展示两张牌，再盖回去。

游戏期间暂停广告弹窗。按 Esc 离开营业厅，或点 **立即关闭广告** 结束游戏并关掉全部广告。游戏进度和成绩只存在当前窗口。

## 怎么关掉广告

随便选一种即可：

- 右键悬浮球，选 **立即关闭广告**。
- 打开 **设置 → 广告**，把强度调成「关闭」，或点「关闭广告」，在假会员页选 **我是穷人，直接关闭**。
- 开屏和弹窗都可以按 **Esc** 关掉；弹窗不会抢走键盘焦点，也不会挡住悬浮球。

广告强度有四档：关闭、轻微、烦人（默认）、全家桶套装。若你选了数据文件夹，开关会记在该目录的 `ads.json` 里；没选文件夹则只对本次生效。

这些广告是整活，不是系统警告，也不会安装「全家桶」或开机项。假会员页上的图案**不是**收款码，不能付款，也没有链接。

## 开发用命令行（从源码构建）

需要文字或 JSON 输出时，可按下文在 Windows 或 Linux 上从源码构建。用 Visual Studio 构建 Release 后，可在项目根目录运行：

```powershell
.\build\Release\burndot-jisu-cli.exe --json
.\build\Release\burndot-jisu-cli.exe --diagnose
.\build\Release\burndot-jisu-cli.exe --help
```

Linux 对应的程序是 `./build/burndot-jisu`，两边的选项相同。命令行工具支持用 `BURNDOT_JISU_DATA_DIR` 指定数据目录。`--diagnose` 会显示本机路径，分享前请检查。

本版只有中文输出。`--language` 选项会被忽略。JSON 字段名仍是英文（`schemaVersion` 为 1），这是为了和正式版保持同一份契约。

## 从源码构建

Linux：

```sh
sudo apt install build-essential cmake ninja-build python3 libcurl4-openssl-dev
cmake -S . -B build -G Ninja
cmake --build build
./build/burndot_tests
python3 scripts/check_privacy.py
```

交叉编译 Windows 程序可用 `scripts/package_windows.sh`（需要 MinGW-w64）。用 MSVC 可参考 `scripts/package_windows.ps1`。

本机使用 Visual Studio 2022 构建时，给资源编译器指定 UTF-8，以正确读取中文项目路径和产品名：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_RC_FLAGS=/c65001
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## 和正式版 BurnDot 的关系

当前同步到上游 [BurnDot v0.6.0](https://github.com/wwmogu/BurnDot/releases/tag/v0.6.0)。本仓库保留了它的 MIT 许可证和第三方声明，并在此基础上增加讽刺广告与中文界面。

请把正式版的问题开到 BurnDot 仓库；把极速版（广告、中文界面、改名）的问题开到本仓库。

### 同步主项目的底层更新

极速版有独立的提交历史。初始源码来自 `v0.5.1`。最近一次完整同步的版本是 `v0.6.0`，对应提交 `c7bbc4871474b8115a402bffde57172bd3fdb93b`。新克隆的仓库里执行一次：

```sh
git remote add --no-tags upstream https://github.com/wwmogu/BurnDot.git
```

之后可随时获取主项目更新，查看基准之后的提交：

```sh
git fetch upstream
git log --reverse --oneline c7bbc4871474b8115a402bffde57172bd3fdb93b..upstream/main
```

从最新的极速版 `main` 新建同步分支，用 `git cherry-pick -x <提交SHA>` 引入需要的修复。有依赖的提交按从旧到新的顺序挑选。`-x` 会在提交信息中记录上游来源，便于下次核对。如果同一提交也改到了界面，处理冲突时保留极速版的中文文案、广告入口和独立数据路径，测试通过后再合回 `main`。

## 许可

MIT。见 [LICENSE](LICENSE) 和 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
