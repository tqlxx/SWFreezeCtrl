#pragma once

#include <cstddef>
#include <cstdint>

namespace swf {

// ---------------------------------------------------------------------------
// 设备路径、服务名与默认持久化配置路径
// ---------------------------------------------------------------------------
inline constexpr const wchar_t* kSWFreezeDevicePath    = L"\\\\.\\SWFreeze";
inline constexpr const wchar_t* kAlbendazoleDevicePath = L"\\\\.\\SWFrzAlbendazole";

inline constexpr const wchar_t* kSWFreezeServiceName    = L"SWFreeze";
inline constexpr const wchar_t* kAlbendazoleServiceName = L"SWFrzAlbendazole";

inline constexpr const wchar_t* kDefaultVolumeConfigPath =
    L"C:\\ProgramData\\SeewoFreezeKernelConfig\\VolumeInfo.config";

// ---------------------------------------------------------------------------
// SWFreeze.sys (UpperFilter) IOCTL 控制码 (METHOD_BUFFERED, FILE_ANY_ACCESS)
// ---------------------------------------------------------------------------
inline constexpr uint32_t IOCTL_SWFREEZE_GET_VERSION            = 0x80002004u;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_PROTECT_INFO       = 0x80002008u;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_KEY_RESULT         = 0x80002028u;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_DRIVER_STATUS      = 0x8000202Cu;
inline constexpr uint32_t IOCTL_SWFREEZE_SET_NOTIFY_EVENTS      = 0x80002034u;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_BOOT_SYSTEM_INFO   = 0x80002038u;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_PASS_THROUGH_INFO  = 0x8000203Cu;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_OLD_DRIVER_QUALITY = 0x80002040u;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_DISK_FULL_INFO     = 0x80002044u;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_PROCESS_IMAGE_REQ  = 0x80002048u;
inline constexpr uint32_t IOCTL_SWFREEZE_SET_PROCESS_IMAGE_INFO = 0x8000204Cu;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_DRIVER_IMAGE_REQ   = 0x80002050u;
inline constexpr uint32_t IOCTL_SWFREEZE_SET_DRIVER_IMAGE_INFO  = 0x80002054u;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_BSOD_INFO          = 0x80002058u;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_THREAD_IDS         = 0x8000205Cu;
inline constexpr uint32_t IOCTL_SWFREEZE_GET_REDIRECT_DATA      = 0x80002060u;
// v2.7.4.2370 新增：查询驱动支持的 VolumeInfo.config 版本 (输出 1024 B，out[0] = 2)
inline constexpr uint32_t IOCTL_SWFREEZE_GET_VOL_CONFIG_VERSION = 0x80002064u;
// [高危] 仅作协议常量声明：驱动内部直接对空指针写入 0 触发内核 BSOD，CLI 不开放调用。
inline constexpr uint32_t IOCTL_SWFREEZE_TRIGGER_BSOD           = 0x80002190u;
inline constexpr uint32_t IOCTL_SWFREEZE_FLUSH_WPP_LOG          = 0x80002194u;

// ---------------------------------------------------------------------------
// SWFrzAlbendazole.sys (LowerFilter) IOCTL 控制码
// ---------------------------------------------------------------------------
inline constexpr uint32_t IOCTL_DISKFLT_GET_THEAD_ID            = 0x8000205Cu;
inline constexpr uint32_t IOCTL_DISKFLT_FLUSH_WPP_LOG           = 0x80002194u;
inline constexpr uint32_t IOCTL_DISKFLT_NOTIFY_START_MON        = 0x80002320u;
inline constexpr uint32_t IOCTL_DISKFLT_GET_STACK_FRAME         = 0x80002324u;
inline constexpr uint32_t IOCTL_DISKFLT_NOTIFY_CREATE_EVENT     = 0x80002328u;
inline constexpr uint32_t IOCTL_DISKFLT_TEST_STACK_FRAME        = 0x8000232Cu;
// [内核内部接口] 仅作协议常量声明：入参 _LOWER_START_MON 含内核态位图指针
// （v2.0 为 0xB0 B，v2.1/v2.7 为 0xC0 B），用户态勿调用。
inline constexpr uint32_t IOCTL_DISKFLT_SET_MON_BITMAP          = 0x80002330u;
inline constexpr uint32_t IOCTL_DISKFLT_CAPTURE_THREAD_STACK    = 0x80002334u;

#pragma pack(push, 1)

// 0x80002004 输出 (1024 B)
struct SWFreezeVersionInfo {
    uint32_t major;
    uint32_t minor;
    uint32_t patch;
    uint32_t build;
    uint8_t  reserve[1008];
};

// _PROTECT_INFO: VolumeInfo.config 与 0x80002008 输出 (1024 B)
// MD5 范围: bytes[16..1023] (长度 0x3F0 = 1008 字节)
struct SWFreezeProtectInfo {
    uint8_t  md5[16];                    // @ 0
    uint32_t readytoProtectVolume;       // @ 16
    uint32_t alreadyProtectVolume;       // @ 20
    uint8_t  diskNum;                    // @ 24
    int32_t  stopProtect;                // @ 25
    int32_t  needUpdate;                 // @ 29
    int64_t  storageFileSize;            // @ 33
    int32_t  bRunSlowly;                 // @ 41
    uint32_t bsodNum;                    // @ 45
    uint32_t bsodMaxUptime;              // @ 49
    int32_t  blueHistoryReport;          // @ 53
    uint32_t lastFreezeState;            // @ 57
    uint32_t lastbsodRuntime;            // @ 61
    uint64_t lastsendbsodtime;           // @ 65
    int32_t  coreDumpZipReport;          // @ 73
    int32_t  isLastPagefileInFreezeVol;  // @ 77
    int32_t  isLastVolumeCorrupt;        // @ 81
    uint8_t  iotDeviceID[19];            // @ 85
    uint8_t  iotSchoolID[5];             // @ 104
    int32_t  bNeedFreeze;                // @ 109
    int32_t  bNeedUnFreeze;              // @ 113
    uint16_t updateRebootCount;          // @ 117
    char     startupTime[20];            // @ 119
    // 以下 4 个字段为 v2.7.4.2370 (配置版本 v2) 新增；v2.0/v2.1 为全 0 保留区
    uint8_t  configVersion;              // @ 139 (0x8B): 0=旧版 v0/v1, 1=UnfreezeThis, 2=v2.7.4+
    uint32_t readytoProtectVolumeV2;     // @ 140 (0x8C): configVersion >= 1 时新版驱动仅读此字段
    uint32_t updatingTimeSet;            // @ 144 (0x90): 非 0 表示启用临时免保护/维护窗口
    uint32_t updatingTimeNotAfter;       // @ 148 (0x94): 维护窗口截止 Unix 时间戳（秒）
    uint8_t  reserve[872];               // @ 152 (0x98)
};

// 0x80002064 输出 (1024 B): 驱动支持的 VolumeInfo.config 版本
struct SWFreezeVolConfigVersion {
    uint8_t  version;                    // @ 0: v2.7.4.2370 返回 2
    uint8_t  reserve[1023];              // @ 1
};

// _BSOD_INFO: bsodt.config 与 0x80002058 输出 (1024 B)
struct SWFreezeBsodInfo {
    uint8_t  md5[16];                    // @ 0
    uint32_t bsodTime;                   // @ 16
    uint32_t startupTimeOccurBsod;       // @ 20
    uint8_t  reserve[1000];              // @ 24
};

// 0x8000202C 输出 (1024 B)
struct SWFreezeDriverStatus {
    int64_t  freezeDriverState;          // @ 0
    int32_t  stopProtect;                // @ 8
    uint32_t readytoProtectVolume;       // @ 12
    uint32_t alreadyProtectVolume;       // @ 16
    uint8_t  reserve[1004];              // @ 20
};

// _FREEZE_EVENT_BOOT_SYSTEM: 0x80002038 输出 (1024 B)
struct SWFreezeBootSystemInfo {
    uint32_t freezeStartupTime;          // @ 0
    int64_t  freezeDriverState;          // @ 4
    char     strDriverInitState[256];    // @ 12
    int32_t  readyProtectVolume;         // @ 268
    int32_t  bitmapCompState;            // @ 272
    int32_t  bootInfoRight;              // @ 276
    uint32_t reinitCallbackTime;         // @ 280
    uint32_t prefetchEnable;             // @ 284
    uint32_t originalIrpCount;           // @ 288
    uint32_t redirectIrpCount;           // @ 292
    uint64_t redirectAlgoTime;           // @ 296
    uint64_t readBytes;                  // @ 304
    uint64_t writeBytes;                 // @ 312
    uint64_t logonUIExitTime;            // @ 320
    uint8_t  reserve[696];               // @ 328
};

// _FREEZE_KEY_RESULT: 0x80002028 输出 (2048 B)
struct SWFreezeKeyResult {
    uint8_t  freeze_BugcheckDataMem_AllocaSuccess;                            // @ 0
    uint32_t freeze_BugcheckDataMem_WriteSize;                                // @ 1
    int32_t  freeze_SetProcessNotify_Status;                                  // @ 5
    uint32_t freeze_InitializerInit_ComIoDevCreate;                           // @ 9
    uint32_t freeze_InitializerInit_AddDeviceCount;                           // @ 13
    uint32_t freeze_InitializerInit_Start;                                    // @ 17
    uint32_t freeze_InitializerInit_VolConfig_OpenReg;                        // @ 21
    uint32_t freeze_InitializerInit_VolConfig_OpenKey;                        // @ 25
    uint32_t freeze_InitializerInit_VolConfig_Open;                           // @ 29
    uint32_t freeze_InitializerInit_VolConfig_Read;                           // @ 33
    uint32_t freeze_InitializerInit_VolConfig_Md5_Wrong;                      // @ 37
    uint32_t freeze_InitializerInit_VolConfig_ReadSuccess;                    // @ 41
    uint32_t freeze_InitializerInit_VolConfig_ReWrite;                        // @ 45
    uint32_t freeze_InitializerInit_VolConfig_Over;                           // @ 49
    uint8_t  freeze_InitializerInit_bChkdsk;                                  // @ 53
    uint8_t  freeze_InitializerInit_bCheckDump;                               // @ 54
    uint8_t  freeze_InitializerInit_bStopProtect;                             // @ 55
    uint8_t  freeze_InitializerInit_bNeedUpdate;                              // @ 56
    uint32_t freeze_InitializerInit_readyProtectVolume;                       // @ 57
    int32_t  freeze_InitializerInit_StartInitProtectVolResource;              // @ 61
    uint32_t freeze_InitializerInit_VolumeInfo_PartitionStyle_Mbr0_Gpt1;      // @ 65
    uint32_t freeze_InitializerInit_CalculateEBR;                             // @ 69
    uint32_t freeze_InitializerInit_diskEbrNum;                               // @ 73
    int32_t  freeze_InitializerInit_GetPartitionStyle_Over;                   // @ 77
    uint32_t freeze_InitializerInit_ProtectVolResource_gVolumeListisValid;    // @ 81
    uint32_t freeze_InitializerInit_ProtectVolResource_GetVolumeInfo_Start;   // @ 85
    uint32_t freeze_InitializerInit_ProtectVolResource_BitMap_Start;          // @ 89
    uint32_t freeze_InitializerInit_passthroughConfigFile;                    // @ 93
    uint32_t freeze_InitializerInit_ProtectVolResource_FailVolume;            // @ 97
    uint32_t freeze_InitializerInit_StartInitProtectVolResource_Over;         // @ 101
    uint32_t freeze_InitializerInit_HookDiskMajorFun_GetObject;               // @ 105
    uint32_t freeze_InitializerInit_SetLoadImage;                             // @ 109
    uint32_t freeze_InitializerInit_DriveImageLoadCallBack;                   // @ 113
    uint32_t freeze_InitializerInit_Over;                                     // @ 117
    uint8_t  freeze_InitializerInit_errorRecorded;                            // @ 121
    uint8_t  freeze_InitializerInit_bRedirectSuccess;                         // @ 122
    char     freeze_InitializerInit_FileFuncString[256];                      // @ 123
    char     freeze_InitializerInit_LogString[256];                           // @ 379
    char     freeze_InitializerInit_ErrorFileString[256];                     // @ 635
    uint8_t  freeze_AddDevice_getDiskNumber[26];                              // @ 891
    int32_t  freeze_AddDevice_getDiskNumberStatus;                            // @ 917
    uint32_t freeze_MajorFunction_firstRead;                                  // @ 921
    uint32_t freeze_MajorFunction_firstWrite;                                 // @ 925
    uint32_t freeze_ReadWriteHandler_Start;                                   // @ 929
    uint32_t freeze_ReadWriteHandler_Noprotect_Update;                        // @ 933
    uint32_t freeze_ReadWriteHandler_UniqueThread;                            // @ 937
    uint32_t freeze_ReadWriteHandler_FilterIrpInBootRecord;                   // @ 941
    uint32_t freeze_ReadWriteHandler_Vol_Valid;                               // @ 945
    uint32_t freeze_ReadWriteHandler_Irp_InProtectVol;                        // @ 949
    uint32_t freeze_ReadWriteHandler_KeSetEvent;                              // @ 953
    uint32_t freeze_ReadWriteThread_Start;                                    // @ 957
    uint32_t freeze_ReadWriteThread_ConsumeIprQueue;                          // @ 961
    uint32_t freeze_ReadWriteThread_DiskIrpHandler;                           // @ 965
    uint32_t freeze_ReadWriteThread_FastFsdRequest;                           // @ 969
    uint8_t  padding[1075];                                                   // @ 973
};

// _FREEZE_EVENT_NOTIFY_HANDLES: 0x80002034 输入 (1024 B)
struct SWFreezeEventNotifyHandles {
    uint64_t hEvtDriverLoad;             // @ 0
    uint64_t hEvtProcessCreate;          // @ 8
    uint64_t hEvtPassThrough;            // @ 16
    uint64_t hEvtOldDriverQuality;       // @ 24
    uint64_t hEvtDiskFull;               // @ 32
    uint8_t  reserve[984];               // @ 40
};

// _FREEZE_EVENT_PASS_THROUGH: 0x8000203C 输出 (1024 B)
struct SWFreezeEventPassThrough {
    int64_t  ataWriteDataSumSectors;     // @ 0
    int64_t  ataWritePartTableSumSectors;// @ 8
    int64_t  ataReadDataSumSectors;      // @ 16
    int64_t  ataReadPartTableSumSectors; // @ 24
    int64_t  scsiWriteDataSumSectors;    // @ 32
    int64_t  scsiWritePartTableSumSectors;// @ 40
    int64_t  scsiReadDataSumSectors;     // @ 48
    int64_t  scsiReadPartTableSumSectors;// @ 56
    int32_t  ideRequestCount;            // @ 64
    int32_t  mpioRequestCount;           // @ 68
    uint8_t  reserve[952];               // @ 72
};

// _FREEZE_EVENT_OLD_DRIVER_QUALITY: 0x80002040 输出 (1024 B)
struct SWFreezeEventOldDriverQuality {
    int32_t  irpInfoAllocFailed;         // @ 0
    int32_t  interBufAllocFailed;        // @ 4
    int32_t  interBufAllocSize;          // @ 8
    int32_t  checkMapTableFailed;        // @ 12
    int32_t  insertMapTableFailed;       // @ 16
    int32_t  setBitmapFailed;            // @ 20
    int32_t  subIrpFailed;               // @ 24
    int32_t  setRWBitmapFailed;          // @ 28
    uint8_t  reserve[992];               // @ 32
};

// _FREEZE_EVENT_DISK_FULL: 0x80002044 输出 (1024 B)
struct SWFreezeEventDiskFull {
    uint32_t volumes;                    // @ 0
    uint8_t  reserve[1020];              // @ 4
};

// _FREEZE_IMAGE_INFO: 0x80002048/4C/50/54 (1024 B)
struct SWFreezeImageInfo {
    int32_t  imageId;                    // @ 0
    char     imageFilePath[260];         // @ 4
    uint32_t majorVersion;               // @ 264
    uint32_t minorVersion;               // @ 268
    uint32_t buildNumber;                // @ 272
    uint32_t revisionNumber;             // @ 276
    char     imageCopyRight[260];        // @ 280
    uint8_t  reserve[484];               // @ 540
};

// _FREEZE_REDIRECT_DATA: 0x80002060 输出 (1024 B)
struct SWFreezeRedirectData {
    uint32_t timeIndex;                  // @ 0
    uint32_t timeBase;                   // @ 4
    uint32_t maxQueueLen;                // @ 8
    uint32_t originalIrpCount;           // @ 12
    uint32_t redirectIrpCount;           // @ 16
    uint64_t readBytes;                  // @ 20
    uint64_t writeBytes;                 // @ 28
    int64_t  maxIrpCompleteTime;         // @ 36
    int64_t  avgIrpCompleteTime;         // @ 44
    uint8_t  reserve[972];               // @ 52
};

// 0x8000205C (SWFreeze 与 Albendazole 共用，输入/输出均需 0x828 = 2088 B)
struct SWFreezeThreadIdList {
    uint64_t threadIds[260];             // @ 0
    uint64_t count;                      // @ 2080
};

// _WALK_STACK_FRAME: 0x80002324 (Albendazole 输入/输出均需 0xA4C = 2636 B)
struct AlbendazoleWalkStackFrame {
    char     szDesc[1024];               // @ 0
    uint64_t BackTrace[200];             // @ 1024
    uint32_t CapturedFrames;             // @ 2624
    uint64_t BackTraceHash;              // @ 2628
};

#pragma pack(pop)

// ---------------------------------------------------------------------------
// 静态断言：严格锁定与 x64 PDB 一致的结构体尺寸及关键字段偏移
// ---------------------------------------------------------------------------
static_assert(sizeof(SWFreezeVersionInfo) == 1024, "SWFreezeVersionInfo size mismatch");

static_assert(sizeof(SWFreezeProtectInfo) == 1024, "SWFreezeProtectInfo size mismatch");
static_assert(offsetof(SWFreezeProtectInfo, readytoProtectVolume) == 16, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, stopProtect) == 25, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, storageFileSize) == 33, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, bsodNum) == 45, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, lastsendbsodtime) == 65, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, iotDeviceID) == 85, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, iotSchoolID) == 104, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, bNeedFreeze) == 109, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, bNeedUnFreeze) == 113, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, updateRebootCount) == 117, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, startupTime) == 119, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, configVersion) == 139, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, readytoProtectVolumeV2) == 140, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, updatingTimeSet) == 144, "offset mismatch");
static_assert(offsetof(SWFreezeProtectInfo, updatingTimeNotAfter) == 148, "offset mismatch");

