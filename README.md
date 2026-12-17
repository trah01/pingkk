# ping看看（pingkk）

适合专业人士和非专业人士的网络检测工具。运维人员可以将它发给办公人员，用于自行排查网络问题并直接导出测试结果。

支持多平台，兼有图形界面和命令行；图形界面采用现代化设计，操作简单，并提供原生级中文支持。

支持：

- TCP、UDP 端口测试（图形界面支持实时时延波形图与 TCP 三次握手示意图）
- HTTP / HTTPS 检测：状态码、目标 IP、连接耗时、证书校验和重定向
- Ping 和路由追踪（Ping 图形界面支持实时波形监控）
- 一键网络检查：检查本机出口、默认网关、DNS、代理和 HTTPS 直连
- DNS 对比诊断：对比系统 DNS、当前 DNS、阿里 DNS 和腾讯 DNS
- 持续测试与自定义超时时间
- 可选高级输出：显示单包大小、丢包率、时延范围、波动及各检测功能的汇总统计
- 一键导出测试报告

## 界面预览

![pingkk 命令行示例](assets/命令行示例.png)

![pingkk 图形界面示例](assets/图形界面示例.png)

图形界面支持将当前测试结果导出为报告图片，方便保存或发送给他人。

![pingkk 测试报告示例](assets/测试报告示例.png)

## 下载

