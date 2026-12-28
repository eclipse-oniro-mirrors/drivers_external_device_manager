/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef SCSI_PERIPHERAL_TYPES_H
#define SCSI_PERIPHERAL_TYPES_H
/**
 * @addtogroup ScsiPeripheralDDK
 * @{
 *
 * @brief 提供 SCSI DDK 使用的宏、枚举和\n
 * 公开数据结构。
 *
 * @syscap SystemCapability.Driver.SCSI.Extension
 * @since 16
 */

/**
 * @file scsi_peripheral_types.h
 *
 * @brief 声明 SCSI DDK C 接口使用的类型和常量。
 *
 * @since 16
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif /* C++ 编译分支结束 */

/**
 * @brief 描述符格式 Sense 公共头的最小长度为 8 字节。
 *
 * @since 16
 */
#define SCSIPERIPHERAL_MIN_DESCRIPTOR_FORMAT_SENSE 8

/**
 * @brief 固定格式 Sense 基本解析所需的最小长度为 18 字节。
 *
 * @since 16
 */
#define SCSIPERIPHERAL_MIN_FIXED_FORMAT_SENSE 18

/**
 * @brief 定义 SCSI DDK 接口错误码。
 *
 * @since 16
 */
typedef enum {
    /** @error 权限校验失败。 */
    SCSIPERIPHERAL_DDK_NO_PERM = 201,
    /** @error 参数无效或缓冲访问范围不合法。 */
    SCSIPERIPHERAL_DDK_INVALID_PARAMETER = 401,
    /** @error 本次接口调用成功；命令类接口表示消息交付成功。 */
    SCSIPERIPHERAL_DDK_SUCCESS = 31700000,
    /** @error 内存相关操作失败，例如内存不足、数据复制失败、\n
     * 初始化失败或共享映射失败。
     */
    SCSIPERIPHERAL_DDK_MEMORY_ERROR = 31700001,
    /** @error 当前状态不允许该操作。 */
    SCSIPERIPHERAL_DDK_INVALID_OPERATION = 31700002,
    /** @error 主机侧设备收发或 I/O 操作失败。 */
    SCSIPERIPHERAL_DDK_IO_ERROR = 31700003,
    /** @error 命令传输超时。 */
    SCSIPERIPHERAL_DDK_TIMEOUT = 31700004,
    /** @error 模块初始化失败或尚未初始化。 */
    SCSIPERIPHERAL_DDK_INIT_ERROR = 31700005,
    /** @error 与 SCSI DDK 服务通信失败。 */
    SCSIPERIPHERAL_DDK_SERVICE_ERROR = 31700006,
    /** @error 未找到对应的设备接口资源。 */
    SCSIPERIPHERAL_DDK_DEVICE_NOT_FOUND = 31700007,
} ScsiPeripheral_DdkErrCode;

/**
 * @brief 定义设备返回的 SCSI 命令状态，由应用判断业务结果。
 *
 * @since 16
 */
typedef enum {
    /** 设备报告命令正常完成 */
    SCSIPERIPHERAL_STATUS_GOOD = 0x00,
    /** 设备报告检查条件，应用结合 Sense 判断原因 */
    SCSIPERIPHERAL_STATUS_CHECK_CONDITION_NEEDED = 0x02,
    /** 设备报告条件满足 */
    SCSIPERIPHERAL_STATUS_CONDITION_MET = 0x04,
    /** 设备报告忙状态 */
    SCSIPERIPHERAL_STATUS_BUSY = 0x08,
    /** 设备报告保留冲突 */
    SCSIPERIPHERAL_STATUS_RESERVATION_CONFLICT = 0x18,
    /** 设备报告任务集已满 */
    SCSIPERIPHERAL_STATUS_TASK_SET_FULL = 0x28,
    /** 设备报告 ACA 条件处于活动状态 */
    SCSIPERIPHERAL_STATUS_ACA_ACTIVE = 0x30,
    /** 设备报告任务已中止 */
    SCSIPERIPHERAL_STATUS_TASK_ABORTED = 0x40,
} ScsiPeripheral_Status;

