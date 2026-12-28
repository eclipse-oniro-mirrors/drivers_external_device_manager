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
 * @addtogroup BlockStorageDDK
 * @{
 *
 * @brief USB block storage abstraction layer — LBA-level block read/write, capacity inquiry, and security protocols for
 * applications.
 *
 * The underlying layer communicates with the kernel sg driver via /dev/sg* nodes + SG_IO ioctl, without depending on
 * libusb. Does not perform mount()/umount(); mounting capability is proxied by the system StorageDaemon.
 * Encryption/decryption callbacks execute locally at the API layer (software crypto pipeline), bypassing HDI IPC.
 *
 * @since 26.1.0
 */

/**
 * @file blockstorage_ddk_api.h
 *
 * @brief Declares the USB BlockStorage DDK interfaces.
 *
 * @kit DriverDevelopmentKit
 * @library libblockstorage_ddk.z.so
 * @syscap SystemCapability.Driver.BlockStorage.Extension
 * @since 26.1.0
 */

#ifndef BLOCKSTORAGE_DDK_API_H
#define BLOCKSTORAGE_DDK_API_H

#include <stdint.h>
#include <stdbool.h>
#include "blockstorage_ddk_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Establishes the module connection.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @return {@link OH_BLOCKSTORAGE_DDK_SUCCESS} if successful;
 *         {@link OH_BLOCKSTORAGE_DDK_INIT_ERROR} initialization failed.
 *         {@link OH_BLOCKSTORAGE_DDK_SERVICE_ERROR} communication with the DDK service failed.
 * @since 26.1.0
 */
int32_t OH_BlockStorage_Init(void);

/**
 * @brief Releases the module connection.
 *
 * Close all device handles and finish in-flight operations before releasing the module.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @return {@link OH_BLOCKSTORAGE_DDK_SUCCESS} if successful;
 *         {@link OH_BLOCKSTORAGE_DDK_INIT_ERROR} not initialized.
 *         {@link OH_BLOCKSTORAGE_DDK_SERVICE_ERROR} communication with the DDK service failed.
 * @since 26.1.0
 */
int32_t OH_BlockStorage_Release(void);

/**
 * @brief Open — Opens a block storage device by deviceId (from the OH peripheral driver framework).
 *
 * Establishes access, queries identity, sends default media preparation, and collects optional reference information.
 * Call ReadCapacity explicitly to prepare geometry for block reads and writes.
 * An occupied device returns a busy error.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * The returned handle also carries a shared-memory file descriptor. Call
 * OH_BlockStorage_CreateDeviceMemMap to map it before using
 * Read, Write, or SendSecurityCommand.
 *
 * @param deviceId Device identifier from the OH peripheral driver framework.
 * @param dev      Output: device handle.
 * @return {@link OH_BLOCKSTORAGE_DDK_SUCCESS} if successful;
 *         {@link OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND} dev is null;
 *         {@link OH_BLOCKSTORAGE_DDK_INIT_ERROR} not initialized;
 *         {@link OH_BLOCKSTORAGE_DDK_IO_ERROR} I/O error;
 *         {@link OH_BLOCKSTORAGE_DDK_MEMORY_ERROR} memory allocation failed;
 *         {@link OH_BLOCKSTORAGE_DDK_BUSY} the device is occupied;
 *         {@link OH_BLOCKSTORAGE_DDK_SERVICE_ERROR} communication or reply validation failed.
 * @since 26.1.0
 */
int32_t OH_BlockStorage_Open(uint64_t deviceId, BlockStorage_Device **dev);

/**
 * @brief Close — Closes the device handle.
 *
 * Finish device operations and destroy application mappings before closing. If remote cleanup is unconfirmed, retry
 * using the original handle.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @param dev Address of the device handle. Set to null after the handle is released.
 * @return {@link OH_BLOCKSTORAGE_DDK_SUCCESS} if successful;
 *         {@link OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND} dev is null;
 *         {@link OH_BLOCKSTORAGE_DDK_INIT_ERROR} not initialized.
 *         {@link OH_BLOCKSTORAGE_DDK_NO_PERM} permission denied;
 *         {@link OH_BLOCKSTORAGE_DDK_SERVICE_ERROR} communication with the original service failed;
 *         {@link OH_BLOCKSTORAGE_DDK_IO_ERROR} local descriptor close reported an error.
 * @since 26.1.0
 */
int32_t OH_BlockStorage_Close(BlockStorage_Device **dev);

/**
 * @brief GetDeviceInfo — Retrieves cached identity, reference information, and the last usable capacity result.
 *
 * Unset reference bits indicate unconfirmed information and do not gate command submission.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @param dev  Device handle.
 * @param info Output: device information snapshot.
 * @return {@link OH_BLOCKSTORAGE_DDK_SUCCESS} if successful;
 *         {@link OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND} dev or info is null;
 * @since 26.1.0
 */
int32_t OH_BlockStorage_GetDeviceInfo(BlockStorage_Device *dev, BlockStorageDeviceInfo *info);

/**
 * @brief Explicitly queries capacity; sends RC16 when a complete GOOD RC10 response reaches its boundary. Short replies preserve capacity outputs.
 * The return code reports API execution. Inspect response for device status, valid Sense data, and actual transferred bytes.
 * Outputs from a failed call are not valid results for that operation.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @since 26.1.0
 */
int32_t OH_BlockStorage_ReadCapacity(BlockStorage_Device *dev, uint64_t *blockCount,
    uint32_t *blockSize, BlockStorage_Response *response);

/**
 * @brief Reads logical blocks into the shared region selected by data; bufferLength must equal count multiplied by blockSize.
 * The return code reports API execution. Inspect response for device status, valid Sense data, and actual transferred bytes.
 * Outputs from a failed call are not valid results for that operation.
 *
 * @note On failure, the mapped payload is undefined and must not be consumed or reused without initialization.
 * A failed read may leave device ciphertext in the mapping. Crypto callbacks write into temporary buffers;
 * their output replaces the mapping only after successful completion with the expected length.
 * Temporary allocation failure returns OH_BLOCKSTORAGE_DDK_MEMORY_ERROR; callback failure or an unexpected
 * callback output length returns OH_BLOCKSTORAGE_DDK_CRYPTO_ERROR. Successful encrypted writes retain ciphertext.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @since 26.1.0
 */
int32_t OH_BlockStorage_Read(BlockStorage_Device *dev, uint64_t lba, uint32_t count,
    BlockStorage_DeviceMemMap *data, BlockStorage_Response *response);

/**
 * @brief Writes the selected shared region to the device. Registered encryption replaces plaintext with ciphertext without automatic restoration.
 * The return code reports API execution. Inspect response for device status, valid Sense data, and actual transferred bytes.
 * Outputs from a failed call are not valid results for that operation.
 *
 * @note On failure, the mapped payload is undefined and must not be consumed or reused without initialization.
 * A failed read may leave device ciphertext in the mapping. Crypto callbacks write into temporary buffers;
 * their output replaces the mapping only after successful completion with the expected length.
 * Temporary allocation failure returns OH_BLOCKSTORAGE_DDK_MEMORY_ERROR; callback failure or an unexpected
 * callback output length returns OH_BLOCKSTORAGE_DDK_CRYPTO_ERROR. Successful encrypted writes retain ciphertext.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @since 26.1.0
 */
int32_t OH_BlockStorage_Write(BlockStorage_Device *dev, uint64_t lba, uint32_t count,
    BlockStorage_DeviceMemMap *data, BlockStorage_Response *response);

/**
 * @brief Sends one SYNCHRONIZE CACHE(10) for the entire logical unit.
 * The return code reports API execution. Inspect response for device status, valid Sense data, and actual transferred bytes.
 * Outputs from a failed call are not valid results for that operation.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @since 26.1.0
 */
int32_t OH_BlockStorage_Sync(BlockStorage_Device *dev, BlockStorage_Response *response);

/**
 * @brief Builds a single-range UNMAP list from lba/count and returns the device response.
 * The return code reports API execution. Inspect response for device status, valid Sense data, and actual transferred bytes.
 * Outputs from a failed call are not valid results for that operation.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @since 26.1.0
 */
int32_t OH_BlockStorage_Discard(BlockStorage_Device *dev, uint64_t lba, uint32_t count,
    BlockStorage_Response *response);

/**
 * @brief SetCryptoVendorCallback — Registers/unregisters the vendor software encryption/decryption callback.
 *
 * Must be registered after Open and before Read/Write; automatically cleared on Close.
 * callback=NULL means unregister.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @param dev      Device handle.
 * @param callback Crypto callback functions and context; NULL to unregister.
 * @return {@link OH_BLOCKSTORAGE_DDK_SUCCESS} if successful;
 *         {@link OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND} dev is null.
 * @since 26.1.0
 */
int32_t OH_BlockStorage_SetCryptoVendorCallback( BlockStorage_Device *dev, const BlockStorage_CryptoVendorCallback *callback);

/**
 * @brief Creates a shared-memory buffer for block reads, writes, and security commands.
 *
 * The buffer is backed by the file descriptor obtained at Open and is mapped into the
 * caller's address space. The service maps the requested range for each synchronous command.
 * To avoid resource leakage, call OH_BlockStorage_DestroyDeviceMemMap after use.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @param dev      Device handle.
 * @param size     Buffer size in bytes.
 * @param devMmap  Output: device memory map through which the buffer is returned.
 * @return {@link OH_BLOCKSTORAGE_DDK_SUCCESS} if successful;
 *         {@link OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND} dev or devMmap is null, or device not opened;
 *         {@link OH_BLOCKSTORAGE_DDK_MEMORY_ERROR} mmap failed.
 * @since 26.1.0
 */
int32_t OH_BlockStorage_CreateDeviceMemMap(BlockStorage_Device *dev, size_t size,
    BlockStorage_DeviceMemMap **devMmap);

/**
 * @brief DestroyDeviceMemMap — Destroys a buffer created by OH_BlockStorage_CreateDeviceMemMap.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @param devMmap Device memory map to destroy.
 * @return {@link OH_BLOCKSTORAGE_DDK_SUCCESS} if successful;
 *         {@link OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND} devMmap is null;
 *         {@link OH_BLOCKSTORAGE_DDK_MEMORY_ERROR} munmap failed.
 * @since 26.1.0
 */
int32_t OH_BlockStorage_DestroyDeviceMemMap(BlockStorage_DeviceMemMap *devMmap);

/**
 * @brief Passes security protocol data through shared memory. With INC_512, length must be a multiple of 512 bytes.
 * The return code reports API execution. Inspect response for device status, valid Sense data, and actual transferred bytes.
 * Outputs from a failed call are not valid results for that operation.
 *
 * @note Depending on the device, protocol, and payload, this operation may change credentials, lock
 * the device, erase encryption keys, or permanently destroy data. The DDK cannot undo these effects.
 * It uses ACCESS_DDK_BLOCKSTORAGE and device ownership checks, with no separate security-command permission,
 * protocol whitelist, or secondary authorization. The application must validate the target and intended operation.
 * API success does not establish protocol authentication or confirm device command success; inspect response
 * and interpret the protocol payload according to the device specification.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @since 26.1.0
 */
int32_t OH_BlockStorage_SendSecurityCommand(BlockStorage_Device *dev, bool isIn, uint8_t securityProtocol,
    uint16_t spSpecific, bool inc512, BlockStorage_DeviceMemMap *data, BlockStorage_Response *response);

/**
 * @brief Retrieves cached diagnostics collected when a service command returned an error.
 *
 * A successful device response is delivered by the command response. This cache may retain older diagnostics.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @param dev         Device handle.
 * @param errorDetail Output: SCSI error detail.
 * @return {@link OH_BLOCKSTORAGE_DDK_SUCCESS} on retrieval; invalid pointers return an error.
 * @since 26.1.0
 */
int32_t OH_BlockStorage_GetLastError(BlockStorage_Device *dev, BlockStorageErrorDetail *errorDetail);

/**
 * @brief Sends one START STOP UNIT eject command without additional cache synchronization or handle release.
 * The return code reports API execution. Inspect response for device status, valid Sense data, and actual transferred bytes.
 * Outputs from a failed call are not valid results for that operation.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @since 26.1.0
 */
int32_t OH_BlockStorage_Eject(BlockStorage_Device *dev, BlockStorage_Response *response);

/**
 * @brief Synchronously sends START STOP UNIT using raw control bytes, without a data stage.
 * The return code reports API execution. Inspect response for device status; outputs are not valid on failure.
 *
 * @permission ohos.permission.ACCESS_DDK_BLOCKSTORAGE
 * @since 26.1.0
 */
int32_t OH_BlockStorage_StartStopUnit(BlockStorage_Device *dev,
    const BlockStorage_StartStopRequest *request, BlockStorage_Response *response);

#ifdef __cplusplus
}
#endif

#endif // BLOCKSTORAGE_DDK_API_H
