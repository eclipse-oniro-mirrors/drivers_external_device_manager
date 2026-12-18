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
 * @brief 提供 USB 音频 DDK 接口及所需类型、宏和数据结构。
 *
 * @since 16
 */

/**
 * @file audio_ddk_api.h
 *
 * @brief 声明供 USB 主机访问音频设备的公开接口。
 *
 * @kit DriverDevelopmentKit
 * @library libaudio_ddk.z.so
 * @syscap SystemCapability.Driver.Audio.Extension
 * @since 16
 */

#ifndef AUDIO_DDK_API_H
#define AUDIO_DDK_API_H

#include <stdint.h>
#include "audio_ddk_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 初始化 Audio DDK。
 *
 * 重复调用会重新校验模块权限并复用已有连接。
 * 只有服务初始化和死亡监听登记均成功，才发布本次代理连接。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块初始化失败。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_MEMORY_ERROR} 内存不足。
 * @since 16
 */
int32_t OH_Audio_Init(void);

/**
 * @brief 释放 Audio DDK 模块连接。
 *
 * 结束本地连接并注销服务死亡监听，返回服务调用结果；服务调用失败时同样完成本地连接清理。
 * 调用前，应用先完成各方向停流和所有设备的 Close。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 * @since 16
 */
int32_t OH_Audio_Release(void);

/**
 * @brief 按 deviceId 打开 USB 音频设备。
 *
 * 整台设备独占使用。同一 deviceId 正在打开、已打开或尚未完成回收时，
 * 重复打开返回 {@link AUDIO_DDK_INVALID_OPERATION}。成功后通过 dev 交付句柄，失败时 *dev 保持调用前的值。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param deviceId 待操作设备的标识。
 * @param interfaceIndex 首次申请占用的接口编号。
 * @param dev 设备句柄。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 为空。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备已打开或尚未完成资源回收。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_MEMORY_ERROR} 内存不足。
 *         {@link AUDIO_DDK_IO_ERROR} 设备输入输出失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 未找到设备或接口。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 设备没有可识别的播放或采集等时端点。
 * @since 16
 */
int32_t OH_Audio_Open(uint64_t deviceId, uint8_t interfaceIndex, Audio_Device **dev);

/**
 * @brief 关闭 USB 音频设备。
 *
 * 成功后销毁本地句柄并将 *dev 置空。服务仍持有资源时保留 *dev，供应用再次 Close。
 * 原服务连接已确认死亡时，仅释放本地句柄并返回本地清理结果。
 * 关闭内部会停止录音交付并唤醒在途读取，成功返回后不再执行本连接的应用回调。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功，或服务已无归属本进程的该设备资源。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 或 *dev 为空。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败，或原连接已被后续 Init 替换。
 *         {@link AUDIO_DDK_IO_ERROR} 设备输入输出失败。
 *         {@link AUDIO_DDK_TIMEOUT} 服务未在等待窗口内完成资源回收。
 * @since 16
 */
int32_t OH_Audio_Close(Audio_Device **dev);

/**
 * @brief 查询设备与本版 DDK 共同支持的音频配置。
 *
 * 只返回设备真实声明且本版支持的整数 PCM 配置。调用成功后最多写入 32 项；
 * 返回项数少于 32 时，下一项 sampleRate 为 0；调用失败时输出列表保持原值。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param list 调用方提供的输出数组，容量至少 32 项。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 或 list 为空。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备正在关闭。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 设备没有本版支持的 PCM 配置。
 * @since 16
 */
int32_t OH_Audio_GetConfigParamsList(Audio_Device *dev, AudioParamsInfo *list);

/**
 * @brief 选择设备真实配置路径并准备本地资源。
 *
 * 按设备能力匹配配置，设置采样率和接口备用设置，准备所选方向的资源。
 * 配置成功后保存当前配置；修改设备期间发生失败时返回实际错误。
 * 切换 PCM 格式前，应用先停止受影响的流，并消费完旧数据或调用 Flush 丢弃旧数据。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param params 待选择的完整配置，忽略 maxPacketSize 输入。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数无效。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备正在关闭。
 *         {@link AUDIO_DDK_IO_ERROR} 设备配置失败。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 设备不支持该配置。
 * @since 16
 */
int32_t OH_Audio_SetConfigParams(Audio_Device *dev, const AudioParamsInfo *params);

/**
 * @brief 按当前配置启动播放。
 *
 * 首批所需 USB 传输必须提交成功，否则停止本次启动并返回实际错误。
 * StartPlay 前写入的数据会保留，启动后继续消费；需要显式反馈时先准备反馈接收。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 为空。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 没有有效的播放配置。
 *         {@link AUDIO_DDK_IO_ERROR} USB 传输提交失败。
 *         {@link AUDIO_DDK_MEMORY_ERROR} 内存不足。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 不支持该操作。
 * @since 16
 */