/**
 * @brief 不透明的 SCSI 设备句柄类型。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_Device ScsiPeripheral_Device;

/**
 * @brief 由 <b>OH_ScsiPeripheral_CreateDeviceMemMap</b> 创建的共享映射描述符。\n
 * 应用映射与服务端临时映射访问同一个后备对象，可在调用完成后重复使用。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_DeviceMemMap {
    /** 应用进程中的映射首地址；本次数据起点还需加上 offset。 */
    uint8_t * const address;
    /** 共享映射总大小，单位为字节。 */
    const size_t size;
    /** 本次使用区域相对映射首地址的字节偏移；默认值为 0，\n
     * 表示从映射首地址开始使用。
     */
    uint32_t offset;
    /** 本次使用区域的字节长度；默认值等于 size，表示\n
     * 使用整个映射。Inquiry 的实际接收上限由请求中的 allocationLength 指定。
     */
    uint32_t bufferLength;
    /** 正常交付响应时回填的本次实际传输字节数。 */
    uint32_t transferredLength;
} ScsiPeripheral_DeviceMemMap;

/**
 * @brief Read10 和 Write10 的请求参数。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_IORequest {
    /** 起始逻辑块地址。 */
    uint32_t lbAddress;
    /** 连续传输的逻辑块数；字节缓冲范围由 data 单独描述。 */
    uint16_t transferLength;
    /** 命令控制字节。 */
    uint8_t control;
    /** 命令第 1 字节的控制标志，由应用填写。 */
    uint8_t byte1;
    /** 命令第 6 字节的控制标志，由应用填写。 */
    uint8_t byte6;
    /** 本次数据传输的共享映射及使用范围。 */
    ScsiPeripheral_DeviceMemMap *data;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_IORequest;

/**
 * @brief 公开 CDB 缓冲最大长度为 16 字节。
 *
 * @since 16
 */
#define SCSIPERIPHERAL_MAX_CMD_DESC_BLOCK_LEN 16

/**
 * @brief 应用自行组织的通用 SCSI 请求参数。
 * @note data 提供请求的共享映射描述结构，数据方向决定是否使用其中的缓冲范围。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_Request {
    /** 应用准备的命令字节。 */
    uint8_t commandDescriptorBlock[SCSIPERIPHERAL_MAX_CMD_DESC_BLOCK_LEN];
    /** 命令实际字节数，范围为 1 至公开 CDB 缓冲容量。 */
    uint8_t cdbLength;
    /** 数据传输方向，取值与 Linux SG_IO 的方向常量一致。 */
    int8_t dataTransferDirection;
    /** 本次数据传输的共享映射及使用范围。 */
    ScsiPeripheral_DeviceMemMap *data;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_Request;

/**
 * @brief 公开 Sense 缓冲最大长度为 252 字节。
 *
 * @since 16
 */
#define SCSIPERIPHERAL_MAX_SENSE_DATA_LEN 252

/**
 * @brief 命令响应字段；设备执行结果由应用根据状态和 Sense 判断。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_Response {
    /** 本次有效 Sense 数据，实际长度由 sbLenWr 给出。 */
    uint8_t senseData[SCSIPERIPHERAL_MAX_SENSE_DATA_LEN];
    /** 设备返回的 SCSI 命令完成状态。 */
    ScsiPeripheral_Status status;
    /** 经过移位和掩码处理的 SCSI 状态值。 */
    uint8_t maskedStatus;
    /** 可选的 SCSI 消息状态。 */
    uint8_t msgStatus;
    /** senseData 中本次有效 Sense 的字节数。 */
    uint8_t sbLenWr;
    /** Linux 主机侧完成状态，按底层语义区分收发错误和设备响应。 */
    uint16_t hostStatus;
    /** Linux 软件驱动完成标记，可能包含 DRIVER_SENSE 等诊断标志。 */
    uint16_t driverStatus;
    /** 底层报告的剩余字节数，即请求长度减去实际传输长度。 */
    int32_t resId;
    /** 底层报告的命令耗时，单位为毫秒。 */
    uint32_t duration;
} ScsiPeripheral_Response;

