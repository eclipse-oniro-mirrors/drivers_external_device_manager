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

#ifndef BLOCKSTORAGE_DDK_TYPES_H
#define BLOCKSTORAGE_DDK_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Defines error codes for BlockStorage DDK.
 *
 * @since 26.1.0
 */
enum BlockStorageDdkErrCode {
    /** @error The operation is successful. */
    OH_BLOCKSTORAGE_DDK_SUCCESS           = 0,
    /** @error Permission denied. The caller does not have ohos.permission.ACCESS_DDK_BLOCKSTORAGE. */
    OH_BLOCKSTORAGE_DDK_NO_PERM           = 201,
    /** @error Invalid parameter. One or more input arguments are null, out of range, or incorrect. */
    OH_BLOCKSTORAGE_DDK_INVALID_PARAMETER = 401,
    /** @error Device not found. The requested /dev/sg* node or USB device cannot be located.
     * This usually means the device was physically disconnected between enumeration and open,
     * or the device address is incorrect.
     */
    OH_BLOCKSTORAGE_DDK_DEVICE_NOT_FOUND  = 32000001,
    /** @error The DDK service is not initialized or encountered an unexpected internal error.
     * This includes IPC communication failures between the API framework and the DDK service.
     */
    OH_BLOCKSTORAGE_DDK_INIT_ERROR        = 32000002,
    /** @error The HDF service or its IPC connection is unavailable. */
    OH_BLOCKSTORAGE_DDK_SERVICE_ERROR     = 32000003,
    /** @error Device or host transport I/O failed. Device business status is returned in response. */
    OH_BLOCKSTORAGE_DDK_IO_ERROR          = 32000004,
    /** @error Transmission timeout. The command did not complete within the specified timeout
     * period. May indicate a stalled device, unstable USB connection, or firmware hang.
     */
    OH_BLOCKSTORAGE_DDK_TIMEOUT           = 32000006,
    /** @error Memory-related error. For example, insufficient memory, memory data copy failure,
     * or memory allocation failure in the DDK service.
     */
    OH_BLOCKSTORAGE_DDK_MEMORY_ERROR      = 32000007,
    /** @error Device busy. The device is not in a valid state for I/O. This may occur when
     * the device is not opened, is currently closing, or is already locked by another handle.
     */
    OH_BLOCKSTORAGE_DDK_BUSY              = 32000008,
    /** @error Encryption or decryption error. The crypto vendor callback failed during
     * data encryption or decryption in a read/write operation.
     */
    OH_BLOCKSTORAGE_DDK_CRYPTO_ERROR      = 32000009,
    /** @error The platform adapter does not implement this operation. Device command support
     * is reported through the device response.
     */
    OH_BLOCKSTORAGE_DDK_NOT_SUPPORTED     = 32000010,
    /** @error Reserved authentication error code. Security protocol device results are delivered
     * through the command response.
     */
    OH_BLOCKSTORAGE_DDK_AUTH_FAILED       = 32000011,
};

typedef struct BlockStorageDevice BlockStorage_Device;

/** Device response. The return code reports API execution; inspect status and valid Sense data for device results. */
typedef struct BlockStorage_Response {
    uint8_t status;
    uint8_t senseData[252];
    uint8_t sbLenWr;
    uint8_t maskedStatus;
    uint8_t msgStatus;
    uint16_t hostStatus;
    uint16_t driverStatus;
    int32_t resId;
    uint32_t duration;
    uint32_t transferredLength;
} BlockStorage_Response;

/** Raw START STOP UNIT control bytes and timeout in milliseconds. */
typedef struct BlockStorage_StartStopRequest {
    uint8_t byte1;
    uint8_t byte4;
    uint8_t control;
    uint32_t timeout;
} BlockStorage_StartStopRequest;

/**
 * @brief Device memory map created by calling <b>OH_BlockStorage_CreateDeviceMemMap</b>.
 * It carries the data phase of Read, Write and SendSecurityCommand.
 *
 * @since 26.1.0
 */
typedef struct BlockStorage_DeviceMemMap {
    /** Buffer address. */
    uint8_t * const address;
    /** Buffer size. */
    const size_t size;
    /** Offset of the used buffer. The default value is 0. */
    uint32_t offset;
    /** Length of the used buffer. By default, the value is equal to the size. */
    uint32_t bufferLength;
    /** Length of the transferred data. */
    uint32_t transferredLength;
} BlockStorage_DeviceMemMap;

typedef struct {
    /** SCSI peripheral device type; 0xFF means not yet obtained. */
    uint8_t deviceType;
    char vendorId[9];
    char productId[17];
    char serialNumber[33];
    char firmwareRev[5];
    char scsiVersion[9];
    uint64_t blockCount;
    uint32_t blockSize;
    uint32_t maxTransferBlocks;
    uint32_t capabilities;        /* BLOCKSTORAGE_CAP_* bitmap */
} BlockStorageDeviceInfo;

#define BLOCKSTORAGE_CAP_HARDWARE_ENCRYPTED  (1U << 0)
#define BLOCKSTORAGE_CAP_SECURITY_PROTOCOL   (1U << 1)
#define BLOCKSTORAGE_CAP_WRITE_PROTECTED     (1U << 2)
#define BLOCKSTORAGE_CAP_DISCARD             (1U << 3)
#define BLOCKSTORAGE_CAP_SYNC_CACHE          (1U << 4)

typedef struct {
    int32_t (*encrypt)(const uint8_t *plainData, uint32_t plainLen, uint8_t *cipherData, uint32_t cipherLen,
        uint32_t *actualLen, uint64_t lba, void *context);
    int32_t (*decrypt)(const uint8_t *cipherData, uint32_t cipherLen, uint8_t *plainData, uint32_t plainLen,
        uint32_t *actualLen, uint64_t lba, void *context);
    void *context;
} BlockStorage_CryptoVendorCallback;

typedef struct {
    int32_t errorCode;
    uint8_t senseKey;
    uint8_t asc;
    uint8_t ascq;
    const char *senseKeyStr;
    uint32_t scsiStatus;
} BlockStorageErrorDetail;

#ifdef __cplusplus
}
#endif

#endif // BLOCKSTORAGE_DDK_TYPES_H
