#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <deque>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include "md5.h"
#include "swfreeze_client.h"

namespace {

constexpr int IDI_APP_ICON = 101;
constexpr UINT WM_APP_WATCH_EVENT = WM_APP + 1;
constexpr UINT WM_APP_WATCH_STOPPED = WM_APP + 2;

constexpr wchar_t kMainClassName[] = L"SWFreezeGuiMainWnd";
constexpr wchar_t kPageClassName[] = L"SWFreezeGuiPageWnd";

// 控件 ID
enum ControlId : int {
    IDC_BTN_REFRESH_ALL = 1001,
    IDC_BTN_ELEVATE,
    IDC_BTN_CLEAR_LOG,
    IDC_LBL_ADMIN_STATUS,
    IDC_TAB_MAIN,

    // Tab 0: 状态总览
    IDC_BTN_ST_REFRESH = 1101,
    IDC_BTN_ST_BOOT,
    IDC_BTN_ST_KEYRES,
    IDC_BTN_ST_FLUSH_SW,
    IDC_BTN_ST_FLUSH_ALB,
    IDC_EDIT_ST_VIEW,

    // Tab 1: 保护配置
    IDC_LBL_CFG_PATH = 1201,
    IDC_EDIT_CFG_PATH,
    IDC_BTN_CFG_BROWSE,
    IDC_BTN_CFG_LOAD,
    IDC_LBL_CFG_MD5,
    IDC_GRP_CFG_VOLS,
    IDC_CHK_VOL_C,
    IDC_CHK_VOL_D,
    IDC_CHK_VOL_E,
    IDC_CHK_VOL_F,
    IDC_CHK_VOL_G,
    IDC_CHK_VOL_H,
    IDC_LBL_CFG_VOL_TEXT,
    IDC_EDIT_CFG_VOL_TEXT,
    IDC_GRP_CFG_FREEZE,
    IDC_RAD_FREEZE_ON,
    IDC_RAD_FREEZE_OFF,
    IDC_LBL_CFG_FORMAT,
    IDC_CMB_CFG_FORMAT,
    IDC_CHK_CFG_UPDTIME,
    IDC_LBL_CFG_UPDTIME,
    IDC_EDIT_CFG_UPDTIME,
    IDC_BTN_CFG_SAVE,
    IDC_BTN_CFG_SAVE_REBOOT,
    IDC_BTN_CFG_SAVEAS,
    IDC_LBL_CFG_NOTE,

    // Tab 2: 遥测与诊断
    IDC_BTN_TM_PASSTHROUGH = 1301,
    IDC_BTN_TM_QUALITY,
    IDC_BTN_TM_DISKFULL,
    IDC_BTN_TM_REDIRECT,
    IDC_BTN_TM_THREADS_SW,
    IDC_BTN_TM_THREADS_ALB,
    IDC_EDIT_TM_VIEW,

    // Tab 3: 防穿透监控
    IDC_BTN_ALB_START = 1401,
    IDC_BTN_ALB_STACKS,
    IDC_BTN_ALB_TEST,
    IDC_LBL_ALB_TID,
    IDC_EDIT_ALB_TID,
    IDC_BTN_ALB_CAPTURE,
    IDC_EDIT_ALB_VIEW,

    // Tab 4: 实时事件监听
    IDC_BTN_EV_START = 1501,
    IDC_BTN_EV_STOP,
    IDC_CHK_EV_AUTOFETCH,
    IDC_LBL_EV_STATUS,
    IDC_EDIT_EV_VIEW,

    // 底部共享日志与状态栏
    IDC_LBL_LOG = 1601,
    IDC_EDIT_LOG,
    IDC_STATUSBAR,
};

struct AppState {
    HWND hwndMain = nullptr;
    HWND hwndTab = nullptr;
    HWND hwndStatus = nullptr;
    HFONT hFontUi = nullptr;
    HFONT hFontMono = nullptr;
    HBRUSH hBrushPage = nullptr;
    HICON hIcon = nullptr;
    bool controlsOk = true;
    bool isAdmin = false;
    bool syncingVols = false;
    bool hasLoadedConfig = false;
    swf::SWFreezeProtectInfo currentConfig{};

    // 顶部工具栏
    HWND lblTitle = nullptr;
    HWND lblAdmin = nullptr;
    HWND btnRefreshAll = nullptr;
    HWND btnElevate = nullptr;
    HWND btnClearLog = nullptr;

    // 5 个分页容器
    HWND pages[5]{};
    int currentTab = 0;

    // Tab 0
    HWND btnStRefresh = nullptr;
    HWND btnStBoot = nullptr;
    HWND btnStKeyRes = nullptr;
    HWND btnStFlushSw = nullptr;
    HWND btnStFlushAlb = nullptr;
    HWND editStView = nullptr;

    // Tab 1
    HWND lblCfgPath = nullptr;
    HWND editCfgPath = nullptr;
    HWND btnCfgBrowse = nullptr;
    HWND btnCfgLoad = nullptr;
    HWND lblCfgMd5 = nullptr;
    HWND grpCfgVols = nullptr;
    HWND chkVol[6]{};  // C..H
    HWND lblCfgVolText = nullptr;
    HWND editCfgVolText = nullptr;
    HWND grpCfgFreeze = nullptr;
    HWND radFreezeOn = nullptr;
    HWND radFreezeOff = nullptr;
    HWND lblCfgFormat = nullptr;
    HWND cmbCfgFormat = nullptr;
    HWND chkCfgUpdTime = nullptr;
    HWND lblCfgUpdTime = nullptr;
    HWND editCfgUpdTime = nullptr;
    HWND btnCfgSave = nullptr;
    HWND btnCfgSaveReboot = nullptr;
    HWND btnCfgSaveAs = nullptr;
    HWND lblCfgNote = nullptr;

    // Tab 2
    HWND btnTmPass = nullptr;
    HWND btnTmQual = nullptr;
    HWND btnTmDiskFull = nullptr;
    HWND btnTmRedir = nullptr;
    HWND btnTmThrSw = nullptr;
    HWND btnTmThrAlb = nullptr;
    HWND editTmView = nullptr;

    // Tab 3
    HWND btnAlbStart = nullptr;
    HWND btnAlbStacks = nullptr;
    HWND btnAlbTest = nullptr;
    HWND lblAlbTid = nullptr;
    HWND editAlbTid = nullptr;
    HWND btnAlbCapture = nullptr;
    HWND editAlbView = nullptr;

    // Tab 4
    HWND btnEvStart = nullptr;
    HWND btnEvStop = nullptr;
    HWND chkEvAutoFetch = nullptr;
    HWND lblEvStatus = nullptr;
    HWND editEvView = nullptr;

    // 底部共享日志
    HWND lblLog = nullptr;
    HWND editLog = nullptr;