前往 [Releases](https://github.com/trah01/pingkk/releases) 下载适合你系统的版本。

仅使用命令行时，可直接[一键安装 CLI](#一键安装-cli)，自动选择系统和处理器架构。

**Windows 10 1809 及以上推荐下载 `pingkk-windows-x64-portable.exe`。** Windows 7、Server 2008 R2 和 Server 2016 等旧系统使用 `pingkk-windows-x64-legacy-portable.exe`；ARM 设备使用 `pingkk-windows-arm64-portable.exe`。单文件版双击即可使用，运行时会自动释放依赖到临时目录，正常关闭后清理。

按系统和处理器架构选择下载包，具体文件以对应 Release 的附件为准：

| 系统 | 处理器架构 | 图形界面便携包 / 应用包 | 安装包 | 命令行（CLI）包 | 文件名前缀 |
| --- | --- | --- | --- | --- | --- |
| Windows | x64（Windows 10 1809 及以上） | `portable.exe`（单文件） | `setup.exe` | `cli.zip` | `pingkk-windows-x64-` |
| Windows | x64（旧系统兼容版） | `portable.exe`（单文件） | `setup.exe` | `cli.zip` | `pingkk-windows-x64-legacy-` |
| Windows | ARM64 | `portable.exe`（单文件） | `setup.exe` | `cli.zip` | `pingkk-windows-arm64-` |
| macOS | Intel（x86_64） | `gui.zip`（含 `.app`） | — | `cli.zip` | `pingkk-macos-intel-` |
| macOS | Apple Silicon（ARM64） | `gui.zip`（含 `.app`） | — | `cli.zip` | `pingkk-macos-arm64-` |
| Linux | x86（32 位） | `portable.tar.xz` | `installer.deb` | `cli.tar.gz` | `pingkk-linux-x86-` |
| Linux | x64（含麒麟 / 统信 x64） | `portable.tar.xz` | `installer.deb` | `cli.tar.gz` | `pingkk-linux-x64-` |
| Linux | ARM64（含麒麟 / 统信 ARM64） | `portable.tar.xz` | `installer.deb` | `cli.tar.gz` | `pingkk-linux-arm64-` |

文件名前缀加上包名即为完整下载文件名，例如 Windows x64 单文件版为 `pingkk-windows-x64-portable.exe`。表中的“—”表示不提供该类型的包。

- **安装包**：Windows 使用 `setup.exe`；Linux 使用 `sudo apt install ./文件名.deb`，由系统安装所需 Qt 运行库，包内不重复携带。首次安装依赖可能需要联网。
- **便携包 / 应用包**：Windows 的 `portable.exe` 直接双击；macOS 解压后打开 `pingkk.app`；Linux 解压后运行 `run-pingkk.sh`。
- **CLI 包**：仅使用命令行时选择。图形界面包也已内置命令行程序，无需重复下载。

Windows 不再提供 x86 / XP 版本。

### 一键安装 CLI

在终端执行对应命令，安装最新版本的命令行工具：

macOS / Linux：

```bash
curl -fsSL https://f.trah.cn/pingkk.sh | sh
```

普通用户默认安装到 `~/.local/bin/pingkk`，无需 root 或 sudo；root 用户默认安装到 `/usr/local/bin/pingkk`。临时文件放在安装目录下，结束后自动清理，无需写入 `/tmp`。如果用户目录尚未加入 PATH，脚本会显示当前终端可执行的设置命令。macOS 自动选择 Intel / Apple Silicon，Linux 支持 x86 / x64 / ARM64，需要 glibc 2.28 及以上；不支持 Alpine / musl。脚本需要系统提供 `curl`、解压工具和 SHA256 工具。

Windows（在 PowerShell 5.1 或更高版本中执行）：

```powershell
irm https://f.trah.cn/pingkk.ps1 | iex
```

也可下载 [pingkk.bat](https://f.trah.cn/pingkk.bat)，双击安装。BAT 会自动调用 PowerShell 5.1 或更高版本，完成后保留窗口显示结果；无需手动打开 PowerShell。

安装到当前用户的 `%LOCALAPPDATA%\Programs\pingkk`，自动加入用户 PATH，无需管理员权限。自动选择 x64、旧系统 x64 兼容版或 ARM64。

安装脚本均直接从 `https://f.trah.cn/pingkk/latest/` 下载 CLI 包及 `SHA256SUMS.txt`，不访问 GitHub，并在安装前校验 SHA256；再次执行即可更新到网站提供的最新版本。安装后运行 `pingkk --help`。

macOS / Linux 也可指定其他当前用户可写的目录，例如：

```bash
curl -fsSL https://f.trah.cn/pingkk.sh | PINGKK_PREFIX="$HOME/apps/pingkk" sh
```

使用自定义目录时，需要将其 `bin` 子目录加入 PATH。

### 兼容性基线

构建优先兼容旧系统，Qt 主版本和工具链按平台固定，不自动升级：

| 平台 | 构建基线 |
| --- | --- |
| Windows x64 现代版 | Qt 6.8.3、MSVC 2022 v143；Windows 10 1809 及以上 |
| Windows x64 兼容版 | Qt 5.15.2、MSVC 2019 v142；面向 Windows 7 SP1 / Server 2008 R2 SP1 及以上，包括 Server 2016。旧系统须安装所需系统更新和 Universal CRT |
| Windows ARM64 | Qt 6.8.3 官方 ARM64 构建，Windows 10 1809 及以上；Qt 5.15 无对应官方原生 ARM64 包 |
| macOS Intel | Qt 5.15.2，macOS 10.13 及以上 |
| macOS Apple Silicon | Qt 6.2.4，macOS 11 及以上 |
| Linux x86 / x64 / ARM64 | Debian 10、glibc 2.28、Qt 5.11；需要 X11 或 XWayland，DEB 的具体依赖以包内声明为准 |

上述是构建目标，不代表已在每一种旧系统上实测。GitHub Actions 进行打包后启动检查，并检查 Windows x64 已知不兼容入口及 macOS 所有内置库的最低系统版本；托管 Runner 不提供 Server 2016，仍需在该系统验收。

手动构建：进入 GitHub 仓库的 Actions → 构建全平台版本 → Run workflow，选择分支和平台；`all` 构建全部平台，也可选择 `windows`、`macos` 或 `linux`。构建完成后，在对应运行页面的 Artifacts 中下载安装包。手动构建不发布 Release；推送版本标签时自动构建并发布全部平台。

Windows 单文件版也支持 `程序.exe --extract 新目录`，用于保留解压文件或替换 Qt 动态库；随后可直接运行目录内的 `pingkk-gui.exe`。目标目录必须尚不存在。

### Android 版

在 Qt Creator 中打开根目录的 `CMakeLists.txt`，选择 Qt 6.8 或更高版本的 **Android arm64-v8a** 套件。在「设备 → Android」中配置该套件要求的 JDK、SDK 和 NDK，连接已开启 USB 调试的手机，选择 `pingkk_gui` 并运行，即可构建和安装调试 APK。HTTP 检测和检查更新依赖支持 HTTPS 的 libcurl 7.52 或更高版本。请为所选 Android ABI 准备静态 libcurl 及其 TLS 依赖，在套件的 CMake 配置中通过 `CURL_DIR` 指定对应的 CMake 包目录，并确保 libcurl 已配置可信 CA。

手机端提供包括 HTTP 检测在内的八种诊断模式、IPv4 / IPv6、持续测试和高级输出。「保存报告」可将当前结果保存为 PNG。诊断程序已随应用安装，设置页省略桌面端的系统命令行安装入口。

### macOS 打开方式

macOS 版本不使用 Apple Developer ID 和公证。解压后若系统提示无法验证应用，请打开“终端”，进入 `pingkk.app` 所在目录并执行：

```bash
xattr -dr com.apple.quarantine pingkk.app
```

然后再双击打开 `pingkk.app`。该命令只会清除此应用的下载隔离标记。

## 命令行用法

图形界面右上角选择 `English` 后，后续测试的日志、诊断信息及报告使用英文。命令行默认使用中文，可添加 `--lang en` 切换英文，例如 `pingkk example.com 443 --lang en` 或 `pingkk --help --lang en`；使用 `--lang zh` 切回中文。

运行 `pingkk gui` 打开已安装的图形界面；未安装时会询问是否下载安装包，直接回车默认同意，输入 `n` 取消。程序会先询问更新渠道（见下文），再自动选择当前系统和处理器架构的发布包，并校验 SHA256。下载文件保留在用户下载目录：Windows 打开安装向导，Debian 系 Linux 打开 DEB 安装包，由用户确认安装；macOS 解压后打开文件夹，将 `pingkk.app` 拖入 `Applications` 即可安装。其他 Linux 系统提供便携包，解压后运行 `run-pingkk.sh`。非交互输入结束时直接取消。

运行 `pingkk gui update` 直接下载最新图形界面安装包，校验后打开供用户安装，无需确认下载。即使已安装图形界面或当前 CLI 已是最新版本，也会下载最新安装包。安装方式与上述相同，可添加 `--lang en` 查看英文提示。

更新提供三种渠道：

| 渠道 | 下载来源 |
| --- | --- |
| 自动（默认） | 先连海外 GitHub，1000ms 内连不上或下载失败时改用国内渠道 |
| 国内 | 国内下载站，适合中国大陆网络 |
| 海外 | GitHub Releases，失败时不切换，直接报错 |

`pingkk update` 和 `pingkk gui update` 运行时会列出这三种渠道，输入序号选择，直接回车选“自动”；在脚本等非交互环境中运行时不询问，直接使用“自动”。

运行 `pingkk update` 升级当前 CLI。下载文件会进行 SHA256 校验，并确认新程序能够运行；校验失败不替换当前程序，下载源版本较旧时不降级。可用 `pingkk --version` 查看当前版本，用 `pingkk update --lang en` 查看英文更新提示。

国内渠道通过下载站的 `latest/version.json` 获取最新版本，格式为 `{"tag_name":"v0.1.3"}`。官网同步脚本 `scripts/sync_website_cli.sh` 会根据已同步的 Release 自动生成该文件。`pingkk update` 确认版本较新后才下载发布包，并核对包内程序版本与版本信息是否一致。

图形界面在“设置”中选择“更新渠道”（会记住上次的选择），再点击“检查更新”，发现新版本后点击“下载更新”。应用会选择对应系统、架构和兼容版本的完整发行包，核对 SHA256 及包内程序版本；准备完成后点击“重启并更新”，由更新程序等待旧进程退出、安装更新并重新打开应用。下载失败或校验失败时，当前应用继续运行。“自动”渠道下载同一版本的 GitHub 附件失败时切换国内渠道的同版本目录，不混用其他版本。

macOS 更新整个 `.app`；Windows 单文件版更新原始便携程序，解压版替换完整程序目录，安装版调用系统安装程序；Linux 便携版替换完整目录，DEB 通过 `pkexec` 和 `apt-get` 更新。系统目录需要权限时会出现系统授权窗口。便携版替换失败时尝试恢复旧文件，安装版由系统安装工具处理。重启后显示更新结果，日志保存在应用缓存目录的 `updates/pingkk-update-*/apply.log`。开发构建及未识别的安装方式需使用官方发行包。

更新会替换当前 CLI 的实际文件路径，macOS / Linux 的系统目录可能需要 `sudo`，Windows 的系统目录需要管理员权限。macOS 应用包内的 CLI 需通过图形界面包整体更新，避免破坏应用签名。macOS / Linux 需要系统已有的 `curl`、解压及 SHA256 工具；Windows 需要 PowerShell 5.1 或更高版本。

更新脚本及下载、解压文件优先放在程序目录，无法写入时改用用户目录，结束后自动清理；macOS / Linux 无需写入 `/tmp`。Windows 安装脚本的临时文件放在用户安装目录下。

```bash
# 测试 TCP 端口
pingkk example.com 443 tcp

# 测试 UDP 端口
pingkk example.com 53 udp

# 同时测试 TCP 和 UDP
pingkk example.com 53 all

# 测试多个端口
pingkk example.com 80,443 tcp

# HTTP / HTTPS 检测，保留完整路径和查询参数
pingkk --http https://example.com
pingkk --http 'https://example.com/path?key=value' --timeout 5000
pingkk --http http://example.com

# 持续测试
pingkk -t example.com 443 tcp

# 默认使用 IPv4；使用 -v6 单独测试 IPv6
pingkk example.com 443 -v6
pingkk example.com -v6
pingkk example.com --route -v6
pingkk example.com --dns -v6
pingkk -jc -v6

# Ping（默认 4 次）和路由追踪
pingkk example.com
pingkk example.com --route

# 一键网络检查与 DNS 对比
pingkk -jc
pingkk --checkup
pingkk --dns example.com
pingkk example.com --dns

# 输出更详细的诊断信息
pingkk --advanced example.com 443 tcp
pingkk -a --dns example.com
```

端口类型可使用 `tcp`、`udp` 或 `all`。地址、端口和协议支持调整顺序，例如 `pingkk 443 example.com tcp`；纯数字地址存在歧义时，第一个参数作为地址。选项 `-t`、`-r`/`--route`、`-a`/`--advanced`、`-jc`/`--checkup`、`--timeout`/`-w`、`--lang`和 `-v6` 可放在命令中的任意位置；`--timeout` 和 `--lang` 的值需紧跟对应选项。高级输出默认关闭，只有指定 `-a` 或 `--advanced` 时才会显示单包大小、丢包率、时延范围、波动及对应功能的汇总统计。

```bash
# 自定义超时时间（毫秒）
pingkk --timeout 1000 example.com 443 tcp
```

默认只测试 IPv4；`-v6` 只测试 IPv6，适用于端口、Ping、路由追踪、DNS 对比和网络检查。图形界面可在顶部选择 `IPv4` 或 `IPv6`，每次只测试所选协议。IPv6 网络检查显示前缀长度，不使用 IPv4 子网掩码。

UDP 端口由用户自行指定；对于常见服务端口，工具会按常规协议发送只读探测报文以提高准确度：`53`（DNS）、`123`（NTP）、`3478` / `19302`（STUN）、`443`（QUIC），其他端口使用通用轻量探测并在超时窗口内智能重试一次。结果清晰区分为三态：收到目标响应时显示「连通」，收到 ICMP 端口不可达时显示「未开放」，未收到回包或拒绝时显示「开放或被过滤」。

图形界面顶部采用扁平标签栏一键切换模式，在 Ping、TCP、UDP 与 TCP + UDP 模式下可展开实时时延波形图；TCP 模式下同步展示三次握手状态示意图（区分建连成功、RST 拒绝、超时未回与不可达），并支持点击波形点回看及随报告图片一并导出。

HTTP 检测使用 `pingkk --http <网址>`，网址需以 `http://` 或 `https://` 开头。检测发送 GET 请求，不显示或保存响应正文；默认直接访问目标，不使用环境代理。图形界面在“功能选择”中选择“HTTP 检测”，通过地址框前的下拉框选择协议（默认 `http://`），输入地址后点击“单次测试”；粘贴完整网址时会自动选择对应协议。

在 HTTP 检测界面勾选“使用代理”，在旁边填写代理地址，例如 `http://127.0.0.1:7890`，地址会自动记住。支持 `http://`、`https://`、`socks5://` 和 `socks5h://`，地址需包含端口；`socks5h://` 由代理解析目标域名。取消勾选即使用直连。命令行可使用 `pingkk --http https://example.com --proxy http://127.0.0.1:7890`。代理仅用于 HTTP/HTTPS 检测，连接失败不会自动改为直连；代理模式输出的“代理 IP”是实际连接的代理地址，DNS 和连接耗时受代理影响。

HTTP 检测支持 `--timeout`、`-v6`、`--lang` 和高级输出，不支持持续测试。默认总超时为 10000ms，覆盖所有重定向及正文接收；最多跟随 10 次 HTTP(S) 重定向。输出 DNS、建立连接、TLS 握手和总耗时，发生重定向时按各次请求累计，高级输出额外显示收到最后一次请求首字节的总耗时。HTTPS 默认校验证书及域名，失败时不跳过校验。HTTP 2xx / 3xx 返回退出码 0，HTTP 4xx / 5xx、网络错误及重定向失败返回 1，参数错误返回 2。

HTTP 检测使用 libcurl（宽松的 curl 许可证，见 `licenses/curl.txt`）。macOS 使用系统 libcurl；Windows 构建通过 vcpkg 安装 `curl[core,ssl]` 静态库，自动使用 Schannel 后端和系统证书库。Linux 构建需要 `libcurl4-openssl-dev`，CLI 运行需要 `libcurl4` 和 `ca-certificates`（Debian / Ubuntu 可运行 `sudo apt install libcurl4 ca-certificates`）；DEB 自动声明 libcurl 运行依赖。

## 许可证

本项目采用 [GNU LGPL v3.0](licenses/LGPL-3.0.txt) 许可证。