/**
 * @brief 逻辑单元就绪查询参数。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_TestUnitReadyRequest {
    /** 命令控制字节。 */
    uint8_t control;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_TestUnitReadyRequest;

/**
 * @brief 标准 Inquiry 或 VPD 扩展页查询参数。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_InquiryRequest {
    /** 待查询的页码；标准 Inquiry 使用 0，VPD 查询由应用指定。 */
    uint8_t pageCode;
    /** 本次允许接收的数据字节上限。 */
    uint16_t allocationLength;
    /** 命令控制字节。 */
    uint8_t control;
    /** 命令第 1 字节的控制标志，由应用填写。 */
    uint8_t byte1;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_InquiryRequest;

/**
 * @brief 厂商标识字段长度为 8 字节。
 *
 * @since 16
 */
#define SCSIPERIPHERAL_VENDOR_ID_LEN 8

/**
 * @brief 产品标识字段长度为 16 字节。
 *
 * @since 16
 */
#define SCSIPERIPHERAL_PRODUCT_ID_LEN 16

/**
 * @brief 产品版本字段长度为 4 字节。
 *
 * @since 16
 */
#define SCSIPERIPHERAL_PRODUCT_REV_LEN 4

/**
 * @brief Inquiry 原始数据及标准查询的身份字段。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_InquiryInfo {
    /** 外围设备类型。 */
    uint8_t deviceType;
    /** 标准 Inquiry 返回的厂商标识。 */
    char idVendor[SCSIPERIPHERAL_VENDOR_ID_LEN + 1];
    /** 标准 Inquiry 返回的产品标识。 */
    char idProduct[SCSIPERIPHERAL_PRODUCT_ID_LEN + 1];
    /** 标准 Inquiry 返回的产品版本。 */
    char revProduct[SCSIPERIPHERAL_PRODUCT_REV_LEN + 1];
    /** 原始查询数据所在的共享映射，包含本次偏移和实际传输长度。 */
    ScsiPeripheral_DeviceMemMap *data;
} ScsiPeripheral_InquiryInfo;

/**
 * @brief ReadCapacity10 容量查询参数。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_ReadCapacityRequest {
    /** 逻辑块地址。 */
    uint32_t lbAddress;
    /** 命令控制字节。 */
    uint8_t control;
    /** 命令第 8 字节的控制标志。 */
    uint8_t byte8;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_ReadCapacityRequest;

/**
 * @brief ReadCapacity10 返回的容量字段。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_CapacityInfo {
    /** 返回的最后一个逻辑块地址；总块数由应用按该值加一计算。 */
    uint32_t lbAddress;
    /** 每个逻辑块的字节数。 */
    uint32_t lbLength;
} ScsiPeripheral_CapacityInfo;

/**
 * @brief 显式 RequestSense 查询参数。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_RequestSenseRequest {
    /** 本次允许接收的数据字节上限。 */
    uint8_t allocationLength;
    /** 命令控制字节。 */
    uint8_t control;
    /** 命令第 1 字节的控制标志，由应用填写。 */
    uint8_t byte1;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_RequestSenseRequest;

/**
 * @brief Sense 中的信息、命令特定信息和 Sense 键特定信息。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_BasicSenseInfo {
    /** Sense 响应格式码。 */
    uint8_t responseCode;
    /** 信息字段是否有效。 */
    bool valid;
    /** Sense 信息字段或对应描述符中的值。 */
    uint64_t information;
    /** Sense 命令特定信息字段或对应描述符中的值。 */
    uint64_t commandSpecific;
    /** Sense 键特定信息是否有效。 */
    bool sksv;
    /** Sense 键特定信息字段或对应描述符中的值。 */
    uint32_t senseKeySpecific;
} ScsiPeripheral_BasicSenseInfo;

/**
 * @brief Verify10 无数据阶段校验参数。
 *
 * @since 16
 */
