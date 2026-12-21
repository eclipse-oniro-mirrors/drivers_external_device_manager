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
 * @brief Provides USB network DDK interfaces for CDC-ECM, CDC-NCM, and RNDIS.
 *
 * Applications exchange complete Ethernet frames. Open prepares ECM/NCM protocols; Start/Stop control host transfers.
 * The DDK manages USB protocols and resources. Upper layers provide IP, DHCP, and application logic.
 * @since 26.1.0
 */

/**
 * @file network_ddk_api.h
 * @brief Declares public USB network DDK interfaces.
 * @kit DriverDevelopmentKit
 * @library libnetwork_ddk.z.so
 * @syscap SystemCapability.Driver.Network.Extension
 * @since 26.1.0
 */

#ifndef NETWORK_DDK_API_H
#define NETWORK_DDK_API_H

#include "network_ddk_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initializes the Network DDK service connection.
 *
 * Creates a service proxy and death recipient for subsequent device access.
 * This function must succeed before calling other interfaces.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_INIT_ERROR} Initialization failed.
 * @since 26.1.0
 */
int32_t OH_Network_Init(void);

/**
 * @brief Releases the current DDK service connection.
 *
 * Finish application work, explicitly unregister callbacks, and close devices before releasing the connection.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_INIT_ERROR} The module has not been initialized.
 * @since 26.1.0
 */
int32_t OH_Network_Release(void);

/**
 * @brief Opens a USB network device by its identifier.
 *
 * Identifies the active configuration, parses functions and endpoints, and obtains device access resources.
 * ECM/NCM prepare the protocol and activate the data alternate setting; device monitoring starts when supported.
 * NCM uses NTB16 without CRC and prepares transmit resources. The host data path is initially stopped.
 * RNDIS initializes the protocol and queries its current address and capacities. Call Start to enable transfers.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param deviceId USB bus number in the upper 32 bits and device address in the lower 32 bits. Convert the driver-extension binding ID once.
 * @param dev Output device handle; release it using OH_Network_Close.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} The output pointer is null or the device does not exist.
 *         {@link OH_NETWORK_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link OH_NETWORK_DDK_DEVICE_BUSY} The device is occupied.
 *         {@link OH_NETWORK_DDK_IO_ERROR} Device access failed.
 *         {@link OH_NETWORK_DDK_MEMORY_ERROR} Memory allocation failed.
 * @since 26.1.0
 */
int32_t OH_Network_Open(uint64_t deviceId, Network_Device** dev);

/**
 * @brief Closes the device and releases resources held by this Open session.
 *
 * Finish pending operations and explicitly unregister receive and link callbacks first.
 * Stops device notifications and releases interfaces and descriptors; retains the handle for retry if cleanup is incomplete.
 * Clears *dev after device resources have been reclaimed successfully.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Address of the device handle; dev and *dev must both be non-null.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} The handle pointer is invalid.
 * @since 26.1.0
 */
int32_t OH_Network_Close(Network_Device** dev);

/**
 * @brief Starts host network data transmission and reception.
 *
 * Open prepares ECM/NCM/RNDIS protocols; Start enables host transfers.
 * Device notification monitoring is independent of Start/Stop. Applications explicitly configure packet filters.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Opened device handle.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} The handle is null.
 *         {@link OH_NETWORK_DDK_DEVICE_CLOSED} The device is not open.
 *         {@link OH_NETWORK_DDK_PROTOCOL_ERROR} Protocol preparation failed.
 *         {@link OH_NETWORK_DDK_IO_ERROR} USB operation failed.
 * @since 26.1.0
 */
int32_t OH_Network_Start(Network_Device* dev);

/**
 * @brief Stops host data transfers while retaining the device handle.
 *
 * ECM/NCM/RNDIS wait for current reception and delivery, clear queued frames, and suspend the worker thread.
 * NCM rejects new sends, discards frames not yet submitted, and waits for the current bounded USB write.
 * Retains callback registration, data alternate setting, statistics, and device notifications for a subsequent Start.
 * RNDIS cancels pending sends and waits for USB completion; incomplete cleanup retains the stopping state for retry.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} The handle is null.
 * @since 26.1.0
 */
int32_t OH_Network_Stop(Network_Device* dev);