static_assert(sizeof(SWFreezeVolConfigVersion) == 1024, "SWFreezeVolConfigVersion size mismatch");

static_assert(sizeof(SWFreezeBsodInfo) == 1024, "SWFreezeBsodInfo size mismatch");
static_assert(offsetof(SWFreezeBsodInfo, bsodTime) == 16, "offset mismatch");
static_assert(offsetof(SWFreezeBsodInfo, startupTimeOccurBsod) == 20, "offset mismatch");

static_assert(sizeof(SWFreezeDriverStatus) == 1024, "SWFreezeDriverStatus size mismatch");
static_assert(offsetof(SWFreezeDriverStatus, stopProtect) == 8, "offset mismatch");
static_assert(offsetof(SWFreezeDriverStatus, readytoProtectVolume) == 12, "offset mismatch");
static_assert(offsetof(SWFreezeDriverStatus, alreadyProtectVolume) == 16, "offset mismatch");

static_assert(sizeof(SWFreezeBootSystemInfo) == 1024, "SWFreezeBootSystemInfo size mismatch");
static_assert(offsetof(SWFreezeBootSystemInfo, strDriverInitState) == 12, "offset mismatch");
static_assert(offsetof(SWFreezeBootSystemInfo, readyProtectVolume) == 268, "offset mismatch");
static_assert(offsetof(SWFreezeBootSystemInfo, redirectAlgoTime) == 296, "offset mismatch");
static_assert(offsetof(SWFreezeBootSystemInfo, logonUIExitTime) == 320, "offset mismatch");