    // 后台事件监听线程状态
    HANDLE hWatchThread = nullptr;
    HANDLE hWatchStopEvent = nullptr;
    std::atomic<bool> watchRunning{false};
    CRITICAL_SECTION watchCs{};
    std::deque<std::wstring> watchQueue;
    std::wstring watchFinalStatus;
};

AppState g_app;

// ---------------------------------------------------------------------------
// 字符串与系统辅助函数
// ---------------------------------------------------------------------------
std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) {
        n = MultiByteToWideChar(CP_ACP, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
        if (n <= 0) return L"";
        std::wstring out(static_cast<size_t>(n), L'\0');
        MultiByteToWideChar(CP_ACP, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
        return out;
    }
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return "";
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring FixedAnsiToWide(const char* buf, size_t maxLen) {
    size_t len = 0;
    while (len < maxLen && buf[len] != '\0') ++len;
    if (len == 0) return L"";
    return Utf8ToWide(std::string(buf, len));
}

std::wstring GetWindowTextStr(HWND h) {
    int len = GetWindowTextLengthW(h);
    if (len <= 0) return L"";
    std::wstring s(static_cast<size_t>(len) + 1, L'\0');
    GetWindowTextW(h, s.data(), len + 1);
    s.resize(static_cast<size_t>(len));
    return s;
}

std::wstring NowTimestamp() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t buf[32]{};
    swprintf(buf, 32, L"%02u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
    return buf;
}

void AppendText(HWND hEdit, const std::wstring& text) {
    if (!hEdit) return;
    int len = GetWindowTextLengthW(hEdit);
    if (len > 120000) {
        SetWindowTextW(hEdit, L"");
        len = 0;
    }
    SendMessageW(hEdit, EM_SETSEL, static_cast<WPARAM>(len), static_cast<LPARAM>(len));
    SendMessageW(hEdit, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
    SendMessageW(hEdit, EM_SCROLLCARET, 0, 0);
}

void LogLine(const std::wstring& msg) {
    std::wstring line = L"[" + NowTimestamp() + L"] " + msg + L"\r\n";
    AppendText(g_app.editLog, line);
}

void LogError(const std::wstring& prefix, DWORD err) {
    LogLine(L"[错误] " + prefix + L": " + Utf8ToWide(swf::LastErrorString(err)));
}

void PushWatchLine(const std::wstring& line) {
    EnterCriticalSection(&g_app.watchCs);
    g_app.watchQueue.push_back(L"[" + NowTimestamp() + L"] " + line + L"\r\n");
    LeaveCriticalSection(&g_app.watchCs);
    if (g_app.hwndMain) {
        PostMessageW(g_app.hwndMain, WM_APP_WATCH_EVENT, 0, 0);
    }
}

bool CheckIsAdmin() {
    SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    PSID adminGroup = nullptr;
    if (!AllocateAndInitializeSid(&ntAuth, 2,
                                  SECURITY_BUILTIN_DOMAIN_RID,
                                  DOMAIN_ALIAS_RID_ADMINS,
                                  0, 0, 0, 0, 0, 0,
                                  &adminGroup)) {
        return false;
    }
    BOOL isMember = FALSE;
    CheckTokenMembership(nullptr, adminGroup, &isMember);
    FreeSid(adminGroup);
    return isMember == TRUE;
}

void RelaunchAsAdmin() {
    wchar_t exePath[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        LogLine(L"[错误] 无法获取当前程序路径。");
        return;
    }
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.lpVerb = L"runas";
    sei.lpFile = exePath;
    sei.hwnd = g_app.hwndMain;
    sei.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&sei)) {
        LogLine(L"已请求以管理员身份重新启动，正在关闭当前实例...");
        PostMessageW(g_app.hwndMain, WM_CLOSE, 0, 0);
    } else {
        DWORD err = GetLastError();
        if (err != ERROR_CANCELLED) {
            LogError(L"管理员提权失败", err);
        } else {
            LogLine(L"已取消 UAC 提权请求。");
        }
    }
}

HWND MakeCtrl(DWORD exStyle, const wchar_t* cls, const wchar_t* text, DWORD style,
              HWND parent, int id, HFONT font) {
    HWND h = CreateWindowExW(exStyle, cls, text, style | WS_CHILD | WS_VISIBLE,
                             0, 0, 10, 10, parent,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    if (!h) {
        g_app.controlsOk = false;
        return nullptr;
    }
    if (font) {
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
    return h;
}

// ---------------------------------------------------------------------------
// 格式化辅助函数
// ---------------------------------------------------------------------------
std::wstring FormatServiceLine(const wchar_t* label, const swf::ServiceInfo& info) {
    std::wostringstream oss;
    oss << L"  [" << label << L"] 状态=" << Utf8ToWide(info.stateText);
    if (!info.startTypeText.empty()) {
        oss << L"  启动类型=" << Utf8ToWide(info.startTypeText);
    }
    if (info.exists) {
        oss << L"  ExitCode=" << info.win32ExitCode;
    }
    if (info.error != ERROR_SUCCESS) {
        oss << L"  (" << Utf8ToWide(swf::LastErrorString(info.error)) << L")";
    }
    return oss.str();
}

std::wstring FormatProtectInfoText(const swf::SWFreezeProtectInfo& p, bool md5Ok) {
    const uint32_t effectiveVol = swf::VolumeConfigManager::GetEffectiveProtectVolume(p);
    std::wostringstream oss;
    oss << L"  MD5 (头部):       " << Utf8ToWide(swf::BytesToHex(p.md5, 16))
        << (md5Ok ? L" [校验通过]\r\n" : L" [校验失败!]\r\n");
    oss << L"  configVersion:    " << static_cast<unsigned>(p.configVersion)
        << (p.configVersion >= 2 ? L" (新版 v2.7+)\r\n" : (p.configVersion == 1 ? L" (过渡版 v1)\r\n" : L" (旧版 v2.0/v2.1)\r\n"));
    oss << L"  生效待保护卷:     0x" << std::hex << effectiveVol << std::dec
        << L" (" << Utf8ToWide(swf::VolumeConfigManager::FormatVolumeMask(effectiveVol)) << L")\r\n";
    oss << L"  待保护卷(@0x10):  0x" << std::hex << p.readytoProtectVolume << std::dec
        << L" (" << Utf8ToWide(swf::VolumeConfigManager::FormatVolumeMask(p.readytoProtectVolume)) << L")\r\n";
    oss << L"  待保护卷(@0x8C):  0x" << std::hex << p.readytoProtectVolumeV2 << std::dec
        << L" (" << Utf8ToWide(swf::VolumeConfigManager::FormatVolumeMask(p.readytoProtectVolumeV2)) << L")\r\n";
    oss << L"  已保护卷掩码:     0x" << std::hex << p.alreadyProtectVolume << std::dec
        << L" (" << Utf8ToWide(swf::VolumeConfigManager::FormatVolumeMask(p.alreadyProtectVolume)) << L")\r\n";
    oss << L"  updatingTimeSet:  " << p.updatingTimeSet << L"\r\n";
    oss << L"  updatingNotAfter: " << p.updatingTimeNotAfter << L"  "
        << Utf8ToWide(swf::VolumeConfigManager::FormatUnixTime(p.updatingTimeNotAfter)) << L"\r\n";
    oss << L"  diskNum:          " << static_cast<unsigned>(p.diskNum) << L"\r\n";
    oss << L"  stopProtect:      " << p.stopProtect << L"\r\n";
    oss << L"  needUpdate:       " << p.needUpdate << L"\r\n";
    oss << L"  bNeedFreeze:      " << p.bNeedFreeze << L"\r\n";
    oss << L"  bNeedUnFreeze:    " << p.bNeedUnFreeze << L"\r\n";
    oss << L"  storageFileSize:  " << p.storageFileSize << L"\r\n";
    oss << L"  bRunSlowly:       " << p.bRunSlowly << L"\r\n";
    oss << L"  bsodNum:          " << p.bsodNum << L"\r\n";
    oss << L"  bsodMaxUptime:    " << p.bsodMaxUptime << L"\r\n";
    oss << L"  lastFreezeState:  " << p.lastFreezeState << L"\r\n";
    oss << L"  lastbsodRuntime:  " << p.lastbsodRuntime << L"\r\n";
    oss << L"  lastsendbsodtime: " << p.lastsendbsodtime << L"\r\n";
    oss << L"  blueHistoryRpt:   " << p.blueHistoryReport << L"\r\n";
    oss << L"  coreDumpZipRpt:   " << p.coreDumpZipReport << L"\r\n";
    oss << L"  pagefileInFreeze: " << p.isLastPagefileInFreezeVol << L"\r\n";
    oss << L"  lastVolCorrupt:   " << p.isLastVolumeCorrupt << L"\r\n";
    oss << L"  updateRebootCnt:  " << p.updateRebootCount << L"\r\n";
    oss << L"  startupTime:      " << FixedAnsiToWide(p.startupTime, sizeof(p.startupTime)) << L"\r\n";
    oss << L"  iotDeviceID:      " << FixedAnsiToWide(reinterpret_cast<const char*>(p.iotDeviceID), sizeof(p.iotDeviceID)) << L"\r\n";
    oss << L"  iotSchoolID:      " << FixedAnsiToWide(reinterpret_cast<const char*>(p.iotSchoolID), sizeof(p.iotSchoolID)) << L"\r\n";
    return oss.str();
}

// ---------------------------------------------------------------------------
// Tab 0: 状态总览操作
// ---------------------------------------------------------------------------
void ActionRefreshStatus(bool logSummary) {
    std::wostringstream oss;
    oss << L"=== SCM 驱动服务状态 ===\r\n";
    auto swSvc = swf::ServiceController::QueryServiceStatus(swf::kSWFreezeServiceName);
    auto albSvc = swf::ServiceController::QueryServiceStatus(swf::kAlbendazoleServiceName);
    oss << FormatServiceLine(L"SWFreeze", swSvc) << L"\r\n";
    oss << FormatServiceLine(L"SWFrzAlbendazole", albSvc) << L"\r\n\r\n";

    oss << L"=== SWFreeze 驱动实时状态 ===\r\n";
    swf::SWFreezeClient client;
    if (!client.Open()) {
        DWORD err = client.LastError();
        oss << L"  无法打开 \\\\.\\SWFreeze: " << Utf8ToWide(swf::LastErrorString(err)) << L"\r\n";
        if (logSummary) {
            LogLine(L"状态已刷新：SCM 完成，无法打开 \\\\.\\SWFreeze (" + Utf8ToWide(swf::LastErrorString(err)) + L")");
        }
    } else {
        swf::SWFreezeVersionInfo ver{};
        if (client.GetVersion(ver)) {
            oss << L"  驱动版本:          " << ver.major << L"." << ver.minor << L"."
                << ver.patch << L"." << ver.build << L"\r\n";
        } else {
            oss << L"  GetVersion 失败:   " << Utf8ToWide(swf::LastErrorString(client.LastError())) << L"\r\n";
        }

        uint8_t cfgVer = 0;
        bool cfgVerSupported = false;
        if (client.GetSupportedVolConfigVersion(cfgVer, cfgVerSupported)) {
            if (cfgVerSupported) {
                oss << L"  配置协议版本:      v" << static_cast<unsigned>(cfgVer)
                    << L" (0x80002064 支持, 兼容 v2.7+)\r\n";
            } else {
                oss << L"  配置协议版本:      v0/v1 Legacy (0x80002064 不支持, v2.0/v2.1 驱动)\r\n";
            }
        }

        swf::SWFreezeDriverStatus st{};
        if (client.GetDriverStatus(st)) {
            oss << L"  freezeDriverState: 0x" << std::hex << st.freezeDriverState << std::dec << L"\r\n";
            oss << L"  stopProtect:       " << st.stopProtect << L"\r\n";
            oss << L"  readyProtectVol:   " << Utf8ToWide(swf::VolumeConfigManager::FormatVolumeMask(st.readytoProtectVolume)) << L"\r\n";
            oss << L"  alreadyProtectVol: " << Utf8ToWide(swf::VolumeConfigManager::FormatVolumeMask(st.alreadyProtectVolume)) << L"\r\n";
        } else {
            oss << L"  GetDriverStatus 失败: " << Utf8ToWide(swf::LastErrorString(client.LastError())) << L"\r\n";
        }

        swf::SWFreezeProtectInfo prot{};
        if (client.GetProtectInfo(prot)) {
            oss << L"\r\n=== gConfigProtectVolInfo (0x80002008) ===\r\n";
            oss << FormatProtectInfoText(prot, swf::VolumeConfigManager::VerifyMd5(prot));
        } else {
            oss << L"  GetProtectInfo 失败: " << Utf8ToWide(swf::LastErrorString(client.LastError())) << L"\r\n";
        }

        swf::SWFreezeBsodInfo bsod{};
        if (client.GetBsodInfo(bsod)) {
            oss << L"\r\n=== gBsodInfo (0x80002058) ===\r\n";
            oss << L"  MD5:                  " << Utf8ToWide(swf::BytesToHex(bsod.md5, 16)) << L"\r\n";
            oss << L"  bsodTime:             " << bsod.bsodTime << L"\r\n";
            oss << L"  startupTimeOccurBsod: " << bsod.startupTimeOccurBsod << L"\r\n";
        } else {
            oss << L"  GetBsodInfo 失败: " << Utf8ToWide(swf::LastErrorString(client.LastError())) << L"\r\n";
        }
        if (logSummary) {
            LogLine(L"已刷新 SWFreeze 实时状态与 SCM 服务信息。");
        }
    }

    SetWindowTextW(g_app.editStView, oss.str().c_str());
}

void ActionQueryBoot() {
    swf::SWFreezeClient client;
    if (!client.Open()) {
        LogError(L"打开 \\\\.\\SWFreeze 失败", client.LastError());
        SetWindowTextW(g_app.editStView, (L"无法打开 \\\\.\\SWFreeze: " + Utf8ToWide(swf::LastErrorString(client.LastError()))).c_str());
        return;
    }
    swf::SWFreezeBootSystemInfo info{};
    if (!client.GetBootSystemInfo(info)) {
        LogError(L"GetBootSystemInfo (0x80002038) 失败", client.LastError());
        return;
    }
    std::wostringstream oss;
    oss << L"=== 启动系统信息 (0x80002038) ===\r\n";
    oss << L"  freezeStartupTime:  " << info.freezeStartupTime << L"\r\n";
    oss << L"  freezeDriverState:  0x" << std::hex << info.freezeDriverState << std::dec << L"\r\n";
    oss << L"  strDriverInitState: " << FixedAnsiToWide(info.strDriverInitState, sizeof(info.strDriverInitState)) << L"\r\n";
    oss << L"  readyProtectVolume: " << info.readyProtectVolume << L"\r\n";
    oss << L"  bitmapCompState:    " << info.bitmapCompState << L"\r\n";
    oss << L"  bootInfoRight:      " << info.bootInfoRight << L"\r\n";
    oss << L"  reinitCallbackTime: " << info.reinitCallbackTime << L"\r\n";
    oss << L"  prefetchEnable:     " << info.prefetchEnable << L"\r\n";
    oss << L"  originalIrpCount:   " << info.originalIrpCount << L"\r\n";
    oss << L"  redirectIrpCount:   " << info.redirectIrpCount << L"\r\n";
    oss << L"  redirectAlgoTime:   " << info.redirectAlgoTime << L"\r\n";
    oss << L"  readBytes:          " << info.readBytes << L"\r\n";
    oss << L"  writeBytes:         " << info.writeBytes << L"\r\n";
    oss << L"  logonUIExitTime:    " << info.logonUIExitTime << L"\r\n";
    SetWindowTextW(g_app.editStView, oss.str().c_str());
    LogLine(L"已查询启动阶段遥测 (0x80002038)。");
}

void ActionQueryKeyResult() {
    swf::SWFreezeClient client;
    if (!client.Open()) {
        LogError(L"打开 \\\\.\\SWFreeze 失败", client.LastError());
        SetWindowTextW(g_app.editStView, (L"无法打开 \\\\.\\SWFreeze: " + Utf8ToWide(swf::LastErrorString(client.LastError()))).c_str());
        return;
    }
    swf::SWFreezeKeyResult kr{};
    if (!client.GetKeyResult(kr)) {
        LogError(L"GetKeyResult (0x80002028) 失败", client.LastError());
        return;
    }
    std::wostringstream oss;
    oss << L"=== _FREEZE_KEY_RESULT (0x80002028) ===\r\n";
    oss << L"  BugcheckDataMem_AllocaSuccess: " << static_cast<unsigned>(kr.freeze_BugcheckDataMem_AllocaSuccess) << L"\r\n";
    oss << L"  BugcheckDataMem_WriteSize:     " << kr.freeze_BugcheckDataMem_WriteSize << L"\r\n";
    oss << L"  SetProcessNotify_Status:       0x" << std::hex << kr.freeze_SetProcessNotify_Status << std::dec << L"\r\n";
    oss << L"  AddDeviceCount:                " << kr.freeze_InitializerInit_AddDeviceCount << L"\r\n";
    oss << L"  VolConfig_Open/Read/Md5Wrong:  "
        << kr.freeze_InitializerInit_VolConfig_Open << L" / "
        << kr.freeze_InitializerInit_VolConfig_Read << L" / "
        << kr.freeze_InitializerInit_VolConfig_Md5_Wrong << L"\r\n";
    oss << L"  bChkdsk/bCheckDump/bStop/bUpd: "
        << static_cast<unsigned>(kr.freeze_InitializerInit_bChkdsk) << L" / "
        << static_cast<unsigned>(kr.freeze_InitializerInit_bCheckDump) << L" / "
        << static_cast<unsigned>(kr.freeze_InitializerInit_bStopProtect) << L" / "
        << static_cast<unsigned>(kr.freeze_InitializerInit_bNeedUpdate) << L"\r\n";
    oss << L"  readyProtectVolume:            "
        << Utf8ToWide(swf::VolumeConfigManager::FormatVolumeMask(kr.freeze_InitializerInit_readyProtectVolume)) << L"\r\n";
    oss << L"  PartitionStyle (MBR=0/GPT=1):  " << kr.freeze_InitializerInit_VolumeInfo_PartitionStyle_Mbr0_Gpt1 << L"\r\n";
    oss << L"  errorRecorded/bRedirectOk:     "
        << static_cast<unsigned>(kr.freeze_InitializerInit_errorRecorded) << L" / "
        << static_cast<unsigned>(kr.freeze_InitializerInit_bRedirectSuccess) << L"\r\n";
    oss << L"  FileFuncString:                "
        << FixedAnsiToWide(kr.freeze_InitializerInit_FileFuncString, sizeof(kr.freeze_InitializerInit_FileFuncString)) << L"\r\n";
    oss << L"  LogString:                     "
        << FixedAnsiToWide(kr.freeze_InitializerInit_LogString, sizeof(kr.freeze_InitializerInit_LogString)) << L"\r\n";
    oss << L"  ErrorFileString:               "
        << FixedAnsiToWide(kr.freeze_InitializerInit_ErrorFileString, sizeof(kr.freeze_InitializerInit_ErrorFileString)) << L"\r\n";
    oss << L"  firstRead/firstWrite:          "
        << kr.freeze_MajorFunction_firstRead << L" / "
        << kr.freeze_MajorFunction_firstWrite << L"\r\n";
    oss << L"  RWThread Start/Consume/Disk/Fast: "
        << kr.freeze_ReadWriteThread_Start << L" / "
        << kr.freeze_ReadWriteThread_ConsumeIprQueue << L" / "
        << kr.freeze_ReadWriteThread_DiskIrpHandler << L" / "
        << kr.freeze_ReadWriteThread_FastFsdRequest << L"\r\n";
    SetWindowTextW(g_app.editStView, oss.str().c_str());
    LogLine(L"已查询 _FREEZE_KEY_RESULT (0x80002028)。");
}

void ActionFlushWpp(bool alb) {
    if (alb) {
        swf::AlbendazoleClient c;
        if (!c.Open()) {
            LogError(L"打开 \\\\.\\SWFrzAlbendazole 失败", c.LastError());
            return;
        }
        if (!c.FlushWppLog()) {
            LogError(L"Albendazole FlushWppLog 失败", c.LastError());
            return;
        }
        LogLine(L"已发送 SWFrzAlbendazole WPP 日志刷新请求 (0x80002194)。");
    } else {
        swf::SWFreezeClient c;
        if (!c.Open()) {
            LogError(L"打开 \\\\.\\SWFreeze 失败", c.LastError());
            return;
        }
        if (!c.FlushWppLog()) {
            LogError(L"SWFreeze FlushWppLog 失败", c.LastError());
            return;
        }
        LogLine(L"已发送 SWFreeze WPP 日志刷新请求 (0x80002194)。");
    }
}

// ---------------------------------------------------------------------------
// Tab 1: 保护配置 (VolumeInfo.config) 操作
// ---------------------------------------------------------------------------
void SyncVolumeChecksFromMask(uint32_t mask) {
    g_app.syncingVols = true;
    for (int i = 0; i < 6; ++i) {
        uint32_t bit = 1u << static_cast<uint32_t>(2 + i);  // C=2 .. H=7
        SendMessageW(g_app.chkVol[i], BM_SETCHECK, (mask & bit) ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    std::string letters;
    if (mask == 0) {
        letters = "none";
    } else {
        for (uint32_t i = 0; i < 26; ++i) {
            if (mask & (1u << i)) {
                letters.push_back(static_cast<char>('A' + i));
            }
        }
    }
    SetWindowTextW(g_app.editCfgVolText, Utf8ToWide(letters).c_str());
    g_app.syncingVols = false;
}

void SyncVolumeTextFromChecks() {
    if (g_app.syncingVols) return;
    g_app.syncingVols = true;

    // 保留 A/B 及 I..Z 已有勾选状态
    uint32_t mask = 0;
    std::string curText = WideToUtf8(GetWindowTextStr(g_app.editCfgVolText));
    uint32_t parsed = 0;
    if (swf::VolumeConfigManager::ParseVolumeMask(curText, parsed)) {
        mask = parsed & ~0x00FCu;  // 清除 C..H，以复选框为准
    }
    for (int i = 0; i < 6; ++i) {
        if (SendMessageW(g_app.chkVol[i], BM_GETCHECK, 0, 0) == BST_CHECKED) {
            mask |= (1u << static_cast<uint32_t>(2 + i));
        }
    }
    std::string letters;
    if (mask == 0) {
        letters = "none";
    } else {
        for (uint32_t i = 0; i < 26; ++i) {
            if (mask & (1u << i)) letters.push_back(static_cast<char>('A' + i));
        }
    }
    SetWindowTextW(g_app.editCfgVolText, Utf8ToWide(letters).c_str());
    g_app.syncingVols = false;
}

void SyncVolumeChecksFromText() {
    if (g_app.syncingVols) return;
    std::string spec = WideToUtf8(GetWindowTextStr(g_app.editCfgVolText));
    uint32_t mask = 0;
    if (!swf::VolumeConfigManager::ParseVolumeMask(spec, mask)) {
        return;
    }
    g_app.syncingVols = true;
    for (int i = 0; i < 6; ++i) {
        uint32_t bit = 1u << static_cast<uint32_t>(2 + i);
        SendMessageW(g_app.chkVol[i], BM_SETCHECK, (mask & bit) ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    g_app.syncingVols = false;
}

void ActionCfgBrowse() {
    wchar_t pathBuf[MAX_PATH]{};
    std::wstring cur = GetWindowTextStr(g_app.editCfgPath);
    wcsncpy(pathBuf, cur.c_str(), MAX_PATH - 1);

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.hwndMain;
    ofn.lpstrFilter = L"VolumeInfo 配置 (*.config)\0*.config\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = pathBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        SetWindowTextW(g_app.editCfgPath, pathBuf);
        LogLine(L"已选择配置文件: " + std::wstring(pathBuf));
    }
}

void ActionCfgLoad() {
    std::wstring path = GetWindowTextStr(g_app.editCfgPath);
    if (path.empty()) {
        LogLine(L"[错误] 配置文件路径为空。");
        return;
    }
    swf::SWFreezeProtectInfo info{};
    bool md5Ok = false;
    std::string err;
    if (!swf::VolumeConfigManager::Load(path, info, md5Ok, err)) {
        SetWindowTextW(g_app.lblCfgMd5, (L"MD5 状态: 读取失败 - " + Utf8ToWide(err)).c_str());
        LogLine(L"[错误] " + Utf8ToWide(err));
        return;
    }
    g_app.currentConfig = info;
    g_app.hasLoadedConfig = true;

    std::wstring verTag = (info.configVersion >= 2) ? L"v2 (新版 2.7+)"
                          : (info.configVersion == 1 ? L"v1 (过渡版)" : L"v0 (旧版 2.0/2.1)");
    std::wstring md5Line = L"MD5: " + Utf8ToWide(swf::BytesToHex(info.md5, 16)) +
                           (md5Ok ? L" [校验通过]" : L" [校验失败!]") +
                           L"  |  配置格式: " + verTag;
    SetWindowTextW(g_app.lblCfgMd5, md5Line.c_str());
    SyncVolumeChecksFromMask(swf::VolumeConfigManager::GetEffectiveProtectVolume(info));

    bool freezeOn = (info.stopProtect == 0);
    SendMessageW(g_app.radFreezeOn, BM_SETCHECK, freezeOn ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_app.radFreezeOff, BM_SETCHECK, freezeOn ? BST_UNCHECKED : BST_CHECKED, 0);

    bool updOn = (info.updatingTimeSet != 0);
    SendMessageW(g_app.chkCfgUpdTime, BM_SETCHECK, updOn ? BST_CHECKED : BST_UNCHECKED, 0);
    if (info.updatingTimeNotAfter > 0) {
        SetWindowTextW(g_app.editCfgUpdTime, std::to_wstring(info.updatingTimeNotAfter).c_str());
    } else {
        SetWindowTextW(g_app.editCfgUpdTime, L"+30");
    }

    LogLine(L"已读取并校验配置: " + path + L" [" + verTag + L"]" + (md5Ok ? L" (MD5 OK)" : L" (MD5 失配)"));
}

bool CollectConfigFromUi(swf::SWFreezeProtectInfo& out) {
    if (g_app.hasLoadedConfig) {
        out = g_app.currentConfig;
    } else {
        std::memset(&out, 0, sizeof(out));
    }
    std::string spec = WideToUtf8(GetWindowTextStr(g_app.editCfgVolText));
    uint32_t mask = 0;
    if (!swf::VolumeConfigManager::ParseVolumeMask(spec, mask)) {
        MessageBoxW(g_app.hwndMain,
                    L"待保护卷格式无效！请输入盘符字母组合（例如 C、CD、CDE）或 none。",
                    L"输入错误", MB_OK | MB_ICONWARNING);
        return false;
    }
    LRESULT fmtIdx = SendMessageW(g_app.cmbCfgFormat, CB_GETCURSEL, 0, 0);
    swf::ConfigFormatMode mode = swf::ConfigFormatMode::AutoDual;
    if (fmtIdx == 1) mode = swf::ConfigFormatMode::LegacyV1;
    else if (fmtIdx == 2) mode = swf::ConfigFormatMode::ModernV2;

    swf::VolumeConfigManager::SetEffectiveProtectVolume(out, mask, mode);
    bool freezeOn = (SendMessageW(g_app.radFreezeOn, BM_GETCHECK, 0, 0) == BST_CHECKED);
    if (freezeOn) {
        out.stopProtect   = 0;
        out.bNeedFreeze   = 1;
        out.bNeedUnFreeze = 0;
    } else {
        out.stopProtect   = 1;
        out.bNeedFreeze   = 0;
        out.bNeedUnFreeze = 1;
    }

    bool updOn = (SendMessageW(g_app.chkCfgUpdTime, BM_GETCHECK, 0, 0) == BST_CHECKED);
    if (updOn) {
        std::string val = WideToUtf8(GetWindowTextStr(g_app.editCfgUpdTime));
        uint32_t notAfter = 0;
        if (!val.empty() && val[0] == '+') {
            char* end = nullptr;
            unsigned long long mins = std::strtoull(val.c_str() + 1, &end, 10);
            if (end == val.c_str() + 1 || *end != '\0' || mins == 0 || mins > 525600ull) {
                MessageBoxW(g_app.hwndMain,
                            L"临时维护窗口时长无效！请输入如 +30（分钟数）或有效的 Unix 秒级时间戳。",
                            L"输入错误", MB_OK | MB_ICONWARNING);
                return false;
            }
            notAfter = static_cast<uint32_t>(std::time(nullptr) + static_cast<std::time_t>(mins * 60ull));
        } else {
            char* end = nullptr;
            unsigned long long ts = std::strtoull(val.c_str(), &end, 10);
            if (val.empty() || end == val.c_str() || *end != '\0' || ts == 0 || ts > 0xFFFFFFFFull) {
                MessageBoxW(g_app.hwndMain,
                            L"临时维护窗口截止时间无效！请输入如 +30（分钟数）或有效的 Unix 秒级时间戳。",
                            L"输入错误", MB_OK | MB_ICONWARNING);
                return false;
            }
            notAfter = static_cast<uint32_t>(ts);
        }
        swf::VolumeConfigManager::SetUpdatingTimeWindow(out, true, notAfter);
    } else if (mode != swf::ConfigFormatMode::LegacyV1) {
        swf::VolumeConfigManager::SetUpdatingTimeWindow(out, false, 0);
    }
    return true;
}

void ActionCfgSave(bool saveAs, bool rebootAfter) {
    swf::SWFreezeProtectInfo info{};
    if (!CollectConfigFromUi(info)) return;

    std::wstring path = GetWindowTextStr(g_app.editCfgPath);
    if (saveAs) {
        wchar_t pathBuf[MAX_PATH]{};
        wcsncpy(pathBuf, path.c_str(), MAX_PATH - 1);
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = g_app.hwndMain;
        ofn.lpstrFilter = L"VolumeInfo 配置 (*.config)\0*.config\0所有文件 (*.*)\0*.*\0";
        ofn.lpstrFile = pathBuf;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
        ofn.lpstrDefExt = L"config";
        if (!GetSaveFileNameW(&ofn)) return;
        path = pathBuf;
    } else {
        std::wstring prompt = L"即将覆盖写入:\n" + path +
                              L"\n\n写入前会自动生成 .bak 备份并重新计算 MD5。";
        if (rebootAfter) {
            prompt += L"\n保存成功后将立即重启计算机（3 秒倒计时，可运行 shutdown /a 取消）。";
        } else {
            prompt += L"\n配置将在系统重启后生效。";
        }
        prompt += L"\n\n确定继续？";
        if (MessageBoxW(g_app.hwndMain, prompt.c_str(),
                        rebootAfter ? L"确认保存并重启" : L"确认保存配置",
                        MB_YESNO | (rebootAfter ? MB_ICONWARNING : MB_ICONQUESTION) | MB_DEFBUTTON2) != IDYES) {
            return;
        }
    }

    std::string err;
    if (!swf::VolumeConfigManager::Save(path, info, !saveAs, err)) {
        LogLine(L"[错误] " + Utf8ToWide(err));
        MessageBoxW(g_app.hwndMain, Utf8ToWide(err).c_str(), L"保存失败", MB_OK | MB_ICONERROR);
        return;
    }

    g_app.currentConfig = info;
    g_app.hasLoadedConfig = true;
    std::wstring md5Line = L"MD5 状态: " + Utf8ToWide(swf::BytesToHex(info.md5, 16)) + L"  [已重算并保存]";
    SetWindowTextW(g_app.lblCfgMd5, md5Line.c_str());
    LogLine(L"已保存配置并重算 MD5: " + path + (saveAs ? L"" : L" (已备份 .bak)"));

    if (saveAs) return;

    bool doReboot = rebootAfter;
    if (!doReboot) {
        int ans = MessageBoxW(g_app.hwndMain,
                              L"配置已保存并重算 MD5，需重启系统后生效。\n是否立即重启计算机？\n（触发后有 3 秒缓冲，可运行 shutdown /a 取消）",
                              L"配置已保存",
                              MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
        doReboot = (ans == IDYES);
    }

    if (doReboot) {
        std::string rbErr;
        if (!swf::SystemController::RebootSystem(rbErr, 3)) {
            LogLine(L"[错误] " + Utf8ToWide(rbErr));
            MessageBoxW(g_app.hwndMain, Utf8ToWide(rbErr).c_str(), L"重启失败", MB_OK | MB_ICONERROR);
        } else {
            LogLine(L"已触发系统重启（3 秒后生效，可运行 shutdown /a 取消）。");
        }
    }
}

// ---------------------------------------------------------------------------
// Tab 2: 遥测与诊断操作
// ---------------------------------------------------------------------------
void ActionTmPassThrough() {
    swf::SWFreezeClient c;
    if (!c.Open()) {
        std::wstring msg = L"无法打开 \\\\.\\SWFreeze: " + Utf8ToWide(swf::LastErrorString(c.LastError()));
        SetWindowTextW(g_app.editTmView, msg.c_str());
        LogLine(L"[错误] " + msg);
        return;
    }
    swf::SWFreezeEventPassThrough pt{};
    if (!c.GetPassThroughInfo(pt)) {
        LogError(L"GetPassThroughInfo (0x8000203C) 失败", c.LastError());
        return;
    }
    std::wostringstream oss;
    oss << L"=== Pass-Through 统计 (0x8000203C) ===\r\n";
    oss << L"  ATA  Write Data / PartTable:  " << pt.ataWriteDataSumSectors << L" / " << pt.ataWritePartTableSumSectors << L" sectors\r\n";
    oss << L"  ATA  Read  Data / PartTable:  " << pt.ataReadDataSumSectors << L" / " << pt.ataReadPartTableSumSectors << L" sectors\r\n";
    oss << L"  SCSI Write Data / PartTable:  " << pt.scsiWriteDataSumSectors << L" / " << pt.scsiWritePartTableSumSectors << L" sectors\r\n";
    oss << L"  SCSI Read  Data / PartTable:  " << pt.scsiReadDataSumSectors << L" / " << pt.scsiReadPartTableSumSectors << L" sectors\r\n";
    oss << L"  IDE Request Count:            " << pt.ideRequestCount << L"\r\n";
    oss << L"  MPIO Request Count:           " << pt.mpioRequestCount << L"\r\n";
    SetWindowTextW(g_app.editTmView, oss.str().c_str());
    LogLine(L"已查询 Pass-Through 统计 (0x8000203C)。");
}

void ActionTmQuality() {
    swf::SWFreezeClient c;
    if (!c.Open()) {
        std::wstring msg = L"无法打开 \\\\.\\SWFreeze: " + Utf8ToWide(swf::LastErrorString(c.LastError()));
        SetWindowTextW(g_app.editTmView, msg.c_str());
        LogLine(L"[错误] " + msg);
        return;
    }
    swf::SWFreezeEventOldDriverQuality q{};
    if (!c.GetOldDriverQuality(q)) {
        LogError(L"GetOldDriverQuality (0x80002040) 失败", c.LastError());
        return;
    }
    std::wostringstream oss;
    oss << L"=== 旧驱动质量错误计数 (0x80002040) ===\r\n";
    oss << L"  irpInfoAllocFailed:   " << q.irpInfoAllocFailed << L"\r\n";
    oss << L"  interBufAllocFailed:  " << q.interBufAllocFailed << L"\r\n";
    oss << L"  interBufAllocSize:    " << q.interBufAllocSize << L"\r\n";
    oss << L"  checkMapTableFailed:  " << q.checkMapTableFailed << L"\r\n";
    oss << L"  insertMapTableFailed: " << q.insertMapTableFailed << L"\r\n";
    oss << L"  setBitmapFailed:      " << q.setBitmapFailed << L"\r\n";
    oss << L"  subIrpFailed:         " << q.subIrpFailed << L"\r\n";
    oss << L"  setRWBitmapFailed:    " << q.setRWBitmapFailed << L"\r\n";
    SetWindowTextW(g_app.editTmView, oss.str().c_str());
    LogLine(L"已查询旧驱动质量错误计数 (0x80002040)。");
}

void ActionTmDiskFull() {
    swf::SWFreezeClient c;
    if (!c.Open()) {
        std::wstring msg = L"无法打开 \\\\.\\SWFreeze: " + Utf8ToWide(swf::LastErrorString(c.LastError()));
        SetWindowTextW(g_app.editTmView, msg.c_str());
        LogLine(L"[错误] " + msg);
        return;
    }
    swf::SWFreezeEventDiskFull df{};
    if (!c.GetDiskFullInfo(df)) {
        LogError(L"GetDiskFullInfo (0x80002044) 失败", c.LastError());
        return;
    }
    std::wostringstream oss;
    oss << L"=== 磁盘空间满告警卷 (0x80002044) ===\r\n";
    oss << L"  volumes mask: 0x" << std::hex << df.volumes << std::dec
        << L" (" << Utf8ToWide(swf::VolumeConfigManager::FormatVolumeMask(df.volumes)) << L")\r\n";
    SetWindowTextW(g_app.editTmView, oss.str().c_str());
    LogLine(L"已查询磁盘空间满告警卷 (0x80002044)。");
}

void ActionTmRedirect() {
    swf::SWFreezeClient c;
    if (!c.Open()) {
        std::wstring msg = L"无法打开 \\\\.\\SWFreeze: " + Utf8ToWide(swf::LastErrorString(c.LastError()));
        SetWindowTextW(g_app.editTmView, msg.c_str());
        LogLine(L"[错误] " + msg);
        return;
    }
    std::wostringstream oss;
    oss << L"=== 重定向遥测出队 (0x80002060) ===\r\n";
    int count = 0;
    while (count < 256) {
        swf::SWFreezeRedirectData rd{};
        bool hasData = false;
        if (!c.PopRedirectData(rd, hasData)) {
            LogError(L"PopRedirectData (0x80002060) 失败", c.LastError());
            return;
        }
        if (!hasData) break;
        ++count;
        oss << L"  [" << count << L"] idx=" << rd.timeIndex
            << L" base=" << rd.timeBase
            << L" maxQ=" << rd.maxQueueLen
            << L" origIRP=" << rd.originalIrpCount
            << L" redirIRP=" << rd.redirectIrpCount
            << L" R=" << rd.readBytes << L"B"
            << L" W=" << rd.writeBytes << L"B"
            << L" maxT=" << rd.maxIrpCompleteTime
            << L" avgT=" << rd.avgIrpCompleteTime << L"\r\n";
    }
    if (count == 0) {
        oss << L"  (队列为空)\r\n";
    }
    SetWindowTextW(g_app.editTmView, oss.str().c_str());
    LogLine(L"重定向遥测出队完成，共 " + std::to_wstring(count) + L" 条。");
}

void ActionTmThreads(bool alb) {
    swf::SWFreezeThreadIdList list{};
    std::wostringstream oss;
    if (alb) {
        swf::AlbendazoleClient c;
        if (!c.Open()) {
            std::wstring msg = L"无法打开 \\\\.\\SWFrzAlbendazole: " + Utf8ToWide(swf::LastErrorString(c.LastError()));
            SetWindowTextW(g_app.editTmView, msg.c_str());
            LogLine(L"[错误] " + msg);
            return;
        }
        if (!c.GetThreadIds(list)) {
            LogError(L"Albendazole GetThreadIds 失败", c.LastError());
            return;
        }
        oss << L"=== SWFrzAlbendazole 线程列表 (count=" << list.count << L") ===\r\n";
    } else {
        swf::SWFreezeClient c;
        if (!c.Open()) {
            std::wstring msg = L"无法打开 \\\\.\\SWFreeze: " + Utf8ToWide(swf::LastErrorString(c.LastError()));
            SetWindowTextW(g_app.editTmView, msg.c_str());
            LogLine(L"[错误] " + msg);
            return;
        }
        if (!c.GetThreadIds(list)) {
            LogError(L"SWFreeze GetThreadIds 失败", c.LastError());
            return;
        }
        oss << L"=== SWFreeze 线程列表 (count=" << list.count << L") ===\r\n";
    }
    uint64_t n = std::min<uint64_t>(list.count, 260);
    for (uint64_t i = 0; i < n; ++i) {
        oss << L"  TID[" << i << L"] = " << list.threadIds[i] << L"\r\n";
    }
    SetWindowTextW(g_app.editTmView, oss.str().c_str());
    LogLine(L"已查询驱动线程列表，共 " + std::to_wstring(list.count) + L" 个。");
}

// ---------------------------------------------------------------------------
// Tab 3: 防穿透监控 (SWFrzAlbendazole) 操作
// ---------------------------------------------------------------------------
void ActionAlbStart() {
    swf::AlbendazoleClient c;
    if (!c.Open()) {
        std::wstring msg = L"无法打开 \\\\.\\SWFrzAlbendazole: " + Utf8ToWide(swf::LastErrorString(c.LastError()));
        SetWindowTextW(g_app.editAlbView, msg.c_str());
        LogLine(L"[错误] " + msg);
        return;
    }
    if (!c.NotifyStartMonitor()) {
        LogError(L"NotifyStartMonitor (0x80002320) 失败", c.LastError());
        return;
    }
    LogLine(L"已开启 SWFrzAlbendazole 监控 (0x80002320)。");
    AppendText(g_app.editAlbView, L"已发送 IOCTL_DISKFLT_NOTIFY_START_MON (0x80002320)。\r\n");
}

void ActionAlbStacks() {
    swf::AlbendazoleClient c;
    if (!c.Open()) {
        std::wstring msg = L"无法打开 \\\\.\\SWFrzAlbendazole: " + Utf8ToWide(swf::LastErrorString(c.LastError()));
        SetWindowTextW(g_app.editAlbView, msg.c_str());
        LogLine(L"[错误] " + msg);
        return;
    }
    std::wostringstream oss;
    oss << L"=== SWFrzAlbendazole 调用栈帧出队 (0x80002324) ===\r\n";
    int count = 0;
    while (count < 128) {
        swf::AlbendazoleWalkStackFrame frame{};
        bool hasData = false;
        if (!c.PopStackFrame(frame, hasData)) {
            LogError(L"PopStackFrame (0x80002324) 失败", c.LastError());
            return;
        }
        if (!hasData) break;
        ++count;
        oss << L"  [" << count << L"] Hash=0x" << std::hex << frame.BackTraceHash << std::dec
            << L" Frames=" << frame.CapturedFrames
            << L" Desc=" << FixedAnsiToWide(frame.szDesc, sizeof(frame.szDesc)) << L"\r\n";
        uint32_t n = std::min<uint32_t>(frame.CapturedFrames, 200);
        for (uint32_t i = 0; i < n; ++i) {
            oss << L"      #" << i << L" 0x" << std::hex << frame.BackTrace[i] << std::dec << L"\r\n";
        }
    }
    if (count == 0) {
        oss << L"  (队列为空)\r\n";
    }
    SetWindowTextW(g_app.editAlbView, oss.str().c_str());
    LogLine(L"调用栈帧出队完成，共 " + std::to_wstring(count) + L" 帧。");
}

void ActionAlbTestStack() {
    swf::AlbendazoleClient c;
    if (!c.Open()) {
        LogError(L"打开 \\\\.\\SWFrzAlbendazole 失败", c.LastError());
        return;
    }
    if (!c.TestStackFrame()) {
        LogError(L"TestStackFrame (0x8000232C) 失败", c.LastError());
        return;
    }
    LogLine(L"已发送调用栈自测指令 (0x8000232C)。");
    AppendText(g_app.editAlbView, L"已发送 IOCTL_DISKFLT_TEST_STACK_FRAME (0x8000232C)。\r\n");
}

void ActionAlbCaptureTid() {
    std::wstring tidW = GetWindowTextStr(g_app.editAlbTid);
    std::string tidS = WideToUtf8(tidW);
    char* end = nullptr;
    unsigned long long tid = std::strtoull(tidS.c_str(), &end, 0);
    if (tidS.empty() || end == tidS.c_str() || *end != '\0' || tid == 0) {
        MessageBoxW(g_app.hwndMain, L"请输入有效的正整数线程 ID（支持十进制或 0x 十六进制）。",
                    L"输入错误", MB_OK | MB_ICONWARNING);
        return;
    }
    swf::AlbendazoleClient c;
    if (!c.Open()) {
        LogError(L"打开 \\\\.\\SWFrzAlbendazole 失败", c.LastError());
        return;
    }
    if (!c.CaptureThreadStack(static_cast<uint64_t>(tid))) {
        LogError(L"CaptureThreadStack (0x80002334) 失败", c.LastError());
        return;
    }
    LogLine(L"已对线程 ID " + std::to_wstring(tid) + L" 触发 Special APC 调用栈捕获 (0x80002334)。");
    AppendText(g_app.editAlbView, L"已请求捕获 TID=" + std::to_wstring(tid) + L" 的内核调用栈。\r\n");
}

// ---------------------------------------------------------------------------
// Tab 4: 后台实时事件监听线程
// ---------------------------------------------------------------------------
DWORD WINAPI WatchThreadProc(LPVOID /*param*/) {
    std::array<HANDLE, 6> evts{};
    for (HANDLE& h : evts) {
        h = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!h) {
            PushWatchLine(L"[错误] CreateEventW 失败: " + Utf8ToWide(swf::LastErrorString(GetLastError())));
            for (HANDLE c : evts) if (c) CloseHandle(c);
            g_app.watchFinalStatus = L"状态: 启动失败";
            g_app.watchRunning = false;
            PostMessageW(g_app.hwndMain, WM_APP_WATCH_STOPPED, 0, 0);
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
            PushWatchLine(L"[警告] SWFreeze SetNotifyEvents 失败: " + Utf8ToWide(swf::LastErrorString(sw.LastError())));
            swOk = false;
        } else {
            PushWatchLine(L"已注册 SWFreeze 5 个事件句柄 (0x80002034)。");
        }
    } else {
        PushWatchLine(L"[跳过] 无法打开 \\\\.\\SWFreeze: " + Utf8ToWide(swf::LastErrorString(sw.LastError())));
    }

    swf::AlbendazoleClient alb;
    bool albOk = alb.Open();
    if (albOk) {
        if (!alb.SetNotifyEvent(evts[5])) {
            PushWatchLine(L"[警告] Albendazole SetNotifyEvent 失败: " + Utf8ToWide(swf::LastErrorString(alb.LastError())));
            albOk = false;
        } else {
            PushWatchLine(L"已注册 SWFrzAlbendazole 栈帧通知事件 (0x80002328)。");
        }
    } else {
        PushWatchLine(L"[跳过] 无法打开 \\\\.\\SWFrzAlbendazole: " + Utf8ToWide(swf::LastErrorString(alb.LastError())));
    }

    if (!swOk && !albOk) {
        PushWatchLine(L"[停止] 两个驱动均未能打开或注册成功，监听退出。");
        cleanup();
        g_app.watchFinalStatus = L"状态: 未连接驱动";
        g_app.watchRunning = false;
        PostMessageW(g_app.hwndMain, WM_APP_WATCH_STOPPED, 0, 0);
        return 1;
    }

    std::array<HANDLE, 7> waitHandles = {
        g_app.hWatchStopEvent,
        evts[0], evts[1], evts[2], evts[3], evts[4], evts[5]
    };

    static constexpr const wchar_t* kNames[6] = {
        L"SWFreeze::DriverLoad",
        L"SWFreeze::ProcessCreate",
        L"SWFreeze::PassThrough",
        L"SWFreeze::OldDriverQuality",
        L"SWFreeze::DiskFull",
        L"Albendazole::StackFrameReady"
    };

    while (true) {
        DWORD res = WaitForMultipleObjects(static_cast<DWORD>(waitHandles.size()),
                                           waitHandles.data(), FALSE, INFINITE);
        if (res == WAIT_OBJECT_0) {
            PushWatchLine(L"监听已停止。");
            break;
        }
        if (res > WAIT_OBJECT_0 && res <= WAIT_OBJECT_0 + 6) {
            DWORD idx = res - WAIT_OBJECT_0 - 1;
            std::wstring msg = L"收到事件: " + std::wstring(kNames[idx]);
            bool autoFetch = (SendMessageW(g_app.chkEvAutoFetch, BM_GETCHECK, 0, 0) == BST_CHECKED);
            if (autoFetch) {
                if (idx == 0 && swOk) {
                    swf::SWFreezeImageInfo img{};
                    if (sw.PollDriverImageRequest(img)) {
                        msg += L"  [驱动: " + FixedAnsiToWide(img.imageFilePath, sizeof(img.imageFilePath)) + L"]";
                    }
                } else if (idx == 1 && swOk) {
                    swf::SWFreezeImageInfo img{};
                    if (sw.PollProcessImageRequest(img)) {
                        msg += L"  [进程: " + FixedAnsiToWide(img.imageFilePath, sizeof(img.imageFilePath)) + L"]";
                    }
                } else if (idx == 2 && swOk) {
                    swf::SWFreezeEventPassThrough pt{};
                    if (sw.GetPassThroughInfo(pt)) {
                        msg += L"  [ATA_W=" + std::to_wstring(pt.ataWriteDataSumSectors) +
                               L", SCSI_W=" + std::to_wstring(pt.scsiWriteDataSumSectors) + L"]";
                    }
                } else if (idx == 4 && swOk) {
                    swf::SWFreezeEventDiskFull df{};
                    if (sw.GetDiskFullInfo(df)) {
                        msg += L"  [满告警卷=" + Utf8ToWide(swf::VolumeConfigManager::FormatVolumeMask(df.volumes)) + L"]";
                    }
                } else if (idx == 5 && albOk) {
                    swf::AlbendazoleWalkStackFrame fr{};
                    bool hasData = false;
                    if (alb.PopStackFrame(fr, hasData) && hasData) {
                        msg += L"  [栈帧数=" + std::to_wstring(fr.CapturedFrames) +
                               L" Desc=" + FixedAnsiToWide(fr.szDesc, sizeof(fr.szDesc)) + L"]";
                    }
                }
            }
            PushWatchLine(msg);
        } else {
            PushWatchLine(L"[错误] WaitForMultipleObjects 失败: " + Utf8ToWide(swf::LastErrorString(GetLastError())));
            break;
        }
    }

    cleanup();
    g_app.watchFinalStatus = L"状态: 已停止";
    g_app.watchRunning = false;
    PostMessageW(g_app.hwndMain, WM_APP_WATCH_STOPPED, 0, 0);
    return 0;
}

void ActionWatchStart() {
    if (g_app.watchRunning.load()) return;
    if (g_app.hWatchThread) {
        WaitForSingleObject(g_app.hWatchThread, 2000);
        CloseHandle(g_app.hWatchThread);
        g_app.hWatchThread = nullptr;
    }
    ResetEvent(g_app.hWatchStopEvent);
    g_app.watchRunning = true;
    EnableWindow(g_app.btnEvStart, FALSE);
    EnableWindow(g_app.btnEvStop, TRUE);
    SetWindowTextW(g_app.lblEvStatus, L"状态: 监听中...");
    g_app.hWatchThread = CreateThread(nullptr, 0, WatchThreadProc, nullptr, 0, nullptr);
    if (!g_app.hWatchThread) {
        g_app.watchRunning = false;
        EnableWindow(g_app.btnEvStart, TRUE);
        EnableWindow(g_app.btnEvStop, FALSE);
        SetWindowTextW(g_app.lblEvStatus, L"状态: 线程创建失败");
        LogError(L"创建监听线程失败", GetLastError());
    }
}

void ActionWatchStop(bool waitSync) {
    if (g_app.hWatchStopEvent) {
        SetEvent(g_app.hWatchStopEvent);
    }
    if (waitSync && g_app.hWatchThread) {
        WaitForSingleObject(g_app.hWatchThread, 3000);
        CloseHandle(g_app.hWatchThread);
        g_app.hWatchThread = nullptr;
        g_app.watchRunning = false;
    }
}

// ---------------------------------------------------------------------------
// 布局管理
// ---------------------------------------------------------------------------
void ShowActiveTabPage() {
    for (int i = 0; i < 5; ++i) {
        ShowWindow(g_app.pages[i], (i == g_app.currentTab) ? SW_SHOW : SW_HIDE);
    }
}

void LayoutControls(int clientW, int clientH) {
    if (!g_app.hwndTab || !g_app.hwndStatus) return;

    SendMessageW(g_app.hwndStatus, WM_SIZE, 0, 0);
    RECT rcStatus{};
    GetWindowRect(g_app.hwndStatus, &rcStatus);
    int statusH = rcStatus.bottom - rcStatus.top;
    int statusParts[2] = {std::max(260, clientW - 320), -1};
    SendMessageW(g_app.hwndStatus, SB_SETPARTS, 2, reinterpret_cast<LPARAM>(statusParts));

    constexpr int pad = 10;
    constexpr int topBarH = 34;

    // 顶部工具栏
    int rightX = clientW - pad;
    MoveWindow(g_app.btnClearLog, rightX - 108, pad, 108, 28, TRUE);
    rightX -= 116;
    MoveWindow(g_app.btnElevate, rightX - 138, pad, 138, 28, TRUE);
    rightX -= 146;
    MoveWindow(g_app.btnRefreshAll, rightX - 88, pad, 88, 28, TRUE);
    rightX -= 96;

    MoveWindow(g_app.lblTitle, pad, pad + 5, 220, 22, TRUE);
    MoveWindow(g_app.lblAdmin, pad + 226, pad + 5, std::max(80, rightX - (pad + 226)), 22, TRUE);

    // 底部共享日志区
    int logH = 115;
    int logTop = clientH - statusH - logH - pad;
    if (logTop < 280) logTop = 280;
    MoveWindow(g_app.lblLog, pad, logTop, 160, 18, TRUE);
    MoveWindow(g_app.editLog, pad, logTop + 20, clientW - 2 * pad, std::max(40, clientH - statusH - (logTop + 20) - pad), TRUE);

    // Tab 控件
    int tabTop = pad + topBarH + 4;
    int tabH = std::max(180, logTop - tabTop - 8);
    MoveWindow(g_app.hwndTab, pad, tabTop, clientW - 2 * pad, tabH, TRUE);

    RECT rcTab{0, 0, clientW - 2 * pad, tabH};
    TabCtrl_AdjustRect(g_app.hwndTab, FALSE, &rcTab);
    int pageX = pad + rcTab.left + 2;
    int pageY = tabTop + rcTab.top + 2;
    int pageW = std::max(100, static_cast<int>(rcTab.right - rcTab.left - 4));
    int pageH = std::max(80, static_cast<int>(rcTab.bottom - rcTab.top - 4));

    for (HWND pg : g_app.pages) {
        MoveWindow(pg, pageX, pageY, pageW, pageH, TRUE);
    }

    int p = 10;
    // Tab 0: 状态总览
    {
        int x = p;
        MoveWindow(g_app.btnStRefresh, x, p, 92, 28, TRUE); x += 98;
        MoveWindow(g_app.btnStBoot, x, p, 148, 28, TRUE); x += 154;
        MoveWindow(g_app.btnStKeyRes, x, p, 196, 28, TRUE); x += 202;
        MoveWindow(g_app.btnStFlushSw, x, p, 170, 28, TRUE); x += 176;
        MoveWindow(g_app.btnStFlushAlb, x, p, 184, 28, TRUE);
        MoveWindow(g_app.editStView, p, p + 36, pageW - 2 * p, std::max(40, pageH - 2 * p - 36), TRUE);
    }

    // Tab 1: 保护配置
    {
        int y = p;
        MoveWindow(g_app.lblCfgPath, p, y + 4, 86, 20, TRUE);
        MoveWindow(g_app.btnCfgLoad, pageW - p - 102, y, 102, 26, TRUE);
        MoveWindow(g_app.btnCfgBrowse, pageW - p - 102 - 84, y, 78, 26, TRUE);
        MoveWindow(g_app.editCfgPath, p + 90, y + 1, std::max(120, pageW - 2 * p - 90 - 194), 24, TRUE);
        y += 34;

        MoveWindow(g_app.lblCfgMd5, p, y, pageW - 2 * p, 22, TRUE);
        y += 28;

        MoveWindow(g_app.grpCfgVols, p, y, pageW - 2 * p, 88, TRUE);
        int cx = p + 16;
        for (int i = 0; i < 6; ++i) {
            MoveWindow(g_app.chkVol[i], cx, y + 22, 56, 22, TRUE);
            cx += 66;
        }
        MoveWindow(g_app.lblCfgVolText, p + 16, y + 54, 225, 22, TRUE);
        MoveWindow(g_app.editCfgVolText, p + 244, y + 51, 180, 24, TRUE);
        y += 96;

        MoveWindow(g_app.grpCfgFreeze, p, y, pageW - 2 * p, 78, TRUE);
        MoveWindow(g_app.radFreezeOn, p + 16, y + 22, pageW - 2 * p - 32, 22, TRUE);
        MoveWindow(g_app.radFreezeOff, p + 16, y + 48, pageW - 2 * p - 32, 22, TRUE);
        y += 86;

        MoveWindow(g_app.lblCfgFormat, p, y + 4, 118, 20, TRUE);
        MoveWindow(g_app.cmbCfgFormat, p + 122, y, 270, 140, TRUE);
        y += 32;

        MoveWindow(g_app.chkCfgUpdTime, p, y + 2, 290, 22, TRUE);
        MoveWindow(g_app.lblCfgUpdTime, p + 296, y + 4, 150, 20, TRUE);
        MoveWindow(g_app.editCfgUpdTime, p + 448, y + 1, 160, 24, TRUE);
        y += 34;

        MoveWindow(g_app.btnCfgSave, p, y, 260, 32, TRUE);
        MoveWindow(g_app.btnCfgSaveReboot, p + 270, y, 120, 32, TRUE);
        MoveWindow(g_app.btnCfgSaveAs, p + 400, y, 100, 32, TRUE);
        y += 38;
        MoveWindow(g_app.lblCfgNote, p, y, pageW - 2 * p, 40, TRUE);
    }

    // Tab 2: 遥测与诊断
    {
        int x = p;
        int y = p;
        MoveWindow(g_app.btnTmPass, x, y, 178, 28, TRUE); x += 184;
        MoveWindow(g_app.btnTmQual, x, y, 166, 28, TRUE); x += 172;
        MoveWindow(g_app.btnTmDiskFull, x, y, 160, 28, TRUE); x += 166;
        MoveWindow(g_app.btnTmRedir, x, y, 172, 28, TRUE);
        y += 34;
        x = p;
        MoveWindow(g_app.btnTmThrSw, x, y, 178, 28, TRUE); x += 184;
        MoveWindow(g_app.btnTmThrAlb, x, y, 190, 28, TRUE);
        MoveWindow(g_app.editTmView, p, y + 36, pageW - 2 * p, std::max(40, pageH - y - 36 - p), TRUE);
    }

    // Tab 3: 防穿透监控
    {
        int x = p;
        int y = p;
        MoveWindow(g_app.btnAlbStart, x, y, 168, 28, TRUE); x += 174;
        MoveWindow(g_app.btnAlbStacks, x, y, 168, 28, TRUE); x += 174;
        MoveWindow(g_app.btnAlbTest, x, y, 152, 28, TRUE);
        y += 34;
        x = p;
        MoveWindow(g_app.lblAlbTid, x, y + 5, 118, 20, TRUE); x += 122;
        MoveWindow(g_app.editAlbTid, x, y + 2, 130, 24, TRUE); x += 138;
        MoveWindow(g_app.btnAlbCapture, x, y, 190, 28, TRUE);
        MoveWindow(g_app.editAlbView, p, y + 36, pageW - 2 * p, std::max(40, pageH - y - 36 - p), TRUE);
    }

    // Tab 4: 实时事件监听
    {
        int x = p;
        MoveWindow(g_app.btnEvStart, x, p, 100, 28, TRUE); x += 108;
        MoveWindow(g_app.btnEvStop, x, p, 100, 28, TRUE); x += 116;
        MoveWindow(g_app.chkEvAutoFetch, x, p + 3, 210, 22, TRUE); x += 218;
        MoveWindow(g_app.lblEvStatus, x, p + 5, std::max(100, pageW - x - p), 20, TRUE);
        MoveWindow(g_app.editEvView, p, p + 36, pageW - 2 * p, std::max(40, pageH - 2 * p - 36), TRUE);
    }
}

// ---------------------------------------------------------------------------
// 创建所有界面控件
// ---------------------------------------------------------------------------
void CreateAllControls(HWND hwnd) {
    g_app.isAdmin = CheckIsAdmin();
    g_app.hBrushPage = CreateSolidBrush(GetSysColor(COLOR_WINDOW));

    g_app.hFontUi = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    g_app.hFontMono = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

    g_app.lblTitle = MakeCtrl(0, L"STATIC", L"SeewoFreeze 驱动控制中心 (x64)", SS_LEFT, hwnd, 0, g_app.hFontUi);
    g_app.lblAdmin = MakeCtrl(0, L"STATIC",
                              g_app.isAdmin ? L"当前权限: 管理员" : L"当前权限: 标准用户（通信与写配置建议提权）",
                              SS_LEFT, hwnd, IDC_LBL_ADMIN_STATUS, g_app.hFontUi);
    g_app.btnRefreshAll = MakeCtrl(0, L"BUTTON", L"刷新全部", BS_PUSHBUTTON, hwnd, IDC_BTN_REFRESH_ALL, g_app.hFontUi);
    g_app.btnElevate = MakeCtrl(0, L"BUTTON", L"以管理员身份重启", BS_PUSHBUTTON, hwnd, IDC_BTN_ELEVATE, g_app.hFontUi);
    g_app.btnClearLog = MakeCtrl(0, L"BUTTON", L"清空底部日志", BS_PUSHBUTTON, hwnd, IDC_BTN_CLEAR_LOG, g_app.hFontUi);
    if (g_app.isAdmin && g_app.btnElevate) {
        EnableWindow(g_app.btnElevate, FALSE);
    }

    g_app.hwndTab = MakeCtrl(0, WC_TABCONTROLW, L"", TCS_TABS | WS_CLIPSIBLINGS, hwnd, IDC_TAB_MAIN, g_app.hFontUi);
    static constexpr const wchar_t* kTabTitles[5] = {
        L"状态总览",
        L"保护配置 (VolumeInfo)",
        L"遥测与诊断",
        L"防穿透监控 (Albendazole)",
        L"实时事件监听"
    };
    for (int i = 0; i < 5; ++i) {
        TCITEMW tie{};
        tie.mask = TCIF_TEXT;
        tie.pszText = const_cast<wchar_t*>(kTabTitles[i]);
        TabCtrl_InsertItem(g_app.hwndTab, i, &tie);

        g_app.pages[i] = CreateWindowExW(0, kPageClassName, L"",
                                         WS_CHILD | WS_CLIPCHILDREN | (i == 0 ? WS_VISIBLE : 0),
                                         0, 0, 100, 100, hwnd, nullptr,
                                         GetModuleHandleW(nullptr), nullptr);
        if (!g_app.pages[i]) g_app.controlsOk = false;
    }

    // Tab 0: 状态总览
    HWND p0 = g_app.pages[0];
    g_app.btnStRefresh = MakeCtrl(0, L"BUTTON", L"刷新状态", BS_PUSHBUTTON, p0, IDC_BTN_ST_REFRESH, g_app.hFontUi);
    g_app.btnStBoot = MakeCtrl(0, L"BUTTON", L"启动遥测 (0x80002038)", BS_PUSHBUTTON, p0, IDC_BTN_ST_BOOT, g_app.hFontUi);
    g_app.btnStKeyRes = MakeCtrl(0, L"BUTTON", L"初始化诊断 KeyResult (0x80002028)", BS_PUSHBUTTON, p0, IDC_BTN_ST_KEYRES, g_app.hFontUi);
    g_app.btnStFlushSw = MakeCtrl(0, L"BUTTON", L"刷新 SWFreeze WPP 日志", BS_PUSHBUTTON, p0, IDC_BTN_ST_FLUSH_SW, g_app.hFontUi);
    g_app.btnStFlushAlb = MakeCtrl(0, L"BUTTON", L"刷新 Albendazole WPP 日志", BS_PUSHBUTTON, p0, IDC_BTN_ST_FLUSH_ALB, g_app.hFontUi);
    g_app.editStView = MakeCtrl(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_HSCROLL,
                                p0, IDC_EDIT_ST_VIEW, g_app.hFontMono);

    // Tab 1: 保护配置
    HWND p1 = g_app.pages[1];
    g_app.lblCfgPath = MakeCtrl(0, L"STATIC", L"配置文件路径:", SS_LEFT, p1, IDC_LBL_CFG_PATH, g_app.hFontUi);
    g_app.editCfgPath = MakeCtrl(WS_EX_CLIENTEDGE, L"EDIT", swf::kDefaultVolumeConfigPath,
                                 ES_AUTOHSCROLL, p1, IDC_EDIT_CFG_PATH, g_app.hFontMono);
    g_app.btnCfgBrowse = MakeCtrl(0, L"BUTTON", L"浏览...", BS_PUSHBUTTON, p1, IDC_BTN_CFG_BROWSE, g_app.hFontUi);
    g_app.btnCfgLoad = MakeCtrl(0, L"BUTTON", L"读取并校验", BS_PUSHBUTTON, p1, IDC_BTN_CFG_LOAD, g_app.hFontUi);
    g_app.lblCfgMd5 = MakeCtrl(0, L"STATIC", L"MD5 状态: (尚未读取)", SS_LEFT, p1, IDC_LBL_CFG_MD5, g_app.hFontMono);

    g_app.grpCfgVols = MakeCtrl(0, L"BUTTON", L"待保护磁盘卷 (readytoProtectVolume)", BS_GROUPBOX, p1, IDC_GRP_CFG_VOLS, g_app.hFontUi);
    static constexpr const wchar_t* kVolLabels[6] = {L"C:", L"D:", L"E:", L"F:", L"G:", L"H:"};
    for (int i = 0; i < 6; ++i) {
        g_app.chkVol[i] = MakeCtrl(0, L"BUTTON", kVolLabels[i], BS_AUTOCHECKBOX, p1, IDC_CHK_VOL_C + i, g_app.hFontUi);
    }
    g_app.lblCfgVolText = MakeCtrl(0, L"STATIC", L"自定义盘符列表 (A-Z / none):", SS_LEFT, p1, IDC_LBL_CFG_VOL_TEXT, g_app.hFontUi);
    g_app.editCfgVolText = MakeCtrl(WS_EX_CLIENTEDGE, L"EDIT", L"none", ES_AUTOHSCROLL, p1, IDC_EDIT_CFG_VOL_TEXT, g_app.hFontMono);

    g_app.grpCfgFreeze = MakeCtrl(0, L"BUTTON", L"冻结开关模式 (重启生效)", BS_GROUPBOX, p1, IDC_GRP_CFG_FREEZE, g_app.hFontUi);
    g_app.radFreezeOn = MakeCtrl(0, L"BUTTON", L"启用保护 (stopProtect=0, bNeedFreeze=1, bNeedUnFreeze=0)",
                                 BS_AUTORADIOBUTTON | WS_GROUP, p1, IDC_RAD_FREEZE_ON, g_app.hFontUi);
    g_app.radFreezeOff = MakeCtrl(0, L"BUTTON", L"停止保护 / 解冻 (stopProtect=1, bNeedFreeze=0, bNeedUnFreeze=1)",
                                  BS_AUTORADIOBUTTON, p1, IDC_RAD_FREEZE_OFF, g_app.hFontUi);
    SendMessageW(g_app.radFreezeOn, BM_SETCHECK, BST_CHECKED, 0);

    g_app.lblCfgFormat = MakeCtrl(0, L"STATIC", L"配置写入格式:", SS_LEFT, p1, IDC_LBL_CFG_FORMAT, g_app.hFontUi);
    g_app.cmbCfgFormat = MakeCtrl(0, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, p1, IDC_CMB_CFG_FORMAT, g_app.hFontUi);
    if (g_app.cmbCfgFormat) {
        SendMessageW(g_app.cmbCfgFormat, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"自动兼容 (同步写入 v1+v2)"));
        SendMessageW(g_app.cmbCfgFormat, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"旧版格式 v1 (v2.0/v2.1)"));
        SendMessageW(g_app.cmbCfgFormat, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"新版格式 v2 (v2.7.4+)"));
        SendMessageW(g_app.cmbCfgFormat, CB_SETCURSEL, 0, 0);
    }
    g_app.chkCfgUpdTime = MakeCtrl(0, L"BUTTON", L"启用临时免保护窗口 (v2.7+ updatingTime)", BS_AUTOCHECKBOX, p1, IDC_CHK_CFG_UPDTIME, g_app.hFontUi);
    g_app.lblCfgUpdTime = MakeCtrl(0, L"STATIC", L"截止 (+分钟或时间戳):", SS_LEFT, p1, IDC_LBL_CFG_UPDTIME, g_app.hFontUi);
    g_app.editCfgUpdTime = MakeCtrl(WS_EX_CLIENTEDGE, L"EDIT", L"+30", ES_AUTOHSCROLL, p1, IDC_EDIT_CFG_UPDTIME, g_app.hFontMono);

    g_app.btnCfgSave = MakeCtrl(0, L"BUTTON", L"保存配置（自动备份 .bak 并重算 MD5）", BS_PUSHBUTTON, p1, IDC_BTN_CFG_SAVE, g_app.hFontUi);
    g_app.btnCfgSaveReboot = MakeCtrl(0, L"BUTTON", L"保存并重启", BS_PUSHBUTTON, p1, IDC_BTN_CFG_SAVE_REBOOT, g_app.hFontUi);
    g_app.btnCfgSaveAs = MakeCtrl(0, L"BUTTON", L"另存为...", BS_PUSHBUTTON, p1, IDC_BTN_CFG_SAVEAS, g_app.hFontUi);
    g_app.lblCfgNote = MakeCtrl(0, L"STATIC",
                                L"说明: MD5 范围 bytes[16..1023] (0x3F0 B)。自动兼容模式会同时写入 @0x10 与 @0x8C，兼顾 v2.0/v2.1 与 v2.7+。\r\n"
                                L"修改 VolumeInfo.config 后需重启系统生效。",
                                SS_LEFT, p1, IDC_LBL_CFG_NOTE, g_app.hFontUi);

    // Tab 2: 遥测与诊断
    HWND p2 = g_app.pages[2];
    g_app.btnTmPass = MakeCtrl(0, L"BUTTON", L"Pass-Through 统计 (0x8000203C)", BS_PUSHBUTTON, p2, IDC_BTN_TM_PASSTHROUGH, g_app.hFontUi);
    g_app.btnTmQual = MakeCtrl(0, L"BUTTON", L"驱动质量计数 (0x80002040)", BS_PUSHBUTTON, p2, IDC_BTN_TM_QUALITY, g_app.hFontUi);
    g_app.btnTmDiskFull = MakeCtrl(0, L"BUTTON", L"磁盘满告警 (0x80002044)", BS_PUSHBUTTON, p2, IDC_BTN_TM_DISKFULL, g_app.hFontUi);
    g_app.btnTmRedir = MakeCtrl(0, L"BUTTON", L"出队重定向遥测 (0x80002060)", BS_PUSHBUTTON, p2, IDC_BTN_TM_REDIRECT, g_app.hFontUi);
    g_app.btnTmThrSw = MakeCtrl(0, L"BUTTON", L"SWFreeze 线程 (0x8000205C)", BS_PUSHBUTTON, p2, IDC_BTN_TM_THREADS_SW, g_app.hFontUi);
    g_app.btnTmThrAlb = MakeCtrl(0, L"BUTTON", L"Albendazole 线程 (0x8000205C)", BS_PUSHBUTTON, p2, IDC_BTN_TM_THREADS_ALB, g_app.hFontUi);
    g_app.editTmView = MakeCtrl(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_HSCROLL,
                                p2, IDC_EDIT_TM_VIEW, g_app.hFontMono);

    // Tab 3: 防穿透监控
    HWND p3 = g_app.pages[3];
    g_app.btnAlbStart = MakeCtrl(0, L"BUTTON", L"开启下层监控 (0x80002320)", BS_PUSHBUTTON, p3, IDC_BTN_ALB_START, g_app.hFontUi);
    g_app.btnAlbStacks = MakeCtrl(0, L"BUTTON", L"拉取调用栈帧 (0x80002324)", BS_PUSHBUTTON, p3, IDC_BTN_ALB_STACKS, g_app.hFontUi);
    g_app.btnAlbTest = MakeCtrl(0, L"BUTTON", L"调用栈自测 (0x8000232C)", BS_PUSHBUTTON, p3, IDC_BTN_ALB_TEST, g_app.hFontUi);
    g_app.lblAlbTid = MakeCtrl(0, L"STATIC", L"目标线程 ID (TID):", SS_LEFT, p3, IDC_LBL_ALB_TID, g_app.hFontUi);
    g_app.editAlbTid = MakeCtrl(WS_EX_CLIENTEDGE, L"EDIT", L"", ES_AUTOHSCROLL, p3, IDC_EDIT_ALB_TID, g_app.hFontMono);
    g_app.btnAlbCapture = MakeCtrl(0, L"BUTTON", L"捕获指定线程栈 (0x80002334)", BS_PUSHBUTTON, p3, IDC_BTN_ALB_CAPTURE, g_app.hFontUi);
    g_app.editAlbView = MakeCtrl(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                 ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_HSCROLL,
                                 p3, IDC_EDIT_ALB_VIEW, g_app.hFontMono);

    // Tab 4: 实时事件监听
    HWND p4 = g_app.pages[4];
    g_app.btnEvStart = MakeCtrl(0, L"BUTTON", L"开始监听", BS_PUSHBUTTON, p4, IDC_BTN_EV_START, g_app.hFontUi);
    g_app.btnEvStop = MakeCtrl(0, L"BUTTON", L"停止监听", BS_PUSHBUTTON, p4, IDC_BTN_EV_STOP, g_app.hFontUi);
    EnableWindow(g_app.btnEvStop, FALSE);
    g_app.chkEvAutoFetch = MakeCtrl(0, L"BUTTON", L"收到事件后自动拉取详情", BS_AUTOCHECKBOX, p4, IDC_CHK_EV_AUTOFETCH, g_app.hFontUi);
    SendMessageW(g_app.chkEvAutoFetch, BM_SETCHECK, BST_CHECKED, 0);
    g_app.lblEvStatus = MakeCtrl(0, L"STATIC", L"状态: 未启动", SS_LEFT, p4, IDC_LBL_EV_STATUS, g_app.hFontUi);
    g_app.editEvView = MakeCtrl(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_HSCROLL,
                                p4, IDC_EDIT_EV_VIEW, g_app.hFontMono);

    // 底部日志与状态栏
    g_app.lblLog = MakeCtrl(0, L"STATIC", L"操作日志:", SS_LEFT, hwnd, IDC_LBL_LOG, g_app.hFontUi);
    g_app.editLog = MakeCtrl(WS_EX_CLIENTEDGE, L"EDIT", L"",
                             ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                             hwnd, IDC_EDIT_LOG, g_app.hFontMono);

    g_app.hwndStatus = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr,
                                       WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                       0, 0, 0, 0, hwnd,
                                       reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_STATUSBAR)),
                                       GetModuleHandleW(nullptr), nullptr);
    if (!g_app.hwndStatus) {
        g_app.controlsOk = false;
    } else {
        SendMessageW(g_app.hwndStatus, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(L"就绪"));
        SendMessageW(g_app.hwndStatus, SB_SETTEXTW, 1,
                     reinterpret_cast<LPARAM>(L"已屏蔽高危 IOCTL: 0x80002190 / 0x80002330"));
    }

    g_app.hWatchStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_app.hWatchStopEvent) {
        g_app.controlsOk = false;
    }
}

