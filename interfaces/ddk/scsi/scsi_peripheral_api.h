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
#ifndef SCSI_PERIPHERAL_API_H
#define SCSI_PERIPHERAL_API_H

/**
 * @addtogroup ScsiPeripheralDDK
 * @{
 *
 * @brief 提供 SCSI DDK 接口，包括模块初始化、释放、设备打开、\n
 * 设备读写及相关命令操作。
 * @note 命令类接口同步返回；成功码表示请求及响应正常传递，设备执行结果由应用读取 response 判断。
 *
 * @note Applications must serialize Init and Release with all other module operations; finish in-flight
 * calls before either changes the module connection. Close and memory-map destruction must not race
 * with calls using the same handle or mapping. The library does not manage application object lifetimes.
 *
 * @syscap SystemCapability.Driver.SCSI.Extension
 * @since 16
 */

/**
 * @file scsi_peripheral_api.h
 *
 * @brief 声明 SCSI DDK 对外 C 接口。
 *
 * @since 16
 */

#include <stdint.h>

#include "scsi_peripheral_types.h"

#ifdef __cplusplus
extern "C" {
#endif /* C++ 编译分支结束 */

/**
 * @brief 初始化 SCSI DDK 模块连接。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块初始化失败。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 * @since 16
 */
int32_t OH_ScsiPeripheral_Init(void);

/**
 * @brief 释放 SCSI DDK 模块连接。
 * @note 应用先完成业务调用，销毁共享映射并关闭所有设备句柄，再释放模块连接。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 * @since 16
 */
int32_t OH_ScsiPeripheral_Release(void);

/**
 * @brief 按设备标识和接口号独占打开 SCSI 接口。
 * @note 成功时交付设备句柄；共享后备对象在本次打开期间由该句柄持有。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param deviceId 待操作的 USB 设备标识。
 * @param interfaceIndex 待操作的 USB 接口号，与 deviceId 共同定位 SCSI 接口。
 * @param dev 设备句柄。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_DEVICE_NOT_FOUND} 未找到对应设备接口。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 16
 */
int32_t OH_ScsiPeripheral_Open(uint64_t deviceId, uint8_t interfaceIndex, ScsiPeripheral_Device **dev);

/**
 * @brief 关闭 SCSI 接口并回收本次打开的资源。
 * @note 应用先结束该句柄的业务调用并销毁共享映射；关闭成功后 *dev 被置为空。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 * @since 16
 */
int32_t OH_ScsiPeripheral_Close(ScsiPeripheral_Device **dev);

/**
 * @brief 向设备查询逻辑单元是否就绪。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request 逻辑单元就绪查询参数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request 或 response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 16
 */
int32_t OH_ScsiPeripheral_TestUnitReady(ScsiPeripheral_Device *dev, ScsiPeripheral_TestUnitReadyRequest *request,
    ScsiPeripheral_Response *response);

/**
 * @brief 查询逻辑单元的标准身份信息或指定 VPD 扩展页。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request Inquiry 查询参数。
 * @param inquiryInfo 标准身份字段及原始查询数据的共享映射。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request、inquiryInfo 为空，或\n
 *             inquiryInfo->data、response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 16
 */
int32_t OH_ScsiPeripheral_Inquiry(ScsiPeripheral_Device *dev, ScsiPeripheral_InquiryRequest *request,
    ScsiPeripheral_InquiryInfo *inquiryInfo, ScsiPeripheral_Response *response);

/**
 * @brief 查询逻辑单元的最后块地址和逻辑块大小。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request ReadCapacity10 容量查询参数。
 * @param capacityInfo 本次返回的最后块地址和逻辑块字节数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request、capacityInfo 为空，或\n
 *             response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 16
 */
int32_t OH_ScsiPeripheral_ReadCapacity10(ScsiPeripheral_Device *dev, ScsiPeripheral_ReadCapacityRequest *request,
    ScsiPeripheral_CapacityInfo *capacityInfo, ScsiPeripheral_Response *response);

/**
 * @brief 向设备发起一次显式 Sense 查询。
 * @note 查询数据写入 response->senseData，response->sbLenWr 表示本次有效字节数。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request RequestSense 查询参数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request 或 response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 16
 */
int32_t OH_ScsiPeripheral_RequestSense(ScsiPeripheral_Device *dev, ScsiPeripheral_RequestSenseRequest *request,
    ScsiPeripheral_Response *response);

/**
 * @brief 读取指定范围的逻辑块。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request 本次命令的请求参数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request、request->data 为空，或\n
 *             response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 16
 */
int32_t OH_ScsiPeripheral_Read10(ScsiPeripheral_Device *dev, ScsiPeripheral_IORequest *request,
    ScsiPeripheral_Response *response);

/**
 * @brief 将共享缓冲中的数据写入指定逻辑块范围。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request 本次命令的请求参数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request、request->data 为空，或\n
 *             response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 16
 */
int32_t OH_ScsiPeripheral_Write10(ScsiPeripheral_Device *dev, ScsiPeripheral_IORequest *request,
    ScsiPeripheral_Response *response);

/**
 * @brief 以无数据阶段模式校验指定逻辑块范围。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request Verify 校验参数，按无数据阶段模式设置。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request 或 response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 16
 */
int32_t OH_ScsiPeripheral_Verify10(ScsiPeripheral_Device *dev, ScsiPeripheral_VerifyRequest *request,
    ScsiPeripheral_Response *response);

/**
 * @brief 发送应用自行组织的 SCSI 命令及对应数据。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request 本次命令的请求参数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request、request->data 为空，或\n
 *             request->cdbLength 为 0 或 response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 16
 */
int32_t OH_ScsiPeripheral_SendRequestByCdb(ScsiPeripheral_Device *dev, ScsiPeripheral_Request *request,
    ScsiPeripheral_Response *response);

/**
 * @brief 创建应用侧共享映射；使用结束后调用\n
 * <b>OH_ScsiPeripheral_DestroyDeviceMemMap</b> 解除映射并释放描述符。
 *
 * @param dev 设备句柄。
 * @param size 共享映射总大小，单位为字节。
 * @param devMmap 成功时接收新建映射描述符的输出地址。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev 或 devMmap 为空。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 * @since 16
 */
int32_t OH_ScsiPeripheral_CreateDeviceMemMap(ScsiPeripheral_Device *dev, size_t size,
    ScsiPeripheral_DeviceMemMap **devMmap);

/**
 * @brief 解除应用侧共享映射并释放映射描述符。
 *
 * @param devMmap 由 <b>OH_ScsiPeripheral_CreateDeviceMemMap</b> 创建的映射描述符。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} devMmap 为空。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 * @since 16
 */
int32_t OH_ScsiPeripheral_DestroyDeviceMemMap(ScsiPeripheral_DeviceMemMap *devMmap);

/**
 * @brief 在应用进程内解析 Sense 的信息、命令特定信息和 Sense 键特定信息字段。
 *
 * @param senseData 待解析的 Sense 数据。
 * @param senseDataLen Sense 的实际有效字节数。
 * @param senseInfo 解析得到的基本 Sense 信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} senseData 或 senseInfo 为空，或\n
 *             Sense 不是描述符格式或固定格式，或\n
 *             senseDataLen 小于 SCSIPERIPHERAL_MIN_DESCRIPTOR_FORMAT_SENSE，或\n
 *             senseDataLen 小于 SCSIPERIPHERAL_MIN_FIXED_FORMAT_SENSE。
 * @since 16
 */
int32_t OH_ScsiPeripheral_ParseBasicSenseInfo(uint8_t *senseData, uint8_t senseDataLen,
    ScsiPeripheral_BasicSenseInfo *senseInfo);

/**
 * @brief 使用 ReadCapacity16 查询 64 位最后块地址和逻辑块大小。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request ReadCapacity16 容量查询参数。
 * @param capacityInfo 本次返回的 64 位最后块地址和逻辑块字节数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request、capacityInfo 或 response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 26.1.0
 */
int32_t OH_ScsiPeripheral_ReadCapacity16(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_ReadCapacity16Request *request,
    ScsiPeripheral_Capacity16Info *capacityInfo,
    ScsiPeripheral_Response *response);

/**
 * @brief 使用 Read16 读取指定逻辑块范围。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request 本次命令的请求参数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request、request->data 或 response 为空，或
 *             传输参数超出支持的缓冲范围。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 26.1.0
 */
int32_t OH_ScsiPeripheral_Read16(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_IO16Request *request,
    ScsiPeripheral_Response *response);

/**
 * @brief 使用 Write16 将共享缓冲数据写入指定逻辑块范围。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request 本次命令的请求参数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request、request->data 或 response 为空，或
 *             传输参数超出支持的缓冲范围。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 26.1.0
 */
int32_t OH_ScsiPeripheral_Write16(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_IO16Request *request,
    ScsiPeripheral_Response *response);

/**
 * @brief 使用 Verify16 以无数据阶段模式校验指定逻辑块范围。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request Verify 校验参数，按无数据阶段模式设置。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request 或 response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 26.1.0
 */
int32_t OH_ScsiPeripheral_Verify16(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_Verify16Request *request,
    ScsiPeripheral_Response *response);

/**
 * @brief 请求设备将逻辑单元的写缓存同步到非易失性存储。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request 缓存同步请求参数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request 或 response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 26.1.0
 */
int32_t OH_ScsiPeripheral_SynchronizeCache(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_SyncCacheRequest *request,
    ScsiPeripheral_Response *response);

/**
 * @brief 通知设备指定逻辑块范围的旧数据已不再需要。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request Unmap 参数列表及控制参数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request、request->paramList 或 response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 26.1.0
 */
int32_t OH_ScsiPeripheral_Unmap(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_UnmapRequest *request,
    ScsiPeripheral_Response *response);

/**
 * @brief 控制设备启动、停止、介质装载或弹出，以及设备支持的电源状态。
 *
 * @permission ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL
 * @param dev 设备句柄。
 * @param request 设备动作请求参数。
 * @param response 本次命令的设备状态、有效 Sense 及传输信息。
 * @return {@link SCSIPERIPHERAL_DDK_SUCCESS} 接口调用成功。
 *         {@link SCSIPERIPHERAL_DDK_NO_PERM} 权限校验失败。
 *         {@link SCSIPERIPHERAL_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_PARAMETER} dev、request 或 response 为空。
 *         {@link SCSIPERIPHERAL_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link SCSIPERIPHERAL_DDK_MEMORY_ERROR} 内存或映射相关操作失败。
 *         {@link SCSIPERIPHERAL_DDK_IO_ERROR} 主机侧设备收发或 I/O 操作失败。
 *         {@link SCSIPERIPHERAL_DDK_TIMEOUT} 命令传输超时。
 *         {@link SCSIPERIPHERAL_DDK_INVALID_OPERATION} 当前状态不允许该操作。
 * @since 26.1.0
 */
int32_t OH_ScsiPeripheral_StartStopUnit(ScsiPeripheral_Device *dev,
    const ScsiPeripheral_StartStopRequest *request, ScsiPeripheral_Response *response);



/** @} */
#ifdef __cplusplus
}
#endif /* C++ 编译分支结束 */

#endif // SCSI_PERIPHERAL_API_H 头文件保护结束
