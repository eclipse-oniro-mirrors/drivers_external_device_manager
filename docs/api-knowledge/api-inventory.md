# external_device_manager（外部设备管理器）API清单

本模块全部对外API面的盘点。共5类API面（Inner API、SA IPC、DDK、NAPI/ArkTS、配置声明）、8个API组；HDI与CLI两类不适用本仓（豁免理由见"稳定性与变更边界"）。

> 源码基线：`88d3e022daa624ee7da959d147d11bdef9360adc`。每组的契约详情见 [API实体知识](external_device_manager-Api.md)；本页只回答"有什么、给谁用、多稳定"。

## API分类总览

| API类别 | 覆盖内容（目录/头文件） | 主要消费者 | 稳定性 | 详细条目 |
|---|---|---|---|---|
| Inner API（C++ innerkits） | `interfaces/innerkits/driver_ext_mgr_client.h` | 系统服务/框架（本仓NAPI中间层与USB DDK框架层） | 自由演进（inner_kits发布，签名变更需兼容评审） | 驱动扩展管理客户端 |
| SA IPC接口码 | `interfaces/innerkits/IDriverExtMgr.idl`、`interfaces/innerkits/hdf_ext_devmgr_interface_code.h` | SA 5110跨进程调用方 | IPC码冻结（禁删改重排，新码追加） | 驱动扩展管理客户端 |
| 驱动模型API（DDK） | `interfaces/ddk/` 下base/usb/hid/scsi/usb_serial五组头文件 | 三方驱动扩展开发者（DriverExtensionAbility进程内） | 评审冻结+版本化（@since标注） | Base DDK、USB DDK、HID DDK、SCSI Peripheral DDK、USB Serial DDK |
| NAPI / ArkTS公共API | `frameworks/js/napi/` 三个模块（d.ts本体在跨仓） | 系统应用/三方应用 | API评审冻结 | NAPI/ArkTS应用侧绑定 |
| 配置声明格式 | `sa_profile/5110.json`、`sa_profile/hdf_ext_devmgr.cfg`、`extdevmgr.gni`、`bundle.json` | 产品配置/系统集成/构建系统 | 视格式定（UID/SELinux/IPC码变更需评审） | SA profile与构建特性声明 |

## 各API面明细

### 1. Inner API（C++ innerkits）

| 头文件 | 库（BUILD.gn目标） | 接口组/类 | 用途一句话 | 条目 |
|---|---|---|---|---|
| `interfaces/innerkits/driver_ext_mgr_client.h` | `driver_ext_mgr_client`（`interfaces/innerkits/BUILD.gn`，bundle.json inner_kits声明，导出符号受 `interfaces/innerkits/driver_ext_mgr_client.map` 约束） | DriverExtMgrClient | 查询/绑定/解绑外部设备，查询设备与驱动包信息 | 驱动扩展管理客户端 |

同目录配套文件：`interfaces/innerkits/driver_ext_mgr_types.h`（IPC数据类型）、`interfaces/innerkits/IDriverExtMgr.idl`、`interfaces/innerkits/IDriverExtMgrCallback.idl`、`interfaces/innerkits/hdf_ext_devmgr_interface_code.h`。

### 2. SA IPC接口（SA 5110，进程 hdf_ext_devmgr）

| 接口码枚举 | 交易（Stub分发） | 说明 | 条目 |
|---|---|---|---|
| `interfaces/innerkits/hdf_ext_devmgr_interface_code.h`（enum DriverExtMgrInterfaceCode） | QUERY_DEVICE=1、BIND_DEVICE、UNBIND_DEVICE、BIND_DRIVER_WITH_DEVICE_ID、UNBIND_DRIVER_WITH_DEVICE_ID、QUERY_DEVICE_INFO、QUERY_DRIVER_INFO、NOTIFY_USB_PERIPHERAL_FAULT=8，共8个接口码；INVALID_CODE=10为无效请求哨兵，码9预留 | IDL为 `interfaces/innerkits/IDriverExtMgr.idl`（8方法）与 `interfaces/innerkits/IDriverExtMgrCallback.idl`（OnConnect/OnDisconnect/OnUnBind三个oneway回调）；Proxy/Stub由idl工具从IDL生成 | 驱动扩展管理客户端 |

### 3. 驱动模型API（DDK，公共C接口，安装于NDK目录）

| 头文件 | 库（BUILD.gn目标） | syscap | 权限 | 起始版本 | 条目 |
|---|---|---|---|---|---|
| `interfaces/ddk/base/ddk_api.h` | `ddk_base`（`frameworks/ddk/base/BUILD.gn`） | SystemCapability.Driver.DDK.Extension | 无（头文件未声明权限） | 12 | Base DDK |
| `interfaces/ddk/usb/usb_ddk_api.h` | `usb_ndk`（`frameworks/ddk/usb/BUILD.gn`） | SystemCapability.Driver.USB.Extension | `ohos.permission.ACCESS_DDK_USB` | 10（个别API为14/16/26.0.0/26.1.0） | USB DDK |
| `interfaces/ddk/hid/hid_ddk_api.h` | `hid`（`frameworks/ddk/hid/BUILD.gn`） | SystemCapability.Driver.HID.Extension | `ohos.permission.ACCESS_DDK_HID` | 11（真机访问类API为18） | HID DDK |
| `interfaces/ddk/scsi/scsi_peripheral_api.h` | `scsi`（`frameworks/ddk/scsi/BUILD.gn`） | SystemCapability.Driver.SCSI.Extension | `ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL` | 16 | SCSI Peripheral DDK |
| `interfaces/ddk/usb_serial/usb_serial_api.h` | `usb_serial_ndk`（`frameworks/ddk/usb_serial/BUILD.gn`） | SystemCapability.Driver.UsbSerial.Extension | `ohos.permission.ACCESS_DDK_USB_SERIAL` | 16 | USB Serial DDK |