static_assert(sizeof(SWFreezeKeyResult) == 2048, "SWFreezeKeyResult size mismatch");
static_assert(offsetof(SWFreezeKeyResult, freeze_InitializerInit_VolConfig_Md5_Wrong) == 37, "offset mismatch");
static_assert(offsetof(SWFreezeKeyResult, freeze_InitializerInit_bStopProtect) == 55, "offset mismatch");
static_assert(offsetof(SWFreezeKeyResult, freeze_InitializerInit_FileFuncString) == 123, "offset mismatch");
static_assert(offsetof(SWFreezeKeyResult, freeze_InitializerInit_LogString) == 379, "offset mismatch");
static_assert(offsetof(SWFreezeKeyResult, freeze_InitializerInit_ErrorFileString) == 635, "offset mismatch");
static_assert(offsetof(SWFreezeKeyResult, freeze_AddDevice_getDiskNumber) == 891, "offset mismatch");
static_assert(offsetof(SWFreezeKeyResult, freeze_AddDevice_getDiskNumberStatus) == 917, "offset mismatch");
static_assert(offsetof(SWFreezeKeyResult, freeze_ReadWriteThread_FastFsdRequest) == 969, "offset mismatch");

static_assert(sizeof(SWFreezeEventNotifyHandles) == 1024, "SWFreezeEventNotifyHandles size mismatch");
static_assert(offsetof(SWFreezeEventNotifyHandles, hEvtDiskFull) == 32, "offset mismatch");

