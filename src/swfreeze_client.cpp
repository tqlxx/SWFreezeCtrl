#include "swfreeze_client.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <vector>

#include "md5.h"

namespace swf {

std::string LastErrorString(DWORD err) {
    if (err == ERROR_SUCCESS) {
        return "ERROR_SUCCESS (0)";
    }
    wchar_t* buf = nullptr;
    DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER |
                  FORMAT_MESSAGE_FROM_SYSTEM |
                  FORMAT_MESSAGE_IGNORE_INSERTS;
    DWORD chars = FormatMessageW(flags, nullptr, err,
                                 MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                                 reinterpret_cast<LPWSTR>(&buf), 0, nullptr);
    std::string msg;
    if (chars > 0 && buf != nullptr) {
        while (chars > 0 && (buf[chars - 1] == L'\r' || buf[chars - 1] == L'\n' || buf[chars - 1] == L' ')) {
            --chars;
        }
        int utf8Len = WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(chars),
                                          nullptr, 0, nullptr, nullptr);
        if (utf8Len > 0) {
            msg.resize(static_cast<size_t>(utf8Len));
            WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(chars),
                                msg.data(), utf8Len, nullptr, nullptr);
        }
        LocalFree(buf);
    }
    if (msg.empty()) {
        msg = "Win32 error";
    }
    return msg + " (" + std::to_string(err) + ")";
}

// ---------------------------------------------------------------------------
// DeviceHandle
// ---------------------------------------------------------------------------
bool DeviceHandle::Open(const wchar_t* devicePath, DWORD desiredAccess) {
    Close();
    handle_ = CreateFileW(devicePath, desiredAccess, 0, nullptr,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle_ == INVALID_HANDLE_VALUE) {
        lastError_ = GetLastError();
        return false;
    }
    lastError_ = ERROR_SUCCESS;
    return true;
}

void DeviceHandle::Close() noexcept {
    if (handle_ != INVALID_HANDLE_VALUE && handle_ != nullptr) {
        CloseHandle(handle_);
        handle_ = INVALID_HANDLE_VALUE;
    }
}

bool DeviceHandle::IoControl(uint32_t code,
                             const void* inBuf, DWORD inSize,
                             void* outBuf, DWORD outSize,
                             DWORD* bytesReturned) {
    if (!IsOpen()) {
        lastError_ = ERROR_INVALID_HANDLE;
        return false;
    }
    DWORD ret = 0;
    BOOL ok = DeviceIoControl(
        handle_,
        static_cast<DWORD>(code),
        const_cast<void*>(inBuf), inSize,
        outBuf, outSize,
        &ret,
        nullptr);
    if (bytesReturned != nullptr) {
        *bytesReturned = ret;
    }
    if (!ok) {
        lastError_ = GetLastError();
        return false;
    }
    lastError_ = ERROR_SUCCESS;
    return true;
}

// ---------------------------------------------------------------------------
// SWFreezeClient
// ---------------------------------------------------------------------------
bool SWFreezeClient::Open(const wchar_t* path) {
    return dev_.Open(path);
}

