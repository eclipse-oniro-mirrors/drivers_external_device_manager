# external_device_manager（外部设备管理器）API场景用法

面向SDD需求开发的场景知识：**需求场景 → API组合 → 用法骨架 → 约束检查点**。每节回答"要做X需求，用哪些API、怎么组合、坑在哪"。场景选取标准：SDD需求开发中反复出现的调用模式（控制面绑定、DDK数据面访问、协议特化访问、缓冲优化）。

> 源码基线：`88d3e022daa624ee7da959d147d11bdef9360adc`。单API契约见 [API实体知识](external_device_manager-Api.md)；新增API规范见 [api-conventions.md](api-conventions.md)。

## 场景：系统侧客户端绑定外设驱动扩展

| 子维度 | 内容 |
|---|---|
| 需求描述 | 系统组件需要在用户插入外设后查询设备并触发驱动扩展启动/停止。SDD设计先确定：调用方身份（持有绑定权限的系统方）、权限、异步边界（绑定结果是回调而非返回值） |
| 涉及API | 驱动扩展管理客户端：`DriverExtMgrClient::GetInstance()`、`QueryDevice`、`BindDevice`、`UnBindDevice`（见 [external_device_manager-Api.md](external_device_manager-Api.md) 驱动扩展管理客户端节） |
| 用法骨架 | 见下方代码块 |
| 约束检查点 | 权限 `ohos.permission.ACCESS_EXTENSIONAL_DEVICE_DRIVER`；BindDevice返回码仅表示受理，结果看OnConnect/OnDisconnect/OnUnBind回调（oneway，勿在回调内做阻塞长任务）；deviceId必须来自QueryDevice/QueryDeviceInfo；SA死亡后client自动重连（proxy_缓存失效重建） |
| 常见错误 | 把BindDevice返回0当作"驱动已就绪"——表现：立刻发消息失败；根因：受理≠完成；正确做法：在OnConnect收到ErrMsg::IsOk且drvExtObj非空后再使用驱动扩展对象 |

```cpp
// 佐证：test/unittest/driver_extension_manager_client_test/driver_extension_manager_client_test.cpp
// （QueryDevice001/BindDevice001/UnBindDevice001用例族）
auto &client = DriverExtMgrClient::GetInstance();

std::vector<std::shared_ptr<DeviceData>> devices;
UsbErrCode ret = client.QueryDevice(BusType::BUS_TYPE_USB, devices);  // 1. 查询
if (ret != UsbErrCode::EDM_OK) { /* 处理错误码（utils/include/edm_errors.h） */ return; }

sptr<IDriverExtMgrCallback> callback = new MyDriverExtMgrCallback();  // 实现三个oneway回调
ret = client.BindDevice(devices[0]->deviceId, callback);              // 2. 绑定（受理语义）
if (ret != UsbErrCode::EDM_OK) { /* 受理失败 */ return; }
// 3. 等OnConnect(deviceId, drvExtObj, errMsg)回调；errMsg.IsOk()且drvExtObj非空即成功
// 4. 收尾：client.UnBindDevice(deviceId); OnUnBind回调确认解绑完成
```

## 场景：驱动扩展内用USB DDK访问USB设备

| 子维度 | 内容 |
|---|---|
| 需求描述 | 驱动扩展（DriverExtensionAbility进程内）对已绑定的USB设备做描述符读取与批量/中断传输。SDD设计先确定：权限持有方（驱动扩展应用）、Init先行的调用次序、缓冲资源的释放责任 |
| 涉及API | USB DDK：`OH_Usb_Init`、`OH_Usb_GetDeviceDescriptor`、`OH_Usb_ClaimInterface`、`OH_Usb_SendPipeRequest`、`OH_Usb_ReleaseInterface`、`OH_Usb_Release`（见 [external_device_manager-Api.md](external_device_manager-Api.md) USB DDK节） |
| 用法骨架 | 见下方代码块 |
| 约束检查点 | 权限 `ohos.permission.ACCESS_DDK_USB`；必须先Init（未Init返回USB_DDK_INVALID_OPERATION）；interfaceIndex对应bInterfaceNumber；GetConfigDescriptor的结果须FreeConfigDescriptor；UsbRequestPipe的endpoint方向要与读/写匹配（26.1.0的WritePipe/ReadPipe注释明示方向不匹配返回INVALID_PARAMETER） |
| 常见错误 | 传输长度误读——表现：transferredLength为垃圾值；根因：该字段仅在返回0时有效；正确做法：先判返回码再用transferredLength |

