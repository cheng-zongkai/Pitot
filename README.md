<p align="center">
  <img src="src/app/pitot.svg" width="96" height="96" alt="Pitot 图标">
</p>

<h1 align="center">Pitot</h1>

<p align="center">
  常驻 Windows 11 任务栏的轻量级硬件监控工具。
</p>

<p align="center">
  <a href="https://github.com/cheng-zongkai/Pitot/releases/latest"><img src="https://img.shields.io/github/v/release/cheng-zongkai/Pitot?label=release" alt="最新版本"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="许可证：MIT"></a>
  <img src="https://img.shields.io/badge/platform-Windows%2011%20x64-0078D4.svg" alt="平台：Windows 11 x64">
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599C.svg" alt="C++20">
  <img src="https://img.shields.io/badge/UI-Win32%20%2B%20Direct2D-5C2D91.svg" alt="Win32 + Direct2D">
</p>

<p align="center">
  <strong>简体中文</strong> · <a href="README.en.md">English</a>
</p>

<p align="center">
  <a href="#功能特性">功能特性</a> ·
  <a href="#快速开始">快速开始</a> ·
  <a href="#配置说明">配置说明</a> ·
  <a href="#硬件支持">硬件支持</a> ·
  <a href="#常见问题">常见问题</a> ·
  <a href="#参与贡献">参与贡献</a>
</p>

---

Pitot 将你最关心的硬件数据直接呈现在 Windows 11 任务栏的空白区域，单击即可展开浮窗查看全部详情：CPU、GPU、内存、存储、网络，以及主板上的所有温度和风扇转速。

采用原生 C++ 编写，无 .NET 或 Web 运行时依赖。内存占用约 10 MB，空载时 CPU 占用远低于 1%。

<p align="center">
  <img src="docs/images/flyout-dark.png" alt="深色模式下的 Pitot 浮窗与任务栏条" width="400">
  &nbsp;
  <img src="docs/images/flyout-light.png" alt="浅色模式下的 Pitot 浮窗与任务栏条" width="400"><br>
  <sub>深色与浅色主题下的浮窗和任务栏条（演示模式下的模拟数据）。</sub>
</p>

## 功能特性

### 任务栏条

<p align="center">
  <img src="docs/images/strip-style-a.png" alt="任务栏条样式 A：双行堆叠带进度条" width="550"><br>
  <img src="docs/images/strip-style-b.png" alt="任务栏条样式 B：数值配趋势线" width="550"><br>
  <img src="docs/images/strip-style-c.png" alt="任务栏条样式 C：紧凑单行" width="550"><br>
  <sub>三种任务栏条样式：双行堆叠、趋势线、紧凑单行。</sub>
</p>

- **自由挑选监控项**：最多任选 8 项并自定义顺序，涵盖 CPU、内存、GPU 利用率，CPU / GPU / SSD / 主板温度，磁盘活动时间、磁盘读写速度以及网络速度。
- **三种显示样式**：带进度条的双行堆叠、附带微型趋势线的数值显示，或紧凑单行。
- **两种停靠位置**：可停靠在开始按钮左侧（任务栏图标居中时）或通知区域左侧，并支持在所有显示器的任务栏上同步显示。
- **阈值告警变色**：温度、内存和磁盘活动时间超过设定阈值时自动变色提醒。
- **精细排版调节**：支持自定义字体、字号、字重与各项间距，设置页会实时显示任务栏剩余可用宽度。

### 浮窗

顶部六张磁贴既是数据总览，也是面板导航；每张磁贴都附带 1 至 60 分钟的趋势曲线。

| 面板 | 显示内容 |
| --- | --- |
| **CPU** | 处理器型号、运行频率、封装功耗、温度（AMD 为 Tctl，Intel 为封装温度）、各核心利用率 |
| **GPU** | 利用率、频率、核心温度、显存；驱动支持时一并显示整卡功耗、风扇转速、热点温度与显存温度 |
| **内存** | 使用中 / 已修改 / 备用 / 可用、已提交、已压缩、速度、页面文件 |
| **存储** | 单条汇总全部磁盘的已用与总容量；分磁盘显示读取、写入、活动时间与 NVMe 温度 |
| **网络** | 指定网卡的实时速度、网络延迟、今日流量与本月流量 |
| **传感器** | 全部 CPU、主板、GPU、SSD 温度与所有风扇转速，每项均可隐藏或重命名 |