/**
 * @brief Retrieves the protocol identified by Open.
 *
 * Returns the network protocol identified in the active configuration.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param protocol Output protocol type.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev or protocol is null.
 * @since 26.1.0
 */
int32_t OH_Network_GetProtocol(Network_Device* dev, Network_Protocol* protocol);

/**
 * @brief Retrieves device identity and currently confirmed properties.
 *
 * Includes VID/PID, MAC, interfaces, maximum frame size, MTU, protocol, and capability flags.
 * A successful NCM MAC change updates the address. Failed device reconfiguration causes this query to fail.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param info Output device information.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev or info is null.
 * @since 26.1.0
 */
int32_t OH_Network_GetDeviceInfo(Network_Device* dev, NetworkDeviceInfo* info);

/**
 * @brief Retrieves capabilities supported by the device and current implementation.
 *
 * Returns NETWORK_CAP_* flags. Check the corresponding flag before using an optional operation.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param capFlags Output capability bitmap.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev or capFlags is null.
 * @since 26.1.0
 */
int32_t OH_Network_GetCapabilities(Network_Device* dev, uint32_t* capFlags);

/**
 * @brief Retrieves the device's currently confirmed MAC address.
 *
 * ECM decodes the USB string referenced by iMACAddress.
 * NCM returns its most recently confirmed working address, updated after successful SetMacAddr.
 * Reopen NCM after failed reconfiguration. Other protocols retain their respective address sources.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param mac Output six-byte MAC address.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev or mac is null.
 * @since 26.1.0
 */
int32_t OH_Network_GetMacAddr(Network_Device* dev, uint8_t mac[6]);

/**
 * @brief Sets the device's working MAC address.
 *
 * NCM requires descriptor-declared address-setting capability and a stopped data path. ECM returns NOT_SUPPORTED.
 * NCM selects data alt 0, restores NTB/frame-size agreements, sets the address, then restores the transfer setting.
 * Sets the working address for this session. Reconfigure packet filters and explicitly Start; callbacks remain registered.
 * If reconfiguration fails after starting, explicitly unregister, close, and reopen; address and device snapshot queries fail.
 * GetMtu retains the original Open agreement for diagnostics.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param mac Input six-byte MAC address.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev or mac is null.
 *         {@link OH_NETWORK_DDK_NOT_SUPPORTED} The device does not support address setting.
 * @since 26.1.0
 */
int32_t OH_Network_SetMacAddr(Network_Device* dev, const uint8_t mac[6]);

/**
 * @brief Retrieves the session MTU in bytes.
 *
 * For ECM/NCM, subtracts the 14-byte base Ethernet header from the confirmed complete frame size.
 * NCM queries maximum datagram size at Open when supported. RNDIS derives its working value from device MTU and transmit capacity.
 * Retains this value for diagnostics after failed ECM/NCM reconfiguration; reopen to restore transfers.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param mtu Output session MTU.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev or mtu is null.
 * @since 26.1.0
 */
int32_t OH_Network_GetMtu(Network_Device* dev, uint32_t* mtu);

/**
 * @brief Reads current link and device-notification monitoring states.
 *
 * Retrieves a snapshot. Subscribe using RegisterLinkCallback for continuing updates.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param info Output combined state. UNKNOWN and FAILED are valid data in a successful query.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The query succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev or info is null.
 *         {@link OH_NETWORK_DDK_NOT_SUPPORTED} The ECM device has no notification endpoint.
 * @since 26.1.0
 */
int32_t OH_Network_GetLinkState(Network_Device* dev, Network_LinkStateInfo* info);

/**
 * @brief Registers or explicitly unregisters a link-state callback.
 *
 * Delivers the initial snapshot, latest pending change, or terminal monitoring failure. Repeated registration returns DEVICE_BUSY.
 * Two null callbacks unregister and wait for active delivery; underlying device notification monitoring continues.
 * The subscription is independent of Start/Stop. Explicitly unregister before normal Close.
 * Prepare the context before registration; callbacks may run before registration returns. Stop, unregister, and close outside callbacks.
 * Unregistration waits for the local thread. Retry if the remote result is uncertain, including an uncertain registration result.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param callback Link callback; NULL together with errorCallback to unregister.
 * @param errorCallback Terminal subscription-error callback using the same context.
 * @return {@link OH_NETWORK_DDK_INVALID_PARAMETER} Exactly one callback is null.
 * @param ctx Application context passed unchanged to callbacks.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev is null.
 *         {@link OH_NETWORK_DDK_MEMORY_ERROR} Explicit allocation or worker creation failed due to insufficient memory.
 *         {@link OH_NETWORK_DDK_IO_ERROR} The local worker thread could not be created.
 * @since 26.1.0
 */
