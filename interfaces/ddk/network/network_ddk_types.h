/*
 * Copyright (C) 2026 HiHope Open Source Organization.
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
 * @brief Defines USB network DDK types for CDC-ECM, CDC-NCM, and RNDIS.
 * @since 26.1.0
 */

/**
 * @file network_ddk_types.h
 * @brief Defines protocol, capability, filter, identity, statistics, error, and callback types.
 * @kit DriverDevelopmentKit
 * @library libnetwork_ddk.z.so
 * @syscap SystemCapability.Driver.Network.Extension
 * @since 26.1.0
 */

#ifndef NETWORK_DDK_TYPES_H
#define NETWORK_DDK_TYPES_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Defines public Network DDK error codes.
 * @since 26.1.0
 */
typedef enum {
    /** @error The operation succeeded. */
    OH_NETWORK_DDK_SUCCESS = 0,
    /** @error Permission denied. */
    OH_NETWORK_DDK_NO_PERM = 31900014,
    /** @error Invalid arguments. */
    OH_NETWORK_DDK_INVALID_PARAMETER = 401,
    /** @error Module initialization failed or has not been performed. */
    OH_NETWORK_DDK_INIT_ERROR = 31900001,
    /** @error Invalid operation category. */
    OH_NETWORK_DDK_INVALID_OPERATION = 31900002,
    /** @error Device I/O failed. */
    OH_NETWORK_DDK_IO_ERROR = 31900003,
    /** @error Transfer timed out. */
    OH_NETWORK_DDK_TIMEOUT = 31900004,
    /** @error Memory allocation or use failed. */
    OH_NETWORK_DDK_MEMORY_ERROR = 31900005,
    /** @error Communication with the DDK service failed. */
    OH_NETWORK_DDK_SERVICE_ERROR = 31900006,
    /** @error The device or handle does not exist. */
    OH_NETWORK_DDK_DEVICE_NOT_FOUND = 31900007,
    /** @error The device or operation is not supported. */
    OH_NETWORK_DDK_NOT_SUPPORTED = 31900008,
    /** @error USB device communication disconnected. */
    OH_NETWORK_DDK_DISCONNECTED = 31900009,
    /** @error Ethernet link is down. */
    OH_NETWORK_DDK_LINK_DOWN = 31900010,
    /** @error The device is closed or has not been started. */
    OH_NETWORK_DDK_DEVICE_CLOSED = 31900011,
    /** @error Protocol preparation failed or a message is malformed. */
    OH_NETWORK_DDK_PROTOCOL_ERROR = 31900012,
    /** @error Device, subscription, or transmit capacity is occupied. */
    OH_NETWORK_DDK_DEVICE_BUSY = 31900013,
} NetworkDdkErrCode;

/**
 * @brief USB network protocol identified during Open.
 *
 * CDC-ECM is the Ethernet Control Model; CDC-NCM is the Network Control Model with NTB support.
 * RNDIS is Remote NDIS. Values identify the network function discovered by Open.
 */
typedef enum {
    NETWORK_PROTO_CDC_ECM = 0,
    NETWORK_PROTO_CDC_NCM = 1,
    NETWORK_PROTO_RNDIS = 2,
    NETWORK_PROTO_UNKNOWN = 0xFF,
} Network_Protocol;


/** Supports setting the device's working MAC address. */
#define NETWORK_CAP_SET_MAC_ADDR (1U << 0)

/** Supports multicast address tables; ECM/NCM use SET_ETHERNET_MULTICAST_FILTERS. */
#define NETWORK_CAP_MULTICAST_FILTER (1U << 1)

/** Supports packet filters; ECM/NCM use SET_ETHERNET_PACKET_FILTER. */
#define NETWORK_CAP_PACKET_FILTER (1U << 2)

/** Supports service software statistics. */
#define NETWORK_CAP_STATS (1U << 3)

/** NTB32 extension capability code; current NCM uses NTB16. */
#define NETWORK_CAP_NCM_NTB32 (1U << 4)

/** Reserved MTU-setting capability code. */
#define NETWORK_CAP_SET_MTU (1U << 6)


/** Promiscuous mode accepts all destination MAC addresses. */
#define NETWORK_FILTER_PROMISCUOUS 0x0001

/** Accepts all multicast frames. */
#define NETWORK_FILTER_ALL_MULTICAST 0x0002

/** Accepts unicast frames addressed to the device's current MAC. */
#define NETWORK_FILTER_DIRECTED 0x0004

/** Accepts broadcast frames. */
#define NETWORK_FILTER_BROADCAST 0x0008

/** Accepts multicast frames selected by the multicast address table. */
#define NETWORK_FILTER_MULTICAST 0x0010


/**
 * @brief Opaque handle created by OH_Network_Open and released by OH_Network_Close.
 * The client allocates and releases the handle. Applications access it through public APIs.
 */
typedef struct Network_Device Network_Device;


/**
 * @brief Snapshot of device identity and currently confirmed properties.
 * Valid after Open. Successful SetMacAddr updates the MAC; other confirmed properties are retained.
 * Reopen after failed NCM reconfiguration to obtain a valid combined snapshot again.
 */
