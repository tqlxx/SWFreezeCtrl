# SWFreezeCtrl

[![CI](https://github.com/tqlxx/SWFreezeCtrl/actions/workflows/ci.yml/badge.svg)](https://github.com/tqlxx/SWFreezeCtrl/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](./LICENSE)

> **⚠️ 免责声明**：本工具仅供**学习交流、安全研究与技术探索**之用，严禁用于商业用途、生产环境或关键基础设施。继续使用前请务必阅读并同意完整 [免责声明 (DISCLAIMER.md)](./DISCLAIMER.md)。

基于对 `SeewoFreeze`（希沃冰点还原 `2.0.4.1976` / `2.1.0.2137` / `2.7.4.2370`）驱动 PDB 符号与反汇编分析编写的 **x64 C++17 驱动控制程序**，支持同时兼容旧版与新版驱动，与上层过滤驱动 `SWFreeze.sys`（`\\.\SWFreeze`）和下层过滤驱动 `SWFrzAlbendazole.sys`（`\\.\SWFrzAlbendazole`）通信、查询 SCM 服务状态，以及读写带 MD5 校验的 `VolumeInfo.config` 配置文件。

## 多版本兼容说明

| 驱动版本 | `0x80002064` (配置版本探测) | `VolumeInfo.config` 待保护卷字段 | 临时免保护维护窗口 | `0x80002330`（内部接口，已屏蔽） |
| --- | :---: | --- | :---: | --- |
| `v2.0.4.1976` | 不支持（按 `v0` 处理） | 仅读 `@0x10` | 无 | 入参 `0xB0` B |
| `v2.1.0.2137` | 不支持（按 `v0` 处理） | 仅读 `@0x10` | 无 | 入参 `0xC0` B |
| `v2.7.4.2370` | 支持（返回 `2`） | `configVersion >= 1` 时仅读 `@0x8C` | `@0x90` / `@0x94` (`updatingTime`) | 入参 `0xC0` B |

> **双兼容策略**：默认（`AutoDual`）写入配置时同时同步 `@0x10` 与 `@0x8C` 两个字段并重算 MD5，因此同一份代码与配置流程可同时兼容旧版（`v2.0/v2.1`）与新版（`v2.7+`）。

> 本仓库为独立开源研究项目，不包含任何第三方闭源程序、驱动程序、调试符号或专有资源。

## 文件说明

| 文件 | 作用 |
| --- | --- |
| `src/swfreeze_protocol.h` | 全部 IOCTL 常量及严格按 x64 PDB 对齐（带 `static_assert` 尺寸/偏移校验）的结构体定义 |
| `src/md5.h` | 轻量无依赖 RFC 1321 MD5，用于校验/重算 `VolumeInfo.config` 的 `md5[16]`（计算范围 `bytes[16..1023]`，长度 `0x3F0`） |
| `src/swfreeze_client.h` / `.cpp` | `DeviceHandle` RAII、`SWFreezeClient`、`AlbendazoleClient`、`ServiceController`、`VolumeConfigManager` |
| `src/main.cpp` | 命令行控制程序与 `--self-test` 离线自检 |
| `src/gui_main.cpp` | 原生 Win32 ComCtl32 图形界面程序 `SWFreezeGui.exe`（5 个功能标签页、零外部依赖） |
| `src/app.rc` / `src/app.ico` / `src/app.manifest` | 原创开源图标（MIT）、Common-Controls v6 视觉样式与 PerMonitorV2 DPI 清单 |
| `CMakeLists.txt` | CMake 构建配置（同时构建 `SWFreezeCtrl` 与 `SWFreezeGui`） |
| `.github/workflows/` | GitHub Actions CI（MSVC + MinGW 双编译器构建测试）与 Tag 自动 Release 工作流 |
| `LICENSE` / `DISCLAIMER.md` | MIT 开源许可证与完整免责声明 |

## 编译方法

### MinGW-w64（推荐）
```powershell
# 命令行工具
g++ -std=c++17 -O2 -Wall -Wextra -Werror -DUNICODE -D_UNICODE -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS `
    src/main.cpp src/swfreeze_client.cpp -o SWFreezeCtrl.exe `
    -ladvapi32 -static -static-libgcc -static-libstdc++

# 图形界面工具
windres src/app.rc -O coff -o app.res
g++ -std=c++17 -O2 -Wall -Wextra -Werror -mwindows -municode -DUNICODE -D_UNICODE -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS `
    -finput-charset=UTF-8 -fexec-charset=UTF-8 `
    src/gui_main.cpp src/swfreeze_client.cpp app.res -o SWFreezeGui.exe `
    -lcomctl32 -ladvapi32 -lcomdlg32 -lgdi32 -lshell32 `
    -static -static-libgcc -static-libstdc++
```

### CMake
```powershell
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## 图形界面（`SWFreezeGui.exe`）功能说明

启动后无需立即提权（`asInvoker`）；若需与驱动通信或修改 `ProgramData` 配置，可点击右上角**「以管理员身份重启」**触发 UAC 提权。

1. **状态总览**：查看 `SWFreeze` / `SWFrzAlbendazole` SCM 服务状态、驱动版本 (`0x80002004`)、运行状态 (`0x8000202C`)、`gConfigProtectVolInfo` (`0x80002008`)、`gBsodInfo` (`0x80002058`)，并提供启动遥测 (`0x80002038`)、初始化诊断 `KeyResult` (`0x80002028`) 及 WPP 日志刷新 (`0x80002194`) 快捷按钮。
2. **保护配置 (`VolumeInfo.config`)**：浏览/读取/校验配置文件 MD5，通过 `C:`–`H:` 复选框或自定义盘符文本（`A`–`Z` / `none`）联动设置保护卷，切换冻结开关，支持「保存配置（自动备份 `.bak` 并重算 MD5，保存后可选立即重启）」、「**保存并重启**」与「另存为...」。
3. **遥测与诊断**：一键查询 Pass-Through 统计 (`0x8000203C`)、驱动质量计数 (`0x80002040`)、磁盘满告警 (`0x80002044`)、出队重定向遥测 (`0x80002060`) 以及双驱动线程列表 (`0x8000205C`)。
4. **防穿透监控 (`SWFrzAlbendazole`)**：开启下层监控 (`0x80002320`)、拉取调用栈帧 (`0x80002324`)、调用栈自测 (`0x8000232C`)，以及对指定 TID 触发 Special APC 栈捕获 (`0x80002334`)。
5. **实时事件监听**：后台线程同时注册 `SWFreeze` 5 类事件 (`0x80002034`) 与 `Albendazole` 栈帧事件 (`0x80002328`)，支持事件到达后自动拉取详情并安全启停。

非阻塞初始化冒烟测试：
```powershell
SWFreezeGui.exe --smoke-test
```

## 命令行用法

运行驱动通信与配置写入命令需要**管理员权限**。

### 状态与诊断
| 命令 | 说明 |
| --- | --- |
| `SWFreezeCtrl.exe status` | 综合查询 SCM 服务、驱动版本、运行状态、`gConfigProtectVolInfo`、`gBsodInfo` |
| `SWFreezeCtrl.exe svc-status` | 仅查询 `SWFreeze` 与 `SWFrzAlbendazole` SCM 服务状态 |
| `SWFreezeCtrl.exe boot` | 查询启动阶段遥测 (`0x80002038`) |
| `SWFreezeCtrl.exe key-result` | 查询内核初始化与读写诊断详情 (`0x80002028`) |
| `SWFreezeCtrl.exe passthrough` | 查询 ATA/SCSI/IDE/MPIO Pass-Through 统计 (`0x8000203C`) |
| `SWFreezeCtrl.exe quality` | 查询旧驱动质量错误计数 (`0x80002040`) |
| `SWFreezeCtrl.exe diskfull` | 查询磁盘空间满告警卷 (`0x80002044`) |
| `SWFreezeCtrl.exe redirect` | 循环出队并打印重定向遥测 (`0x80002060`) |
| `SWFreezeCtrl.exe threads [sw\|alb]` | 列出驱动工作线程 ID (`0x8000205C`) |
| `SWFreezeCtrl.exe flush-log [sw\|alb]` | 刷新缓存的 WPP 内核日志 (`0x80002194`) |
| `SWFreezeCtrl.exe watch-events [timeout_ms]` | 创建自动重置事件并注册到驱动 (`0x80002034` / `0x80002328`) 等待触发 |

### 下层过滤驱动 `SWFrzAlbendazole`
| 命令 | 说明 |
| --- | --- |
| `SWFreezeCtrl.exe alb-start` | 发送 `IOCTL_DISKFLT_NOTIFY_START_MON` (`0x80002320`) |
| `SWFreezeCtrl.exe alb-stacks` | 循环出队并打印捕获到的调用栈帧 (`0x80002324`) |
| `SWFreezeCtrl.exe alb-test-stack` | 触发调用栈捕获自测 (`0x8000232C`) |
| `SWFreezeCtrl.exe alb-capture-tid <tid>` | 对指定线程 ID 触发 Special APC 栈捕获 (`0x80002334`) |

### `VolumeInfo.config` 配置管理（重启生效）
| 命令 | 说明 |
| --- | --- |
| `SWFreezeCtrl.exe config-read [path]` | 读取并校验 `VolumeInfo.config`（含 v2 字段解析） |
| `SWFreezeCtrl.exe config-freeze <on\|off> [path] [--reboot]` | 修改冻结开关（`stopProtect` / `bNeedFreeze` / `bNeedUnFreeze`），自动创建 `.bak` 备份并重算 MD5（可加 `--reboot` 立即重启） |
| `SWFreezeCtrl.exe config-volumes <drives> [path] [--v1\|--v2] [--reboot]` | 修改待保护卷掩码（示例：`C`、`CD`、`none`），默认双兼容写入 `@0x10` 与 `@0x8C` |
| `SWFreezeCtrl.exe config-updating-time <off\|minutes> [path] [--reboot]` | 开启/关闭 v2.7+ 临时维护免保护窗口（`updatingTimeSet` / `updatingTimeNotAfter`） |
| `SWFreezeCtrl.exe reboot [--yes]` | 启用 `SE_SHUTDOWN_NAME` 优雅重启计算机（3 秒缓冲，可 `shutdown /a` 取消） |

> **为什么开启还原后仍能持久化修改 `VolumeInfo.config`？**  
> `SWFreeze.sys` 在初始化时会调用 `SetBitmapDirectRWFile`，将 `\ProgramData\SeewoFreezeKernelConfig\VolumeInfo.config`、`ReservedArea.db`、`bsodt.config`（及新版 `bollan.dat` 等）**原本分配的物理簇**加入 `bitMap_Exceptional` 直通放行集合。只要用户态采用 **`OPEN_EXISTING` + 原地覆写 1024 字节 + `FlushFileBuffers`**（本工具已强制与官方 `FreezeVolConfigManager::WriteConfigInfo` 保持一致），写入会直达物理磁盘，重启后依然生效；若误用 `CREATE_ALWAYS` 截断或删除重建，可能会重新分配簇并被还原。

### 离线自检
```powershell
SWFreezeCtrl.exe --self-test
```

## 安全与架构说明

- **架构匹配**：本程序面向 **x64 Windows** 编译，以确保 `SWFreezeEventNotifyHandles`、`SWFreezeThreadIdList`、`AlbendazoleWalkStackFrame` 等结构体与 64 位驱动严格对齐。
- **危险 IOCTL 保护**：
  - `0x80002190`（`IOCTL_SWFREEZE_TRIGGER_BSOD`）会在驱动中直接解引用空指针触发蓝屏，仅作常量声明，CLI 与 GUI **均不开放**调用。
  - `0x80002330`（`IOCTL_DISKFLT_SET_MON_BITMAP`）入参 `_LOWER_START_MON` 包含内核态位图指针，属于驱动间内部接口，CLI 与 GUI **均不开放**调用。

## CI/CD 与自动发布

- **CI（`.github/workflows/ci.yml`）**：推送到 `main`/`master`、创建 Pull Request 或手动触发时，自动在 `windows-latest` 上执行 **MSVC 2022 x64** 与 **MinGW-w64 x64** 双编译器 Release 构建，运行 `SWFreezeCtrl.exe --self-test`、`--help` 与 `SWFreezeGui.exe --smoke-test`，并上传构建产物 Artifact。
- **CD / Release（`.github/workflows/release.yml`）**：推送 `v*` 标签（例如 `git tag v1.0.0 && git push origin v1.0.0`）时，自动编译零外部依赖静态链接的 x64 二进制，打包 `SWFreezeCtrl-<tag>-win-x64.zip` 并生成 `SHA256SUMS.txt`，自动发布 GitHub Release。

## 许可证

本项目基于 [MIT License](./LICENSE) 开源；使用前请先阅读 [免责声明 (DISCLAIMER.md)](./DISCLAIMER.md)。
