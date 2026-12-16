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
 * @brief 定义 CDC-ECM、CDC-NCM 和 RNDIS 使用的 USB 网络 DDK 类型。
 * @since 16
 */

/**
 * @file network_ddk_types.h
 * @brief 定义协议、能力、过滤、设备信息、统计、错误和应用回调类型。
 * @kit DriverDevelopmentKit
 * @library libnetwork_ddk.z.so
 * @syscap SystemCapability.Driver.Network.Extension
 * @since 16
 */

#ifndef NETWORK_DDK_TYPES_H
#define NETWORK_DDK_TYPES_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 定义 Network DDK 公开错误码。
 * @since 16
 */
typedef enum {
    /** @error 操作成功。 */
    OH_NETWORK_DDK_SUCCESS = 0,
    /** @error 没有访问权限。 */
    OH_NETWORK_DDK_NO_PERM = 31900014,
    /** @error 参数不合法。 */
    OH_NETWORK_DDK_INVALID_PARAMETER = 401,
    /** @error 模块初始化失败或尚未初始化。 */
    OH_NETWORK_DDK_INIT_ERROR = 31900001,
    /** @error 操作类别不合法。 */
    OH_NETWORK_DDK_INVALID_OPERATION = 31900002,
    /** @error 设备输入输出失败。 */
    OH_NETWORK_DDK_IO_ERROR = 31900003,
    /** @error 传输超时。 */
    OH_NETWORK_DDK_TIMEOUT = 31900004,
    /** @error 内存分配或使用失败。 */
    OH_NETWORK_DDK_MEMORY_ERROR = 31900005,
    /** @error 与 DDK 服务通信失败。 */
    OH_NETWORK_DDK_SERVICE_ERROR = 31900006,
    /** @error 设备或句柄不存在。 */
    OH_NETWORK_DDK_DEVICE_NOT_FOUND = 31900007,
    /** @error 设备或操作不受支持。 */
    OH_NETWORK_DDK_NOT_SUPPORTED = 31900008,
    /** @error USB 设备通信断开。 */
    OH_NETWORK_DDK_DISCONNECTED = 31900009,
    /** @error 以太网链路断开。 */
    OH_NETWORK_DDK_LINK_DOWN = 31900010,
    /** @error 设备已关闭或尚未启动。 */
    OH_NETWORK_DDK_DEVICE_CLOSED = 31900011,
    /** @error 协议准备或消息结构错误。 */
    OH_NETWORK_DDK_PROTOCOL_ERROR = 31900012,
    /** @error 设备、订阅或发送容量已占用。 */
    OH_NETWORK_DDK_DEVICE_BUSY = 31900013,
} NetworkDdkErrCode;

/**
 * @brief USB 网络协议类型，在 Open 期间识别。
 *
 * CDC-ECM 为以太网控制模型，CDC-NCM 为支持 NTB 的网络控制模型；
 * RNDIS 为远程 NDIS 协议，枚举值表示 Open 识别的网络功能。
 */
typedef enum {
    NETWORK_PROTO_CDC_ECM = 0,
    NETWORK_PROTO_CDC_NCM = 1,
    NETWORK_PROTO_RNDIS = 2,
    NETWORK_PROTO_UNKNOWN = 0xFF,
} Network_Protocol;


/** 设备工作 MAC 地址设置能力。 */
#define NETWORK_CAP_SET_MAC_ADDR (1U << 0)

/** 支持组播地址表配置，ECM/NCM 对应 SET_ETHERNET_MULTICAST_FILTERS。 */
#define NETWORK_CAP_MULTICAST_FILTER (1U << 1)

/** 支持包过滤配置，ECM/NCM 对应 SET_ETHERNET_PACKET_FILTER。 */
#define NETWORK_CAP_PACKET_FILTER (1U << 2)

/** 支持服务端软件统计。 */
#define NETWORK_CAP_STATS (1U << 3)

/** NTB32 扩展能力编码；当前 NCM 使用 NTB16。 */
#define NETWORK_CAP_NCM_NTB32 (1U << 4)

/** 预留的 MTU 设置能力编码。 */
#define NETWORK_CAP_SET_MTU (1U << 6)


/** 混杂模式，接收各种目的 MAC 地址的帧。 */
#define NETWORK_FILTER_PROMISCUOUS 0x0001

/** 接收全部组播帧。 */
#define NETWORK_FILTER_ALL_MULTICAST 0x0002

/** 接收目的地址为设备当前 MAC 的单播帧。 */
#define NETWORK_FILTER_DIRECTED 0x0004

/** 接收广播帧。 */
#define NETWORK_FILTER_BROADCAST 0x0008

/** 按组播地址表选择接收的组播帧。 */
#define NETWORK_FILTER_MULTICAST 0x0010


/**
 * @brief 不透明设备句柄，由 OH_Network_Open 创建、OH_Network_Close 释放。
 * 句柄由客户端实现分配和释放，应用通过公开接口使用。
 */
typedef struct Network_Device Network_Device;


/**
 * @brief 本次设备身份及当前已确认属性的快照。
 * Open 后有效，成功 SetMacAddr 更新 MAC，其他已确定属性保持。
 * NCM 重配置失败后须重新打开才能再次取得有效聚合快照。
 */
