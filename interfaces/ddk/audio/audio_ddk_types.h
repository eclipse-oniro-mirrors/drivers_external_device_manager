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

#ifndef AUDIO_DDK_TYPES_H
#define AUDIO_DDK_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Defines Audio DDK error codes.
 *
 * @since 26.1.0
 */
typedef enum {
    /** @error The operation succeeded. */
    AUDIO_DDK_SUCCESS = 0,
    /** @error Permission denied. */
    AUDIO_DDK_NO_PERM = 201,
    /** @error Invalid arguments. */
    AUDIO_DDK_INVALID_PARAMETER = 401,
    /** @error Insufficient memory, or a copy, initialization, or mapping operation failed. */
    AUDIO_DDK_MEMORY_ERROR = 31800001,
    /** @error The current state does not allow the operation. */
    AUDIO_DDK_INVALID_OPERATION = 31800002,
    /** @error Device I/O failed. */
    AUDIO_DDK_IO_ERROR = 31800003,
    /** @error A transfer or wait timed out. */
    AUDIO_DDK_TIMEOUT = 31800004,
    /** @error Module initialization failed or has not been performed. */
    AUDIO_DDK_INIT_ERROR = 31800005,
    /** @error Communication with the Audio DDK service failed. */
    AUDIO_DDK_SERVICE_ERROR = 31800006,
    /** @error The device was not found. */
    AUDIO_DDK_DEVICE_NOT_FOUND = 31800007,
    /** @error The device or operation is not supported. */
    AUDIO_DDK_NOT_SUPPORTED = 31800008,
    /** @error The output array is too small. Count receives the required capacity. */
    AUDIO_DDK_BUFFER_TOO_SMALL = 31800009,
} AudioDdkErrCode;

/**
 * @brief Integer PCM sample formats.
 *
 * Values specify valid bit depth and the sample storage container. Multibyte samples use UAC little-endian order.
 * AUDIO_PCM_24_IN32 stores valid data in the upper 24 bits of a 32-bit container; the lower 8 bits are zero.
 *
 * @since 26.1.0
 */
typedef enum {
    /** Signed 8-bit PCM, one byte per sample, silence 0x00. */
    AUDIO_PCM_S8 = 0,
    /** Unsigned 8-bit PCM, one byte per sample, silence 0x80. */
    AUDIO_PCM_U8,
    /** Signed 16-bit PCM, two bytes per sample. */
    AUDIO_PCM_16,
    /** Signed 24-bit PCM, packed into three bytes per sample. */
    AUDIO_PCM_24_PACKED,
    /** Signed 24-bit PCM, four bytes per sample with the upper 24 bits valid. */
    AUDIO_PCM_24_IN32,
    /** Signed 32-bit integer PCM, four bytes per sample. */
    AUDIO_PCM_32,
} AudioPcmFormat;

/**
 * @brief A complete audio configuration.
 *
 * Returned by OH_AudioDdk_GetConfigParamsList and selected using OH_AudioDdk_SetConfigParams.
 * The first five fields identify a configuration. maxPacketSize is a read-only query result ignored when setting.
 *
 * @since 26.1.0
 */
typedef struct {
    uint32_t sampleRate;        /**< Sample rate in Hz. */
    uint8_t channels;           /**< Number of interleaved logical channels, from 1 to 8. */
    AudioPcmFormat format;      /**< Integer PCM format and its storage container. */
    uint8_t direction;          /**< Direction: 0 for playback, 1 for capture. */
    uint8_t endpoint;           /**< Isochronous endpoint address, for example 0x03 for playback OUT or 0x83 for capture IN. */
    uint16_t maxPacketSize;     /**< Maximum effective bytes per service interval for this path. */
} AudioParamsInfo;

/**
 * @brief Volume range expressed in UAC fixed-point units.
 *
 * min, max, and step use units of 1/256 dB; step is the increment reported by the device.
 * Only a single range is representable.
 *
 * @since 26.1.0
 */
typedef struct {
    int16_t min;        /**< Minimum finite volume in units of 1/256 dB. */
    int16_t max;        /**< Maximum finite volume in units of 1/256 dB. */
    uint16_t step;      /**< Device-reported adjustment step in units of 1/256 dB. */
} AudioVolumeRange;

/**
 * @brief Volume and mute capabilities for a direction and control channel.
 *
 * Channel 0 is master; 1 through N are logical channels. Flags reflect the selected target's descriptors only.
 *
 * @since 26.1.0
 */
typedef struct {
    bool volumeReadable;    /**< The device declares volume readable. */
    bool volumeWritable;    /**< The device declares volume writable. */
    bool muteReadable;      /**< The device declares mute readable. */
    bool muteWritable;      /**< The device declares mute writable. */
} AudioControlCapabilities;

/**
 * @brief Capture data callback.
 *
 * The DDK owns the data, which is valid only during the callback. Copy it before returning if needed later.
 * overflow indicates whether complete PCM frames were dropped due to insufficient queue space since the last report.
 *
 * @param bufferData DDK-owned captured PCM data, valid only during this callback.
 * @param len Data length in bytes, always a multiple of the current PCM frame size.
 * @param overflow True if the capture queue overflowed since the last report.
 * @since 26.1.0
 */
typedef void (*AudioCaptureCallback)(const uint8_t *bufferData, uint32_t len, bool overflow);

/**
 * @brief Capture terminal-error callback.
 *
 * The client delivery thread reports a terminal capture or IPC error once, using the public error code.
 *
 * @param errorCode {@link AudioDdkErrCode} Public error code from AudioDdkErrCode.
 * @since 26.1.0
 */
typedef void (*AudioCaptureErrorCallback)(int32_t errorCode);

/**
 * @brief Device clock-source information.
 *
 * controls retains the UAC2 Clock Source bmControls field describing frequency and validity controls.
 * The connected Clock Selector determines the source-selection path.
 *
 * @since 26.1.0
 */
typedef struct {
    uint8_t clockId;           /**< Actual device clock-source ID. */
    uint8_t controls;          /**< Clock Source bmControls; bits 1:0 describe sampling-frequency control capabilities. */
    char clockName[64];        /**< Clock-source name. */
} AudioClockSourceInfo;

/**
 * @brief UAC fixed-point value representing negative-infinity attenuation.
 *
 * UAC volume protocol value 0x8000 represents negative-infinity attenuation.
 *
 * @since 26.1.0
 */
#define AUDIO_VOLUME_NEGATIVE_INFINITY INT16_MIN

/**
 * @brief Opaque audio device handle created by Open and released by Close.
 *
 * @since 26.1.0
 */
typedef struct Audio_Device Audio_Device;

#ifdef __cplusplus
}
#endif

#endif // AUDIO_DDK_TYPES_H