typedef struct {
    uint16_t vid;              /**< USB vendor ID. */
    uint16_t pid;              /**< USB product ID. */
    uint8_t mac[6];            /**< Currently confirmed working MAC address. */
    uint8_t controlInterface;  /**< Control interface number. */
    uint8_t dataInterface;     /**< Data interface number. */
    uint32_t maxFrameSize;     /**< Maximum complete Ethernet frame size in bytes, including base header and excluding FCS. */
    uint32_t maxSegmentSize;   /**< MTU in bytes for base Ethernet encapsulation without VLAN. */
    Network_Protocol protocol; /**< Protocol identified by Open. */
    uint32_t capabilities;     /**< NETWORK_CAP_* capability bitmap. */
} NetworkDeviceInfo;


/**
 * @brief Device-reported Ethernet link state, separate from USB device presence.
 */
typedef enum {
    NETWORK_LINK_DOWN = 0,    /**< The device reported link down. */
    NETWORK_LINK_UNKNOWN = 2, /**< No confirmed link state is currently available. */
    NETWORK_LINK_UP = 1,      /**< The device reported link up. */
} Network_LinkState;


/**
 * @brief Traffic, error, and drop counters available after successful Open.
 * Accumulated for one Open session and retained across Start/Stop.
 * NCM/RNDIS count successful transmission after USB completes the Ethernet frames.
 */
typedef struct {
    uint64_t rxBytes;   /**< Received frame bytes, including Ethernet headers. */
    uint64_t txBytes;   /**< Original Ethernet frame bytes actually transmitted. */
    uint64_t rxPackets; /**< Received frame count. */
    uint64_t txPackets; /**< Frame count whose transmission actually completed. */
    uint64_t rxErrors;  /**< USB reception, allocation, and minimum frame-header-length errors. */
    uint64_t txErrors;  /**< Actual USB transmit failures, timeouts, or short writes. */
    uint64_t rxDropped; /**< New frames dropped because the receive queue was full. */
    uint64_t txDropped; /**< Accepted asynchronous frames later discarded; zero for synchronous ECM. */
} NetworkStats;


/**
 * @brief Most recently recorded error diagnostics, retained until overwritten.
 */
typedef struct {
    int32_t errorCode;         /**< Public OH_NETWORK_DDK_* error code. */
    int32_t nativeError;       /**< Original error for the operation, including errno on USB transfer paths. */
    char description[256];     /**< Human-readable error diagnostics. */
    Network_Protocol protocol; /**< Protocol in use when the error occurred. */
    uint8_t reserved[64];      /**< Reserved extension fields. */
} NetworkErrorDetail;


/** Reports terminal receive-thread errors; applications explicitly unregister from another thread. */
typedef void (*NetworkErrorCallback)(void* ctx, int32_t errorCode);

/**
 * @brief Complete Ethernet frame receive callback.
 *
 * Runs on the client receive thread. Data is valid only during this invocation; copy it if needed later.
 * ECM/NCM separate USB reception from application delivery.
 * @param ctx Application context supplied at registration.
 * @param data Complete frame containing destination MAC, source MAC, EtherType, and payload.
 * @param length Frame length in bytes, including Ethernet header and excluding FCS.
 */
typedef void (*NetworkRxCallback)(void* ctx, const uint8_t* data, uint32_t length);

/** Device notification monitoring state, independent of host frame Start/Stop. */
typedef enum {
    // Notification monitoring remains active; the link state may still be unknown.
    NETWORK_LINK_MONITOR_RUNNING = 0,
    // This monitoring session has failed; no automatic rebuild is performed.
    NETWORK_LINK_MONITOR_FAILED = 1,
} Network_LinkMonitorState;

typedef struct {
    // Device link state, separate from monitoring activity.
    Network_LinkState linkState;
    // Notification monitoring state used to obtain the link state.
    Network_LinkMonitorState monitorState;
} Network_LinkStateInfo;

typedef enum {
    // Initial state or the latest pending link-state change.
    NETWORK_LINK_EVENT_STATE = 0,
    // Terminal monitoring failure, delivered before ordinary state updates not yet started.
    NETWORK_LINK_EVENT_MONITOR_FAILED = 1,
} Network_LinkEventType;

/**
 * @brief Application link callback reporting initial state, latest pending change, or terminal monitoring failure.
 * The snapshot is valid only during this invocation. Copy fields needed later.
 * @param ctx Application context supplied at registration.
 * @param eventType State-update or monitoring-failure event.
 * @param info Read-only combined link and monitoring snapshot.
 */
typedef void (*NetworkLinkCallback)(void* ctx, Network_LinkEventType eventType, const Network_LinkStateInfo* info);

typedef enum {
    // Adds protocol-defined zero-byte padding at an exact USB packet boundary; the default mode.
    NETWORK_TX_TERMINATION_PADDING = 0,
    // Uses a zero-length USB packet to terminate transmission.
    NETWORK_TX_TERMINATION_ZLP = 1,
} Network_TxTerminationMode;


#ifdef __cplusplus
}
#endif

#endif // NETWORK_DDK_TYPES_H