```cpp
// 佐证：test/unittest/ddk_usb_test/ddk_usb_emulator_test.cpp（OH_Usb_Init/GetDeviceDescriptor/GetConfigDescriptor等用例）
int32_t ret = OH_Usb_Init();                       // 1. 初始化DDK（唯一先行动作）
if (ret != USB_DDK_SUCCESS) { /* NO_PERM=201/INVALID_OPERATION=27400002 */ }

struct UsbDeviceDescriptor desc;
OH_Usb_GetDeviceDescriptor(deviceId, &desc);       // 2. 设备描述符

uint64_t interfaceHandle = 0;
ret = OH_Usb_ClaimInterface(deviceId, interfaceIndex, &interfaceHandle);  // 3. 占用接口
if (ret != USB_DDK_SUCCESS) { /* DEVICE_BUSY场景错误处理 */ }

struct UsbDdkConfigDescriptor *config = nullptr;
ret = OH_Usb_GetConfigDescriptor(deviceId, configIndex, &config);
if (ret == USB_DDK_SUCCESS) { /* 遍历config->interface...用完必须释放 */
    OH_Usb_FreeConfigDescriptor(config);
}

struct UsbRequestPipe pipe = {interfaceHandle, timeoutMs, endpoint};
ret = OH_Usb_SendPipeRequest(&pipe, devMmap);      // 4. 中断/批量传输（同步）
OH_Usb_ReleaseInterface(interfaceHandle);          // 5. 释放接口
OH_Usb_Release();                                  // 6. 释放DDK
```

## 场景：USB串口设备读写

| 子维度 | 内容 |
|---|---|
| 需求描述 | 驱动扩展内对USB串口（ACM协议）外设配置波特率/流控并读写数据。SDD设计先确定：超时策略（阻塞/立即返回/限时）、接口定位方式（deviceId+interfaceIndex） |
| 涉及API | USB Serial DDK：`OH_UsbSerial_Init`、`OH_UsbSerial_Open`、`OH_UsbSerial_SetBaudRate`、`OH_UsbSerial_SetTimeout`、`OH_UsbSerial_Read`、`OH_UsbSerial_Write`、`OH_UsbSerial_Close`、`OH_UsbSerial_Release`（见 [external_device_manager-Api.md](external_device_manager-Api.md) USB Serial DDK节） |
| 用法骨架 | 见下方代码块 |
| 约束检查点 | 权限 `ohos.permission.ACCESS_DDK_USB_SERIAL`；Open的interfaceIndex必须是支持ACM的接口（DEVICE_NOT_FOUND=31600006的常见根因）；timeout范围[-1,25500]且按100ms取整——设计限时时勿按毫秒精度假设；Read/Write的bufferSize为0返回INVALID_PARAMETER |
| 常见错误 | 超时后以为读满——表现：bytesRead小于bufferSize即返回；根因：超时到达即返回已有数据；正确做法：循环Read直到凑足长度或主动放弃 |

```cpp
// 佐证：test/unittest/ddk_usb_serial_test/ddk_usb_serial_test.cpp
int32_t ret = OH_UsbSerial_Init();
if (ret != USB_SERIAL_DDK_SUCCESS) { return; }

UsbSerial_Device *dev = nullptr;
ret = OH_UsbSerial_Open(deviceId, interfaceIndex, &dev);   // ACM接口
if (ret != USB_SERIAL_DDK_SUCCESS) { OH_UsbSerial_Release(); return; }

OH_UsbSerial_SetBaudRate(dev, baudRate);
OH_UsbSerial_SetTimeout(dev, 1000);                        // 1000ms→按100ms取整

uint32_t readLen = 0;
ret = OH_UsbSerial_Read(dev, buf, sizeof(buf), &readLen);  // 阻塞/限时读
if (ret == USB_SERIAL_DDK_SUCCESS) { /* 使用buf前readLen字节 */ }
ret = OH_UsbSerial_Write(dev, out, outLen, &written);

OH_UsbSerial_Close(&dev);          // 二级指针，释放后置空
OH_UsbSerial_Release();
```