int32_t OH_Audio_StartPlay(Audio_Device *dev);

/**
 * @brief 停止播放及其必要反馈传输。
 *
 * 停止播放传输，等待提交线程、在途 USB 传输和完成回调退出后返回。
 * 有效配置与未消费数据保留，供后续 StartPlay 继续使用或由 Flush 显式清除。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 为空。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_IO_ERROR} 设备输入输出失败。
 *         {@link AUDIO_DDK_TIMEOUT} 传输或回调尚未完成收尾。
 * @since 16
 */
int32_t OH_Audio_StopPlay(Audio_Device *dev);

/**
 * @brief 同步排空已接受数据并停止所选方向。
 *
 * 播放方向等待已接受 PCM 完成 USB 传输，再停止播放并完成反馈收尾。
 * 采集方向要求先成功 StopCapture，再由客户端交付线程通过回调交完剩余完整帧。
 * 连接与有效配置保留；主动 Read 模式返回 AUDIO_DDK_INVALID_OPERATION。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param direction 方向：0 为播放，1 为采集。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 方向或设备句柄无效。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 所选方向状态不适用，或采集采用主动 Read。
 *         {@link AUDIO_DDK_IO_ERROR} 排空期间发生传输错误。
 *         {@link AUDIO_DDK_TIMEOUT} 传输或回调尚未完成收尾。
 * @since 16
 */
int32_t OH_Audio_Drain(Audio_Device *dev, uint8_t direction);

/**
 * @brief 清除所选方向的全部待处理数据。
 *
 * 保留连接和有效配置。播放须先停止并确认传输收尾；尚未起流的播放预填数据可直接清除。录音支持运行中同步清空。
 * 清理完成后保留原有运行或停止状态，清理两端待交付数据，采集溢出标志重置为 false。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param direction 方向：0 为播放，1 为采集。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 方向或设备句柄无效。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 播放仍在运行或播放传输尚未完成收尾。
 * @since 16
 */
int32_t OH_Audio_Flush(Audio_Device *dev, uint8_t direction);

/**
 * @brief 启动采集。
 *
 * 数据回调与错误回调须同时为空或同时非空：同时为空选择主动 Read，同时非空选择回调交付。
 * 回调函数由客户端交付线程串行调用，引用保留至下次 StartCapture 更新或 Close 释放句柄。
 * 应用应及时返回；回调内的异步处理需自行复制数据。回调可能在 StartCapture 返回前发生。
 * 回调内禁止同步调用 StopCapture、录音 Drain/Flush、Close、Release，控制操作由其他线程执行。
 * 应用回调处理数据或错误后及时返回；需要上述同步收尾操作时，通知控制线程执行。
 * 回调发出通知后即返回，由控制线程独立完成同步接口调用。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param dataCallback 采集数据回调；主动 Read 模式传空指针。
 * @param errorCallback 采集错误回调；主动 Read 模式传空指针。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 为空，或两个回调只有一个为空。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 缺少有效采集配置，或采集正在运行且需要保留本轮回调关联。
 *         {@link AUDIO_DDK_MEMORY_ERROR} 内存不足。
 *         {@link AUDIO_DDK_IO_ERROR} USB 传输提交失败。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 不支持该操作。
 * @since 16
 */
int32_t OH_Audio_StartCapture(Audio_Device *dev, AudioCaptureCallback dataCallback,
    AudioCaptureErrorCallback errorCallback);

/**
 * @brief 停止采集。
 *
 * 停止 USB 接收，再结束交付线程并等待已进入的应用回调返回。
 * 未读取或未交付的 PCM、回调引用及溢出报告保留，供后续读取、StartCapture 或录音 Drain 使用。
 * 成功返回前等待客户端交付线程及已进入的应用回调退出。
 * 成功后本轮应用回调交付已经结束；失败时保留回调引用。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 为空。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_IO_ERROR} 设备输入输出失败。
 *         {@link AUDIO_DDK_TIMEOUT} 传输、线程或回调尚未完成收尾。
 * @since 16
 */
int32_t OH_Audio_StopCapture(Audio_Device *dev);

/**
 * @brief 向播放队列写入 PCM 数据。
 *
 * 非阻塞调用，单次最多复制并传递 64 KiB 数据；原始 length 仍发送给服务用于帧对齐校验。
 * 原始请求长度须为当前 PCM 帧大小的整数倍；帧对齐校验失败时返回 AUDIO_DDK_INVALID_PARAMETER，接受量为 0。
 * 空间不足时允许部分写入，bytesWritten 表示实际接受量且始终按完整帧对齐。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param data 待提交的 PCM 数据。
 * @param length 原始请求长度，单位为字节。
 * @param bytesWritten 实际接受的字节数。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败、数据未按完整帧对齐，或设备没有有效播放配置。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 播放已因流错误终止。
 * @since 16
 */
