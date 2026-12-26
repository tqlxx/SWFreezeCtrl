#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>
#include <string>
#include <vector>

#include "md5.h"
#include "swfreeze_client.h"

namespace {

std::wstring ToWide(const char* s) {
    if (!s || !*s) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 1) {
        n = MultiByteToWideChar(CP_ACP, 0, s, -1, nullptr, 0);
        if (n <= 1) return L"";
        std::wstring w(static_cast<size_t>(n - 1), L'\0');
        MultiByteToWideChar(CP_ACP, 0, s, -1, w.data(), n);
        return w;
    }
    std::wstring w(static_cast<size_t>(n - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    return w;
}

std::string SafeFixedString(const char* buf, size_t maxLen) {
    size_t len = 0;
    while (len < maxLen && buf[len] != '\0') ++len;
    return std::string(buf, len);
}

void PrintUsage() {
    std::cout <<
        "SWFreezeCtrl - SeewoFreeze (希沃冰点还原) 驱动控制工具 (x64)\n"
        "说明: 通信操作需管理员权限；本工具不开放高危 BSOD IOCTL (0x80002190) 及\n"
        "      内核内部指针 IOCTL (0x80002330)。\n\n"
        "用法: SWFreezeCtrl.exe <命令> [参数]\n\n"
        "【状态与诊断】\n"
        "  status                    综合查询 SCM 服务、版本、运行状态、保护配置与 BSOD 信息\n"
        "  svc-status                仅查询 SWFreeze / SWFrzAlbendazole 服务状态\n"
        "  boot                      查询启动阶段遥测 (0x80002038)\n"
        "  key-result                查询内核初始化与读写诊断详情 (0x80002028)\n"
        "  passthrough               查询 ATA/SCSI/IDE/MPIO Pass-Through 统计 (0x8000203C)\n"
        "  quality                   查询旧驱动质量错误计数 (0x80002040)\n"
        "  diskfull                  查询磁盘空间满告警卷 (0x80002044)\n"
        "  redirect                  循环出队并打印重定向遥测 (0x80002060)\n"
        "  threads [sw|alb]          列出驱动工作线程 ID (0x8000205C，默认 sw)\n"
        "  flush-log [sw|alb]        刷新缓存的 WPP 内核日志 (0x80002194，默认 sw)\n"
        "  watch-events [timeout_ms] 注册内核通知事件并等待触发 (默认 10000 ms)\n\n"
        "【下层过滤驱动 SWFrzAlbendazole】\n"
        "  alb-start                 发送 IOCTL_DISKFLT_NOTIFY_START_MON (0x80002320)\n"
        "  alb-stacks                循环出队并打印捕获到的调用栈帧 (0x80002324)\n"
        "  alb-test-stack            触发下层驱动调用栈自测 (0x8000232C)\n"
        "  alb-capture-tid <tid>     对指定线程 ID 触发 Special APC 调用栈捕获 (0x80002334)\n\n"
        "【VolumeInfo.config 离线/重启生效配置（兼容 v2.0 / v2.1 / v2.7+）】\n"
        "  config-read [path]        读取并校验 VolumeInfo.config（含 v2 字段解析）\n"
        "  config-freeze <on|off> [path] [--reboot]\n"
        "                            切换冻结开关并重算 MD5（可加 --reboot 立即重启）\n"
        "  config-volumes <drives> [path] [--v1|--v2] [--reboot]\n"
        "                            设置待保护卷 (如 C、CD、none)，默认双兼容写入\n"
        "  config-updating-time <off|minutes> [path] [--reboot]\n"
        "                            设置 v2.7+ 临时维护免保护窗口（可加 --reboot 立即重启）\n"
        "  reboot [--yes]            优雅重启计算机（3 秒缓冲，可 shutdown /a 取消）\n\n"
        "【其他】\n"
        "  --self-test               离线自检（结构体布局、MD5 向量、掩码转换与配置编解码）\n"
        "  --help / -h               显示本帮助信息\n";
}

void PrintServiceInfo(const char* label, const swf::ServiceInfo& info) {
    std::cout << "  [" << label << "] 状态=" << info.stateText;
    if (!info.startTypeText.empty()) {
        std::cout << "  启动类型=" << info.startTypeText;
    }
    if (info.exists) {
        std::cout << "  ExitCode=" << info.win32ExitCode;
    }
    if (info.error != ERROR_SUCCESS) {
        std::cout << "  (" << swf::LastErrorString(info.error) << ")";
    }
    std::cout << "\n";
}

void PrintProtectInfo(const swf::SWFreezeProtectInfo& p, bool md5Ok) {
    const uint32_t effectiveVol = swf::VolumeConfigManager::GetEffectiveProtectVolume(p);
    std::cout << "  MD5 (文件头):     " << swf::BytesToHex(p.md5, 16)
              << (md5Ok ? " [校验通过]" : " [校验失败!]") << "\n";
    std::cout << "  configVersion:    " << static_cast<unsigned>(p.configVersion)
              << (p.configVersion >= 2 ? " (新版 v2.7+)" : (p.configVersion == 1 ? " (过渡版 v1)" : " (旧版 v2.0/v2.1)"))
              << "\n";
    std::cout << "  生效待保护卷:     0x" << std::hex << effectiveVol << std::dec
              << " (" << swf::VolumeConfigManager::FormatVolumeMask(effectiveVol) << ")\n";
    std::cout << "  待保护卷(@0x10):  0x" << std::hex << p.readytoProtectVolume << std::dec
              << " (" << swf::VolumeConfigManager::FormatVolumeMask(p.readytoProtectVolume) << ")\n";
    std::cout << "  待保护卷(@0x8C):  0x" << std::hex << p.readytoProtectVolumeV2 << std::dec
              << " (" << swf::VolumeConfigManager::FormatVolumeMask(p.readytoProtectVolumeV2) << ")\n";
    std::cout << "  已保护卷掩码:     0x" << std::hex << p.alreadyProtectVolume << std::dec
              << " (" << swf::VolumeConfigManager::FormatVolumeMask(p.alreadyProtectVolume) << ")\n";
    std::cout << "  updatingTimeSet:  " << p.updatingTimeSet << "\n";
    std::cout << "  updatingNotAfter: " << p.updatingTimeNotAfter
              << "  " << swf::VolumeConfigManager::FormatUnixTime(p.updatingTimeNotAfter) << "\n";
    std::cout << "  diskNum:          " << static_cast<unsigned>(p.diskNum) << "\n";
    std::cout << "  stopProtect:      " << p.stopProtect << "\n";
    std::cout << "  needUpdate:       " << p.needUpdate << "\n";
    std::cout << "  bNeedFreeze:      " << p.bNeedFreeze << "\n";
    std::cout << "  bNeedUnFreeze:    " << p.bNeedUnFreeze << "\n";
    std::cout << "  storageFileSize:  " << p.storageFileSize << "\n";
    std::cout << "  bRunSlowly:       " << p.bRunSlowly << "\n";
    std::cout << "  bsodNum:          " << p.bsodNum << "\n";
    std::cout << "  bsodMaxUptime:    " << p.bsodMaxUptime << "\n";
    std::cout << "  lastFreezeState:  " << p.lastFreezeState << "\n";
    std::cout << "  lastbsodRuntime:  " << p.lastbsodRuntime << "\n";
    std::cout << "  lastsendbsodtime: " << p.lastsendbsodtime << "\n";
    std::cout << "  blueHistoryRpt:   " << p.blueHistoryReport << "\n";
    std::cout << "  coreDumpZipRpt:   " << p.coreDumpZipReport << "\n";
    std::cout << "  pagefileInFreeze: " << p.isLastPagefileInFreezeVol << "\n";
    std::cout << "  lastVolCorrupt:   " << p.isLastVolumeCorrupt << "\n";
    std::cout << "  updateRebootCnt:  " << p.updateRebootCount << "\n";
    std::cout << "  startupTime:      " << SafeFixedString(p.startupTime, sizeof(p.startupTime)) << "\n";
    std::cout << "  iotDeviceID:      " << SafeFixedString(reinterpret_cast<const char*>(p.iotDeviceID), sizeof(p.iotDeviceID)) << "\n";
    std::cout << "  iotSchoolID:      " << SafeFixedString(reinterpret_cast<const char*>(p.iotSchoolID), sizeof(p.iotSchoolID)) << "\n";
}

int CmdSvcStatus() {
    std::cout << "=== SCM 驱动服务状态 ===\n";
    PrintServiceInfo("SWFreeze", swf::ServiceController::QueryServiceStatus(swf::kSWFreezeServiceName));
    PrintServiceInfo("SWFrzAlbendazole", swf::ServiceController::QueryServiceStatus(swf::kAlbendazoleServiceName));
    return 0;
}

int CmdStatus() {
    CmdSvcStatus();
    std::cout << "\n=== SWFreeze 驱动实时状态 ===\n";
    swf::SWFreezeClient client;
    if (!client.Open()) {
        std::cerr << "  无法打开 \\\\.\\SWFreeze: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }

    swf::SWFreezeVersionInfo ver{};
    if (client.GetVersion(ver)) {
        std::cout << "  驱动版本:         " << ver.major << "." << ver.minor << "."
                  << ver.patch << "." << ver.build << "\n";
    } else {
        std::cerr << "  GetVersion 失败: " << swf::LastErrorString(client.LastError()) << "\n";
    }

    uint8_t cfgVer = 0;
    bool cfgVerSupported = false;
    if (client.GetSupportedVolConfigVersion(cfgVer, cfgVerSupported)) {
        if (cfgVerSupported) {
            std::cout << "  配置协议版本:     v" << static_cast<unsigned>(cfgVer)
                      << " (0x80002064 支持, 兼容 v2.7+)\n";
        } else {
            std::cout << "  配置协议版本:     v0/v1 Legacy (0x80002064 不支持, v2.0/v2.1 驱动)\n";
        }
    }

    swf::SWFreezeDriverStatus st{};
    if (client.GetDriverStatus(st)) {
        std::cout << "  freezeDriverState: 0x" << std::hex << st.freezeDriverState << std::dec << "\n";
        std::cout << "  stopProtect:       " << st.stopProtect << "\n";
        std::cout << "  readyProtectVol:   " << swf::VolumeConfigManager::FormatVolumeMask(st.readytoProtectVolume) << "\n";
        std::cout << "  alreadyProtectVol: " << swf::VolumeConfigManager::FormatVolumeMask(st.alreadyProtectVolume) << "\n";
    } else {
        std::cerr << "  GetDriverStatus 失败: " << swf::LastErrorString(client.LastError()) << "\n";
    }

    swf::SWFreezeProtectInfo prot{};
    if (client.GetProtectInfo(prot)) {
        std::cout << "\n=== gConfigProtectVolInfo (0x80002008) ===\n";
        PrintProtectInfo(prot, swf::VolumeConfigManager::VerifyMd5(prot));
    } else {
        std::cerr << "  GetProtectInfo 失败: " << swf::LastErrorString(client.LastError()) << "\n";
    }

    swf::SWFreezeBsodInfo bsod{};
    if (client.GetBsodInfo(bsod)) {
        std::cout << "\n=== gBsodInfo (0x80002058) ===\n";
        std::cout << "  MD5:                  " << swf::BytesToHex(bsod.md5, 16) << "\n";
        std::cout << "  bsodTime:             " << bsod.bsodTime << "\n";
        std::cout << "  startupTimeOccurBsod: " << bsod.startupTimeOccurBsod << "\n";
    } else {
        std::cerr << "  GetBsodInfo 失败: " << swf::LastErrorString(client.LastError()) << "\n";
    }
    return 0;
}

int CmdBoot() {
    swf::SWFreezeClient client;
    if (!client.Open()) {
        std::cerr << "无法打开 \\\\.\\SWFreeze: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    swf::SWFreezeBootSystemInfo info{};
    if (!client.GetBootSystemInfo(info)) {
        std::cerr << "GetBootSystemInfo 失败: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    std::cout << "=== 启动系统信息 (0x80002038) ===\n";
    std::cout << "  freezeStartupTime:  " << info.freezeStartupTime << "\n";
    std::cout << "  freezeDriverState:  0x" << std::hex << info.freezeDriverState << std::dec << "\n";
    std::cout << "  strDriverInitState: " << SafeFixedString(info.strDriverInitState, sizeof(info.strDriverInitState)) << "\n";
    std::cout << "  readyProtectVolume: " << info.readyProtectVolume << "\n";
    std::cout << "  bitmapCompState:    " << info.bitmapCompState << "\n";
    std::cout << "  bootInfoRight:      " << info.bootInfoRight << "\n";
    std::cout << "  reinitCallbackTime: " << info.reinitCallbackTime << "\n";
    std::cout << "  prefetchEnable:     " << info.prefetchEnable << "\n";
    std::cout << "  originalIrpCount:   " << info.originalIrpCount << "\n";
    std::cout << "  redirectIrpCount:   " << info.redirectIrpCount << "\n";
    std::cout << "  redirectAlgoTime:   " << info.redirectAlgoTime << "\n";
    std::cout << "  readBytes:          " << info.readBytes << "\n";
    std::cout << "  writeBytes:         " << info.writeBytes << "\n";
    std::cout << "  logonUIExitTime:    " << info.logonUIExitTime << "\n";
    return 0;
}

int CmdKeyResult() {
    swf::SWFreezeClient client;
    if (!client.Open()) {
        std::cerr << "无法打开 \\\\.\\SWFreeze: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    swf::SWFreezeKeyResult kr{};
    if (!client.GetKeyResult(kr)) {
        std::cerr << "GetKeyResult 失败: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    std::cout << "=== _FREEZE_KEY_RESULT (0x80002028) ===\n";
    std::cout << "  BugcheckDataMem_AllocaSuccess: " << static_cast<unsigned>(kr.freeze_BugcheckDataMem_AllocaSuccess) << "\n";
    std::cout << "  BugcheckDataMem_WriteSize:     " << kr.freeze_BugcheckDataMem_WriteSize << "\n";
    std::cout << "  SetProcessNotify_Status:       0x" << std::hex << kr.freeze_SetProcessNotify_Status << std::dec << "\n";
    std::cout << "  AddDeviceCount:                " << kr.freeze_InitializerInit_AddDeviceCount << "\n";
    std::cout << "  VolConfig_Open/Read/Md5Wrong:  "
              << kr.freeze_InitializerInit_VolConfig_Open << " / "
              << kr.freeze_InitializerInit_VolConfig_Read << " / "
              << kr.freeze_InitializerInit_VolConfig_Md5_Wrong << "\n";
    std::cout << "  bChkdsk/bCheckDump/bStop/bUpd: "
              << static_cast<unsigned>(kr.freeze_InitializerInit_bChkdsk) << " / "
              << static_cast<unsigned>(kr.freeze_InitializerInit_bCheckDump) << " / "
              << static_cast<unsigned>(kr.freeze_InitializerInit_bStopProtect) << " / "
              << static_cast<unsigned>(kr.freeze_InitializerInit_bNeedUpdate) << "\n";
    std::cout << "  readyProtectVolume:            "
              << swf::VolumeConfigManager::FormatVolumeMask(kr.freeze_InitializerInit_readyProtectVolume) << "\n";
    std::cout << "  PartitionStyle (MBR=0/GPT=1):  " << kr.freeze_InitializerInit_VolumeInfo_PartitionStyle_Mbr0_Gpt1 << "\n";
    std::cout << "  errorRecorded/bRedirectOk:     "
              << static_cast<unsigned>(kr.freeze_InitializerInit_errorRecorded) << " / "
              << static_cast<unsigned>(kr.freeze_InitializerInit_bRedirectSuccess) << "\n";
    std::cout << "  FileFuncString:                "
              << SafeFixedString(kr.freeze_InitializerInit_FileFuncString, sizeof(kr.freeze_InitializerInit_FileFuncString)) << "\n";
    std::cout << "  LogString:                     "
              << SafeFixedString(kr.freeze_InitializerInit_LogString, sizeof(kr.freeze_InitializerInit_LogString)) << "\n";
    std::cout << "  ErrorFileString:               "
              << SafeFixedString(kr.freeze_InitializerInit_ErrorFileString, sizeof(kr.freeze_InitializerInit_ErrorFileString)) << "\n";
    std::cout << "  firstRead/firstWrite:          "
              << kr.freeze_MajorFunction_firstRead << " / "
              << kr.freeze_MajorFunction_firstWrite << "\n";
    std::cout << "  RWThread Start/Consume/Disk/Fast: "
              << kr.freeze_ReadWriteThread_Start << " / "
              << kr.freeze_ReadWriteThread_ConsumeIprQueue << " / "
              << kr.freeze_ReadWriteThread_DiskIrpHandler << " / "
              << kr.freeze_ReadWriteThread_FastFsdRequest << "\n";
    return 0;
}

int CmdPassThrough() {
    swf::SWFreezeClient client;
    if (!client.Open()) {
        std::cerr << "无法打开 \\\\.\\SWFreeze: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    swf::SWFreezeEventPassThrough pt{};
    if (!client.GetPassThroughInfo(pt)) {
        std::cerr << "GetPassThroughInfo 失败: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    std::cout << "=== Pass-Through 统计 (0x8000203C) ===\n";
    std::cout << "  ATA  Write Data / PartTable:  " << pt.ataWriteDataSumSectors << " / " << pt.ataWritePartTableSumSectors << " sectors\n";
    std::cout << "  ATA  Read  Data / PartTable:  " << pt.ataReadDataSumSectors << " / " << pt.ataReadPartTableSumSectors << " sectors\n";
    std::cout << "  SCSI Write Data / PartTable:  " << pt.scsiWriteDataSumSectors << " / " << pt.scsiWritePartTableSumSectors << " sectors\n";
    std::cout << "  SCSI Read  Data / PartTable:  " << pt.scsiReadDataSumSectors << " / " << pt.scsiReadPartTableSumSectors << " sectors\n";
    std::cout << "  IDE Request Count:            " << pt.ideRequestCount << "\n";
    std::cout << "  MPIO Request Count:           " << pt.mpioRequestCount << "\n";
    return 0;
}

int CmdQuality() {
    swf::SWFreezeClient client;
    if (!client.Open()) {
        std::cerr << "无法打开 \\\\.\\SWFreeze: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    swf::SWFreezeEventOldDriverQuality q{};
    if (!client.GetOldDriverQuality(q)) {
        std::cerr << "GetOldDriverQuality 失败: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    std::cout << "=== 旧驱动质量错误计数 (0x80002040) ===\n";
    std::cout << "  irpInfoAllocFailed:   " << q.irpInfoAllocFailed << "\n";
    std::cout << "  interBufAllocFailed:  " << q.interBufAllocFailed << "\n";
    std::cout << "  interBufAllocSize:    " << q.interBufAllocSize << "\n";
    std::cout << "  checkMapTableFailed:  " << q.checkMapTableFailed << "\n";
    std::cout << "  insertMapTableFailed: " << q.insertMapTableFailed << "\n";
    std::cout << "  setBitmapFailed:      " << q.setBitmapFailed << "\n";
    std::cout << "  subIrpFailed:         " << q.subIrpFailed << "\n";
    std::cout << "  setRWBitmapFailed:    " << q.setRWBitmapFailed << "\n";
    return 0;
}

int CmdDiskFull() {
    swf::SWFreezeClient client;
    if (!client.Open()) {
        std::cerr << "无法打开 \\\\.\\SWFreeze: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    swf::SWFreezeEventDiskFull df{};
    if (!client.GetDiskFullInfo(df)) {
        std::cerr << "GetDiskFullInfo 失败: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    std::cout << "=== 磁盘空间满告警卷 (0x80002044) ===\n";
    std::cout << "  volumes mask: 0x" << std::hex << df.volumes << std::dec
              << " (" << swf::VolumeConfigManager::FormatVolumeMask(df.volumes) << ")\n";
    return 0;
}

int CmdRedirect() {
    swf::SWFreezeClient client;
    if (!client.Open()) {
        std::cerr << "无法打开 \\\\.\\SWFreeze: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    std::cout << "=== 重定向遥测出队 (0x80002060) ===\n";
    int count = 0;
    while (count < 256) {
        swf::SWFreezeRedirectData rd{};
        bool hasData = false;
        if (!client.PopRedirectData(rd, hasData)) {
            std::cerr << "PopRedirectData 失败: " << swf::LastErrorString(client.LastError()) << "\n";
            return 1;
        }
        if (!hasData) break;
        ++count;
        std::cout << "  [" << count << "] idx=" << rd.timeIndex
                  << " base=" << rd.timeBase
                  << " maxQ=" << rd.maxQueueLen
                  << " origIRP=" << rd.originalIrpCount
                  << " redirIRP=" << rd.redirectIrpCount
                  << " R=" << rd.readBytes << "B"
                  << " W=" << rd.writeBytes << "B"
                  << " maxT=" << rd.maxIrpCompleteTime
                  << " avgT=" << rd.avgIrpCompleteTime << "\n";
    }
    if (count == 0) {
        std::cout << "  (队列为空)\n";
    }
    return 0;
}

int CmdThreads(const std::string& target) {
    swf::SWFreezeThreadIdList list{};
    if (target == "alb") {
        swf::AlbendazoleClient client;
        if (!client.Open()) {
            std::cerr << "无法打开 \\\\.\\SWFrzAlbendazole: " << swf::LastErrorString(client.LastError()) << "\n";
            return 1;
        }
        if (!client.GetThreadIds(list)) {
            std::cerr << "GetThreadIds(alb) 失败: " << swf::LastErrorString(client.LastError()) << "\n";
            return 1;
        }
        std::cout << "=== SWFrzAlbendazole 线程列表 (count=" << list.count << ") ===\n";
    } else {
        swf::SWFreezeClient client;
        if (!client.Open()) {
            std::cerr << "无法打开 \\\\.\\SWFreeze: " << swf::LastErrorString(client.LastError()) << "\n";
            return 1;
        }
        if (!client.GetThreadIds(list)) {
            std::cerr << "GetThreadIds(sw) 失败: " << swf::LastErrorString(client.LastError()) << "\n";
            return 1;
        }
        std::cout << "=== SWFreeze 线程列表 (count=" << list.count << ") ===\n";
    }
    const uint64_t n = std::min<uint64_t>(list.count, 260);
    for (uint64_t i = 0; i < n; ++i) {
        std::cout << "  TID[" << i << "] = " << list.threadIds[i] << "\n";
    }
    return 0;
}

int CmdFlushLog(const std::string& target) {
    if (target == "alb") {
        swf::AlbendazoleClient client;
        if (!client.Open()) {
            std::cerr << "无法打开 \\\\.\\SWFrzAlbendazole: " << swf::LastErrorString(client.LastError()) << "\n";
            return 1;
        }
        if (!client.FlushWppLog()) {
            std::cerr << "FlushWppLog(alb) 失败: " << swf::LastErrorString(client.LastError()) << "\n";
            return 1;
        }
        std::cout << "已发送 SWFrzAlbendazole WPP 日志刷新请求 (0x80002194)。\n";
    } else {
        swf::SWFreezeClient client;
        if (!client.Open()) {
            std::cerr << "无法打开 \\\\.\\SWFreeze: " << swf::LastErrorString(client.LastError()) << "\n";
            return 1;
        }
        if (!client.FlushWppLog()) {
            std::cerr << "FlushWppLog(sw) 失败: " << swf::LastErrorString(client.LastError()) << "\n";
            return 1;
        }
        std::cout << "已发送 SWFreeze WPP 日志刷新请求 (0x80002194)。\n";
    }
    return 0;
}

int CmdWatchEvents(DWORD timeoutMs) {
    std::array<HANDLE, 6> evts{};
    for (HANDLE& h : evts) {
        h = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!h) {
            std::cerr << "CreateEventW 失败: " << swf::LastErrorString(GetLastError()) << "\n";
            for (HANDLE c : evts) if (c) CloseHandle(c);
            return 1;
        }
    }

    auto cleanup = [&]() {
        for (HANDLE h : evts) if (h) CloseHandle(h);
    };

    swf::SWFreezeClient sw;
    bool swOk = sw.Open();
    if (swOk) {
        swf::SWFreezeEventNotifyHandles handles{};
        handles.hEvtDriverLoad       = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(evts[0]));
        handles.hEvtProcessCreate    = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(evts[1]));
        handles.hEvtPassThrough      = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(evts[2]));
        handles.hEvtOldDriverQuality = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(evts[3]));
        handles.hEvtDiskFull         = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(evts[4]));
        if (!sw.SetNotifyEvents(handles)) {
            std::cerr << "SWFreeze SetNotifyEvents 失败: " << swf::LastErrorString(sw.LastError()) << "\n";
            swOk = false;
        }
    } else {
        std::cerr << "跳过 \\\\.\\SWFreeze: " << swf::LastErrorString(sw.LastError()) << "\n";
    }

    swf::AlbendazoleClient alb;
    bool albOk = alb.Open();
    if (albOk) {
        if (!alb.SetNotifyEvent(evts[5])) {
            std::cerr << "Albendazole SetNotifyEvent 失败: " << swf::LastErrorString(alb.LastError()) << "\n";
            albOk = false;
        }
    } else {
        std::cerr << "跳过 \\\\.\\SWFrzAlbendazole: " << swf::LastErrorString(alb.LastError()) << "\n";
    }

    if (!swOk && !albOk) {
        cleanup();
        return 1;
    }

    static constexpr const char* kNames[6] = {
        "SWFreeze::DriverLoad",
        "SWFreeze::ProcessCreate",
        "SWFreeze::PassThrough",
        "SWFreeze::OldDriverQuality",
        "SWFreeze::DiskFull",
        "Albendazole::StackFrameReady"
    };

    std::cout << "已注册通知事件，等待触发（超时 " << timeoutMs << " ms）...\n";
    DWORD res = WaitForMultipleObjects(static_cast<DWORD>(evts.size()), evts.data(), FALSE, timeoutMs);
    if (res >= WAIT_OBJECT_0 && res < WAIT_OBJECT_0 + evts.size()) {
        std::cout << "收到内核事件: " << kNames[res - WAIT_OBJECT_0] << "\n";
    } else if (res == WAIT_TIMEOUT) {
        std::cout << "等待超时，未收到内核事件。\n";
    } else {
        std::cerr << "WaitForMultipleObjects 失败: " << swf::LastErrorString(GetLastError()) << "\n";
    }

    cleanup();
    return 0;
}

int CmdAlbStart() {
    swf::AlbendazoleClient client;
    if (!client.Open()) {
        std::cerr << "无法打开 \\\\.\\SWFrzAlbendazole: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    if (!client.NotifyStartMonitor()) {
        std::cerr << "NotifyStartMonitor 失败: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    std::cout << "已开启 SWFrzAlbendazole 监控 (0x80002320)。\n";
    return 0;
}

int CmdAlbStacks() {
    swf::AlbendazoleClient client;
    if (!client.Open()) {
        std::cerr << "无法打开 \\\\.\\SWFrzAlbendazole: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    std::cout << "=== SWFrzAlbendazole 调用栈帧出队 (0x80002324) ===\n";
    int count = 0;
    while (count < 128) {
        swf::AlbendazoleWalkStackFrame frame{};
        bool hasData = false;
        if (!client.PopStackFrame(frame, hasData)) {
            std::cerr << "PopStackFrame 失败: " << swf::LastErrorString(client.LastError()) << "\n";
            return 1;
        }
        if (!hasData) break;
        ++count;
        std::cout << "  [" << count << "] Hash=0x" << std::hex << frame.BackTraceHash << std::dec
                  << " Frames=" << frame.CapturedFrames
                  << " Desc=" << SafeFixedString(frame.szDesc, sizeof(frame.szDesc)) << "\n";
        const uint32_t n = std::min<uint32_t>(frame.CapturedFrames, 200);
        for (uint32_t i = 0; i < n; ++i) {
            std::cout << "      #" << i << " 0x" << std::hex << frame.BackTrace[i] << std::dec << "\n";
        }
    }
    if (count == 0) {
        std::cout << "  (队列为空)\n";
    }
    return 0;
}

int CmdAlbTestStack() {
    swf::AlbendazoleClient client;
    if (!client.Open()) {
        std::cerr << "无法打开 \\\\.\\SWFrzAlbendazole: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    if (!client.TestStackFrame()) {
        std::cerr << "TestStackFrame 失败: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    std::cout << "已发送调用栈自测指令 (0x8000232C)。\n";
    return 0;
}

int CmdAlbCaptureTid(const char* tidStr) {
    char* end = nullptr;
    unsigned long long tid = std::strtoull(tidStr, &end, 0);
    if (!tidStr || end == tidStr || *end != '\0' || tid == 0) {
        std::cerr << "无效的线程 ID: " << (tidStr ? tidStr : "") << "\n";
        return 1;
    }
    swf::AlbendazoleClient client;
    if (!client.Open()) {
        std::cerr << "无法打开 \\\\.\\SWFrzAlbendazole: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    if (!client.CaptureThreadStack(static_cast<uint64_t>(tid))) {
        std::cerr << "CaptureThreadStack 失败: " << swf::LastErrorString(client.LastError()) << "\n";
        return 1;
    }
    std::cout << "已对线程 ID " << tid << " 触发调用栈捕获 (0x80002334)。\n";
    return 0;
}

int CmdConfigRead(const std::wstring& path) {
    swf::SWFreezeProtectInfo info{};
    bool md5Ok = false;
    std::string err;
    if (!swf::VolumeConfigManager::Load(path, info, md5Ok, err)) {
        std::cerr << err << "\n";
        return 1;
    }
    std::cout << "=== VolumeInfo.config ===\n";
    PrintProtectInfo(info, md5Ok);
    return md5Ok ? 0 : 2;
}

int TriggerRebootNow() {
    std::string rbErr;
    if (!swf::SystemController::RebootSystem(rbErr, 3)) {
        std::cerr << rbErr << "\n";
        return 1;
    }
    std::cout << "已触发系统重启（3 秒缓冲，可运行 shutdown /a 取消）。\n";
    return 0;
}

int CmdReboot(bool skipConfirm) {
    if (!skipConfirm) {
        std::cout << "即将优雅重启计算机（3 秒缓冲，可运行 shutdown /a 取消）。确认继续？[y/N]: " << std::flush;
        std::string ans;
        if (!std::getline(std::cin, ans) || ans.empty() || (ans[0] != 'y' && ans[0] != 'Y')) {
            std::cout << "已取消重启。\n";
            return 0;
        }
    }
    return TriggerRebootNow();
}

int CmdConfigFreeze(const std::string& mode, const std::wstring& path, bool rebootAfter) {
    if (mode != "on" && mode != "off") {
        std::cerr << "参数错误：请指定 on 或 off。\n";
        return 1;
    }
    swf::SWFreezeProtectInfo info{};
    bool md5Ok = false;
    std::string err;
    if (!swf::VolumeConfigManager::Load(path, info, md5Ok, err)) {
        std::cerr << err << "\n";
        return 1;
    }
    if (mode == "on") {
        info.stopProtect   = 0;
        info.bNeedFreeze   = 1;
        info.bNeedUnFreeze = 0;
    } else {
        info.stopProtect   = 1;
        info.bNeedFreeze   = 0;
        info.bNeedUnFreeze = 1;
    }
    if (!swf::VolumeConfigManager::Save(path, info, true, err)) {
        std::cerr << err << "\n";
        return 1;
    }
    std::cout << "已更新冻结开关为 [" << mode << "] 并重算 MD5（已备份为 .bak），重启后生效。\n";
    return rebootAfter ? TriggerRebootNow() : 0;
}

int CmdConfigVolumes(const std::string& spec, const std::wstring& path,
                     swf::ConfigFormatMode mode, bool rebootAfter) {
    uint32_t mask = 0;
    if (!swf::VolumeConfigManager::ParseVolumeMask(spec, mask)) {
        std::cerr << "无效的盘符列表: " << spec << "（示例: C、CD、CDE 或 none）\n";
        return 1;
    }
    swf::SWFreezeProtectInfo info{};
    bool md5Ok = false;
    std::string err;
    if (!swf::VolumeConfigManager::Load(path, info, md5Ok, err)) {
        std::cerr << err << "\n";
        return 1;
    }
    swf::VolumeConfigManager::SetEffectiveProtectVolume(info, mask, mode);
    if (!swf::VolumeConfigManager::Save(path, info, true, err)) {
        std::cerr << err << "\n";
        return 1;
    }
    const char* modeLabel = (mode == swf::ConfigFormatMode::LegacyV1)
                                ? "Legacy v1"
                                : (mode == swf::ConfigFormatMode::ModernV2 ? "Modern v2" : "AutoDual (v1+v2)");
    std::cout << "已更新待保护卷为 0x" << std::hex << mask << std::dec
              << " (" << swf::VolumeConfigManager::FormatVolumeMask(mask)
              << ") [模式: " << modeLabel
              << ", configVersion=" << static_cast<unsigned>(info.configVersion)
              << "] 并重算 MD5（已备份为 .bak），重启后生效。\n";
    return rebootAfter ? TriggerRebootNow() : 0;
}

int CmdConfigUpdatingTime(const std::string& arg, const std::wstring& path, bool rebootAfter) {
    swf::SWFreezeProtectInfo info{};
    bool md5Ok = false;
    std::string err;
    if (!swf::VolumeConfigManager::Load(path, info, md5Ok, err)) {
        std::cerr << err << "\n";
        return 1;
    }
    if (arg == "off" || arg == "0") {
        swf::VolumeConfigManager::SetUpdatingTimeWindow(info, false, 0);
        if (!swf::VolumeConfigManager::Save(path, info, true, err)) {
            std::cerr << err << "\n";
            return 1;
        }
        std::cout << "已关闭临时免保护维护窗口 (updatingTimeSet=0) 并重算 MD5，重启后生效。\n";
        return rebootAfter ? TriggerRebootNow() : 0;
    }
    char* end = nullptr;
    unsigned long long mins = std::strtoull(arg.c_str(), &end, 10);
    if (arg.empty() || end == arg.c_str() || *end != '\0' || mins == 0 || mins > 525600ull) {
        std::cerr << "参数错误：请指定 off 或 1..525600 之间的分钟数。\n";
        return 1;
    }
    uint32_t notAfter = static_cast<uint32_t>(std::time(nullptr) + static_cast<std::time_t>(mins * 60ull));
    swf::VolumeConfigManager::SetUpdatingTimeWindow(info, true, notAfter);
    if (!swf::VolumeConfigManager::Save(path, info, true, err)) {
        std::cerr << err << "\n";
        return 1;
    }
    std::cout << "已启用 v2.7+ 临时免保护维护窗口 (" << mins << " 分钟，截止 "
              << notAfter << " / " << swf::VolumeConfigManager::FormatUnixTime(notAfter)
              << ") 并重算 MD5，重启后生效。\n";
    return rebootAfter ? TriggerRebootNow() : 0;
}

int RunSelfTest() {
    auto check = [](bool cond, const char* name) -> bool {
        std::cout << (cond ? "[PASS] " : "[FAIL] ") << name << "\n";
        return cond;
    };

    bool ok = true;

    // 1. RFC 1321 MD5 标准向量测试
    auto testMd5 = [&](const char* input, const char* expectedHex, const char* label) {
        uint8_t digest[16]{};
        swf::Md5Digest(reinterpret_cast<const uint8_t*>(input), std::strlen(input), digest);
        std::string got = swf::BytesToHex(digest, 16);
        ok = check(got == expectedHex, label) && ok;
    };
    testMd5("", "d41d8cd98f00b204e9800998ecf8427e", "MD5(\"\")");
    testMd5("abc", "900150983cd24fb0d6963f7d28e17f72", "MD5(\"abc\")");
    testMd5("message digest", "f96b697d7cb7938d525a2f31aaf161d0", "MD5(\"message digest\")");

    // 2. 盘符掩码转换测试
    uint32_t mask = 0;
    ok = check(swf::VolumeConfigManager::ParseVolumeMask("CD", mask) && mask == 0x0C,
               "ParseVolumeMask(\"CD\") == 0x0C") && ok;
    ok = check(swf::VolumeConfigManager::FormatVolumeMask(mask) == "C:,D:",
               "FormatVolumeMask(0x0C) == \"C:,D:\"") && ok;
    ok = check(swf::VolumeConfigManager::ParseVolumeMask("none", mask) && mask == 0,
               "ParseVolumeMask(\"none\") == 0") && ok;
    uint32_t badMask = 0;
    ok = check(!swf::VolumeConfigManager::ParseVolumeMask("C1", badMask),
               "ParseVolumeMask(\"C1\") rejected") && ok;

    // 3. VolumeInfo.config 内存构造与 MD5 校验闭环测试
    swf::SWFreezeProtectInfo cfg{};
    cfg.readytoProtectVolume = 0x04;  // C:
    cfg.stopProtect = 0;
    cfg.bNeedFreeze = 1;
    std::memcpy(cfg.startupTime, "2026-12-26 01:00:00", 19);
    swf::VolumeConfigManager::UpdateMd5(cfg);
    ok = check(swf::VolumeConfigManager::VerifyMd5(cfg),
               "SWFreezeProtectInfo MD5 verify valid") && ok;
    cfg.stopProtect = 1;
    ok = check(!swf::VolumeConfigManager::VerifyMd5(cfg),
               "SWFreezeProtectInfo MD5 detects tamper") && ok;

    // 4. 多版本配置协议 (v0/v1 vs v2.7+ v2) 兼容逻辑测试
    swf::SWFreezeProtectInfo v1{};
    swf::VolumeConfigManager::SetEffectiveProtectVolume(v1, 0x04, swf::ConfigFormatMode::LegacyV1);
    ok = check(v1.configVersion == 0 && v1.readytoProtectVolume == 0x04 &&
                   v1.readytoProtectVolumeV2 == 0 &&
                   swf::VolumeConfigManager::GetEffectiveProtectVolume(v1) == 0x04,
               "LegacyV1 volume mask & effective read") && ok;

    swf::SWFreezeProtectInfo dual{};
    swf::VolumeConfigManager::SetEffectiveProtectVolume(dual, 0x0C, swf::ConfigFormatMode::AutoDual);
    ok = check(dual.readytoProtectVolume == 0x0C && dual.readytoProtectVolumeV2 == 0x0C &&
                   swf::VolumeConfigManager::GetEffectiveProtectVolume(dual) == 0x0C,
               "AutoDual mirrors @0x10 and @0x8C") && ok;

    swf::SWFreezeProtectInfo v2{};
    v2.readytoProtectVolume = 0x04;
    swf::VolumeConfigManager::SetEffectiveProtectVolume(v2, 0x1C, swf::ConfigFormatMode::ModernV2);
    ok = check(v2.configVersion == 2 && v2.readytoProtectVolume == 0x1C &&
                   v2.readytoProtectVolumeV2 == 0x1C &&
                   swf::VolumeConfigManager::GetEffectiveProtectVolume(v2) == 0x1C,
               "ModernV2 upgrades configVersion to 2 and dual-writes") && ok;
    // 验证 configVersion >= 1 时仅读 @0x8C
    v2.readytoProtectVolume = 0x04;
    ok = check(swf::VolumeConfigManager::GetEffectiveProtectVolume(v2) == 0x1C,
               "configVersion >= 1 prioritizes @0x8C") && ok;

    swf::VolumeConfigManager::SetUpdatingTimeWindow(v2, true, 1798243200u);
    ok = check(v2.updatingTimeSet == 1 && v2.updatingTimeNotAfter == 1798243200u &&
                   v2.configVersion >= 2,
               "SetUpdatingTimeWindow enable") && ok;
    ok = check(swf::VolumeConfigManager::FormatUnixTime(0) == "(未设置)" &&
                   swf::VolumeConfigManager::FormatUnixTime(1798243200u).find("2026-") == 0,
               "FormatUnixTime works") && ok;
    swf::VolumeConfigManager::SetUpdatingTimeWindow(v2, false, 0);
    ok = check(v2.updatingTimeSet == 0 && v2.updatingTimeNotAfter == 0,
               "SetUpdatingTimeWindow disable") && ok;

    // 5. 临时文件 Save (CREATE_NEW -> OPEN_EXISTING 原地覆写) + Load 闭环测试
    {
        wchar_t tmpDir[MAX_PATH]{};
        wchar_t tmpFile[MAX_PATH]{};
        DWORD dirLen = GetTempPathW(MAX_PATH, tmpDir);
        bool fsOk = false;
        if (dirLen > 0 && dirLen < MAX_PATH && GetTempFileNameW(tmpDir, L"swf", 0, tmpFile) != 0) {
            DeleteFileW(tmpFile);  // 删除空文件以先验证 CREATE_NEW 分支
            std::wstring path = tmpFile;
            std::string err;
            swf::SWFreezeProtectInfo w1{};
            swf::VolumeConfigManager::SetEffectiveProtectVolume(w1, 0x04, swf::ConfigFormatMode::AutoDual);
            w1.stopProtect = 0;
            bool ok1 = swf::VolumeConfigManager::Save(path, w1, false, err);

            // 二次写入走 OPEN_EXISTING 原地覆写分支
            swf::SWFreezeProtectInfo w2 = w1;
            swf::VolumeConfigManager::SetEffectiveProtectVolume(w2, 0x0C, swf::ConfigFormatMode::ModernV2);
            w2.stopProtect = 1;
            bool ok2 = ok1 && swf::VolumeConfigManager::Save(path, w2, false, err);

            swf::SWFreezeProtectInfo loaded{};
            bool md5Ok = false;
            bool ok3 = ok2 && swf::VolumeConfigManager::Load(path, loaded, md5Ok, err);
            fsOk = ok3 && md5Ok && loaded.stopProtect == 1 &&
                   loaded.configVersion == 2 &&
                   loaded.readytoProtectVolume == 0x0C &&
                   loaded.readytoProtectVolumeV2 == 0x0C;
            DeleteFileW(tmpFile);
        }
        ok = check(fsOk, "VolumeConfigManager Save (CREATE_NEW + OPEN_EXISTING in-place) & Load") && ok;
    }

    // 6. 运行时结构体尺寸与新字段偏移核对
    ok = check(sizeof(swf::SWFreezeProtectInfo) == 1024, "sizeof(SWFreezeProtectInfo) == 1024") && ok;
    ok = check(sizeof(swf::SWFreezeVolConfigVersion) == 1024, "sizeof(SWFreezeVolConfigVersion) == 1024") && ok;
    ok = check(offsetof(swf::SWFreezeProtectInfo, configVersion) == 0x8B &&
                   offsetof(swf::SWFreezeProtectInfo, readytoProtectVolumeV2) == 0x8C &&
                   offsetof(swf::SWFreezeProtectInfo, updatingTimeSet) == 0x90 &&
                   offsetof(swf::SWFreezeProtectInfo, updatingTimeNotAfter) == 0x94,
               "SWFreezeProtectInfo v2 offsets (0x8B/0x8C/0x90/0x94)") && ok;
    ok = check(sizeof(swf::SWFreezeKeyResult) == 2048, "sizeof(SWFreezeKeyResult) == 2048") && ok;
    ok = check(sizeof(swf::SWFreezeThreadIdList) == 0x828, "sizeof(SWFreezeThreadIdList) == 0x828") && ok;
    ok = check(sizeof(swf::AlbendazoleWalkStackFrame) == 0xA4C, "sizeof(AlbendazoleWalkStackFrame) == 0xA4C") && ok;

    std::cout << (ok ? "\n全部离线自检通过。\n" : "\n离线自检存在失败项。\n");
    return ok ? 0 : 1;
}

}  // namespace

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(CP_UTF8);

    if (argc < 2) {
        PrintUsage();
        return 0;
    }

    const std::string cmd = argv[1];
    if (cmd == "--help" || cmd == "-h" || cmd == "help") {
        PrintUsage();
        return 0;
    }
    if (cmd == "--self-test") {
        return RunSelfTest();
    }
    if (cmd == "status") {
        return CmdStatus();
    }
    if (cmd == "svc-status") {
        return CmdSvcStatus();
    }
    if (cmd == "boot") {
        return CmdBoot();
    }
    if (cmd == "key-result") {
        return CmdKeyResult();
    }
    if (cmd == "passthrough") {
        return CmdPassThrough();
    }
    if (cmd == "quality") {
        return CmdQuality();
    }
    if (cmd == "diskfull") {
        return CmdDiskFull();
    }
    if (cmd == "redirect") {
        return CmdRedirect();
    }
    if (cmd == "threads") {
        return CmdThreads(argc >= 3 ? argv[2] : "sw");
    }
    if (cmd == "flush-log") {
        return CmdFlushLog(argc >= 3 ? argv[2] : "sw");
    }
    if (cmd == "watch-events") {
        DWORD timeout = 10000;
        if (argc >= 3) {
            timeout = static_cast<DWORD>(std::strtoul(argv[2], nullptr, 10));
        }
        return CmdWatchEvents(timeout);
    }
    if (cmd == "alb-start") {
        return CmdAlbStart();
    }
    if (cmd == "alb-stacks") {
        return CmdAlbStacks();
    }
    if (cmd == "alb-test-stack") {
        return CmdAlbTestStack();
    }
    if (cmd == "alb-capture-tid") {
        if (argc < 3) {
            std::cerr << "用法: SWFreezeCtrl.exe alb-capture-tid <tid>\n";
            return 1;
        }
        return CmdAlbCaptureTid(argv[2]);
    }
    if (cmd == "config-read") {
        std::wstring path = argc >= 3 ? ToWide(argv[2]) : swf::kDefaultVolumeConfigPath;
        return CmdConfigRead(path);
    }
    if (cmd == "config-freeze") {
        if (argc < 3) {
            std::cerr << "用法: SWFreezeCtrl.exe config-freeze <on|off> [path] [--reboot]\n";
            return 1;
        }
        std::wstring path = swf::kDefaultVolumeConfigPath;
        bool rebootAfter = false;
        for (int i = 3; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--reboot") {
                rebootAfter = true;
            } else {
                path = ToWide(argv[i]);
            }
        }
        return CmdConfigFreeze(argv[2], path, rebootAfter);
    }
    if (cmd == "config-volumes") {
        if (argc < 3) {
            std::cerr << "用法: SWFreezeCtrl.exe config-volumes <drives> [path] [--v1|--v2] [--reboot]\n";
            return 1;
        }
        std::wstring path = swf::kDefaultVolumeConfigPath;
        swf::ConfigFormatMode mode = swf::ConfigFormatMode::AutoDual;
        bool rebootAfter = false;
        for (int i = 3; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--v1") {
                mode = swf::ConfigFormatMode::LegacyV1;
            } else if (arg == "--v2") {
                mode = swf::ConfigFormatMode::ModernV2;
            } else if (arg == "--reboot") {
                rebootAfter = true;
            } else {
                path = ToWide(argv[i]);
            }
        }
        return CmdConfigVolumes(argv[2], path, mode, rebootAfter);
    }
    if (cmd == "config-updating-time") {
        if (argc < 3) {
            std::cerr << "用法: SWFreezeCtrl.exe config-updating-time <off|minutes> [path] [--reboot]\n";
            return 1;
        }
        std::wstring path = swf::kDefaultVolumeConfigPath;
        bool rebootAfter = false;
        for (int i = 3; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--reboot") {
                rebootAfter = true;
            } else {
                path = ToWide(argv[i]);
            }
        }
        return CmdConfigUpdatingTime(argv[2], path, rebootAfter);
    }
    if (cmd == "reboot") {
        bool skipConfirm = false;
        for (int i = 2; i < argc; ++i) {
            if (std::string(argv[i]) == "--yes") {
                skipConfirm = true;
            }
        }
        return CmdReboot(skipConfirm);
    }

    std::cerr << "未知命令: " << cmd << "\n使用 --help 查看可用命令。\n";
    return 1;
}
