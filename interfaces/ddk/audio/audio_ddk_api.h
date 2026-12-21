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
 * @addtogroup AudioDDK
 * @{
 *
 * @brief Provides USB audio DDK interfaces, types, macros, and data structures.
 *
 * @since 26.1.0
 */

/**
 * @file audio_ddk_api.h
 *
 * @brief Declares public interfaces for accessing USB audio devices from a USB host.
 *
 * @kit DriverDevelopmentKit
 * @library libaudio_ddk.z.so
 * @syscap SystemCapability.Driver.Audio.Extension
 * @since 26.1.0
 */

#ifndef AUDIO_DDK_API_H
#define AUDIO_DDK_API_H

#include <stdint.h>
#include "audio_ddk_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initializes the Audio DDK.
 *
 * Repeated calls verify module permission again and reuse an existing connection.
 * The proxy is published only after service initialization and death-recipient registration succeed.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INIT_ERROR} Module initialization failed.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_MEMORY_ERROR} Insufficient memory.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_Init(void);

/**
 * @brief Releases the Audio DDK connection.
 *
 * Removes the local connection and death recipient even if the service call fails; returns the service result.
 * Stop streaming in both directions and close all devices before calling this function.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_Release(void);

/**
 * @brief Exclusively opens a USB audio device identified by deviceId.
 *
 * The entire device is exclusively owned. If the same deviceId is opening, open, or awaiting cleanup,
 * a repeated Open returns AUDIO_DDK_INVALID_OPERATION. Success sets *dev; failure leaves *dev unchanged.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param deviceId Identifier of the target device.
 * @param interfaceIndex Interface number initially claimed.
 * @param dev Device handle.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example a null dev pointer.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is already open or resource cleanup is pending.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_MEMORY_ERROR} Insufficient memory.
 *         {@link AUDIO_DDK_IO_ERROR} Device I/O failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device or interface was not found.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} The device has no identifiable playback or capture isochronous endpoint.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_Open(uint64_t deviceId, uint8_t interfaceIndex, Audio_Device** dev);

/**
 * @brief Closes a USB audio device.
 *
 * Success destroys the local handle and clears *dev. Keep *dev and retry Close if the service still holds resources.
 * If the original service connection is confirmed dead, releases only the local handle and returns that result.
 * Stops capture delivery and wakes pending reads; no application callback remains active after successful Close.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @return {@link AUDIO_DDK_SUCCESS} Cleanup succeeded or the service holds no resources for this process and device.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example dev or *dev is null.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Service communication failed or a later Init replaced the original connection.
 *         {@link AUDIO_DDK_IO_ERROR} Device I/O failed.
 *         {@link AUDIO_DDK_TIMEOUT} Service resource cleanup did not finish within the wait window.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_Close(Audio_Device** dev);

/**
 * @brief Queries integer PCM configurations supported by both the device and this DDK.
 *
 * Only configurations actually declared by the device and supported by this DDK are returned.
 * Use count to query capacity and receive the number of entries. No sentinel or truncation is used.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param list Output array, or NULL with *count == 0 to query the required capacity.
 * @param count Non-null in/out entry count: input array capacity, output required/returned entry count.
 * A capacity query writes no entries. An undersized array is not modified; *count receives the required capacity.
 * On other failures, neither the output array nor *count is modified. No sentinel entry is written.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} dev or count is null, or list is null with a nonzero input count.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is closing.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} The device has no supported integer PCM configuration.
 *         {@link AUDIO_DDK_BUFFER_TOO_SMALL} The array is too small; *count receives the required capacity.
 *         {@link AUDIO_DDK_MEMORY_ERROR} The result count cannot be represented by uint32_t.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_GetConfigParamsList(Audio_Device* dev, AudioParamsInfo* list, uint32_t* count);

/**
 * @brief Selects a device configuration and prepares local resources.
 *
 * Matches device capabilities, sets the sample rate and alternate setting, and prepares the selected direction.
 * Saves the configuration on success; returns the actual error if changing device settings fails.
 * Before changing PCM format, stop the affected stream and consume its old data or discard it using Flush.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param params Complete target configuration; the input maxPacketSize is ignored.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is closing.
 *         {@link AUDIO_DDK_IO_ERROR} Device configuration failed.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} The device does not support this configuration.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_SetConfigParams(Audio_Device* dev, const AudioParamsInfo* params);

/**
 * @brief Starts playback using the current configuration.
 *
 * All initially required USB transfers must be submitted successfully; otherwise startup stops with the actual error.
 * Data queued before StartPlay is retained. Explicit feedback reception is prepared first when required.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example a null dev pointer.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} No valid playback configuration exists.
 *         {@link AUDIO_DDK_IO_ERROR} USB transfer submission failed or the local worker thread could not be created.
 *         {@link AUDIO_DDK_MEMORY_ERROR} Insufficient memory.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} The operation is not supported.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_StartPlay(Audio_Device* dev);

/**
 * @brief Stops playback and its required feedback transfers.
 *
 * Waits for the submission thread, pending USB transfers, and completion callbacks to finish.
 * Retains the valid configuration and unconsumed data for StartPlay or explicit removal by Flush.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example a null dev pointer.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_IO_ERROR} Device I/O failed.
 *         {@link AUDIO_DDK_TIMEOUT} Transfers or callbacks have not finished cleanup.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_StopPlay(Audio_Device* dev);

/**
 * @brief Synchronously drains accepted data and stops the selected direction.
 *
 * For playback, waits for accepted PCM data to finish USB transfer, then stops playback and feedback.
 * For capture, StopCapture must succeed first; the delivery thread then delivers remaining complete frames.
 * Retains the connection and valid configuration. Active Read mode returns AUDIO_DDK_INVALID_OPERATION.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param direction Direction: 0 for playback, 1 for capture.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid direction or device handle.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The direction is in an unsuitable state or capture uses active Read mode.
 *         {@link AUDIO_DDK_IO_ERROR} A transfer error occurred while draining.
 *         {@link AUDIO_DDK_TIMEOUT} Transfers or callbacks have not finished cleanup.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_Drain(Audio_Device* dev, uint8_t direction);

/**
 * @brief Discards all pending data in the selected direction.
 *
 * Retains the connection and configuration. Stop playback and finish transfer cleanup first; prefilled data can be cleared before startup. Running capture can be flushed synchronously.
 * Preserves the running/stopped state, clears pending data on both sides, and resets capture overflow to false.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param direction Direction: 0 for playback, 1 for capture.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid direction or device handle.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} Playback is running or its transfers have not finished cleanup.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_Flush(Audio_Device* dev, uint8_t direction);

/**
 * @brief Starts capture.
 *
 * Both callbacks must be null for active Read mode or both non-null for callback delivery.
 * Callbacks run serially on the client delivery thread and remain referenced until the next StartCapture or Close.
 * Return promptly and copy data before deferring processing. A callback may run before StartCapture returns.
 * Do not synchronously call StopCapture, capture Drain/Flush, Close, or Release from a callback.
 * Request a separate control thread to perform blocking or lifecycle operations.
 * Return after notifying that thread; do not wait for it to complete a synchronous operation.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param dataCallback Capture data callback; NULL for active Read mode.
 * @param errorCallback Capture error callback; NULL for active Read mode.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example a null dev or only one null callback.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} No valid capture configuration exists, or running capture must retain its current callback association.
 *         {@link AUDIO_DDK_MEMORY_ERROR} Insufficient memory.
 *         {@link AUDIO_DDK_IO_ERROR} USB transfer submission failed or the local worker thread could not be created.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} The operation is not supported.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_StartCapture(
    Audio_Device* dev, AudioCaptureCallback dataCallback, AudioCaptureErrorCallback errorCallback);

/**
 * @brief Stops capture.
 *
 * Stops USB reception, terminates the delivery thread, and waits for active application callbacks to return.
 * Retains unread or undelivered PCM, callback references, and overflow reporting for Read, StartCapture, or capture Drain.
 * Waits for the delivery thread and active application callbacks before returning success.
 * Successful completion ends this callback delivery session; failure retains the callback references.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example a null dev pointer.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_IO_ERROR} Device I/O failed.
 *         {@link AUDIO_DDK_TIMEOUT} Transfers, threads, or callbacks have not finished cleanup.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_StopCapture(Audio_Device* dev);

/**
 * @brief Writes PCM data to the playback queue.
 *
 * Nonblocking; copies and transfers at most 64 KiB per call. Sends the original length for frame-alignment checks.
 * The requested length must be a multiple of the current PCM frame size; otherwise returns AUDIO_DDK_INVALID_PARAMETER with zero accepted bytes.
 * Partial writes are allowed when space is limited. bytesWritten is always aligned to complete frames.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param data PCM data to submit.
 * @param length Original requested length in bytes.
 * @param bytesWritten Actual number of accepted bytes.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, incomplete PCM frames, or no valid playback configuration.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} Playback terminated due to a stream error.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_Write(Audio_Device* dev, const uint8_t* data, uint32_t length, uint32_t* bytesWritten);

/**
 * @brief Reads captured PCM data.
 *
 * Nonblocking; handles at most 512 KiB per call. length is a byte capacity; the service returns complete PCM frames.
 * If capacity is smaller than one frame, succeeds with bytesRead == 0. After abnormal termination, valid tail data is delivered before the terminal error.
 * An empty queue after normal StopCapture succeeds with bytesRead == 0. overflow reports complete frames discarded since the last report.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param data Output PCM buffer.
 * @param length Output buffer capacity in bytes.
 * @param bytesRead Actual delivered bytes, aligned to complete PCM frames.
 * @param overflow True if capture overflow occurred since the last report.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example null dev/data/bytesRead/overflow or zero length.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_MEMORY_ERROR} Copying received data failed.
 *         {@link AUDIO_DDK_INVALID_OPERATION} No readable capture data has been established during this Open session.
 *         {@link AUDIO_DDK_IO_ERROR} Capture terminated due to a transfer error.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} Capture terminated because the device disconnected.
 *         {@link AUDIO_DDK_TIMEOUT} Capture terminated due to transfer timeout.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_Read(Audio_Device* dev, uint8_t* data, uint32_t length, uint32_t* bytesRead, bool* overflow);

/**
 * @brief Sets device volume for a direction and control channel.
 *
 * volume uses UAC fixed-point units of 1/256 dB; AUDIO_VOLUME_NEGATIVE_INFINITY represents protocol value 0x8000.
 * Encodes and sends the supplied value to the selected control unit and returns the control-transfer result.
 * The caller handles percentage conversion, range, and step selection. Set mute through the corresponding API.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param direction Direction: 0 for playback, 1 for capture.
 * @param channel Control channel: 0 for master, 1 through N for logical channels.
 * @param volume UAC fixed-point volume in units of 1/256 dB.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example a null dev pointer.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is closing.
 *         {@link AUDIO_DDK_IO_ERROR} The control transfer failed.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} The selected target has no writable volume control.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_SetVolume(Audio_Device* dev, uint8_t direction, uint8_t channel, int16_t volume);

/**
 * @brief Reads device volume for a direction and control channel.
 *
 * Returns the device's UAC fixed-point value in 1/256 dB. Output is valid only on success; use GetMute for mute status.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param direction Direction: 0 for playback, 1 for capture.
 * @param channel Control channel: 0 for master, 1 through N for logical channels.
 * @param volume Output volume in units of 1/256 dB.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example null dev or volume.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is closing.
 *         {@link AUDIO_DDK_IO_ERROR} The control transfer failed or its actual length violates the protocol.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} The selected target has no readable volume control.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_GetVolume(Audio_Device* dev, uint8_t direction, uint8_t channel, int16_t* volume);

/**
 * @brief Sets mute for a direction and control channel.
 *
 * Encodes and sends mute to the selected target without changing its existing volume setting.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param direction Direction: 0 for playback, 1 for capture.
 * @param channel Control channel: 0 for master, 1 through N for logical channels.
 * @param mute True to mute, false to unmute.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example a null dev pointer.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is closing.
 *         {@link AUDIO_DDK_IO_ERROR} The control transfer failed.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} The selected target has no writable mute control.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_SetMute(Audio_Device* dev, uint8_t direction, uint8_t channel, bool mute);

/**
 * @brief Reads mute for a direction and control channel.
 *
 * Stores the device's mute status in mute on success.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param direction Direction: 0 for playback, 1 for capture.
 * @param channel Control channel: 0 for master, 1 through N for logical channels.
 * @param mute Output mute status.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example null dev or mute.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is closing.
 *         {@link AUDIO_DDK_IO_ERROR} The control transfer failed or its actual length violates the protocol.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} The selected target has no readable mute control.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_GetMute(Audio_Device* dev, uint8_t direction, uint8_t channel, bool* mute);

/**
 * @brief Queries the actual volume range for a direction and control channel.
 *
 * Only a single range is representable; multiple UAC2 ranges return AUDIO_DDK_NOT_SUPPORTED.
 * Returns the actual query error. Volume and mute read/write APIs return their own operation results.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param direction Direction: 0 for playback, 1 for capture.
 * @param channel Control channel: 0 for master, 1 through N for logical channels.
 * @param range Output volume range; valid only on success.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example null dev or range.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is closing.
 *         {@link AUDIO_DDK_IO_ERROR} The control transfer failed or its actual length violates the protocol.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} No usable volume range exists or the UAC2 device returned multiple ranges.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_GetVolumeRange(Audio_Device* dev, uint8_t direction, uint8_t channel, AudioVolumeRange* range);

/**
 * @brief Queries volume and mute capabilities for the selected control target.
 *
 * Returns the descriptor's volume and mute read/write flags for the selected direction and channel.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param direction Direction: 0 for playback, 1 for capture.
 * @param channel Control channel: 0 for master, 1 through N for logical channels.
 * @param capabilities Output control capability flags; valid only on success.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments, for example null dev or capabilities.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is closing.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} A unique feature unit cannot be located for the selected target.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_GetControlCapabilities(
    Audio_Device* dev, uint8_t direction, uint8_t channel, AudioControlCapabilities* capabilities);

/**
 * @brief Sends a vendor-specific USB control request.
 *
 * Passes request fields and data unchanged. Bit 7 of requestType selects OUT transmission or IN reception into data.
 * length ranges from 0 to 65535 bytes. A completed zero-length transfer succeeds.
 *
 * Only (requestType & 0x60) == 0x40 is accepted. Standard, class, and reserved request types return
 * AUDIO_DDK_INVALID_PARAMETER. Direction and recipient are retained.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param requestType USB setup packet bmRequestType.
 * @param request USB setup packet bRequest.
 * @param value USB setup packet wValue.
 * @param index USB setup packet wIndex.
 * @param data Transmission or reception buffer, according to the transfer direction.
 * @param length Data-stage length in bytes.
 * @param transferred Actual number of transferred bytes; may be NULL.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments or length greater than 65535.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is closing.
 *         {@link AUDIO_DDK_MEMORY_ERROR} Copying IN response data failed.
 *         {@link AUDIO_DDK_IO_ERROR} The control transfer failed.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_SendVendorRequest(Audio_Device* dev, uint8_t requestType, uint8_t request, uint16_t value,
    uint16_t index, uint8_t* data, uint32_t length, uint32_t* transferred);

/**
 * @brief Queries clock sources actually declared by the device.
 *
 * Returns AUDIO_DDK_SUCCESS, including when *count is zero; the return value never carries an entry count.
 * Descriptor read or parsing failure returns an error and leaves the output array and count unchanged.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param clockSources Output array, or NULL with *count == 0 to query the required capacity.
 * @param count Non-null in/out entry count: input array capacity, output required/returned entry count.
 * A capacity query writes no entries. An undersized array is not modified; *count receives the required capacity.
 * On other failures, neither the output array nor *count is modified. No sentinel entry is written.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded; *count receives the number of clock sources.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} dev or count is null, or clockSources is null with a nonzero input count.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is closing.
 *         {@link AUDIO_DDK_IO_ERROR} Reading device descriptors failed.
 *         {@link AUDIO_DDK_BUFFER_TOO_SMALL} The array is too small; *count receives the required capacity.
 *         {@link AUDIO_DDK_MEMORY_ERROR} The result count cannot be represented by uint32_t.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_GetClockSources(Audio_Device* dev, AudioClockSourceInfo* clockSources, uint32_t* count);

/**
 * @brief Selects a clock source through an actually connected clock-selector input.
 *
 * Resolves terminal and selector connections, maps the source ID to an input index, and switches it as required.
 * Success means the device accepted the requested path. Set stream parameters with OH_AudioDdk_SetConfigParams.
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev Device handle.
 * @param clockId Actual clock source ID returned by OH_AudioDdk_GetClockSources.
 * @return {@link AUDIO_DDK_SUCCESS} The operation succeeded.
 *         {@link AUDIO_DDK_NO_PERM} Permission verification failed.
 *         {@link AUDIO_DDK_INVALID_PARAMETER} Invalid arguments or the requested clock source does not exist.
 *         {@link AUDIO_DDK_INIT_ERROR} The module has not been initialized.
 *         {@link AUDIO_DDK_SERVICE_ERROR} Communication with the DDK service failed.
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} The device is not open.
 *         {@link AUDIO_DDK_INVALID_OPERATION} The device is closing.
 *         {@link AUDIO_DDK_IO_ERROR} Clock-selector control transfer failed.
 *         {@link AUDIO_DDK_NOT_SUPPORTED} An actually connected selector input cannot be located.
 * @since 26.1.0
 */
int32_t OH_AudioDdk_SetClockSource(Audio_Device* dev, uint8_t clockId);

#ifdef __cplusplus
}
#endif

#endif // AUDIO_DDK_API_H
