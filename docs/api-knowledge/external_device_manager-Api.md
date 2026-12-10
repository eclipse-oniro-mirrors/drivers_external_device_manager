# external_device_manager（外部设备管理器）API实体知识

按API组组织，每组一张五维表：**接口定义、语义与场景、规格与约束、知识关联、代码与符号**。路径相对仓根；涉及的运行机制细节见 [../knowledge/](../knowledge/)，本页聚焦"对外契约"。

> 源码基线：`88d3e022daa624ee7da959d147d11bdef9360adc`。API分组与总览见 [api-inventory.md](api-inventory.md)；只摘录本模块**对外承诺**的方法，内部辅助函数不入本页。

## 驱动扩展管理客户端（DriverExtMgrClient / IDriverExtMgr）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/innerkits/driver_ext_mgr_client.h`（目标 `driver_ext_mgr_client`，声明于 `interfaces/innerkits/BUILD.gn` 并发布为bundle.json inner_kits；导出符号受 `interfaces/innerkits/driver_ext_mgr_client.map` 约束） |
| 关键方法 | `QueryDevice(uint32_t busType, std::vector<std::shared_ptr<DeviceData>> &devices)` 按总线类型查询设备；`BindDevice(uint64_t deviceId, const sptr<IDriverExtMgrCallback> &connectCallback)` 绑定设备触发驱动扩展启动；`UnBindDevice(uint64_t deviceId)` 解绑；`BindDriverWithDeviceId` / `UnbindDriverWithDeviceId` 按deviceId绑定/解绑驱动；`QueryDeviceInfo`（全量与按deviceId两个重载）查询设备信息与匹配状态；`QueryDriverInfo`（全量与按driverUid两个重载）查询驱动包信息；`NotifyUsbPeripheralFault(const std::string &domain, const std::string &faultName)` 上报USB外设故障 |
| 数据类型 | `interfaces/innerkits/driver_ext_mgr_types.h`：DeviceData（busType/deviceId/descripton）、USBDevice（productId/vendorId）、DeviceInfoData（deviceId/isDriverMatched/driverUid）、USBDeviceInfoData（含USBInterfaceDesc列表）、DriverInfoData（driverUid/driverName/bundleSize/version/description）、USBDriverInfoData（pids/vids）、ErrMsg（errCode+msg）；错误码枚举UsbErrCode见 `utils/include/edm_errors.h`；deviceId编码规则见 [../knowledge/glossary.md](../knowledge/glossary.md) |
| 获取方式 | `DriverExtMgrClient::GetInstance()`（DelayedRefSingleton）；内部经SystemAbilityManager的 `CheckSystemAbility(HDF_EXTERNAL_DEVICE_MANAGER_SA_ID)`（SA 5110）取得代理并注册死亡通知，实现在 `frameworks/native/driver_ext_mgr_client.cpp` |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 设备/驱动包生命周期管理与信息查询。**BindDevice/BindDriverWithDeviceId的返回值是"受理"语义**：绑定结果经 `IDriverExtMgrCallback::OnConnect` 异步回调（ErrMsg携带结果，drvExtObj为驱动扩展远程对象）——受理成功不等于驱动扩展启动完成 |
| 典型调用流程 | GetInstance → Connect（查5110代理、iface_cast、AddDeathRecipient）→ Proxy封包IPC（接口码取自 `interfaces/innerkits/hdf_ext_devmgr_interface_code.h`）→ SA侧Stub校验权限后分发（`services/native/driver_extension_manager/src/driver_ext_mgr.cpp`）→ 同步返回错误码；绑定类交易另经oneway回调异步通知结果 |
| 前置条件 | SA 5110（进程hdf_ext_devmgr）可按需拉起（`sa_profile/hdf_ext_devmgr.cfg` 中ondemand=true）；调用方持有对应权限（见规格与约束）；BindDevice的deviceId应来自QueryDevice/QueryDeviceInfo结果 |
| 后置状态 | 绑定成功后驱动扩展Ability拉起、设备-驱动匹配关系建立（机制见 [../knowledge/edm-Technology.md](../knowledge/edm-Technology.md)）；客户端缓存的proxy_在SA死亡时由DeathRecipient清空，下次调用自动重连 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | BindDevice/UnBindDevice（及BindDriverWithDeviceId/UnbindDriverWithDeviceId）需 `ohos.permission.ACCESS_EXTENSIONAL_DEVICE_DRIVER`；QueryDeviceInfo/QueryDriverInfo需 `ohos.permission.ACCESS_DDK_DRIVERS`（两个权限常量位于 `services/native/driver_extension_manager/src/driver_ext_mgr.cpp` 顶部）；SA进程自身system_basic APL |
| 错误码 | `utils/include/edm_errors.h` 的UsbErrCode：EDM_OK=0，其余自ErrCodeOffset(SUBSYS_DRIVERS, 1)起（EDM_NOK、EDM_ERR_GET_SYSTEM_ABILITY_MANAGER_FAILED、EDM_ERR_GET_SERVICE_FAILED、EDM_ERR_INVALID_PARAM、EDM_ERR_NO_PERM、EDM_ERR_NOT_SYSTEM_APP、EDM_ERR_SERVICE_NOT_BOUND等）；客户端将代理层ERR_INVALID_VALUE/ERR_INVALID_DATA分别翻译为EDM_ERR_INVALID_OBJECT/EDM_ERR_INVALID_PARAM（`frameworks/native/driver_ext_mgr_client.cpp` 的ProxyRetTranslate） |
| 线程与并发 | 客户端以mutex_保护proxy_缓存（`interfaces/innerkits/driver_ext_mgr_client.h`）；OnConnect/OnDisconnect/OnUnBind为oneway回调，在binder线程池执行，实现方不应在其中执行阻塞长任务 |
| 容量与配额 | 无头文件声明的数量/频率限额 |
| 稳定性等级 | IPC接口码1-8冻结（码9预留、INVALID_CODE=10为哨兵，见 `interfaces/innerkits/hdf_ext_devmgr_interface_code.h` 注释）；IDL为Proxy/Stub生成源，禁止手改生成物；inner_kits导出面签名变更需兼容评审，详见 [api-conventions.md](api-conventions.md) |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | samgr（SA注册/查询）、BundleManager（驱动包HAP安装状态）、bus extension（USB设备枚举，机制见 [../knowledge/architecture.md](../knowledge/architecture.md)） |
| 下游影响 | 绑定触发DriverExtensionAbility生命周期；驱动包/设备事件上报HiSysEvent（`hisysevent.yaml` 的EXT_DEVICE_EVENT等） |
| 平级关联 | 与五组DDK分工：本组管理"控制面"（设备/驱动包生命周期与查询），DDK在驱动扩展进程内做"数据面"访问（USB/HID/SCSI/Serial传输） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/innerkits/driver_ext_mgr_client.h`；IDL：`interfaces/innerkits/IDriverExtMgr.idl`、`interfaces/innerkits/IDriverExtMgrCallback.idl` |
| 实现入口 | 客户端 `frameworks/native/driver_ext_mgr_client.cpp`；SA侧 `services/native/driver_extension_manager/src/driver_ext_mgr.cpp`（权限校验与分发）；IPC数据类型序列化 `services/native/driver_extension_manager/src/driver_ext_mgr_types.cpp` |
| IPC接口码/协议 | `interfaces/innerkits/hdf_ext_devmgr_interface_code.h`（enum DriverExtMgrInterfaceCode，1-8） |
| 测试参考 | `test/unittest/driver_extension_manager_client_test/driver_extension_manager_client_test.cpp`（QueryDevice001/BindDevice001/UnBindDevice001等用例可作标准用法范例） |

## Base DDK（共享内存管理）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/ddk/base/ddk_api.h`（目标 `ddk_base`，`frameworks/ddk/base/BUILD.gn`，以公共C API动态库发布，导出符号受 `frameworks/ddk/base/libddk_base.map` 约束） |
| 关键方法 | `OH_DDK_CreateAshmem(const uint8_t *name, uint32_t size, DDK_Ashmem **ashmem)` 创建共享内存；`OH_DDK_MapAshmem(DDK_Ashmem *ashmem, const uint8_t ashmemMapType)` 映射到用户空间；`OH_DDK_UnmapAshmem(DDK_Ashmem *ashmem)` 解除映射；`OH_DDK_DestroyAshmem(DDK_Ashmem *ashmem)` 销毁 |
| 数据类型 | DDK_Ashmem（ashmemFd/address/size/offset/bufferLength/transferredLength），定义于 `interfaces/ddk/base/ddk_types.h` |
| 获取方式 | 公共C函数，链接ddk_base库直接调用 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 为DDK批量数据传输提供共享内存缓冲（配合 `interfaces/ddk/usb/usb_ddk_api.h` 的OH_Usb_SendPipeRequestWithAshmem使用）。四操作构成生命周期：创建→映射→使用→解除映射/销毁 |
| 典型调用流程 | CreateAshmem → MapAshmem → 传输API使用缓冲 → UnmapAshmem → DestroyAshmem；同步调用，无回调 |
| 前置条件 | @since 12；syscap SystemCapability.Driver.DDK.Extension；头文件未声明权限要求 |
| 后置状态 | 头文件明确提示：未销毁不再使用的共享内存会资源泄漏（CreateAshmem注释）；Destroy后指针不可再用 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 无（`interfaces/ddk/base/ddk_api.h` 各API未声明@permission） |
| 错误码 | DDK_RetCode（`interfaces/ddk/base/ddk_types.h`）：DDK_SUCCESS=0、DDK_FAILURE=28600001、DDK_INVALID_PARAMETER=28600002、DDK_INVALID_OPERATION=28600003、DDK_NULL_PTR=28600004；返回负值表示失败 |
| 线程与并发 | 同步C函数；跨线程共享DDK_Ashmem需调用方自行同步（头文件未承诺线程安全） |
| 容量与配额 | 无头文件声明的尺寸上限 |
| 稳定性等级 | @since 12公共DDK API，评审冻结：签名/参数/返回码值/@since不得破坏性变更 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | c_utils、hilog（`frameworks/ddk/base/BUILD.gn` external_deps，无IPC/HDI依赖） |
| 下游影响 | USB DDK的ashmem传输路径（OH_Usb_SendPipeRequestWithAshmem，@since 12） |
| 平级关联 | USB DDK的OH_Usb_CreateDeviceMemMap提供设备内存映射缓冲，与ashmem路径并列（传输机制见 [../knowledge/edm-Technology.md](../knowledge/edm-Technology.md) DDK章节） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/ddk/base/ddk_api.h`、`interfaces/ddk/base/ddk_types.h` |
| 实现入口 | `frameworks/ddk/base/ddk_api.cpp` |
| IPC接口码/协议 | 无（进程内实现，不依赖SA 5110） |
| 测试参考 | `test/unittest/ddk_base_test/ddk_base_test.cpp`、`test/unittest/ddk_base_test/ddk_base_emulator_test.cpp` |

## USB DDK（USB主机侧数据面访问）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/ddk/usb/usb_ddk_api.h`（实现 `frameworks/ddk/usb/usb_ddk_api.cpp`，构建定义 `frameworks/ddk/usb/BUILD.gn`，以公共C API动态库发布） |
| 关键方法 | 初始化/释放：`OH_Usb_Init`（@since 10）、`OH_Usb_Release`（10）、`OH_Usb_ReleaseResource`（14）；描述符：`OH_Usb_GetDeviceDescriptor`、`OH_Usb_GetConfigDescriptor`、`OH_Usb_FreeConfigDescriptor`（10）；接口：`OH_Usb_ClaimInterface`、`OH_Usb_ReleaseInterface`、`OH_Usb_SelectInterfaceSetting`、`OH_Usb_GetCurrentInterfaceSetting`（10）；控制/管道传输：`OH_Usb_SendControlReadRequest`、`OH_Usb_SendControlWriteRequest`、`OH_Usb_SendPipeRequest`（10）、`OH_Usb_SendPipeRequestWithAshmem`（12）、`OH_Usb_ControlTransfer`（26.0.0）、`OH_Usb_WritePipe`、`OH_Usb_ReadPipe`（26.1.0）；缓冲：`OH_Usb_CreateDeviceMemMap`、`OH_Usb_DestroyDeviceMemMap`（10）、`OH_Usb_CreateDeviceMemBuffer`、`OH_Usb_DestroyDeviceMemBuffer`（26.1.0）；枚举：`OH_Usb_GetDevices`（16）、`OH_Usb_GetNonRootHubs`（26.0.0） |
| 数据类型 | `interfaces/ddk/usb/usb_ddk_types.h`：UsbControlRequestSetup、UsbDeviceDescriptor、UsbDdkConfigDescriptor（含interface/altsetting/extra）、UsbRequestPipe（interfaceHandle/timeout/endpoint）、UsbDeviceMemMap、Usb_DeviceArray（@since 16）、Usb_NonRootHubArray（@since 26.0.0，ID由总线号左移32位加设备地址构成） |
| 获取方式 | 公共C函数，链接USB DDK动态库直接调用；Init完成DDK服务连接后才可调用其余多数API |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | USB主机侧访问：描述符读取、接口claim/alternate设置、控制传输与中断/批量管道传输、设备内存缓冲。OH_Usb_SendPipeRequest族同步返回；**transferredLength语义**：实际传输长度仅在返回0时有效（@since 26.1.0 API的注释明确该约定） |
| 典型调用流程 | OH_Usb_Init → OH_Usb_GetDeviceDescriptor/GetConfigDescriptor → OH_Usb_ClaimInterface →（SelectInterfaceSetting）→ SendPipeRequest/ControlTransfer → OH_Usb_ReleaseInterface → OH_Usb_Release；传大块数据先CreateDeviceMemMap/CreateDeviceMemBuffer |
| 前置条件 | @since 10起（个别API 12/14/16/26.0.0/26.1.0）；syscap SystemCapability.Driver.USB.Extension；每API均声明 `ohos.permission.ACCESS_DDK_USB`；26.x新API注释明确"未Init时返回USB_DDK_INVALID_OPERATION" |
| 后置状态 | GetConfigDescriptor/CreateDeviceMemMap/CreateDeviceMemBuffer分配的资源须分别用FreeConfigDescriptor/DestroyDeviceMemMap/DestroyDeviceMemBuffer释放，否则泄漏（头文件注释明示） |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | `ohos.permission.ACCESS_DDK_USB`（`interfaces/ddk/usb/usb_ddk_api.h` 全部API的@permission标注） |
| 错误码 | UsbDdkErrCode（`interfaces/ddk/usb/usb_ddk_types.h`）：USB_DDK_SUCCESS=0、USB_DDK_NO_PERM=201、USB_DDK_INVALID_PARAMETER=401、USB_DDK_MEMORY_ERROR=27400001、USB_DDK_INVALID_OPERATION=27400002、USB_DDK_IO_FAILED=27400003、USB_DDK_TIMEOUT=27400004。注意早期API（@since 10批）仅承诺"0成功/负值失败"，结构化错误码语义在@since 16起的注释中完整化 |
| 线程与并发 | 同步API；多线程共用interfaceHandle/pipe的并发安全头文件未承诺，调用方自行串行化 |
| 容量与配额 | 无头文件声明的传输长度上限；timeout参数为毫秒（ControlTransfer为0表示不限时） |
| 稳定性等级 | 公共DDK API，评审冻结+@since版本化；26.x批API变更同样受兼容约束 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | HDI代理库 `libusb_ddk_proxy_1.1`、`libusb_ddk_proxy_1.2`（`frameworks/ddk/usb/BUILD.gn`）；`interfaces/innerkits/BUILD.gn` 的driver_ext_mgr_client（USB DDK框架层依赖之） |
| 下游影响 | 驱动扩展进程内USB数据面读写；DDK事件上报（`hisysevent.yaml` 的EXTERNAL_DEVICE_DDK_EVENT） |
| 平级关联 | 与USB Serial DDK/SCSI DDK同基于USB总线但协议层不同（Serial=ACM、SCSI=UAS）；与Base DDK组合ashmem传输；绑定前置（哪个deviceId可用）依赖驱动扩展管理客户端 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/ddk/usb/usb_ddk_api.h`、`interfaces/ddk/usb/usb_ddk_types.h` |
| 实现入口 | `frameworks/ddk/usb/usb_ddk_api.cpp`；配置描述符解析 `frameworks/ddk/usb/usb_config_desc_parser.cpp` |
| IPC接口码/协议 | 无直接SA IPC；经HDI代理访问USB DDK服务（服务存在性还受 `extdevmgr.gni` 的extdevmgr_usb_pass_through开关影响，见 [../knowledge/edm-Technology.md](../knowledge/edm-Technology.md)） |
| 测试参考 | `test/unittest/ddk_usb_test/ddk_usb_emulator_test.cpp`（OH_Usb_Init/GetDeviceDescriptor/GetConfigDescriptor等逐API用例）；配置解析测试 `test/unittest/ddk_usb_config_desc_test/` |

## HID DDK（虚拟输入设备与真机HID访问）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/ddk/hid/hid_ddk_api.h`（目标 `hid`，`frameworks/ddk/hid/BUILD.gn`，以公共C API动态库发布） |
| 关键方法 | 虚拟设备三件套（@since 11）：`OH_Hid_CreateDevice(Hid_Device *hidDevice, Hid_EventProperties *hidEventProperties)` 返回deviceId、`OH_Hid_EmitEvent(int32_t deviceId, const Hid_EmitItem items[], uint16_t length)`、`OH_Hid_DestroyDevice(int32_t deviceId)`；真机访问（@since 18）：`OH_Hid_Init`、`OH_Hid_Release`、`OH_Hid_Open(uint64_t deviceId, uint8_t interfaceIndex, Hid_DeviceHandle **dev)`、`OH_Hid_Close`、`OH_Hid_Write`、`OH_Hid_Read`、`OH_Hid_ReadTimeout`、`OH_Hid_SetNonBlocking`、`OH_Hid_GetRawInfo`、`OH_Hid_GetRawName`、`OH_Hid_GetPhysicalAddress`、`OH_Hid_GetRawUniqueId`、`OH_Hid_SendReport`、`OH_Hid_GetReport`、`OH_Hid_GetReportDescriptor` |
| 数据类型 | `interfaces/ddk/hid/hid_ddk_types.h`：Hid_Device（deviceName/vendorId/productId/version/bustype/properties）、Hid_EventProperties（事件类型/键值/坐标Abs/Rel/杂项数组+hidAbsMax/Min/Fuzz/Flat[64]）、Hid_EmitItem（type/code/value）、Hid_DeviceHandle（不透明句柄）、Hid_RawDevInfo、Hid_ReportType（INPUT/OUTPUT/FEATURE）；常量HID_MAX_REPORT_BUFFER_SIZE=16*1024-1 |
| 获取方式 | 公共C函数，链接hid库直接调用 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 两条能力线：@since 11的**虚拟输入设备**（创建设备→注入输入事件→销毁，供无实体设备的输入模拟）；@since 18的**真机HID设备访问**（Open→读写报告→Close，dev为阻塞/非阻塞可设置的句柄） |
| 典型调用流程 | 虚拟设备：CreateDevice → EmitEvent（含HID_SYN_REPORT收尾事件）→ DestroyDevice；真机访问：OH_Hid_Init → OH_Hid_Open → Read/ReadTimeout/Write → OH_Hid_Close → OH_Hid_Release |
| 前置条件 | @since 11/18两批；syscap SystemCapability.Driver.HID.Extension；每API声明 `ohos.permission.ACCESS_DDK_HID`；@since 18批API在DDK未Init时返回HID_DDK_INIT_ERROR |
| 后置状态 | CreateDevice返回非负deviceId（失败为负数）；Open分配的Hid_DeviceHandle必须经Close释放（Close入参为二级指针，释放后置空） |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | `ohos.permission.ACCESS_DDK_HID`（`interfaces/ddk/hid/hid_ddk_api.h` 全部API的@permission标注） |
| 错误码 | Hid_DdkErrCode（`interfaces/ddk/hid/hid_ddk_types.h`）：HID_DDK_SUCCESS=0、NO_PERM=201、INVALID_PARAMETER=401、FAILURE=27300001、NULL_PTR=27300002、INVALID_OPERATION=27300003、TIMEOUT=27300004，以及@since 18加入的INIT_ERROR=27300005、SERVICE_ERROR=27300006、MEMORY_ERROR=27300007、IO_ERROR=27300008、DEVICE_NOT_FOUND=27300009 |
| 线程与并发 | Read默认阻塞，SetNonBlocking(1)切换非阻塞；timeout参数-1为无限等待（OH_Hid_ReadTimeout注释） |
| 容量与配额 | Write/Read/报告类API的data/bufSize上限为HID_MAX_REPORT_BUFFER_SIZE=16*1024-1（超限返回INVALID_PARAMETER，注释明示）；GetReportDescriptor注释建议bufSize用HID_MAX_REPORT_DESCRIPTOR_SIZE——该宏仅见于注释、`interfaces/ddk/hid/hid_ddk_types.h` 未见定义，待核实（SDK头或跨仓定义） |
| 稳定性等级 | 公共DDK API，评审冻结+@since版本化（11/18两批） |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | HDI代理库 `libhid_ddk_proxy_1.0`、`libhid_ddk_proxy_1.1`（`frameworks/ddk/hid/BUILD.gn`，属drivers_interface_input部件） |
| 下游影响 | 虚拟设备事件进入输入子系统（可被UI消费）；真机访问走DDK服务 |
| 平级关联 | 与USB DDK区别：HID DDK面向输入设备协议层（报告/事件），USB DDK面向USB端点/管道层 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/ddk/hid/hid_ddk_api.h`、`interfaces/ddk/hid/hid_ddk_types.h` |
| 实现入口 | `frameworks/ddk/hid/input_emit_event.cpp` |
| IPC接口码/协议 | 无直接SA IPC；经drivers_interface_input的HDI代理访问 |
| 测试参考 | `test/unittest/ddk_hid_test/ddk_hid_emulator_test.cpp` |

## SCSI Peripheral DDK（SCSI外设命令通道）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/ddk/scsi/scsi_peripheral_api.h`（目标 `scsi`，`frameworks/ddk/scsi/BUILD.gn`，以公共C API动态库发布） |
| 关键方法 | `OH_ScsiPeripheral_Init`、`OH_ScsiPeripheral_Release`；`OH_ScsiPeripheral_Open(uint64_t deviceId, uint8_t interfaceIndex, ScsiPeripheral_Device **dev)`、`OH_ScsiPeripheral_Close`；标准命令：`OH_ScsiPeripheral_TestUnitReady`、`OH_ScsiPeripheral_Inquiry`、`OH_ScsiPeripheral_ReadCapacity10`、`OH_ScsiPeripheral_RequestSense`、`OH_ScsiPeripheral_Read10`、`OH_ScsiPeripheral_Write10`、`OH_ScsiPeripheral_Verify10`；透传：`OH_ScsiPeripheral_SendRequestByCdb`（自定CDB）；缓冲：`OH_ScsiPeripheral_CreateDeviceMemMap`、`OH_ScsiPeripheral_DestroyDeviceMemMap`；sense解析：`OH_ScsiPeripheral_ParseBasicSenseInfo`（16个API，全部@since 16） |
| 数据类型 | `interfaces/ddk/scsi/scsi_peripheral_types.h`：ScsiPeripheral_Device、ScsiPeripheral_Response、ScsiPeripheral_IORequest、ScsiPeripheral_Request（CDB透传）、ScsiPeripheral_BasicSenseInfo等；常量SCSIPERIPHERAL_MIN_DESCRIPTOR_FORMAT_SENSE=8、SCSIPERIPHERAL_MIN_FIXED_FORMAT_SENSE=18 |
| 获取方式 | 公共C函数，链接scsi库直接调用 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | UAS协议SCSI外设的命令级访问：标准命令封装+CDB透传+设备内存映射缓冲；**ParseBasicSenseInfo是纯本地解析函数**（无设备交互，仅校验sense数据格式） |
| 典型调用流程 | Init → Open（deviceId+interfaceIndex）→ TestUnitReady/Inquiry/ReadCapacity10（探测）→ Read10/Write10（数据面，配合CreateDeviceMemMap）→ Close → Release；命令失败后RequestSense取sense数据再ParseBasicSenseInfo解析 |
| 前置条件 | @since 16；syscap SystemCapability.Driver.SCSI.Extension；每API声明 `ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL`；未Init时返回SCSIPERIPHERAL_DDK_INIT_ERROR |
| 后置状态 | Open分配的ScsiPeripheral_Device须Close释放；CreateDeviceMemMap分配的devMmap须DestroyDeviceMemMap释放（头文件注释明示防泄漏） |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | `ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL`（`interfaces/ddk/scsi/scsi_peripheral_api.h` 全部API的@permission标注） |
| 错误码 | ScsiPeripheralDdkErrCode（`interfaces/ddk/scsi/scsi_peripheral_types.h`）：NO_PERM=201、INVALID_PARAMETER=401、SUCCESS=31700000、MEMORY_ERROR=31700001、INVALID_OPERATION=31700002、IO_ERROR=31700003、TIMEOUT=31700004、INIT_ERROR=31700005、SERVICE_ERROR=31700006、DEVICE_NOT_FOUND=31700007 |
| 线程与并发 | 同步API；命令接口无并发承诺，多线程共用dev需调用方串行化 |
| 容量与配额 | ParseBasicSenseInfo要求senseDataLen不小于SCSIPERIPHERAL_MIN_DESCRIPTOR_FORMAT_SENSE（Descriptor格式）或SCSIPERIPHERAL_MIN_FIXED_FORMAT_SENSE（Fixed格式） |
| 稳定性等级 | 公共DDK API（@since 16），评审冻结+版本化 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | HDI代理库 `libscsi_ddk_proxy_1.0`（`frameworks/ddk/scsi/BUILD.gn`，属drivers_interface_usb部件） |
| 下游影响 | 存储类外设（U盘等）的驱动扩展数据面 |
| 平级关联 | 与USB DDK同为USB物理链路，但直接面向SCSI协议（UAS接口），Open的interfaceIndex对应UAS接口而非任意接口 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/ddk/scsi/scsi_peripheral_api.h`、`interfaces/ddk/scsi/scsi_peripheral_types.h` |
| 实现入口 | `frameworks/ddk/scsi/scsi_ddk_api.cpp` |
| IPC接口码/协议 | 无直接SA IPC；经drivers_interface_usb的HDI代理访问 |
| 测试参考 | `test/unittest/ddk_scsi_test/ddk_scsi_test.cpp`、`test/unittest/ddk_scsi_test/ddk_scsi_success_test.cpp` |

## USB Serial DDK（USB串口设备读写）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/ddk/usb_serial/usb_serial_api.h`（实现 `frameworks/ddk/usb_serial/usb_serial_ddk_api.cpp`，构建定义 `frameworks/ddk/usb_serial/BUILD.gn`；头文件自述Kit为DriverDevelopmentKit、库为 `libusb_serial.z.so`） |
| 关键方法 | `OH_UsbSerial_Init`、`OH_UsbSerial_Release`；`OH_UsbSerial_Open(uint64_t deviceId, uint8_t interfaceIndex, UsbSerial_Device **dev)`、`OH_UsbSerial_Close`；数据面：`OH_UsbSerial_Read`、`OH_UsbSerial_Write`；参数配置：`OH_UsbSerial_SetBaudRate`、`OH_UsbSerial_SetParams`、`OH_UsbSerial_SetTimeout`、`OH_UsbSerial_SetFlowControl`；缓冲清理：`OH_UsbSerial_Flush`、`OH_UsbSerial_FlushInput`、`OH_UsbSerial_FlushOutput`（13个API，全部@since 16） |
| 数据类型 | `interfaces/ddk/usb_serial/usb_serial_types.h`：UsbSerial_Device、UsbSerial_Params、UsbSerial_FlowControl等 |
| 获取方式 | 公共C函数，链接USB Serial DDK动态库直接调用 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | USB ACM协议串口设备访问：打开/关闭、读写、串口参数与流控配置、缓冲清理。**超时语义**（SetTimeout注释）：-1无限等待、0立即返回已有数据、正值等待指定毫秒；**取整与上限**：超时按最近100ms取整、上限25500ms（传入超范围返回INVALID_PARAMETER）；默认0 |
| 典型调用流程 | Init → Open → SetBaudRate/SetParams/SetTimeout/SetFlowControl → Read/Write → Flush → Close → Release |
| 前置条件 | @since 16；syscap SystemCapability.Driver.UsbSerial.Extension；每API声明 `ohos.permission.ACCESS_DDK_USB_SERIAL`；Open的interfaceIndex对应支持USB协议ACM的接口（注释明示）；未Init返回USB_SERIAL_DDK_INIT_ERROR |
| 后置状态 | Open分配的UsbSerial_Device必须Close释放（Close入参为二级指针）；流控默认无、超时默认0（不调用配置函数时的默认行为，注释明示） |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | `ohos.permission.ACCESS_DDK_USB_SERIAL`（`interfaces/ddk/usb_serial/usb_serial_api.h` 全部API的@permission标注） |
| 错误码 | UsbSerialDdkErrCode（`interfaces/ddk/usb_serial/usb_serial_types.h`）：NO_PERM=201、INVALID_PARAMETER=401、SUCCESS=31600000、INVALID_OPERATION=31600001、INIT_ERROR=31600002、SERVICE_ERROR=31600003、MEMORY_ERROR=31600004、IO_ERROR=31600005、DEVICE_NOT_FOUND=31600006 |
| 线程与并发 | 同步API；Read/Write并发安全未承诺，调用方自行串行化 |
| 容量与配额 | timeout范围[-1, 25500]ms，按100ms取整（SetTimeout注释）；Read/Write的bufferSize为0返回INVALID_PARAMETER |
| 稳定性等级 | 公共DDK API（@since 16），评审冻结+版本化；头文件声明Kit归属与库名 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | HDI代理库 `libusb_serial_ddk_proxy_1.0`（`frameworks/ddk/usb_serial/BUILD.gn`，属drivers_interface_usb部件） |
| 下游影响 | 串口类外设（工控/调试终端等）驱动扩展数据面 |
| 平级关联 | 与USB DDK区别：Serial面向ACM协议接口（Open的interfaceIndex语义不同），不暴露端点/管道细节；与HID/SCSI同为USB总线上的协议特化DDK |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/ddk/usb_serial/usb_serial_api.h`、`interfaces/ddk/usb_serial/usb_serial_types.h` |
| 实现入口 | `frameworks/ddk/usb_serial/usb_serial_ddk_api.cpp` |
| IPC接口码/协议 | 无直接SA IPC；经drivers_interface_usb的HDI代理访问 |
| 测试参考 | `test/unittest/ddk_usb_serial_test/ddk_usb_serial_test.cpp`、`test/unittest/ddk_usb_serial_test/ddk_usb_serial_success_test.cpp` |

## NAPI/ArkTS应用侧绑定（deviceManager / DriverExtensionAbility / DriverExtensionContext）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `frameworks/js/napi/device_manager/BUILD.gn`（目标 `devicemanager_napi`，安装目录module/driver）、`frameworks/js/napi/driver_extension_ability/BUILD.gn`、`frameworks/js/napi/driver_extension_context/BUILD.gn`；d.ts本体在跨仓interface/sdk_c（具体文件待核实） |
| 关键方法 | 应用侧以d.ts为准（跨仓，本页不展开）；本仓中间层 `frameworks/js/napi/device_manager/device_manager_middle.cpp` 将ArkTS调用桥接到 `DriverExtMgrClient`；DriverExtensionAbility生命周期与DriverExtensionContext能力由 `frameworks/js/napi/driver_extension_ability/driver_extension_ability_module.cpp`、`frameworks/js/napi/driver_extension_context/driver_extension_context_module.cpp` 提供 |
| 数据类型 | d.ts类型定义在跨仓；C++侧复用 `interfaces/innerkits/driver_ext_mgr_types.h` |
| 获取方式 | 应用import对应ohos模块；模块名以d.ts为准（本仓taihe生成物文件名提示deviceManager模块名为ohos.driver.deviceManager：`frameworks/js/taihe/src/ohos.driver.deviceManager.impl.cpp`） |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 应用侧入口：设备管理（查询/绑定/解绑，经NAPI→DriverExtMgrClient→SA 5110）与驱动扩展Ability/Context（厂商驱动以DriverExtensionAbility形态开发）。绑定类API同为异步结果语义（Promise/回调） |
| 典型调用流程 | ArkTS调用 → devicemanager_napi（device_manager_middle.cpp）→ `DriverExtMgrClient`（`interfaces/innerkits/driver_ext_mgr_client.h`）→ SA 5110 → 回调回ArkTS |
| 前置条件 | 应用侧权限要求以d.ts声明为准（控制面权限与客户端一致：绑定类ACCESS_EXTENSIONAL_DEVICE_DRIVER、查询类ACCESS_DDK_DRIVERS——待核实d.ts最终声明） |
| 后置状态 | 与驱动扩展管理客户端一致 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 以跨仓d.ts声明为准（本仓无法核实最终开放级别与权限标注，待核实） |
| 错误码 | 应用侧错误码映射以d.ts为准；中间层透传UsbErrCode（`utils/include/edm_errors.h`） |
| 线程与并发 | NAPI异步工作经libuv（`frameworks/js/napi/device_manager/BUILD.gn` 依赖libuv）；回调线程语义以d.ts为准 |
| 容量与配额 | 以d.ts为准 |
| 稳定性等级 | d.ts公共API评审冻结；**ANI/Taihe绑定（`frameworks/js/ani/`、`frameworks/js/taihe/`）为taihe_ffi_gen生成物，禁止手改**，API面必须与NAPI同步再生成 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | `interfaces/innerkits/BUILD.gn` 的driver_ext_mgr_client；napi/ace_napi、libuv |
| 下游影响 | 应用可见的外设管理与驱动扩展开发体验；`extdevmgr_feature_metrics_enable` 开启时中间层接入api_metrics（`frameworks/js/napi/device_manager/BUILD.gn` 条件依赖） |
| 平级关联 | 与驱动扩展管理客户端是同一SA 5110控制面的两种消费形态（C++ innerkits vs ArkTS NAPI） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | 本仓绑定实现 `frameworks/js/napi/`；API声明在跨仓d.ts（待核实具体路径） |
| 实现入口 | `frameworks/js/napi/device_manager/device_manager_middle.cpp`；`frameworks/js/napi/driver_extension_ability/driver_extension_ability_module.cpp`；`frameworks/js/napi/driver_extension_context/driver_extension_context_module.cpp` |
| IPC接口码/协议 | 复用 `interfaces/innerkits/hdf_ext_devmgr_interface_code.h`（经client库） |
| 测试参考 | `test/unittest/device_manager_js_test/`、`test/unittest/systemapi_js_test/`（JS接口行为测试） |

## SA profile与构建特性声明

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `sa_profile/5110.json`、`sa_profile/hdf_ext_devmgr.cfg`、`extdevmgr.gni`、`bundle.json`（目标 `ext_dev_mgr_sa`，`sa_profile/BUILD.gn`） |
| 关键方法 | （声明格式而非函数）5110.json：process=hdf_ext_devmgr、systemability.name=5110、libpath=libdriver_extension_manager.z.so、run-on-create=false、auto-restart=true、distributed=false、dump_level=1、min_hdi_proxy_version=[libusb_proxy_2.0.z.so, libusb_ddk_proxy_1.2.z.so] |
| 数据类型 | hdf_ext_devmgr.cfg：服务ondemand=true；uid=hdf_ext_devmgr；gid=[hdf_ext_devmgr, shell, uhid, usb_host]；permission共14项（含 `ohos.permission.ACCESS_DDK_USB`、`ohos.permission.CONNECT_DRIVER_EXTENSION` 等）；apl=system_basic；secon=u:r:hdf_ext_devmgr:s0；两个job（post-fs-data建pcie_driver目录、services:hdf_ext_devmgr建pkg_service目录） |
| 获取方式 | 由samgr/safwk/init在系统启动或按需拉起时解析 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | SA 5110的运行契约：进程/库/拉起方式/最低HDI代理版本/进程身份与权限/数据目录。**min_hdi_proxy_version是硬约束**——设备上的USB代理库低于该版本时服务不应加载 |
| 典型调用流程 | init读cfg注册ondemand服务 → samgr按5110.json拉起libdriver_extension_manager.z.so → safwk承载SystemAbility → 首个IPC请求触发（run-on-create=false） |
| 前置条件 | 特性开关 `external_device_manager_enable_service`（`extdevmgr.gni`，默认true）控制服务与测试是否构建 |
| 后置状态 | 服务进程以hdf_ext_devmgr身份运行，持有cfg声明的权限与SELinux标签 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | cfg的permission/APL/secon为安全敏感面：UID/GID、SELinux标签、APL变更需安全评审（AGENTS.md约束） |
| 错误码 | 不适用 |
| 线程与并发 | 不适用 |
| 容量与配额 | 不适用 |
| 稳定性等级 | min_hdi_proxy_version变更影响HDI版本兼容（需评审）；six syscap（bundle.json）与五组DDK一一对应，新增DDK须新增syscap |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | init（服务生命周期）、samgr/safwk（SA承载） |
| 下游影响 | 六个特性开关（`extdevmgr.gni`）：extdevmgr_usb_pass_through=true（USB代理2.0/1.0切换）、external_device_manager_enable_service=true、extdevmgr_feature_metrics_enable=false（检测到hiviewdfx_api_metrics部件时自动置true）、external_device_manager_enable_app_launch=false、external_device_manager_enable_pcie=false（含部件不在构建图时的兜底关闭逻辑）、extdevmgr_benchmarktest_enable=false |
| 平级关联 | hisysevent.yaml（domain EXTERNAL_DEVICE，5事件：DRIVER_PACKAGE_CYCLE_MANAGER、EXT_DEVICE_EVENT、PCIE_MATCH_EVENT、EXTERNAL_DEVICE_SA_EVENT、EXTERNAL_DEVICE_DDK_EVENT）为对外DFX schema契约 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `sa_profile/5110.json`、`sa_profile/hdf_ext_devmgr.cfg`、`extdevmgr.gni`、`bundle.json`、`hisysevent.yaml` |
| 实现入口 | 服务实现 `services/native/driver_extension_manager/src/driver_ext_mgr.cpp`（SystemAbility::MakeAndRegisterAbility）；事件上报实现 `services/native/driver_extension_manager/src/drivers_hisysevent/` |
| IPC接口码/协议 | 不适用 |
| 测试参考 | 服务行为测试 `test/unittest/driver_ext_mgr_test/`；模块测试 `test/moduletest/` |
