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

#ifndef AUDIO_DDK_TYPES_H
#define AUDIO_DDK_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 定义 Audio DDK 错误码。
 *
 * @since 16
 */
typedef enum {
    /** @error 操作成功。 */
    AUDIO_DDK_SUCCESS = 0,
    /** @error 权限不足。 */
    AUDIO_DDK_NO_PERM = 201,
    /** @error 参数无效。 */
    AUDIO_DDK_INVALID_PARAMETER = 401,
    /** @error 内存不足、复制失败、初始化失败或映射失败。 */
    AUDIO_DDK_MEMORY_ERROR = 31800001,
    /** @error 当前状态不允许该操作。 */
    AUDIO_DDK_INVALID_OPERATION = 31800002,
    /** @error 设备输入输出操作失败。 */
    AUDIO_DDK_IO_ERROR = 31800003,
    /** @error 传输或等待超时。 */
    AUDIO_DDK_TIMEOUT = 31800004,
    /** @error 模块初始化失败或尚未初始化。 */
    AUDIO_DDK_INIT_ERROR = 31800005,
    /** @error 与 Audio DDK 服务通信失败。 */
    AUDIO_DDK_SERVICE_ERROR = 31800006,
    /** @error 未找到设备。 */
    AUDIO_DDK_DEVICE_NOT_FOUND = 31800007,
    /** @error 设备或操作不受支持。 */
    AUDIO_DDK_NOT_SUPPORTED = 31800008,
} AudioDdkErrCode;

/**
 * @brief 整数 PCM 样本格式。
 *
 * 枚举同时表示有效位深和每个样本的存储容器，多字节样本采用 UAC 小端排列。
 * AUDIO_PCM_24_IN32 使用 32 位容器的高 24 位保存有效数据，低 8 位为 0。
 *
 * @since 16
 */
typedef enum {
    /** 有符号 8 位 PCM，每样本 1 字节，静音值为 0x00。 */
    AUDIO_PCM_S8 = 0,
    /** 无符号 8 位 PCM，每样本 1 字节，静音值为 0x80。 */
    AUDIO_PCM_U8,
    /** 有符号 16 位 PCM，每样本 2 字节。 */
    AUDIO_PCM_16,
    /** 有符号 24 位 PCM，每样本紧凑存储为 3 字节。 */
    AUDIO_PCM_24_PACKED,
    /** 有符号 24 位 PCM，每样本占 4 字节，高 24 位有效。 */
    AUDIO_PCM_24_IN32,
    /** 有符号 32 位整数 PCM，每样本 4 字节。 */
    AUDIO_PCM_32,
} AudioPcmFormat;

/**
 * @brief 一套完整的音频配置。
 *
 * 由 {@link OH_Audio_GetConfigParamsList} 返回，并供 {@link OH_Audio_SetConfigParams} 选择。
 * 前五项共同定位配置；maxPacketSize 是查询返回的只读属性，设置时忽略其输入值。
 *
 * @since 16
 */
typedef struct {
    uint32_t sampleRate;        /**< 采样率，单位为 Hz。 */
    uint8_t channels;           /**< 交错排列的逻辑声道数，范围为 1～8。 */
    AudioPcmFormat format;      /**< 整数 PCM 格式及其存储容器。 */
    uint8_t direction;          /**< 方向：0 为播放，1 为采集。 */
    uint8_t endpoint;           /**< 等时端点地址，例如 0x03 为播放 OUT，0x83 为采集 IN。 */
    uint16_t maxPacketSize;     /**< 该路径每个服务间隔可传输的最大有效字节数。 */
} AudioParamsInfo;

/**
 * @brief 使用 UAC 定点单位的音量量程。
 *
 * min、max 和 step 的单位均为 1/256 dB；step 为设备报告的调整步进。
 * 本版仅表示单段量程。
 *
 * @since 16
 */
typedef struct {
    int16_t min;        /**< 最小有限音量，单位为 1/256 dB。 */
    int16_t max;        /**< 最大有限音量，单位为 1/256 dB。 */
    uint16_t step;      /**< 设备声明的调整步进，单位为 1/256 dB。 */
} AudioVolumeRange;

/**
 * @brief 指定方向和控制声道的音量、静音能力。
 *
 * 声道 0 为主控，1～N 为对应逻辑声道。标志仅反映所选目标的设备描述符声明。
 *
 * @since 16
 */
typedef struct {
    bool volumeReadable;    /**< 设备声明音量可读。 */
    bool volumeWritable;    /**< 设备声明音量可写。 */
    bool muteReadable;      /**< 设备声明静音状态可读。 */
    bool muteWritable;      /**< 设备声明静音状态可写。 */
} AudioControlCapabilities;

/**
 * @brief 采集数据回调类型。
 *
 * 数据归 DDK 所有，仅在本次回调执行期间有效；需要后续使用时，应用应在返回前复制。
 * overflow 表示上次溢出报告后是否因采集队列空间不足丢弃过完整 PCM 帧。
 *
 * @param bufferData 由 DDK 持有的采集 PCM 数据，应用在本次回调有效期内访问。
 * @param len 数据字节数，始终为当前 PCM 帧大小的整数倍。
 * @param overflow 上次报告后发生过采集队列溢出时为 true。
 * @since 16
 */
typedef void (*AudioCaptureCallback)(const uint8_t *bufferData, uint32_t len, bool overflow);

/**
 * @brief 采集终止错误回调类型。
 *
 * 客户端交付线程在采集终止错误或 IPC 失败时通知一次，携带对应的公开错误码。
 *
 * @param errorCode {@link AudioDdkErrCode} 中的公开错误码。
 * @since 16
 */
typedef void (*AudioCaptureErrorCallback)(int32_t errorCode);

/**
 * @brief 设备时钟源信息。
 *
 * controls 保留真实 UAC2 Clock Source 的 bmControls 字段，描述频率和有效性控制能力。
 * 时钟源的选择路径由设备连接的 Clock Selector 决定。
 *
 * @since 16
 */
typedef struct {
    uint8_t clockId;           /**< 设备真实时钟源 ID。 */
    uint8_t controls;          /**< Clock Source 的 bmControls；位 1:0 表示采样频率控制能力。 */
    char clockName[64];        /**< 时钟源名称。 */
} AudioClockSourceInfo;

/**
 * @brief 表示负无穷衰减的 UAC 定点值。
 *
 * UAC 音量协议编码为 0x8000，表示负无穷衰减。
 *
 * @since 16
 */
#define AUDIO_VOLUME_NEGATIVE_INFINITY INT16_MIN

/**
 * @brief Audio 设备句柄类型，由 Open 创建、Close 释放，应用通过指针引用本次设备连接。
 *
 * @since 16
 */
typedef struct Audio_Device Audio_Device;

#ifdef __cplusplus
}
#endif

#endif // 结束头文件保护：AUDIO_DDK_TYPES_H