## 场景：SCSI外设读写（U盘类存储）

| 子维度 | 内容 |
|---|---|
| 需求描述 | 驱动扩展内对UAS协议SCSI外设做容量探测与逻辑块读写。SDD设计先确定：数据缓冲来源（DeviceMemMap）、命令失败后的sense处理链路 |
| 涉及API | SCSI Peripheral DDK：`OH_ScsiPeripheral_Init`、`OH_ScsiPeripheral_Open`、`OH_ScsiPeripheral_Inquiry`、`OH_ScsiPeripheral_ReadCapacity10`、`OH_ScsiPeripheral_Read10`、`OH_ScsiPeripheral_Write10`、`OH_ScsiPeripheral_RequestSense`、`OH_ScsiPeripheral_ParseBasicSenseInfo`、`OH_ScsiPeripheral_Close`、`OH_ScsiPeripheral_Release`（见 [external_device_manager-Api.md](external_device_manager-Api.md) SCSI Peripheral DDK节） |
| 用法骨架 | 见下方代码块 |
| 约束检查点 | 权限 `ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL`；Open的interfaceIndex对应UAS接口；Read10/Write10的request->data为空返回INVALID_PARAMETER；CreateDeviceMemMap的devMmap须Destroy释放；ParseBasicSenseInfo要求senseDataLen≥SCSIPERIPHERAL_MIN_FIXED_FORMAT_SENSE（Fixed格式）或≥SCSIPERIPHERAL_MIN_DESCRIPTOR_FORMAT_SENSE（Descriptor格式） |
| 常见错误 | 命令失败只看错误码——表现：拿不到失败细节；根因：SCSI命令的失败细节在sense数据里；正确做法：TIMEOUT/IO_ERROR后调RequestSense再ParseBasicSenseInfo取sense键 |

```cpp
// 佐证：test/unittest/ddk_scsi_test/ddk_scsi_test.cpp、ddk_scsi_success_test.cpp
int32_t ret = OH_ScsiPeripheral_Init();
ScsiPeripheral_Device *dev = nullptr;
ret = OH_ScsiPeripheral_Open(deviceId, interfaceIndex, &dev);   // UAS接口
if (ret != SCSIPERIPHERAL_DDK_SUCCESS) { OH_ScsiPeripheral_Release(); return; }

ScsiPeripheral_InquiryRequest inqReq = {0};
ScsiPeripheral_InquiryInfo inqInfo = {0};
ScsiPeripheral_Response resp = {0};
OH_ScsiPeripheral_Inquiry(dev, &inqReq, &inqInfo, &resp);       // 探测逻辑单元

ScsiPeripheral_CapacityInfo cap = {0};
ScsiPeripheral_ReadCapacityRequest capReq = {0};
OH_ScsiPeripheral_ReadCapacity10(dev, &capReq, &cap, &resp);    // 容量

ScsiPeripheral_IORequest ioReq = {0};                            // ioReq.data指向设备内存映射缓冲
ret = OH_ScsiPeripheral_Read10(dev, &ioReq, &resp);
if (ret != SCSIPERIPHERAL_DDK_SUCCESS) {                         // 失败→取sense
    ScsiPeripheral_RequestSenseRequest senseReq = {0};
    OH_ScsiPeripheral_RequestSense(dev, &senseReq, &resp);
    ScsiPeripheral_BasicSenseInfo senseInfo = {0};
    OH_ScsiPeripheral_ParseBasicSenseInfo(senseReq.senseData, senseReq.senseDataLen, &senseInfo);
}
OH_ScsiPeripheral_Close(&dev);
OH_ScsiPeripheral_Release();
```

## 场景：HID虚拟输入设备创建与事件注入