int32_t OH_Network_RegisterLinkCallback(Network_Device* dev,
                                        NetworkLinkCallback callback,
                                        NetworkErrorCallback errorCallback,
                                        void* ctx);

/**
 * @brief Sets Ethernet packet-filter flags.
 *
 * ECM/NCM/RNDIS accept the application's filter bitmap after Open and while running.
 * ECM/NCM use SET_ETHERNET_PACKET_FILTER when supported; RNDIS maps the flags to
 * OID_GEN_CURRENT_PACKET_FILTER. NCM must declare the corresponding capability.
 * The bitmap and multicast address table jointly define the desired receive scope.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param filterBitmap Combination of NETWORK_FILTER_* flags.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev is null.
 *         {@link OH_NETWORK_DDK_NOT_SUPPORTED} Packet filtering is not supported.
 *         {@link OH_NETWORK_DDK_IO_ERROR} USB control transfer failed.
 * @since 26.1.0
 */
int32_t OH_Network_SetPacketFilter(Network_Device* dev, uint16_t filterBitmap);

/**
 * @brief Sets or clears the multicast MAC address table.
 *
 * Requires NETWORK_CAP_MULTICAST_FILTER and is limited by device and interface list capacities.
 * ECM/NCM use the CDC multicast request; RNDIS uses the corresponding multicast OID.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param macList Contiguous six-byte addresses; may be NULL when count is zero to clear the table.
 * @param count Number of address entries.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev is null.
 *         {@link OH_NETWORK_DDK_NOT_SUPPORTED} Multicast filtering is not supported.
 *         {@link OH_NETWORK_DDK_INVALID_PARAMETER} The nonempty list length or pointer is invalid.
 * @since 26.1.0
 */
int32_t OH_Network_SetMulticastFilter(Network_Device* dev, const uint8_t (*macList)[6], uint32_t count);

/**
 * @brief Sets transmit termination mode for the current ECM/NCM session.
 *
 * Set before Start or after Stop. Defaults to PADDING; Stop retains the setting and Close ends it.
 * The local mode controls subsequent USB transmit termination. RNDIS returns NOT_SUPPORTED.
 * NCM includes tail padding in NTB block length. ZLP uses a separate zero-length USB packet.
 * @param dev Device handle.
 * @param mode Transmit termination mode: zero-byte padding or zero-length packet.
 */
int32_t OH_Network_SetTxTerminationMode(Network_Device* dev, Network_TxTerminationMode mode);

/**
 * @brief Submits one complete Ethernet frame.
 *
 * ECM waits for the complete USB write and termination; NCM copies accepted frames for later asynchronous aggregation.
 * NCM queues at most 256 frames. A full queue returns DEVICE_BUSY and bytesSent == 0.
 * RNDIS encapsulates and submits frames asynchronously. SUCCESS means USB accepted the request; a full slot pool returns DEVICE_BUSY.
 * NCM/RNDIS record background transmit results in statistics and diagnostics. The application confirms peer reception.
 * Frames may be submitted with UNKNOWN/DOWN link or failed monitoring; the corresponding protocol's send contract applies.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle successfully started using Start.
 * @param data Complete frame containing destination MAC, source MAC, EtherType, and payload.
 * @param length Frame length including Ethernet header and excluding FCS, from 14 through maxFrameSize.
 * @param bytesSent Original frame length completed by ECM or accepted by NCM/RNDIS; zero on failure.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The corresponding protocol's send contract succeeded.
 *         {@link OH_NETWORK_DDK_INVALID_PARAMETER} Invalid data pointer or length.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev is null.
 *         {@link OH_NETWORK_DDK_DEVICE_CLOSED} The device has not been started.
 *         {@link OH_NETWORK_DDK_IO_ERROR} USB failed or write/termination was incomplete.
 * @since 26.1.0
 */