void HandleCommand(WORD id, WORD code) {
    if (id >= IDC_CHK_VOL_C && id <= IDC_CHK_VOL_H && code == BN_CLICKED) {
        SyncVolumeTextFromChecks();
        return;
    }
    if (id == IDC_EDIT_CFG_VOL_TEXT && code == EN_CHANGE) {
        SyncVolumeChecksFromText();
        return;
    }

    if (code != BN_CLICKED && code != 0) return;

    switch (id) {
        case IDC_BTN_REFRESH_ALL:
            ActionRefreshStatus(true);
            break;
        case IDC_BTN_ELEVATE:
            RelaunchAsAdmin();
            break;
        case IDC_BTN_CLEAR_LOG:
            SetWindowTextW(g_app.editLog, L"");
            break;

        // Tab 0
        case IDC_BTN_ST_REFRESH:   ActionRefreshStatus(true); break;
        case IDC_BTN_ST_BOOT:      ActionQueryBoot(); break;
        case IDC_BTN_ST_KEYRES:    ActionQueryKeyResult(); break;
        case IDC_BTN_ST_FLUSH_SW:  ActionFlushWpp(false); break;
        case IDC_BTN_ST_FLUSH_ALB: ActionFlushWpp(true); break;

        // Tab 1
        case IDC_BTN_CFG_BROWSE:      ActionCfgBrowse(); break;
        case IDC_BTN_CFG_LOAD:        ActionCfgLoad(); break;
        case IDC_BTN_CFG_SAVE:        ActionCfgSave(false, false); break;
        case IDC_BTN_CFG_SAVE_REBOOT: ActionCfgSave(false, true); break;
        case IDC_BTN_CFG_SAVEAS:      ActionCfgSave(true, false); break;

        // Tab 2
        case IDC_BTN_TM_PASSTHROUGH: ActionTmPassThrough(); break;
        case IDC_BTN_TM_QUALITY:     ActionTmQuality(); break;
        case IDC_BTN_TM_DISKFULL:    ActionTmDiskFull(); break;
        case IDC_BTN_TM_REDIRECT:    ActionTmRedirect(); break;
        case IDC_BTN_TM_THREADS_SW:  ActionTmThreads(false); break;
        case IDC_BTN_TM_THREADS_ALB: ActionTmThreads(true); break;

        // Tab 3
        case IDC_BTN_ALB_START:    ActionAlbStart(); break;
        case IDC_BTN_ALB_STACKS:   ActionAlbStacks(); break;
        case IDC_BTN_ALB_TEST:     ActionAlbTestStack(); break;
        case IDC_BTN_ALB_CAPTURE:  ActionAlbCaptureTid(); break;

        // Tab 4
        case IDC_BTN_EV_START:     ActionWatchStart(); break;
        case IDC_BTN_EV_STOP:      ActionWatchStop(false); break;
        default: break;
    }
}