| 子维度 | 内容 |
|---|---|
| 需求描述 | 无实体输入设备场景（自动化/模拟输入）创建虚拟HID设备并注入键鼠事件。SDD设计先确定：设备能力声明（Hid_EventProperties数组）、事件收尾约定（SYN_REPORT） |
| 涉及API | HID DDK（@since 11批）：`OH_Hid_CreateDevice`、`OH_Hid_EmitEvent`、`OH_Hid_DestroyDevice`（见 [external_device_manager-Api.md](external_device_manager-Api.md) HID DDK节） |
| 用法骨架 | 见下方代码块 |
| 约束检查点 | 权限 `ohos.permission.ACCESS_DDK_HID`；Hid_Device的properties数组与propLength一致；事件列表末尾须含HID_SYN_REPORT收尾（Linux输入协议约定）；CreateDevice返回负数即失败（返回值为deviceId） |
| 常见错误 | 注入事件"无效果"——表现：系统不响应；根因：缺SYN_REPORT收尾事件，事件未提交；正确做法：每次EmitEvent列表以HID_SYN_REPORT结束 |

```cpp
// 佐证：test/unittest/ddk_hid_test/ddk_hid_emulator_test.cpp
Hid_Device hidDevice = {
    .deviceName = "virtual_keyboard",
    .vendorId = 0x1234, .productId = 0x5678,
    .properties = nullptr, .propLength = 0,
};
Hid_EventProperties evProps = {0};
evProps.hidEventTypes.hidEventType = nullptr;
evProps.hidKeys.hidKeyCode = keyCodes;          // Hid_KeyCode数组
evProps.hidKeys.length = keyCount;

int32_t deviceId = OH_Hid_CreateDevice(&hidDevice, &evProps);  // 返回非负=成功
if (deviceId < 0) { /* HID_DDK_*错误码处理 */ return; }

Hid_EmitItem items[] = {
    {HID_EV_KEY, HID_KEY_A, 1},                 // 按下A
    {HID_EV_SYN, HID_SYN_REPORT, 0},            // 收尾提交
};
OH_Hid_EmitEvent(deviceId, items, sizeof(items) / sizeof(items[0]));

OH_Hid_DestroyDevice(deviceId);                 // 用毕销毁
```

## 场景：共享内存优化DDK批量传输

| 子维度 | 内容 |
|---|---|
| 需求描述 | 大块数据经USB DDK传输时以共享内存替代普通缓冲，降低拷贝开销。SDD设计先确定：缓冲生命周期责任方（驱动扩展自己创建/映射/销毁全链负责）、MapType权限值 |
| 涉及API | Base DDK：`OH_DDK_CreateAshmem`、`OH_DDK_MapAshmem`、`OH_DDK_UnmapAshmem`、`OH_DDK_DestroyAshmem`；组合USB DDK的 `OH_Usb_SendPipeRequestWithAshmem`（@since 12）（见 [external_device_manager-Api.md](external_device_manager-Api.md) Base DDK节与USB DDK节） |
| 用法骨架 | 见下方代码块 |
| 约束检查点 | ashmem四步生命周期闭环（创建→映射→传输→解除映射→销毁），任一步缺失即泄漏（CreateAshmem注释明示）；SendPipeRequestWithAshmem的ashmem须来自OH_DDK_CreateAshmem；传输后transferredLength回写进DDK_Ashmem结构 |
| 常见错误 | 只Destroy不Unmap（或反之）——表现：句柄/映射残留；根因：四操作非自动级联；正确做法：严格按Unmap→Destroy顺序成对释放 |

```cpp
// 佐证：test/unittest/ddk_base_test/ddk_base_test.cpp（ashmem生命周期用例）
DDK_Ashmem *ashmem = nullptr;
DDK_RetCode ret = OH_DDK_CreateAshmem(name, size, &ashmem);   // 1. 创建
if (ret != DDK_SUCCESS) { return; }

ret = OH_DDK_MapAshmem(ashmem, mapType);                      // 2. 映射（保护权限值）
if (ret != DDK_SUCCESS) { OH_DDK_DestroyAshmem(ashmem); return; }

// 3. 组合USB DDK（@since 12）：
//    struct UsbRequestPipe pipe = {interfaceHandle, timeout, endpoint};
//    int32_t usbRet = OH_Usb_SendPipeRequestWithAshmem(&pipe, ashmem);
//    ashmem->transferredLength 在返回USB_DDK_SUCCESS时有效

OH_DDK_UnmapAshmem(ashmem);                                   // 4. 解除映射
OH_DDK_DestroyAshmem(ashmem);                                 // 5. 销毁
```
