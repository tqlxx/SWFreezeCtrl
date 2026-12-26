#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

#include "swfreeze_protocol.h"

namespace swf {

// 格式化 Win32 错误码为 UTF-8 字符串
std::string LastErrorString(DWORD err);

// 句柄 RAII 封装
class DeviceHandle {
public:
    DeviceHandle() noexcept = default;
    explicit DeviceHandle(HANDLE h) noexcept : handle_(h) {}
    ~DeviceHandle() noexcept { Close(); }

    DeviceHandle(const DeviceHandle&) = delete;
    DeviceHandle& operator=(const DeviceHandle&) = delete;

    DeviceHandle(DeviceHandle&& other) noexcept : handle_(other.handle_) {
        other.handle_ = INVALID_HANDLE_VALUE;
    }
    DeviceHandle& operator=(DeviceHandle&& other) noexcept {
        if (this != &other) {
            Close();
            handle_ = other.handle_;
            other.handle_ = INVALID_HANDLE_VALUE;
        }
        return *this;
    }

    bool Open(const wchar_t* devicePath, DWORD desiredAccess = GENERIC_READ | GENERIC_WRITE);
    void Close() noexcept;

    [[nodiscard]] bool IsOpen() const noexcept {
        return handle_ != INVALID_HANDLE_VALUE && handle_ != nullptr;
    }
    [[nodiscard]] HANDLE Get() const noexcept { return handle_; }
    [[nodiscard]] DWORD LastError() const noexcept { return lastError_; }

    bool IoControl(uint32_t code,
                   const void* inBuf, DWORD inSize,
                   void* outBuf, DWORD outSize,
                   DWORD* bytesReturned = nullptr);

private:
    HANDLE handle_    = INVALID_HANDLE_VALUE;
    DWORD  lastError_ = ERROR_SUCCESS;
};

// SWFreeze.sys (\\.\SWFreeze) 客户端封装：覆盖全部 17 个安全用户态 IOCTL
class SWFreezeClient {
public:
    bool Open(const wchar_t* path = kSWFreezeDevicePath);
    void Close() noexcept { dev_.Close(); }
    [[nodiscard]] bool IsOpen() const noexcept { return dev_.IsOpen(); }
    [[nodiscard]] DWORD LastError() const noexcept { return dev_.LastError(); }

    bool GetVersion(SWFreezeVersionInfo& out);                           // 0x80002004
    bool GetProtectInfo(SWFreezeProtectInfo& out);                       // 0x80002008
    bool GetKeyResult(SWFreezeKeyResult& out);                           // 0x80002028
    bool GetDriverStatus(SWFreezeDriverStatus& out);                     // 0x8000202C
    bool SetNotifyEvents(const SWFreezeEventNotifyHandles& handles);     // 0x80002034
    bool GetBootSystemInfo(SWFreezeBootSystemInfo& out);                 // 0x80002038
    bool GetPassThroughInfo(SWFreezeEventPassThrough& out);              // 0x8000203C
    bool GetOldDriverQuality(SWFreezeEventOldDriverQuality& out);        // 0x80002040
    bool GetDiskFullInfo(SWFreezeEventDiskFull& out);                    // 0x80002044
    bool PollProcessImageRequest(SWFreezeImageInfo& out);                // 0x80002048
    bool SubmitProcessImageInfo(const SWFreezeImageInfo& info);          // 0x8000204C
    bool PollDriverImageRequest(SWFreezeImageInfo& out);                 // 0x80002050
    bool SubmitDriverImageInfo(const SWFreezeImageInfo& info);           // 0x80002054
    bool GetBsodInfo(SWFreezeBsodInfo& out);                             // 0x80002058
    bool GetThreadIds(SWFreezeThreadIdList& out);                        // 0x8000205C
    bool PopRedirectData(SWFreezeRedirectData& out, bool& hasData);      // 0x80002060
    // 0x80002064: 若设备未打开返回 false；旧版驱动不支持该 IOCTL 时 supported=false, version=0 并返回 true
    bool GetSupportedVolConfigVersion(uint8_t& version, bool& supported);
    bool FlushWppLog();                                                  // 0x80002194

private:
    DeviceHandle dev_;
};

// SWFrzAlbendazole.sys (\\.\SWFrzAlbendazole) 客户端封装：覆盖全部 7 个用户态 IOCTL
class AlbendazoleClient {
public:
    bool Open(const wchar_t* path = kAlbendazoleDevicePath);
    void Close() noexcept { dev_.Close(); }
    [[nodiscard]] bool IsOpen() const noexcept { return dev_.IsOpen(); }
    [[nodiscard]] DWORD LastError() const noexcept { return dev_.LastError(); }