typedef struct ScsiPeripheral_VerifyRequest {
    /** 起始逻辑块地址。 */
    uint32_t lbAddress;
    /** 需要校验的连续逻辑块数。 */
    uint16_t verificationLength;
    /** 命令控制字节。 */
    uint8_t control;
    /** 命令第 1 字节的控制标志，由应用填写。 */
    uint8_t byte1;
    /** 命令第 6 字节的控制标志，由应用填写。 */
    uint8_t byte6;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_VerifyRequest;

/**
 * @brief Read16 和 Write16 的请求参数。
 * @since 26.1.0
 */
typedef struct ScsiPeripheral_IO16Request {
    /** 64 位起始逻辑块地址。 */
    uint64_t lbAddress;
    /** 32 位连续逻辑块数；为 0 时命令不传输数据。 */
    uint32_t transferLength;
    /** 命令控制字节。 */
    uint8_t control;
    /** 命令第 1 字节的 RDPROTECT/WRPROTECT、DPO、FUA 标志，按应用填写的值下发。 */
    uint8_t byte1;
    /** 命令第 14 字节，包含 GROUP NUMBER 等控制字段。 */
    uint8_t byte14;
    /** 共享缓冲；size 为映射总大小，offset 和 bufferLength 描述本次传输范围。 */
    ScsiPeripheral_DeviceMemMap *data;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_IO16Request;

/**
 * @brief ReadCapacity16 容量查询参数。
 * @since 26.1.0
 */
typedef struct ScsiPeripheral_ReadCapacity16Request {
    /** 命令控制字节。 */
    uint8_t control;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_ReadCapacity16Request;

/**
 * @brief ReadCapacity16 返回的容量字段。
 * @since 26.1.0
 */
typedef struct ScsiPeripheral_Capacity16Info {
    /** 64 位最后逻辑块地址；总块数由应用按该值加一计算。 */
    uint64_t returnedLba;
    /** 每个逻辑块的字节数。 */
    uint32_t lbLength;
} ScsiPeripheral_Capacity16Info;

/**
 * @brief Verify16 无数据阶段校验参数。
 * @since 26.1.0
 */
typedef struct ScsiPeripheral_Verify16Request {
    /** 64 位起始逻辑块地址。 */
    uint64_t lbAddress;
    /** 32 位连续校验块数；为 0 时不校验逻辑块。 */
    uint32_t verificationLength;
    /** 命令控制字节。 */
    uint8_t control;
    /** 命令第 1 字节的 VRPROTECT、BYTCHK 标志，由应用按无数据模式准备并原样下发。 */
    uint8_t byte1;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_Verify16Request;

/**
 * @brief 逻辑单元缓存同步请求参数。
 * @since 26.1.0
 */
typedef struct ScsiPeripheral_SyncCacheRequest {
    /** 缓存同步命令第 1 字节；第 1 位为 IMMED，第 2 位为设备支持时使用的 SYNC_NV。 */
    uint8_t byte1;
    /** 命令控制字节。 */
    uint8_t control;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_SyncCacheRequest;

/**
 * @brief Unmap 逻辑块空间释放参数。
 * @since 26.1.0
 */
typedef struct ScsiPeripheral_UnmapRequest {
    /** 命令第 1 字节，第 0 位为 ANCHOR。 */
    uint8_t byte1;
    /** 命令控制字节。 */
    uint8_t control;
    /** Unmap 参数列表所在的映射；offset 为列表起点，bufferLength 为列表字节数。 */
    ScsiPeripheral_DeviceMemMap *paramList;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_UnmapRequest;

/**
 * @brief 设备启动、停止、介质装载或弹出请求参数。
 * @since 26.1.0
 */
typedef struct ScsiPeripheral_StartStopRequest {
    /** 命令第 1 字节，第 0 位 IMMED 控制是否立即返回。 */
    uint8_t byte1;
    /** 命令第 4 字节；第 0 位为 START，第 1 位为 LOEJ，第 2 位为 NO_FLUSH，第 4 至 7 位为电源条件。 */
    uint8_t byte4;
    /** 命令控制字节。 */
    uint8_t control;
    /** 命令超时，单位为毫秒。 */
    uint32_t timeout;
} ScsiPeripheral_StartStopRequest;


#ifdef __cplusplus
}
/** @} */
#endif /* C++ 编译分支结束 */
#endif // SCSI_PERIPHERAL_TYPES_H 头文件保护结束