int32_t OH_Network_Send(Network_Device* dev, const uint8_t* data, uint32_t length, uint32_t* bytesSent);

/**
 * @brief Registers or explicitly unregisters a complete Ethernet frame receive callback.
 *
 * Registration prepares service USB reads and a client delivery thread; at most 256 frames are queued.
 * A full queue drops new frames and increments rxDropped. Stop suspends workers and retains registration.
 * Callbacks run on the client receive thread. Data is valid only during the callback; copy it if needed later.
 * NCM extracts complete frames by NTB indexes; RNDIS extracts frames by message lengths, then delivers each frame.
 * Two null callbacks explicitly unregister and wait for active callbacks. Unregister before replacing an existing callback.
 * Prepare the context before registration; callbacks may run before registration returns. Stop, unregister, and close outside callbacks.
 * Unregistration waits for the local thread. Retry if the remote result is uncertain, including an uncertain registration result.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle; registration is allowed after Open and before Start for ECM/NCM/RNDIS.
 * @param callback Receive callback; NULL together with errorCallback to unregister.
 * @param errorCallback Terminal subscription-error callback using the same context.
 * @return {@link OH_NETWORK_DDK_INVALID_PARAMETER} Exactly one callback is null.
 * @param ctx Application context passed unchanged to callbacks.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev is null.
 *         {@link OH_NETWORK_DDK_DEVICE_BUSY} A receive callback is already registered.
 *         {@link OH_NETWORK_DDK_MEMORY_ERROR} Explicit allocation or worker creation failed due to insufficient memory.
 *         {@link OH_NETWORK_DDK_IO_ERROR} The local worker thread could not be created.
 * @since 26.1.0
 */
int32_t OH_Network_RegisterRxCallback(Network_Device* dev,
                                      NetworkRxCallback callback,
                                      NetworkErrorCallback errorCallback,
                                      void* ctx);

/**
 * @brief Retrieves traffic, error, and drop statistics for the current Open session.
 *
 * Returns service software counters accumulated across Start, Stop, and unregistration.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param stats Output statistics snapshot.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev or stats is null.
 *         {@link OH_NETWORK_DDK_NOT_SUPPORTED} Statistics are not enabled.
 * @since 26.1.0
 */
int32_t OH_Network_GetStats(Network_Device* dev, NetworkStats* stats);

/**
 * @brief Retrieves the service's most recently recorded error diagnostics.
 *
 * Retained until another operation records an error. Failed asynchronous RNDIS completion also updates it; receive/notification failures are observed through statistics and states.
 * nativeError preserves the operation's original error, including errno for USB transfers. Use the current return value for the current result.
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param errorDetail Output error details.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The operation succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev or errorDetail is null.
 * @since 26.1.0
 */
int32_t OH_Network_GetLastError(Network_Device* dev, NetworkErrorDetail* errorDetail);

/**
 * @brief Sends a vendor-specific USB control request specified by the application.
 *
 * Uses the supplied vendor request fields and payload.
 * A data stage is optional. Bit 7 of requestType selects direction.
 * Only (requestType & 0x60) == 0x40 is accepted. Standard, class, and reserved request types return
 * OH_NETWORK_DDK_INVALID_PARAMETER. Direction and recipient are retained.
 *
 * @permission ohos.permission.ACCESS_DDK_NETWORK
 * @param dev Device handle.
 * @param requestType USB bmRequestType, including the direction bit.
 * @param request USB bRequest code.
 * @param value USB wValue parameter.
 * @param index USB wIndex parameter.
 * @param data OUT data to send or IN reception buffer.
 * @param dataLen OUT byte length or IN buffer capacity; zero for no data stage.
 * @param bytesTransferred Output actual transferred byte count.
 * @return {@link OH_NETWORK_DDK_SUCCESS} The transfer succeeded.
 *         {@link OH_NETWORK_DDK_DEVICE_NOT_FOUND} dev is null.
 *         {@link OH_NETWORK_DDK_INVALID_PARAMETER} Length exceeds 65535 bytes or a nonzero length is paired with a null pointer.
 *         {@link OH_NETWORK_DDK_IO_ERROR} Control transfer failed.
 *         {@link OH_NETWORK_DDK_TIMEOUT} The transfer timed out.
 * @since 26.1.0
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

#endif // NETWORK_DDK_API_H