LRESULT CALLBACK PageWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND:
            return SendMessageW(GetParent(hwnd), WM_COMMAND, wParam, lParam);
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkMode(hdc, TRANSPARENT);
            return reinterpret_cast<LRESULT>(g_app.hBrushPage);
        }
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            g_app.hwndMain = hwnd;
            CreateAllControls(hwnd);
            if (g_app.hIcon) {
                SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(g_app.hIcon));
                SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_app.hIcon));
            }
            return 0;

        case WM_SIZE:
            LayoutControls(LOWORD(lParam), HIWORD(lParam));
            return 0;

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = 880;
            mmi->ptMinTrackSize.y = 700;
            return 0;
        }

        case WM_NOTIFY: {
            auto* nm = reinterpret_cast<NMHDR*>(lParam);
            if (nm && nm->idFrom == IDC_TAB_MAIN && nm->code == TCN_SELCHANGE) {
                g_app.currentTab = TabCtrl_GetCurSel(g_app.hwndTab);
                ShowActiveTabPage();
            }
            return 0;
        }

        case WM_COMMAND:
            HandleCommand(LOWORD(wParam), HIWORD(wParam));
            return 0;

        case WM_APP_WATCH_EVENT: {
            std::deque<std::wstring> batch;
            EnterCriticalSection(&g_app.watchCs);
            batch.swap(g_app.watchQueue);
            LeaveCriticalSection(&g_app.watchCs);
            for (const auto& s : batch) {
                AppendText(g_app.editEvView, s);
            }
            return 0;
        }

        case WM_APP_WATCH_STOPPED: {
            if (g_app.hWatchThread) {
                WaitForSingleObject(g_app.hWatchThread, 500);
                CloseHandle(g_app.hWatchThread);
                g_app.hWatchThread = nullptr;
            }
            EnableWindow(g_app.btnEvStart, TRUE);
            EnableWindow(g_app.btnEvStop, FALSE);
            SetWindowTextW(g_app.lblEvStatus, g_app.watchFinalStatus.c_str());
            return 0;
        }

        case WM_CLOSE:
            ActionWatchStop(true);
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            if (g_app.hWatchStopEvent) {
                CloseHandle(g_app.hWatchStopEvent);
                g_app.hWatchStopEvent = nullptr;
            }
            if (g_app.hFontUi) { DeleteObject(g_app.hFontUi); g_app.hFontUi = nullptr; }
            if (g_app.hFontMono) { DeleteObject(g_app.hFontMono); g_app.hFontMono = nullptr; }
            if (g_app.hBrushPage) { DeleteObject(g_app.hBrushPage); g_app.hBrushPage = nullptr; }
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, LPWSTR lpCmdLine, int nCmdShow) {
    const bool smokeTest = (lpCmdLine && wcsstr(lpCmdLine, L"--smoke-test") != nullptr);

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_TAB_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    InitializeCriticalSection(&g_app.watchCs);
    g_app.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON));

    WNDCLASSEXW pageWc{};
    pageWc.cbSize = sizeof(pageWc);
    pageWc.lpfnWndProc = PageWndProc;
    pageWc.hInstance = hInstance;
    pageWc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    pageWc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    pageWc.lpszClassName = kPageClassName;
    if (!RegisterClassExW(&pageWc)) {
        DeleteCriticalSection(&g_app.watchCs);
        return 2;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInstance;
    wc.hIcon = g_app.hIcon;
    wc.hIconSm = g_app.hIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    wc.lpszClassName = kMainClassName;
    if (!RegisterClassExW(&wc)) {
        DeleteCriticalSection(&g_app.watchCs);
        return 3;
    }

    HWND hwnd = CreateWindowExW(
        0, kMainClassName, L"SeewoFreeze 驱动控制中心 (SWFreezeGui)",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1000, 760,
        nullptr, nullptr, hInstance, nullptr);
    if (!hwnd || !g_app.controlsOk) {
        if (hwnd) DestroyWindow(hwnd);
        DeleteCriticalSection(&g_app.watchCs);
        return 4;
    }

    RECT rc{};
    GetClientRect(hwnd, &rc);
    LayoutControls(rc.right - rc.left, rc.bottom - rc.top);
    ShowActiveTabPage();
    ActionRefreshStatus(false);
    LogLine(L"SWFreezeGui 已启动（已屏蔽高危 IOCTL: 0x80002190 / 0x80002330）。");

    if (smokeTest) {
        bool ok = g_app.controlsOk && g_app.hwndTab && g_app.hwndStatus &&
                  g_app.editStView && g_app.editCfgPath && g_app.cmbCfgFormat &&
                  g_app.chkCfgUpdTime && g_app.editCfgUpdTime &&
                  g_app.btnCfgSaveReboot &&
                  g_app.editTmView && g_app.editAlbView && g_app.editEvView && g_app.editLog;
        for (HWND pg : g_app.pages) {
            if (!pg) ok = false;
        }
        DestroyWindow(hwnd);
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        DeleteCriticalSection(&g_app.watchCs);
        return ok ? 0 : 5;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    DeleteCriticalSection(&g_app.watchCs);
    return static_cast<int>(msg.wParam);
}