static_assert(sizeof(SWFreezeEventPassThrough) == 1024, "SWFreezeEventPassThrough size mismatch");
static_assert(offsetof(SWFreezeEventPassThrough, ideRequestCount) == 64, "offset mismatch");
static_assert(offsetof(SWFreezeEventPassThrough, mpioRequestCount) == 68, "offset mismatch");

static_assert(sizeof(SWFreezeEventOldDriverQuality) == 1024, "SWFreezeEventOldDriverQuality size mismatch");
static_assert(offsetof(SWFreezeEventOldDriverQuality, setRWBitmapFailed) == 28, "offset mismatch");

static_assert(sizeof(SWFreezeEventDiskFull) == 1024, "SWFreezeEventDiskFull size mismatch");

static_assert(sizeof(SWFreezeImageInfo) == 1024, "SWFreezeImageInfo size mismatch");
static_assert(offsetof(SWFreezeImageInfo, imageFilePath) == 4, "offset mismatch");
static_assert(offsetof(SWFreezeImageInfo, majorVersion) == 264, "offset mismatch");
static_assert(offsetof(SWFreezeImageInfo, imageCopyRight) == 280, "offset mismatch");

static_assert(sizeof(SWFreezeRedirectData) == 1024, "SWFreezeRedirectData size mismatch");
static_assert(offsetof(SWFreezeRedirectData, readBytes) == 20, "offset mismatch");
static_assert(offsetof(SWFreezeRedirectData, avgIrpCompleteTime) == 44, "offset mismatch");

static_assert(sizeof(SWFreezeThreadIdList) == 0x828, "SWFreezeThreadIdList size mismatch");
static_assert(offsetof(SWFreezeThreadIdList, count) == 2080, "offset mismatch");

static_assert(sizeof(AlbendazoleWalkStackFrame) == 0xA4C, "AlbendazoleWalkStackFrame size mismatch");
static_assert(offsetof(AlbendazoleWalkStackFrame, BackTrace) == 1024, "offset mismatch");
static_assert(offsetof(AlbendazoleWalkStackFrame, CapturedFrames) == 2624, "offset mismatch");
static_assert(offsetof(AlbendazoleWalkStackFrame, BackTraceHash) == 2628, "offset mismatch");

}  // namespace swf