每个面板均附带按任务管理器方式分组的 Top 进程列表，支持通过内核机制统计单进程磁盘与网络流量；右键进程可直接结束进程。

### 更多细节

- 跟随 Windows 自动切换浅色与深色主题，浮窗采用 Acrylic 亚克力背景。
- 原生支持简体中文与英文界面。
- 当温度持续高于高温阈值时发送 Windows 系统通知。
- 通过计划任务实现开机自启动，免去每次登录的 UAC 弹窗。
- 与 [FanControl](https://github.com/Rem0o/FanControl.Releases) 和平共处：共享硬件访问互斥锁，绝不修改风扇、电压或频率寄存器。
- 优雅降级：无法读取的指标会直接隐藏或给出原因说明，绝不伪造 `0` 值。

## 快速开始

### 运行要求

- Windows 11，x64 架构。
- 管理员权限（读取硬件传感器、内核 ETW 会话以及内存页表信息均需要提权）。
- 读取 CPU 与主板传感器需要 [PawnIO](https://pawnio.eu/) 驱动。未安装时其余功能仍可正常使用，浮窗会说明传感器缺失的原因；首次启动若未检测到 PawnIO，Pitot 可自动为你下载并打开官方安装程序。

### 安装方式

前往 [GitHub Releases](https://github.com/cheng-zongkai/Pitot/releases) 页面下载。每个版本都提供两种包含相同文件的分发包：

- **安装程序（`Pitot-<version>-setup.exe`，推荐）**：将 Pitot 安装到 `C:\Program Files\Pitot` 并创建开始菜单快捷方式。
- **便携压缩包（`Pitot-<version>-win-x64.zip`）**：解压到任意目录即可直接运行。

两者均包含 `Pitot.exe`、`PitotNvidia.dll`、`PitotAdlx.dll` 及许可证文件。其中 `PitotAdlx.dll` 用于读取额外的 AMD GPU 指标，附带独立许可协议 `PitotAdlx-EULA.txt`；若你不同意该协议，可直接删除该 DLL，Pitot 仍可正常运行。每次发布均在 `SHA256SUMS.txt` 中提供文件校验值。

由于二进制文件尚未进行代码签名，Windows SmartScreen 可能会弹出安全提示；确认下载来源可信后，点击**更多信息** -> **仍要运行**即可。

使用安装程序：

1. 运行 `Pitot-<version>-setup.exe` 并同意 UAC 提权提示。
2. 更新版本时直接运行新版安装程序即可，安装器会先优雅关闭正在运行的 Pitot。
3. 可在 **设置 > 应用** 中卸载；卸载会同步清理当前安装副本的开机自启动任务，并保留你的配置文件与流量历史。

使用便携压缩包：

1. 将压缩包内的**全部文件**解压到固定目录（例如 `C:\Tools\Pitot`）。请勿在压缩包内或临时目录中直接运行，并保持 DLL 文件与 `Pitot.exe` 位于同一目录。
2. 运行 `Pitot.exe` 并同意 UAC 提权提示。
3. 更新时请先右键任务栏条退出 Pitot 再替换文件。如果开启了开机自启动且之后移动或删除了目录，请先在设置中关闭开机自启动（或在移动后重新开关一次），以同步更新计划任务路径。

### 从源码构建

如需自行编译，请准备带有 C++ 工作负载的 Visual Studio 2022 Build Tools、CMake 与 Ninja：

```powershell
winget install --id Kitware.CMake -e
winget install --id Ninja-build.Ninja -e
winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

随后编译 Debug 与 Release 版本并运行单元测试：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Config all -Test
```

构建产物位于 `build\x64-release\Pitot.exe`，同目录下会生成 `PitotNvidia.dll`，请将两者放在一起使用。

### 使用方法

1. 启动 `Pitot.exe` 并通过 UAC 提示，任务栏条随即出现在任务栏上。
2. 单击任意监控项即可在对应面板打开浮窗；再次单击或按 <kbd>Esc</kbd> 关闭。点击固定按钮可在失焦时保持浮窗常驻。
3. 点击浮窗中的齿轮图标打开设置，开启开机自启动后，后续登录将不再弹出 UAC 提示。

鼠标悬停在任务栏条上可查看精确数值，右键可退出程序。

### GPU 扩展指标（可选）

GPU 利用率、频率、核心温度与显存占用适用于所有显卡。整卡功耗、风扇转速、热点温度与显存温度依赖厂商驱动接口：

- **AMD**：通过 `PitotAdlx.dll` 提供，安装程序与便携包均已内置。该 DLL 基于 AMD 专有许可的 ADLX SDK 构建，遵循独立协议 `PitotAdlx-EULA.txt`，因此 SDK 头文件未提交到本仓库。若从源码自行构建，可运行以下命令下载一次头文件（即表示同意 AMD 许可协议），随后重新编译即可生成 `PitotAdlx.dll`：

  ```powershell
  powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\get-adlx.ps1 -AcceptAmdLicense
  ```

- **NVIDIA**：通过随 Pitot 一同构建的 `PitotNvidia.dll` 提供，运行时动态调用系统中已安装的驱动组件 `nvml.dll` 与 `nvapi64.dll`。具体可显示上述四项中的哪些指标取决于显卡型号与驱动版本。该路径依据 NVIDIA 公开头文件编写，尚未在 NVIDIA 实机上验证，欢迎反馈测试结果。

## 配置说明

所有选项均可在设置窗口中调整，并保存至 `%APPDATA%\Pitot\config.ini`。你也可以直接手动编辑该文件，保存后配置立即生效。

<p align="center">
  <img src="docs/images/settings-strip.png" alt="设置窗口的任务栏条配置页" width="760">
</p>

```ini
[strip]
; a = 双行堆叠, b = 趋势线, c = 紧凑单行
style = a
; left = 开始按钮左侧, right = 通知区域左侧
position = left
items = cpu, memory, temp:gpu, net

[sensors]
warn = 60
hot = 80
notify = 1

; 隐藏或重命名任意传感器
[sensor.nct6687d.0x104]
alias = VRM
```

完整配置项说明请参阅 [docs/configuration.md](docs/configuration.md)。

## 硬件支持

| 组件 | 支持范围 | 数据来源 |
| --- | --- | --- |
| CPU 利用率、内存、磁盘、网络 | 所有硬件 | Windows |
| CPU 温度、运行频率、封装功耗 | AMD Zen（Family 17h–1Ah）；带封装温度传感器的 Intel Core 与 Atom | PawnIO |
| 主板温度与风扇 | Nuvoton NCT6683D / 6686D / 6687D、NCT6779D–NCT6799D，ITE IT86xx / IT87xx，Fintek F718xx（覆盖绝大多数华硕、华擎、技嘉与微星桌面主板） | PawnIO |
| GPU 基础指标 | 所有显卡 | Windows (D3DKMT) |
| GPU 扩展指标 | AMD、NVIDIA | ADLX、NVML / NVAPI |
| SSD 温度 | NVMe 固态硬盘 | Windows 存储 API |

Pitot 目前在一台主力机上开发并完成实机测试：Ryzen 7 5700X、MSI PRO B550M-P WIFI6E、Radeon RX 9060 XT。如果在你的设备上出现读数缺失或异常，欢迎附带 `pitot.log` 提交 Issue。

### 已知限制

以下暂不支持的项目会在浮窗中自动隐藏，不会显示虚假的 `0`。

- **主板传感器**：目前仅在 NCT6687D 上完成实机核验；Nuvoton NCT67xx、ITE 与 Fintek 路径均参照 LibreHardwareMonitor 实现，尚未在对应主板上实测，欢迎提交硬件报告。各通道具体对应的测点因主板布线而异，因此默认按芯片引脚名（SYSTIN、CPUTIN、AUXTIN…）或编号（“Temp 1”、“Fan 2”）命名，可对照 HWiNFO 后在设置中重命名。NCT6687D 的默认命名沿用微星主板布局（部分新款微星 800 系主板有所调整）。不支持 Nuvoton NCT6701D、约 2013 年前的老芯片（NCT6771F / 6776F、Winbond）以及部分华硕 ROG 主板额外的嵌入式控制器（EC）传感器。遇到未识别芯片时会在日志中记录其芯片 ID。
- **笔记本风扇与主板温度**：笔记本电脑通常通过各厂商私有的嵌入式控制器（EC）上报这些数据，不同品牌乃至型号差异极大且缺乏公开文档，因此暂不读取。笔记本上的 CPU、GPU 与 SSD 读数仍可正常工作。
- **Intel CPU**：仅读取封装温度、封装功耗与运行频率，不读取单核心温度。该路径依据 Intel SDM 与 LibreHardwareMonitor 编写，尚未在 Intel 实机上验证，欢迎反馈。
- **AMD CPU**：分 CCD 温度仅在 Zen 2 / Zen 3 桌面版、Threadripper 3000、Zen 4 桌面版与 Zen 5 桌面版上提供；其余 Zen 型号（初代 Zen、APU、移动端）仅显示 Tctl。
- **其他 CPU 厂商**（兆芯、VIA 等）：暂无 CPU 传感器支持。
- **GPU 扩展指标**：AMD 需要 `PitotAdlx.dll`（Release 分发包已内置，源码构建需先按上文下载 ADLX 头文件）；NVIDIA 路径尚未在实机验证；Intel 显卡（含 Arc）目前仅提供基础指标。
- **SATA 硬盘**（SSD 或机械硬盘）：暂不读取温度，仅支持 NVMe 固态硬盘温度。
- **超过 64 个逻辑处理器**：各核心利用率与运行频率仅覆盖前 64 个逻辑处理器。
- **PawnIO 驱动依赖**：所有 CPU 与主板传感器均依赖 PawnIO，部分反作弊软件可能会拦截该驱动。

## 常见问题

**为什么需要管理员权限？**
读取 CPU 和主板传感器、统计单进程网络与磁盘流量（内核 ETW）以及获取完整内存页表细分信息都需要管理员权限。

**与 FanControl 或 HWiNFO 同时运行安全吗？**
Pitot 不会修改任何风扇、电压或频率设置。访问传感器芯片前会先获取与 FanControl、LibreHardwareMonitor 相同的全局互斥锁，若超时则跳过本轮采样。Pitot 唯一执行的写入操作是：在 Nuvoton NCT6791D 及更新芯片上，当硬件监控 I/O 端口被 BIOS 锁定时，与 FanControl / LibreHardwareMonitor 一样清除该锁位。完整硬件写入清单见 [docs/hardware.md](docs/hardware.md#writes-pitot-performs)。

**看不到 CPU 和主板传感器？**
请安装 [PawnIO](https://pawnio.eu/) 驱动。若被反作弊软件拦截，浮窗底部的状态栏会明确提示原因。

**任务栏条放不下或被遮挡？**
当 Windows 任务栏图标设为左对齐时，开始按钮左侧没有剩余空间；请在设置中将任务栏条位置切换到通知区域一侧。

**日志文件在哪里？**
位于 `%LOCALAPPDATA%\Pitot\pitot.log`。若程序发生崩溃，同目录下会生成精简的 `crash-*.dmp` 转储文件。提交 Issue 时请一并附上。

**Windows SmartScreen 弹出警告怎么办？**
本地构建与未签名的 Release 二进制文件不含 Authenticode 发布者签名，SmartScreen 会依据文件与发布者的信誉给出提示。即便使用受信任的代码签名证书，新签名的版本在积累足够信誉前也可能出现提示。详见 [Microsoft SmartScreen 说明文档](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation)。

## 参与贡献

欢迎提交 Issue、硬件兼容性报告与 Pull Request！开发前置条件、代码规范与 PR 检查清单请参阅 [CONTRIBUTING.md](CONTRIBUTING.md)，安全漏洞上报请参阅 [SECURITY.md](SECURITY.md)。

- [开发者文档](docs/README.md) — 涵盖系统架构、各子系统行为与验证方法
- [docs/decisions/](docs/decisions/README.md) — 架构决策记录（ADR）
- [AGENTS.md](AGENTS.md) — 面向 AI 编程助手的工作规范

风扇控制、超频与 ARM64 架构不在本项目规划范围内。

## 致谢

- [PawnIO](https://pawnio.eu/)（namazso）— 提供安全的用户态硬件访问能力。
- [LibreHardwareMonitor](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor) — 提供寄存器布局与解码公式参考（未复制任何代码）。
- [phnt](https://github.com/winsiderss/phnt) — 提供 Windows 原生 API 结构定义参考。

## 许可证

Pitot 基于 [MIT 许可证](LICENSE) 开源发布。

程序内置了经签名的 PawnIO 模块（LGPL-2.1-or-later，源码位于 `third_party/pawnio/`）。可选组件 `PitotAdlx.dll` 基于 AMD 专有许可的 ADLX SDK 构建，其成品依据 [PitotAdlx-EULA.txt](PitotAdlx-EULA.txt) 而非 MIT 分发。`PitotNvidia.dll` 为 Pitot 原创代码，其运行时调用的 NVIDIA 驱动 DLL 不随 Pitot 分发。详细声明请参阅 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