    bool NotifyStartMonitor();                                           // 0x80002320
    bool PopStackFrame(AlbendazoleWalkStackFrame& out, bool& hasData);   // 0x80002324
    bool SetNotifyEvent(HANDLE hEvent);                                  // 0x80002328
    bool TestStackFrame();                                               // 0x8000232C
    bool CaptureThreadStack(uint64_t threadId);                          // 0x80002334
    bool GetThreadIds(SWFreezeThreadIdList& out);                        // 0x8000205C
    bool FlushWppLog();                                                  // 0x80002194

private:
    DeviceHandle dev_;
};

// SCM 驱动服务状态查询
struct ServiceInfo {
    bool        exists        = false;
    DWORD       currentState  = 0;
    DWORD       startType     = 0;
    DWORD       serviceType   = 0;
    DWORD       win32ExitCode = 0;
    DWORD       error         = ERROR_SUCCESS;
    std::string stateText;
    std::string startTypeText;
};

class ServiceController {
public:
    static ServiceInfo QueryServiceStatus(const wchar_t* serviceName);
};

// VolumeInfo.config (_PROTECT_INFO) 读写与 MD5 校验工具
enum class ConfigFormatMode {
    AutoDual,   // 默认双写 @0x10 与 @0x8C，同时兼容旧版 v2.0/v2.1 与新版 v2.7.4+
    LegacyV1,   // 显式写旧版格式（configVersion=0，清空 v2 字段）
    ModernV2,   // 显式写新版 v2 格式（双写 @0x10 与 @0x8C，configVersion >= 2）
};

class VolumeConfigManager {
public:
    static bool Load(const std::wstring& path, SWFreezeProtectInfo& out,
                     bool& md5Valid, std::string& error);
    static bool Save(const std::wstring& path, SWFreezeProtectInfo& info,
                     bool createBackup, std::string& error);

    static void ComputeMd5(const SWFreezeProtectInfo& info, uint8_t out[16]);
    static bool VerifyMd5(const SWFreezeProtectInfo& info);
    static void UpdateMd5(SWFreezeProtectInfo& info);

    // 多版本兼容读写辅助
    static uint32_t GetEffectiveProtectVolume(const SWFreezeProtectInfo& info);
    static void SetEffectiveProtectVolume(SWFreezeProtectInfo& info, uint32_t mask,
                                          ConfigFormatMode mode = ConfigFormatMode::AutoDual);
    static void SetUpdatingTimeWindow(SWFreezeProtectInfo& info, bool enable,
                                      uint32_t notAfterUnixSec);
    static std::string FormatUnixTime(uint32_t unixSec);

    // 盘符位掩码工具：bit 0 = A:, bit 2 = C:, ..., bit 25 = Z:
    static std::string FormatVolumeMask(uint32_t mask);
    static bool ParseVolumeMask(const std::string& spec, uint32_t& outMask);
};

// 系统电源控制辅助
class SystemController {
public:
    // 启用 SE_SHUTDOWN_NAME 并调用 InitiateSystemShutdownExW 触发优雅重启（默认延迟 3 秒，可 shutdown /a 取消）
    static bool RebootSystem(std::string& error, DWORD timeoutSeconds = 3);
};

}  // namespace swf