int32_t OH_Audio_Write(Audio_Device *dev, const uint8_t *data, uint32_t length, uint32_t *bytesWritten);

/**
 * @brief 读取已采集的 PCM 数据。
 *
 * 非阻塞调用，单次最多处理 512 KiB。length 是任意字节数的输出容量，服务按完整 PCM 帧返回数据。
 * 容量不足一帧时，成功返回且 bytesRead 为 0。采集异常终止后先交付有效尾部，耗尽后再返回终止错误。
 * 正常 StopCapture 后读取空队列，成功返回且 bytesRead 为 0。overflow 报告上次报告后是否丢弃过完整帧。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param data 输出 PCM 缓冲区。
 * @param length 输出缓冲区容量，单位为字节。
 * @param bytesRead 实际交付字节数，按完整 PCM 帧对齐。
 * @param overflow 上次报告后发生过采集溢出时为 true。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev、data、bytesRead、overflow 为空，或 length 为 0。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_MEMORY_ERROR} 接收数据复制失败。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 本次打开尚未建立可读取的采集数据。
 *         {@link AUDIO_DDK_IO_ERROR} 采集因传输错误终止。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 采集因设备失联终止。
 *         {@link AUDIO_DDK_TIMEOUT} 采集因传输超时终止。
 * @since 16
 */
int32_t OH_Audio_Read(Audio_Device *dev, uint8_t *data, uint32_t length, uint32_t *bytesRead,
    bool *overflow);

/**
 * @brief 设置指定方向和控制声道的设备音量。
 *
 * volume 使用 UAC 定点值，单位为 1/256 dB；AUDIO_VOLUME_NEGATIVE_INFINITY 表示协议值 0x8000。
 * 将调用方提供的定点值按协议编码后发送到所选控制单元，返回本次控制传输结果。
 * 百分比映射、量程和步进选择由调用方处理，静音通过对应接口设置。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param direction 方向：0 为播放，1 为采集。
 * @param channel 控制声道：0 为主控，1～N 为对应逻辑声道。
 * @param volume UAC 定点音量，单位为 1/256 dB。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 为空。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备正在关闭。
 *         {@link AUDIO_DDK_IO_ERROR} 控制传输失败。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 所选目标没有可写音量控制。
 * @since 16
 */
int32_t OH_Audio_SetVolume(Audio_Device *dev, uint8_t direction, uint8_t channel, int16_t volume);

/**
 * @brief 读取指定方向和控制声道的当前设备音量。
 *
 * 返回设备实际提供的 UAC 定点音量，单位为 1/256 dB。输出仅在调用成功时有效；静音状态由 GetMute 读取。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param direction 方向：0 为播放，1 为采集。
 * @param channel 控制声道：0 为主控，1～N 为对应逻辑声道。
 * @param volume 输出音量，单位为 1/256 dB。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 或 volume 为空。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备正在关闭。
 *         {@link AUDIO_DDK_IO_ERROR} 控制传输失败，或实际长度不符合协议要求。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 所选目标没有可读音量控制。
 * @since 16
 */
int32_t OH_Audio_GetVolume(Audio_Device *dev, uint8_t direction, uint8_t channel, int16_t *volume);

/**
 * @brief 设置指定方向和控制声道的静音状态。
 *
 * 将 mute 转换为设备静音控制值并发送到所选目标，保留设备原有音量设置。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param direction 方向：0 为播放，1 为采集。
 * @param channel 控制声道：0 为主控，1～N 为对应逻辑声道。
 * @param mute true 表示静音，false 表示取消静音。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 为空。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备正在关闭。
 *         {@link AUDIO_DDK_IO_ERROR} 控制传输失败。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 所选目标没有可写静音控制。
 * @since 16
 */
int32_t OH_Audio_SetMute(Audio_Device *dev, uint8_t direction, uint8_t channel, bool mute);

/**
 * @brief 读取指定方向和控制声道的静音状态。
 *
 * 读取设备返回的静音状态，成功时写入 mute。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param direction 方向：0 为播放，1 为采集。
 * @param channel 控制声道：0 为主控，1～N 为对应逻辑声道。
 * @param mute 输出静音状态。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 或 mute 为空。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备正在关闭。
 *         {@link AUDIO_DDK_IO_ERROR} 控制传输失败，或实际长度不符合协议要求。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 所选目标没有可读静音控制。
 * @since 16
 */
int32_t OH_Audio_GetMute(Audio_Device *dev, uint8_t direction, uint8_t channel, bool *mute);

