/*
 * Copyright (C) 2026 HiHope Open Source Organization .
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/**
 * @addtogroup NetworkDDK
 * @{
 *
 * @brief 提供 USB 网络设备的 DDK 接口，支持 CDC-ECM、CDC-NCM 和 RNDIS。
 *
 * 应用按完整以太网帧使用接口。ECM/NCM 在 Open 完成协议准备，Start/Stop 控制主机收发。
 * DDK 负责 USB 接口协议及资源管理，IP 协议栈、DHCP 和应用业务由上层负责。
 * @since 16
 */

/**
 * @file network_ddk_api.h
 * @brief 声明 USB 网络 DDK 的公开接口。
 * @kit DriverDevelopmentKit
 * @library libnetwork_ddk.z.so
 * @syscap SystemCapability.Driver.Network.Extension
 * @since 16
 */

#ifndef NETWORK_DDK_API_H
#define NETWORK_DDK_API_H

#include "network_ddk_types.h"

#ifdef __cplusplus
extern "C" {
#endif


/**
 * @brief 初始化 Network DDK 的服务连接。
 *
 * 建立服务代理和死亡监听，供后续设备访问使用。
 * 使用其他接口前先成功调用本接口。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_INIT_ERROR} 表示初始化失败。
 * @since 16
 */
int32_t OH_Network_Init(void);

/**
 * @brief 释放当前模块与 DDK 服务的连接。
 *
 * 应用先结束业务、显式注销已登记回调并关闭设备，再释放模块连接。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_INIT_ERROR} 表示模块尚未初始化。
 * @since 16
 */
int32_t OH_Network_Release(void);

/**
 * @brief 按设备标识打开 USB 网络设备。
 *
 * 识别当前活动配置、解析功能与端点，并取得本次设备访问资源。
 * ECM/NCM 完成协议准备并激活所选数据备用设置；存在通知能力时建立设备监听。
 * NCM 使用无 CRC 的 NTB16 并准备发送资源，主机数据通路初始为停止态。
 * RNDIS 完成正式初始化、当前地址和容量查询；成功后仍需 Start 才能收发。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param deviceId 高 32 位为 USB 总线号，低 32 位为设备地址。驱动扩展从绑定参数取得总线设备号后转换一次。
 * @param dev 输出设备句柄，应用须通过 OH_Network_Close 释放。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示输出指针为空或设备不存在；
 *         {@link OH_NETWORK_DDK_INIT_ERROR} 表示模块未初始化；
 *         {@link OH_NETWORK_DDK_DEVICE_BUSY} 表示设备已占用；
 *         {@link OH_NETWORK_DDK_IO_ERROR} 表示设备访问失败；
 *         {@link OH_NETWORK_DDK_MEMORY_ERROR} 表示内存分配失败。
 * @since 16
 */
int32_t OH_Network_Open(uint64_t deviceId, Network_Device** dev);

/**
 * @brief 关闭设备并释放本次打开持有的资源。
 *
 * 应用先完成在途业务，并显式注销已登记的接收与链路回调。
 * 关闭内部设备通知、释放接口及文件描述符；未完成回收时保留句柄供再次关闭。
 * 设备资源回收成功后将 *dev 置空。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄指针，dev 和 *dev 均须非空。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示句柄指针无效。
 * @since 16
 */
int32_t OH_Network_Close(Network_Device** dev);

/**
 * @brief 启动主机侧网络数据收发。
 *
 * ECM/NCM/RNDIS 的协议准备均在 Open 完成，Start 启用主机收发。
 * 设备通知监听独立于 Start/Stop，业务包过滤由应用主动配置。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 已打开的设备句柄。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示句柄为空；
 *         {@link OH_NETWORK_DDK_DEVICE_CLOSED} 表示设备未打开；
 *         {@link OH_NETWORK_DDK_PROTOCOL_ERROR} 表示协议准备失败；
 *         {@link OH_NETWORK_DDK_IO_ERROR} 表示 USB 操作失败。
 * @since 16
 */
int32_t OH_Network_Start(Network_Device* dev);

/**
 * @brief 停止主机数据收发并保留设备句柄。
 *
 * ECM/NCM/RNDIS 等待当前接收与交付完成，清空待交付帧并休眠工作线程。
 * NCM 拒绝新发送、舍弃尚未提交的帧，并等待当前有限时长的 USB 写入结束。
 * ECM/NCM/RNDIS 保留回调注册、数据备用设置、统计和设备通知，随后可再次 Start。
 * RNDIS 取消在途发送并等待 USB 最终归还；回收未完成时保留停止中状态供再次收尾。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示句柄为空。
 * @since 16
 */
int32_t OH_Network_Stop(Network_Device* dev);

/**
 * @brief 获取 Open 识别的设备协议。
 *
 * 返回当前活动配置中识别的协议类型。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param protocol 输出协议类型。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 或 protocol 为空。
 * @since 16
 */
int32_t OH_Network_GetProtocol(Network_Device* dev, Network_Protocol* protocol);

/**
 * @brief 获取设备身份及当前已确认属性的聚合快照。
 *
 * 包含 VID/PID、MAC、接口号、最大帧长、MTU、协议和能力位图。
 * 成功修改 NCM MAC 后同步更新地址；设备重配置失败后返回错误。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param info 输出设备信息。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 或 info 为空。
 * @since 16
 */
int32_t OH_Network_GetDeviceInfo(Network_Device* dev, NetworkDeviceInfo* info);

/**
 * @brief 获取设备及当前实现支持的能力位图。
 *
 * 返回 NETWORK_CAP_* 标志；应用调用可选功能前先检查对应能力。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param capFlags 输出能力位图。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 或 capFlags 为空。
 * @since 16
 */
int32_t OH_Network_GetCapabilities(Network_Device* dev, uint32_t* capFlags);

/**
 * @brief 获取设备当前已确认的 MAC 地址。
 *
 * ECM 返回 iMACAddress 指定的 USB 字符串解析结果。
 * NCM 返回最近确认的工作地址，成功 SetMacAddr 后更新。
 * NCM 重配置失败后须重新打开才可再次获取，其他协议保持各自地址来源。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param mac 输出 6 字节 MAC 地址。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 或 mac 为空。
 * @since 16
 */
int32_t OH_Network_GetMacAddr(Network_Device* dev, uint8_t mac[6]);

/**
 * @brief 设置设备工作 MAC 地址。
 *
 * NCM 在描述符声明地址设置能力且数据通路已停止时执行重配置；ECM 返回 NOT_SUPPORTED。
 * NCM 进入数据 alt 0，恢复本次 NTB/帧长约定、设置地址，再恢复传输备用设置才返回成功。
 * 本接口设置本次工作地址；应用重新配置所需过滤规则后主动 Start，原回调注册保留。
 * 设备重配置开始后失败，须显式注销、关闭并重新打开；地址及设备快照查询会失败，
 * GetMtu 保留原 Open 约定供诊断使用。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param mac 输入 6 字节 MAC 地址。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 或 mac 为空；
 *         {@link OH_NETWORK_DDK_NOT_SUPPORTED} 表示设备不支持地址设置。
 * @since 16
 */
int32_t OH_Network_SetMacAddr(Network_Device* dev, const uint8_t mac[6]);

/**
 * @brief 获取本次打开使用的 MTU，单位为字节。
 *
 * ECM/NCM 按已确认的完整帧长减去 14 字节基础以太网头计算。
 * NCM 有相应能力时在 Open 查询最大数据报长度；RNDIS 返回按设备 MTU 和发送容量确定的工作值。
 * ECM/NCM 重配置失败后，该值保留用于诊断，设备收发通过重新打开恢复。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param mtu 输出本次 MTU。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 或 mtu 为空。
 * @since 16
 */
int32_t OH_Network_GetMtu(Network_Device* dev, uint32_t* mtu);

/**
 * @brief 读取当前连接状态和设备通知监听状态。
 *
 * 本接口获取状态快照；持续推送通过 RegisterLinkCallback 订阅。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param info 输出组合状态，UNKNOWN 和 FAILED 均可作为查询成功的数据返回。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示查询成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 或 info 为空；
 *         {@link OH_NETWORK_DDK_NOT_SUPPORTED} 表示 ECM 没有通知端点。
 * @since 16
 */
int32_t OH_Network_GetLinkState(Network_Device* dev, Network_LinkStateInfo* info);

/**
 * @brief 注册或显式注销应用链路状态回调。
 *
 * ECM/NCM/RNDIS 交付初始快照、最新待交付变化或终结监听故障；重复注册返回 DEVICE_BUSY。
 * 两个回调同时为空表示注销，注销等待正在执行的交付完成，底层设备通知继续运行。
 * 订阅独立于 Start/Stop，正常 Close 前由应用显式注销。
 * 注册前准备好上下文，回调可能早于注册接口返回。回调外执行停止、注销和关闭。
 * 注销等待本地线程退出，远端结果未确认时再次注销。注册结果未确认也需显式注销。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param callback 链路状态回调，和错误回调同时为空时注销。
 * @param errorCallback 订阅终止错误回调，使用同一应用上下文。
 * @return {@link OH_NETWORK_DDK_INVALID_PARAMETER} 表示只有一个回调为空。
 * @param ctx 原样传给回调的应用上下文。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 为空。
 * @since 16
 */
int32_t OH_Network_RegisterLinkCallback(Network_Device* dev,
                                        NetworkLinkCallback callback,
                                        NetworkErrorCallback errorCallback,
                                        void* ctx);


/**
 * @brief 设置以太网包过滤位图。
 *
 * ECM/NCM/RNDIS 在 Open 后及运行中均可配置，服务使用应用提供的过滤位图。
 * ECM/NCM 使用支持的 SET_ETHERNET_PACKET_FILTER，RNDIS 映射到
 * OID_GEN_CURRENT_PACKET_FILTER；NCM 须声明相应能力。
 * 位图与组播地址表共同表达应用需要的接收范围。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param filterBitmap NETWORK_FILTER_* 标志的组合。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 为空；
 *         {@link OH_NETWORK_DDK_NOT_SUPPORTED} 表示不支持包过滤；
 *         {@link OH_NETWORK_DDK_IO_ERROR} 表示 USB 控制传输失败。
 * @since 16
 */
int32_t OH_Network_SetPacketFilter(Network_Device* dev, uint16_t filterBitmap);

/**
 * @brief 设置或清空组播 MAC 地址表。
 *
 * 仅在声明 NETWORK_CAP_MULTICAST_FILTER 时支持，受设备及接口列表容量约束。
 * ECM/NCM 使用 CDC 组播请求，RNDIS 使用相应组播 OID。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param macList 连续的 6 字节地址数组；count 为 0 时允许为空并清空列表。
 * @param count 地址条目数。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 为空；
 *         {@link OH_NETWORK_DDK_NOT_SUPPORTED} 表示不支持组播过滤；
 *         {@link OH_NETWORK_DDK_INVALID_PARAMETER} 表示非空列表长度与指针不合法。
 * @since 16
 */
int32_t OH_Network_SetMulticastFilter(Network_Device* dev, const uint8_t (*macList)[6], uint32_t count);

/**
 * @brief 设置本次 ECM/NCM 打开的发送结束模式。
 *
 * 未 Start 或 Stop 后设置；默认 PADDING，Stop 保留，Close 结束本次设置。
 * 本地保存的模式供后续 USB 发送结束处理使用；RNDIS 返回 NOT_SUPPORTED。
 * NCM 尾部填充计入 NTB 块长，ZLP 使用独立的零长度 USB 包。
 * @param dev 设备句柄。
 * @param mode 发送结束方式：补零字节或零长度包。
 */
int32_t OH_Network_SetTxTerminationMode(Network_Device* dev, Network_TxTerminationMode mode);

/**
 * @brief 提交一个完整以太网帧。
 *
 * ECM 等待完整 USB 写入及必要结束处理；NCM 复制帧并在接受成功后返回，随后异步聚合发送。
 * NCM 最多保留 256 个等待帧；队列满时返回 DEVICE_BUSY，bytesSent 为 0。
 * RNDIS 按帧封装并异步提交 USB，SUCCESS 表示 USB 已接受请求；名额满时返回 DEVICE_BUSY。
 * NCM/RNDIS 后台发送结果记录在统计和诊断中，对端接收结果由应用确认。
 * 连接快照为 UNKNOWN、DOWN 或监听故障时仍可提交帧，结果遵循对应协议的发送契约。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 已 Start 的设备句柄。
 * @param data 完整帧，包含目的 MAC、源 MAC、EtherType 和载荷。
 * @param length ECM/NCM/RNDIS 帧长包含以太网头、不含 FCS，范围为 14 到 maxFrameSize。
 * @param bytesSent ECM 完成或 NCM/RNDIS 接受的原始帧长；失败时为 0。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示按相应发送契约成功；
 *         {@link OH_NETWORK_DDK_INVALID_PARAMETER} 表示数据指针或长度不合法；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 为空；
 *         {@link OH_NETWORK_DDK_DEVICE_CLOSED} 表示未启动；
 *         {@link OH_NETWORK_DDK_IO_ERROR} 表示 USB 失败或写入、结束处理不完整。
 * @since 16
 */
int32_t OH_Network_Send(Network_Device* dev, const uint8_t* data, uint32_t length, uint32_t* bytesSent);

/**
 * @brief 注册或显式注销完整以太网帧接收回调。
 *
 * ECM/NCM/RNDIS 注册时建立服务端 USB 读取及客户端交付线程，最多保留 256 个等待帧。
 * 队列满时丢弃新帧并累计 rxDropped；Stop 休眠工作线程并保留注册。
 * 回调在客户端接收线程执行，数据只在本次回调有效，需要保留时须复制。
 * NCM 按 NTB 索引提取完整帧；RNDIS 按消息长度顺序提取帧，再逐帧交付。
 * 双空回调显式注销并等待在途回调返回；非空重复注册被拒绝，更换前先注销。
 * 注册前准备好上下文，回调可能早于注册接口返回。回调外执行停止、注销和关闭。
 * 注销等待本地线程退出，远端结果未确认时再次注销。注册结果未确认也需显式注销。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄；ECM/NCM/RNDIS 允许 Open 后、Start 前注册。
 * @param callback 接收函数，和错误回调同时为空时注销。
 * @param errorCallback 订阅终止错误回调，使用同一应用上下文。
 * @return {@link OH_NETWORK_DDK_INVALID_PARAMETER} 表示只有一个回调为空。
 * @param ctx 原样传给回调的应用上下文。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 为空；
 *         {@link OH_NETWORK_DDK_DEVICE_BUSY} 表示已有接收注册。
 * @since 16
 */
int32_t OH_Network_RegisterRxCallback(Network_Device* dev,
                                      NetworkRxCallback callback,
                                      NetworkErrorCallback errorCallback,
                                      void* ctx);


/**
 * @brief 获取本次打开期间的流量、错误与丢弃统计。
 *
 * ECM/NCM/RNDIS 返回服务端软件计数，跨 Start、Stop 和注销累计。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param stats 输出统计快照。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 或 stats 为空；
 *         {@link OH_NETWORK_DDK_NOT_SUPPORTED} 表示统计功能未启用。
 * @since 16
 */
int32_t OH_Network_GetStats(Network_Device* dev, NetworkStats* stats);

/**
 * @brief 获取服务最近记录的错误诊断。
 *
 * 记录保留至下一次操作错误更新；RNDIS 异步发送完成失败也更新记录。接收与通知故障分别通过统计和状态观察。
 * nativeError 保留相应操作记录的原始错误值，USB 传输记录 errno；本次结果以本次返回值为准。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param errorDetail 输出错误详情。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 或 errorDetail 为空。
 * @since 16
 */
int32_t OH_Network_GetLastError(Network_Device* dev, NetworkErrorDetail* errorDetail);

/**
 * @brief 透传应用指定的 USB 控制请求。
 *
 * 使用应用提供的请求字段及载荷执行 USB 控制传输，配置副作用由应用管理。
 * 允许无数据阶段，方向由 requestType 的 bit7 指定。
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev 设备句柄。
 * @param requestType USB bmRequestType，包含方向位。
 * @param request USB bRequest 请求码。
 * @param value USB wValue 参数。
 * @param index USB wIndex 参数。
 * @param data OUT 时为待发送数据，IN 时为接收缓冲。
 * @param dataLen OUT 时为发送字节数，IN 时为接收容量；无数据阶段时为 0。
 * @param bytesTransferred 输出实际传输字节数。
 * @return {@link OH_NETWORK_DDK_SUCCESS} 表示传输成功；
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} 表示 dev 为空；
 *         {@link OH_NETWORK_DDK_INVALID_PARAMETER} 表示超过 65535 字节或非零长度配空指针；
 *         {@link OH_NETWORK_DDK_IO_ERROR} 表示控制传输失败；
 *         {@link OH_NETWORK_DDK_TIMEOUT} 表示超时。
 * @since 16
 */
int32_t OH_Network_SendVendorRequest(Network_Device* dev,
                                     uint8_t requestType,
                                     uint8_t request,
                                     uint16_t value,
                                     uint16_t index,
                                     uint8_t* data,
                                     uint32_t dataLen,
                                     uint32_t* bytesTransferred);

#ifdef __cplusplus
}
#endif

#endif // NETWORK_DDK_API_H 头文件保护