typedef struct {
    uint16_t vid;              /**< USB 厂商编号。 */
    uint16_t pid;              /**< USB 产品编号。 */
    uint8_t mac[6];            /**< 当前已确认的设备工作 MAC。 */
    uint8_t controlInterface;  /**< 控制接口号。 */
    uint8_t dataInterface;     /**< 数据接口号。 */
    uint32_t maxFrameSize;     /**< 完整以太网帧上限，包含基础头、不含 FCS，单位为字节。 */
    uint32_t maxSegmentSize;   /**< 基础无 VLAN 封装下的 MTU，单位为字节。 */
    Network_Protocol protocol; /**< Open 识别的协议类型。 */
    uint32_t capabilities;     /**< NETWORK_CAP_* 能力位图。 */
} NetworkDeviceInfo;


/**
 * @brief 设备报告的以太网连接状态，与 USB 设备是否在线分别表达。
 */
typedef enum {
    NETWORK_LINK_DOWN = 0,    /**< 设备已报告链路断开。 */
    NETWORK_LINK_UNKNOWN = 2, /**< 当前没有可确认的连接状态。 */
    NETWORK_LINK_UP = 1,      /**< 设备已报告链路连接。 */
} Network_LinkState;


/**
 * @brief 流量、错误和丢弃计数，在 Open 成功后可查询。
 * ECM/NCM/RNDIS 按一次 Open 累计，跨 Start/Stop 保留计数。
 * NCM/RNDIS 按实际 USB 完成的以太网帧累计发送成功计数。
 */
typedef struct {
    uint64_t rxBytes;   /**< 累计接收帧字节数，包含以太网头。 */
    uint64_t txBytes;   /**< 累计实际发送的原始以太网帧字节数。 */
    uint64_t rxPackets; /**< 累计接收帧数。 */
    uint64_t txPackets; /**< 累计实际发送完成的帧数。 */
    uint64_t rxErrors;  /**< USB 接收、分配及基础帧头长度错误次数。 */
    uint64_t txErrors;  /**< 实际 USB 发送失败、超时或短写次数。 */
    uint64_t rxDropped; /**< 接收等待队列满时丢弃的新帧数。 */
    uint64_t txDropped; /**< 异步发送已接受后舍弃的帧数；同步 ECM 为 0。 */
} NetworkStats;


/**
 * @brief 最近一次已记录错误的诊断，保留至下一次记录覆盖。
 */
typedef struct {
    int32_t errorCode;         /**< 公开错误码 OH_NETWORK_DDK_*。 */
    int32_t nativeError;       /**< 相应操作记录的原始错误值；USB 传输路径保留 errno。 */
    char description[256];     /**< 可读错误诊断文本。 */
    Network_Protocol protocol; /**< 发生错误时的协议。 */
    uint8_t reserved[64];      /**< 保留扩展字段。 */
} NetworkErrorDetail;


/** 已注册的接收线程发生终止错误时通知应用，应用在其他线程显式注销。 */
typedef void (*NetworkErrorCallback)(void* ctx, int32_t errorCode);

/**
 * @brief 完整以太网帧接收回调。
 *
 * 在客户端接收线程执行，数据仅在本次调用有效；需保留时自行复制。
 * ECM/NCM 的 USB 接收与应用交付分离。
 * @param ctx 注册时提供的应用上下文。
 * @param data 完整帧，含目的 MAC、源 MAC、EtherType 和载荷。
 * @param length 含以太网头、不含 FCS 的帧长，单位为字节。
 */
typedef void (*NetworkRxCallback)(void* ctx, const uint8_t* data, uint32_t length);

/** 设备通知监听状态，独立于主机帧收发的 Start/Stop。 */
typedef enum {
    // 设备通知监听仍有效，连接结论可能尚未知。
    NETWORK_LINK_MONITOR_RUNNING = 0,
    // 本次监听已失效，当前没有自动重建。
    NETWORK_LINK_MONITOR_FAILED = 1,
} Network_LinkMonitorState;

typedef struct {
    // 设备连接结论，与监听是否运行分别表达。
    Network_LinkState linkState;
    // 取得连接结论所依赖的通知监听状态。
    Network_LinkMonitorState monitorState;
} Network_LinkStateInfo;

typedef enum {
    // 初始状态或最新待交付的连接状态变化。
    NETWORK_LINK_EVENT_STATE = 0,
    // 监听终结故障，优先于尚未开始的普通状态交付。
    NETWORK_LINK_EVENT_MONITOR_FAILED = 1,
} Network_LinkEventType;

/**
 * @brief 应用链路订阅回调，交付初始状态、最新待交付变化或终结监听故障。
 * 快照在本次调用内有效，需延后使用时复制所需字段。
 * @param ctx 注册时提供的应用上下文。
 * @param eventType 状态事件或监听故障事件。
 * @param info 连接与监听的只读组合快照。
 */
typedef void (*NetworkLinkCallback)(void* ctx, Network_LinkEventType eventType, const Network_LinkStateInfo* info);

typedef enum {
    // 整 USB 包长边界时按协议布局补零字节，默认使用此方式。
    NETWORK_TX_TERMINATION_PADDING = 0,
    // 以零长度 USB 包表达发送结束。
    NETWORK_TX_TERMINATION_ZLP = 1,
} Network_TxTerminationMode;


#ifdef __cplusplus
}
#endif

#endif // NETWORK_DDK_TYPES_H 头文件保护