USB Serial头文件自述Kit归属DriverDevelopmentKit、库名 `libusb_serial.z.so`；其余DDK头文件未见Kit/库名标注（以SDK发布形态为准，待核实）。

### 4. NAPI / ArkTS应用侧API

| 模块 | 本仓绑定实现（BUILD.gn目标） | d.ts位置 | 开放级别 | 条目 |
|---|---|---|---|---|
| ohos.driver.deviceManager | `frameworks/js/napi/device_manager/`（目标 `devicemanager_napi`，安装目录module/driver） | 跨仓interface/sdk_c（具体文件待核实） | 待核实 | NAPI/ArkTS应用侧绑定 |
| DriverExtensionAbility | `frameworks/js/napi/driver_extension_ability/` | 跨仓（待核实） | 待核实 | 同上 |
| DriverExtensionContext | `frameworks/js/napi/driver_extension_context/` | 跨仓（待核实） | 待核实 | 同上 |

ANI/Taihe绑定（`frameworks/js/ani/`、`frameworks/js/taihe/`）为taihe_ffi_gen生成物，API面须与NAPI保持同步（禁止手改，见 [api-conventions.md](api-conventions.md)）。

### 5. 配置声明格式

| 格式 | 典型文件位置 | 声明对象 | 解析方 | 条目 |
|---|---|---|---|---|
| SA profile JSON | `sa_profile/5110.json` | SA 5110进程名/库路径/按需拉起/HDI代理最低版本 | samgr/safwk | SA profile与构建特性声明 |
| init服务cfg | `sa_profile/hdf_ext_devmgr.cfg` | 服务UID/GID/权限/APL/SELinux标签/启动job | init | 同上 |
| GN特性开关 | `extdevmgr.gni` | 六个extdevmgr/external_device_manager特性 | 构建系统 | 同上 |
| 部件声明 | `bundle.json` | 六项syscap、inner_kits、features | 构建系统/部件管理 | 同上 |
| HiSysEvent事件定义 | `hisysevent.yaml`（domain EXTERNAL_DEVICE） | 五个事件的字段schema | HiSysEvent消费方（hiview等） | 同上（DFX契约） |

## 消费者视图

| API面 | 已知主要消费方 | 跨仓同步点（如有） |
|---|---|---|
| driver_ext_mgr_client（A1/A2） | 本仓 `frameworks/js/napi/device_manager/`（devicemanager_napi依赖该库）与 `frameworks/ddk/usb/BUILD.gn`（该目录USB DDK库目标依赖本库）；外部仓消费方待核实（bundle.json未登记被依赖关系） | IDL与IPC码：Proxy/Stub由idl_gen_interface生成，改IDL须重新生成两侧；SA ID 5110对应跨仓 `system_ability_definition.h` |
| 五组DDK（A6） | 三方驱动扩展开发者（DriverExtensionAbility进程内C调用） | 各DDK依赖HDI代理库版本：`libusb_ddk_proxy_1.1`、`libusb_ddk_proxy_1.2`、`libhid_ddk_proxy_1.0`、`libhid_ddk_proxy_1.1`、`libscsi_ddk_proxy_1.0`、`libusb_serial_ddk_proxy_1.0`（声明于各 `frameworks/ddk/` BUILD.gn）；`sa_profile/5110.json` 的 min_hdi_proxy_version 需与之同步 |
| NAPI/ArkTS（A5） | 应用侧调用方（设备管理、驱动扩展Ability开发） | d.ts在跨仓interface/sdk_c；`frameworks/js/ani/` 与 `frameworks/js/taihe/` 生成物须与NAPI再生成同步 |
| 配置声明（A8） | 产品配置、系统集成、构建系统 | min_hdi_proxy_version、SELinux标签（u:r:hdf_ext_devmgr:s0）、UID/GID变更需与安全/部件评审同步 |

## 稳定性与变更边界

- **豁免类别**：HDI（A3）——本仓非HDI定义仓，仅通过 `drivers_interface_usb`、`drivers_interface_input` 部件依赖消费HDI代理库（依赖声明见 `bundle.json` 与各DDK的BUILD.gn）；CLI（A7）——仓内无tools类目录，无命令行工具面。
- **自由演进**：innerkits头文件内部实现细节（非bundle.json inner_kits导出面）；sa_profile的job命令；extdevmgr.gni特性开关（变更影响产品构建配置，需评审但不涉API兼容）。
- **需跨仓同步**：IDL/IPC码（生成物、Stub/Proxy两侧）；DDK的HDI代理库版本依赖与 `sa_profile/5110.json` min_hdi_proxy_version；NAPI与ANI/Taihe生成物。
- **版本化/评审冻结**：`interfaces/ddk/` 全部公共C API（签名、参数类型、返回码值、@since版本）；NAPI对应的d.ts API；hisysevent.yaml事件schema（字段名/类型/级别）。