bool SWFreezeClient::GetVersion(SWFreezeVersionInfo& out) {
    std::memset(&out, 0, sizeof(out));
    return dev_.IoControl(IOCTL_SWFREEZE_GET_VERSION,
                          nullptr, 0, &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::GetProtectInfo(SWFreezeProtectInfo& out) {
    std::memset(&out, 0, sizeof(out));
    return dev_.IoControl(IOCTL_SWFREEZE_GET_PROTECT_INFO,
                          nullptr, 0, &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::GetKeyResult(SWFreezeKeyResult& out) {
    std::memset(&out, 0, sizeof(out));
    return dev_.IoControl(IOCTL_SWFREEZE_GET_KEY_RESULT,
                          nullptr, 0, &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::GetDriverStatus(SWFreezeDriverStatus& out) {
    std::memset(&out, 0, sizeof(out));
    return dev_.IoControl(IOCTL_SWFREEZE_GET_DRIVER_STATUS,
                          nullptr, 0, &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::SetNotifyEvents(const SWFreezeEventNotifyHandles& handles) {
    return dev_.IoControl(IOCTL_SWFREEZE_SET_NOTIFY_EVENTS,
                          &handles, static_cast<DWORD>(sizeof(handles)),
                          nullptr, 0);
}

bool SWFreezeClient::GetBootSystemInfo(SWFreezeBootSystemInfo& out) {
    std::memset(&out, 0, sizeof(out));
    return dev_.IoControl(IOCTL_SWFREEZE_GET_BOOT_SYSTEM_INFO,
                          nullptr, 0, &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::GetPassThroughInfo(SWFreezeEventPassThrough& out) {
    std::memset(&out, 0, sizeof(out));
    return dev_.IoControl(IOCTL_SWFREEZE_GET_PASS_THROUGH_INFO,
                          nullptr, 0, &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::GetOldDriverQuality(SWFreezeEventOldDriverQuality& out) {
    std::memset(&out, 0, sizeof(out));
    return dev_.IoControl(IOCTL_SWFREEZE_GET_OLD_DRIVER_QUALITY,
                          nullptr, 0, &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::GetDiskFullInfo(SWFreezeEventDiskFull& out) {
    std::memset(&out, 0, sizeof(out));
    return dev_.IoControl(IOCTL_SWFREEZE_GET_DISK_FULL_INFO,
                          nullptr, 0, &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::PollProcessImageRequest(SWFreezeImageInfo& out) {
    std::memset(&out, 0, sizeof(out));
    return dev_.IoControl(IOCTL_SWFREEZE_GET_PROCESS_IMAGE_REQ,
                          nullptr, 0, &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::SubmitProcessImageInfo(const SWFreezeImageInfo& info) {
    return dev_.IoControl(IOCTL_SWFREEZE_SET_PROCESS_IMAGE_INFO,
                          &info, static_cast<DWORD>(sizeof(info)),
                          nullptr, 0);
}

bool SWFreezeClient::PollDriverImageRequest(SWFreezeImageInfo& out) {
    std::memset(&out, 0, sizeof(out));
    return dev_.IoControl(IOCTL_SWFREEZE_GET_DRIVER_IMAGE_REQ,
                          nullptr, 0, &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::SubmitDriverImageInfo(const SWFreezeImageInfo& info) {
    return dev_.IoControl(IOCTL_SWFREEZE_SET_DRIVER_IMAGE_INFO,
                          &info, static_cast<DWORD>(sizeof(info)),
                          nullptr, 0);
}

bool SWFreezeClient::GetBsodInfo(SWFreezeBsodInfo& out) {
    std::memset(&out, 0, sizeof(out));
    return dev_.IoControl(IOCTL_SWFREEZE_GET_BSOD_INFO,
                          nullptr, 0, &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::GetThreadIds(SWFreezeThreadIdList& out) {
    std::memset(&out, 0, sizeof(out));
    // 驱动校验 InputBufferLength == 0x828 且写入 OutputBuffer (0x828 字节)
    return dev_.IoControl(IOCTL_SWFREEZE_GET_THREAD_IDS,
                          &out, static_cast<DWORD>(sizeof(out)),
                          &out, static_cast<DWORD>(sizeof(out)));
}

bool SWFreezeClient::PopRedirectData(SWFreezeRedirectData& out, bool& hasData) {
    std::memset(&out, 0, sizeof(out));
    hasData = false;
    DWORD bytes = 0;
    if (!dev_.IoControl(IOCTL_SWFREEZE_GET_REDIRECT_DATA,
                        nullptr, 0,
                        &out, static_cast<DWORD>(sizeof(out)),
                        &bytes)) {
        return false;
    }
    if (bytes >= sizeof(out)) {
        const uint8_t* raw = reinterpret_cast<const uint8_t*>(&out);
        for (size_t i = 0; i < sizeof(out); ++i) {
            if (raw[i] != 0) {
                hasData = true;
                break;
            }
        }
    }
    return true;
}

bool SWFreezeClient::GetSupportedVolConfigVersion(uint8_t& version, bool& supported) {
    version = 0;
    supported = false;
    if (!IsOpen()) {
        return false;
    }
    SWFreezeVolConfigVersion buf{};
    DWORD bytes = 0;
    if (dev_.IoControl(IOCTL_SWFREEZE_GET_VOL_CONFIG_VERSION,
                       nullptr, 0,
                       &buf, static_cast<DWORD>(sizeof(buf)),
                       &bytes) &&
        bytes >= sizeof(buf)) {
        version = buf.version;
        supported = true;
    } else {
        version = 0;
        supported = false;
    }
    return true;
}

bool SWFreezeClient::FlushWppLog() {
    return dev_.IoControl(IOCTL_SWFREEZE_FLUSH_WPP_LOG, nullptr, 0, nullptr, 0);
}

// ---------------------------------------------------------------------------
// AlbendazoleClient
// ---------------------------------------------------------------------------
bool AlbendazoleClient::Open(const wchar_t* path) {
    return dev_.Open(path);
}

bool AlbendazoleClient::NotifyStartMonitor() {
    return dev_.IoControl(IOCTL_DISKFLT_NOTIFY_START_MON, nullptr, 0, nullptr, 0);
}

bool AlbendazoleClient::PopStackFrame(AlbendazoleWalkStackFrame& out, bool& hasData) {
    std::memset(&out, 0, sizeof(out));
    hasData = false;
    DWORD bytes = 0;
    // AbdzDeviceIoControl 检查 InputBufferLength == 0xA4C
    if (!dev_.IoControl(IOCTL_DISKFLT_GET_STACK_FRAME,
                        &out, static_cast<DWORD>(sizeof(out)),
                        &out, static_cast<DWORD>(sizeof(out)),
                        &bytes)) {
        return false;
    }
    hasData = (bytes == sizeof(out)) && (out.CapturedFrames > 0 || out.szDesc[0] != '\0');
    return true;
}

bool AlbendazoleClient::SetNotifyEvent(HANDLE hEvent) {
    uint64_t rawHandle = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(hEvent));
    return dev_.IoControl(IOCTL_DISKFLT_NOTIFY_CREATE_EVENT,
                          &rawHandle, static_cast<DWORD>(sizeof(rawHandle)),
                          nullptr, 0);
}

bool AlbendazoleClient::TestStackFrame() {
    return dev_.IoControl(IOCTL_DISKFLT_TEST_STACK_FRAME, nullptr, 0, nullptr, 0);
}

bool AlbendazoleClient::CaptureThreadStack(uint64_t threadId) {
    return dev_.IoControl(IOCTL_DISKFLT_CAPTURE_THREAD_STACK,
                          &threadId, static_cast<DWORD>(sizeof(threadId)),
                          nullptr, 0);
}

bool AlbendazoleClient::GetThreadIds(SWFreezeThreadIdList& out) {
    std::memset(&out, 0, sizeof(out));
    // AbdzDeviceIoControl 同样检查 InputBufferLength == 0x828
    return dev_.IoControl(IOCTL_DISKFLT_GET_THEAD_ID,
                          &out, static_cast<DWORD>(sizeof(out)),
                          &out, static_cast<DWORD>(sizeof(out)));
}

bool AlbendazoleClient::FlushWppLog() {
    return dev_.IoControl(IOCTL_DISKFLT_FLUSH_WPP_LOG, nullptr, 0, nullptr, 0);
}

// ---------------------------------------------------------------------------
// ServiceController
// ---------------------------------------------------------------------------
static std::string StateToText(DWORD state) {
    switch (state) {
        case SERVICE_STOPPED:          return "STOPPED";
        case SERVICE_START_PENDING:    return "START_PENDING";
        case SERVICE_STOP_PENDING:     return "STOP_PENDING";
        case SERVICE_RUNNING:          return "RUNNING";
        case SERVICE_CONTINUE_PENDING: return "CONTINUE_PENDING";
        case SERVICE_PAUSE_PENDING:    return "PAUSE_PENDING";
        case SERVICE_PAUSED:           return "PAUSED";
        default:                       return "UNKNOWN(" + std::to_string(state) + ")";
    }
}

static std::string StartTypeToText(DWORD startType) {
    switch (startType) {
        case SERVICE_BOOT_START:   return "BOOT_START(0)";
        case SERVICE_SYSTEM_START: return "SYSTEM_START(1)";
        case SERVICE_AUTO_START:   return "AUTO_START(2)";
        case SERVICE_DEMAND_START: return "DEMAND_START(3)";
        case SERVICE_DISABLED:     return "DISABLED(4)";
        default:                   return "UNKNOWN(" + std::to_string(startType) + ")";
    }
}

ServiceInfo ServiceController::QueryServiceStatus(const wchar_t* serviceName) {
    ServiceInfo info;
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) {
        info.error = GetLastError();
        info.stateText = "SCM_OPEN_FAILED";
        return info;
    }
    SC_HANDLE svc = OpenServiceW(scm, serviceName, SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG);
    if (!svc) {
        info.error = GetLastError();
        if (info.error == ERROR_SERVICE_DOES_NOT_EXIST) {
            info.stateText = "NOT_INSTALLED";
        } else {
            info.stateText = "OPEN_FAILED";
        }
        CloseServiceHandle(scm);
        return info;
    }

    info.exists = true;
    SERVICE_STATUS status{};
    if (::QueryServiceStatus(svc, &status)) {
        info.currentState  = status.dwCurrentState;
        info.serviceType   = status.dwServiceType;
        info.win32ExitCode = status.dwWin32ExitCode;
        info.stateText     = StateToText(status.dwCurrentState);
    } else {
        info.error = GetLastError();
        info.stateText = "QUERY_STATUS_FAILED";
    }

    DWORD needed = 0;
    QueryServiceConfigW(svc, nullptr, 0, &needed);
    if (needed > 0) {
        std::vector<uint8_t> buf(needed);
        auto* cfg = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(buf.data());
        if (QueryServiceConfigW(svc, cfg, needed, &needed)) {
            info.startType = cfg->dwStartType;
            info.startTypeText = StartTypeToText(cfg->dwStartType);
        }
    }

    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return info;
}

// ---------------------------------------------------------------------------
// VolumeConfigManager
// ---------------------------------------------------------------------------
void VolumeConfigManager::ComputeMd5(const SWFreezeProtectInfo& info, uint8_t out[16]) {
    const uint8_t* raw = reinterpret_cast<const uint8_t*>(&info);
    // 与 FrzInitializer::CheckConfigMd5 一致：计算 offset 0x10 起、长度 0x3F0 (1008 B) 的 MD5
    Md5Digest(raw + 16, sizeof(SWFreezeProtectInfo) - 16, out);
}

bool VolumeConfigManager::VerifyMd5(const SWFreezeProtectInfo& info) {
    uint8_t digest[16]{};
    ComputeMd5(info, digest);
    return std::memcmp(info.md5, digest, 16) == 0;
}

void VolumeConfigManager::UpdateMd5(SWFreezeProtectInfo& info) {
    ComputeMd5(info, info.md5);
}

uint32_t VolumeConfigManager::GetEffectiveProtectVolume(const SWFreezeProtectInfo& info) {
    // v2.7.4.2370 在 configVersion >= 1 时仅读取 @0x8C；旧版 v2.0/v2.1 仅读取 @0x10
    return (info.configVersion >= 1) ? info.readytoProtectVolumeV2 : info.readytoProtectVolume;
}

void VolumeConfigManager::SetEffectiveProtectVolume(SWFreezeProtectInfo& info, uint32_t mask,
                                                    ConfigFormatMode mode) {
    switch (mode) {
        case ConfigFormatMode::LegacyV1:
            info.readytoProtectVolume   = mask;
            info.configVersion          = 0;
            info.readytoProtectVolumeV2 = 0;
            info.updatingTimeSet        = 0;
            info.updatingTimeNotAfter   = 0;
            break;
        case ConfigFormatMode::ModernV2:
            info.readytoProtectVolume   = mask;
            info.readytoProtectVolumeV2 = mask;
            info.configVersion          = std::max<uint8_t>(info.configVersion, 2);
            break;
        case ConfigFormatMode::AutoDual:
        default:
            // 双写 @0x10 与 @0x8C：旧版读 @0x10，新版 v2 (>=1) 读 @0x8C，新版首次见 v0 会自动迁移到 @0x8C
            info.readytoProtectVolume   = mask;
            info.readytoProtectVolumeV2 = mask;
            break;
    }
}

void VolumeConfigManager::SetUpdatingTimeWindow(SWFreezeProtectInfo& info, bool enable,
                                                uint32_t notAfterUnixSec) {
    if (enable) {
        const uint32_t effectiveMask = GetEffectiveProtectVolume(info);
        info.readytoProtectVolume   = effectiveMask;
        info.readytoProtectVolumeV2 = effectiveMask;
        info.configVersion          = std::max<uint8_t>(info.configVersion, 2);
        info.updatingTimeSet        = 1;
        info.updatingTimeNotAfter   = notAfterUnixSec;
    } else {
        info.updatingTimeSet      = 0;
        info.updatingTimeNotAfter = 0;
    }
}

std::string VolumeConfigManager::FormatUnixTime(uint32_t unixSec) {
    if (unixSec == 0) {
        return "(未设置)";
    }
    std::time_t tt = static_cast<std::time_t>(unixSec);
    std::tm lt{};
#ifdef _WIN32
    if (localtime_s(&lt, &tt) != 0) {
        return "(无效时间戳)";
    }
#else
    if (!localtime_r(&tt, &lt)) {
        return "(无效时间戳)";
    }
#endif
    char buf[64]{};
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d (本地)",
                  lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday,
                  lt.tm_hour, lt.tm_min, lt.tm_sec);
    return buf;
}

bool VolumeConfigManager::Load(const std::wstring& path, SWFreezeProtectInfo& out,
                               bool& md5Valid, std::string& error) {
    std::memset(&out, 0, sizeof(out));
    md5Valid = false;

    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        error = "打开配置文件失败: " + LastErrorString(GetLastError());
        return false;
    }

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(h, &fileSize) || fileSize.QuadPart != static_cast<LONGLONG>(sizeof(out))) {
        CloseHandle(h);
        error = "配置文件大小异常，期望 1024 字节，实际 " +
                std::to_string(fileSize.QuadPart) + " 字节";
        return false;
    }

    DWORD bytesRead = 0;
    BOOL ok = ReadFile(h, &out, static_cast<DWORD>(sizeof(out)), &bytesRead, nullptr);
    DWORD err = ok ? ERROR_SUCCESS : GetLastError();
    CloseHandle(h);

    if (!ok || bytesRead != sizeof(out)) {
        error = "读取配置文件失败: " + LastErrorString(err);
        return false;
    }

    md5Valid = VerifyMd5(out);
    return true;
}

bool VolumeConfigManager::Save(const std::wstring& path, SWFreezeProtectInfo& info,
                               bool createBackup, std::string& error) {
    UpdateMd5(info);

    if (createBackup) {
        std::wstring bakPath = path + L".bak";
        if (!CopyFileW(path.c_str(), bakPath.c_str(), FALSE)) {
            DWORD err = GetLastError();
            if (err != ERROR_FILE_NOT_FOUND) {
                error = "创建备份失败 (.bak): " + LastErrorString(err);
                return false;
            }
        }
    }

    // 关键：在还原开启状态下，SWFreeze.sys 通过 SetBitmapDirectRWFile 将
    // VolumeInfo.config 原本分配的物理簇加入 bitMap_Exceptional 直通放行集合。
    // 必须使用 OPEN_EXISTING + FILE_FLAG_WRITE_THROUGH 原地覆写 1024 字节，
    // 严禁使用 CREATE_ALWAYS 截断/重分配簇（否则写入会落入重定向区并在重启后丢失）。
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                           nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH,
                           nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD openErr = GetLastError();
        if (openErr != ERROR_FILE_NOT_FOUND) {
            error = "写入配置文件失败 (打开): " + LastErrorString(openErr);
            return false;
        }
        // 目标文件不存在（如「另存为...」新建离线配置）时才创建新文件
        h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                        nullptr, CREATE_NEW,
                        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH,
                        nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            error = "写入配置文件失败 (创建): " + LastErrorString(GetLastError());
            return false;
        }
    } else {
        LARGE_INTEGER zero{};
        if (!SetFilePointerEx(h, zero, nullptr, FILE_BEGIN)) {
            DWORD seekErr = GetLastError();
            CloseHandle(h);
            error = "写入配置文件失败 (定位偏移 0): " + LastErrorString(seekErr);
            return false;
        }
    }

    DWORD written = 0;
    BOOL ok = WriteFile(h, &info, static_cast<DWORD>(sizeof(info)), &written, nullptr);
    DWORD err = ok ? ERROR_SUCCESS : GetLastError();
    if (ok) {
        FlushFileBuffers(h);
    }
    CloseHandle(h);

    if (!ok || written != sizeof(info)) {
        error = "写入配置文件失败: " + LastErrorString(err);
        return false;
    }
    return true;
}

std::string VolumeConfigManager::FormatVolumeMask(uint32_t mask) {
    if (mask == 0) {
        return "(none)";
    }
    std::string out;
    for (uint32_t i = 0; i < 26; ++i) {
        if ((mask & (1u << i)) != 0u) {
            if (!out.empty()) out.push_back(',');
            out.push_back(static_cast<char>('A' + i));
            out.push_back(':');
        }
    }
    if ((mask & ~((1u << 26) - 1u)) != 0u) {
        out += " (+high bits)";
    }
    return out;
}

bool VolumeConfigManager::ParseVolumeMask(const std::string& spec, uint32_t& outMask) {
    if (spec.empty()) return false;
    std::string lower;
    lower.reserve(spec.size());
    for (unsigned char ch : spec) {
        lower.push_back(static_cast<char>(std::tolower(ch)));
    }
    if (lower == "none" || lower == "0") {
        outMask = 0;
        return true;
    }
    uint32_t mask = 0;
    for (unsigned char ch : spec) {
        if (ch == ',' || ch == ';' || ch == ':' || ch == ' ' || ch == '\\' || ch == '/') {
            continue;
        }
        if (ch >= 'a' && ch <= 'z') {
            mask |= (1u << (ch - 'a'));
        } else if (ch >= 'A' && ch <= 'Z') {
            mask |= (1u << (ch - 'A'));
        } else {
            return false;
        }
    }
    outMask = mask;
    return true;
}

// ---------------------------------------------------------------------------
// SystemController
// ---------------------------------------------------------------------------
bool SystemController::RebootSystem(std::string& error, DWORD timeoutSeconds) {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        error = "获取进程令牌失败 (OpenProcessToken): " + LastErrorString(GetLastError());
        return false;
    }

    LUID luid{};
    if (!LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &luid)) {
        DWORD err = GetLastError();
        CloseHandle(token);
        error = "查询关机权限失败 (LookupPrivilegeValueW): " + LastErrorString(err);
        return false;
    }

    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Luid = luid;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    SetLastError(ERROR_SUCCESS);
    BOOL adjOk = AdjustTokenPrivileges(token, FALSE, &tp, sizeof(tp), nullptr, nullptr);
    DWORD adjErr = GetLastError();
    CloseHandle(token);
    if (!adjOk || adjErr != ERROR_SUCCESS) {
        error = "启用关机权限失败 (AdjustTokenPrivileges，请确认以管理员身份运行): " +
                LastErrorString(adjErr);
        return false;
    }

    wchar_t reason[] = L"SWFreezeCtrl 配置已更新，正在重启系统以使保护配置生效。";
    BOOL ok = InitiateSystemShutdownExW(
        nullptr,
        reason,
        timeoutSeconds,
        FALSE,  // 不强制关闭未保存应用
        TRUE,   // 重启而非关机
        SHTDN_REASON_MAJOR_APPLICATION | SHTDN_REASON_MINOR_RECONFIG | SHTDN_REASON_FLAG_PLANNED);
    if (!ok) {
        error = "触发系统重启失败 (InitiateSystemShutdownExW): " + LastErrorString(GetLastError());
        return false;
    }
    error.clear();
    return true;
}

}  // namespace swf