/**
 * @brief 查询指定方向和控制声道的真实音量量程。
 *
 * 本版仅表示单段量程，UAC2 设备返回多段时报告 AUDIO_DDK_NOT_SUPPORTED。
 * 查询失败时返回实际错误；音量和静音读写接口分别依据各自调用结果返回。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param direction 方向：0 为播放，1 为采集。
 * @param channel 控制声道：0 为主控，1～N 为对应逻辑声道。
 * @param range 输出音量量程，仅在成功时有效。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 或 range 为空。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备正在关闭。
 *         {@link AUDIO_DDK_IO_ERROR} 控制传输失败，或实际长度不符合协议要求。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 所选目标无可用音量量程，或 UAC2 返回多段量程。
 * @since 16
 */
int32_t OH_Audio_GetVolumeRange(Audio_Device *dev, uint8_t direction, uint8_t channel,
    AudioVolumeRange *range);

/**
 * @brief 查询指定控制目标的音量和静音能力。
 *
 * 读取设备描述符中所选方向、声道的音量和静音读写标志，并通过 capabilities 返回。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param direction 方向：0 为播放，1 为采集。
 * @param channel 控制声道：0 为主控，1～N 为对应逻辑声道。
 * @param capabilities 输出控制能力标志，仅在成功时有效。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 或 capabilities 为空。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备正在关闭。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 无法为所选目标定位唯一功能单元。
 * @since 16
 */
int32_t OH_Audio_GetControlCapabilities(Audio_Device *dev, uint8_t direction, uint8_t channel,
    AudioControlCapabilities *capabilities);

/**
 * @brief 发送原始 USB 控制请求。
 *
 * 请求字段与数据原样传递。requestType 的位 7 决定方向：OUT 发送 data，IN 将响应写入 data。
 * length 的有效范围为 0～65535 字节；零长度传输正常完成时返回成功。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param requestType USB 建立包的 bmRequestType 字段。
 * @param request USB 建立包的 bRequest 字段。
 * @param value USB 建立包的 wValue 字段。
 * @param index USB 建立包的 wIndex 字段。
 * @param data 按传输方向用作发送或接收的数据缓冲区。
 * @param length 数据阶段长度，单位为字节。
 * @param transferred 实际传输字节数，允许为空指针。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，或 length 超过 65535。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备正在关闭。
 *         {@link AUDIO_DDK_MEMORY_ERROR} IN 响应数据复制失败。
 *         {@link AUDIO_DDK_IO_ERROR} 控制传输失败。
 * @since 16
 */
int32_t OH_Audio_SendVendorRequest(Audio_Device *dev, uint8_t requestType, uint8_t request,
    uint16_t value, uint16_t index, uint8_t *data, uint32_t length, uint32_t *transferred);

/**
 * @brief 查询设备真实声明的时钟源。
 *
 * 成功时返回设备真实时钟源的交付数量，范围为 0～32。
 * 正常设备未声明 UAC2 时钟源时返回 0；描述符读取或解析失败时返回对应错误码，输出数组保持原值。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param clockSources 调用方提供的输出数组，容量至少 32 项。
 * @return 0～32：实际交付的时钟源数量。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，例如 dev 或 clockSources 为空。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备正在关闭。
 *         {@link AUDIO_DDK_IO_ERROR} 设备描述符读取失败。
 * @since 16
 */
int32_t OH_Audio_GetClockSources(Audio_Device *dev, AudioClockSourceInfo *clockSources);

/**
 * @brief 通过真实连接的时钟选择器输入选择时钟源。
 *
 * 解析设备终端和时钟选择器的连接，将 Clock Source ID 映射到对应输入序号，并按需发送切换请求。
 * 成功表示设备接受了所请求路径；音频流参数通过 OH_Audio_SetConfigParams 设置。
 *
 * @permission ohos.permission.ACCESS_DDK_AUDIO
 * @param dev 设备句柄。
 * @param clockId 由 OH_Audio_GetClockSources 返回的真实时钟源 ID。
 * @return {@link AUDIO_DDK_SUCCESS} 操作成功。
 *         {@link AUDIO_DDK_NO_PERM} 权限校验失败。
 *         {@link AUDIO_DDK_INVALID_PARAMETER} 参数校验失败，或请求的时钟源不存在。
 *         {@link AUDIO_DDK_INIT_ERROR} 模块尚未初始化。
 *         {@link AUDIO_DDK_SERVICE_ERROR} 与 DDK 服务通信失败。
 *         {@link AUDIO_DDK_DEVICE_NOT_FOUND} 设备未打开。
 *         {@link AUDIO_DDK_INVALID_OPERATION} 设备正在关闭。
 *         {@link AUDIO_DDK_IO_ERROR} 时钟选择器控制传输失败。
 *         {@link AUDIO_DDK_NOT_SUPPORTED} 无法定位真实连接的选择器输入。
 * @since 16
 */
int32_t OH_Audio_SetClockSource(Audio_Device *dev, uint8_t clockId);

#ifdef __cplusplus
}
#endif

#endif // 结束头文件保护：AUDIO_DDK_API_H
