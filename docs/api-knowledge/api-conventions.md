# external_device_manager（外部设备管理器）API设计与变更约束

新增或修改本模块API前必读。本页是**API层面的模块铁律**；通用编码约束见 [../knowledge/coding-standards.md](../knowledge/coding-standards.md)，不重复。

> 源码基线：`88d3e022daa624ee7da959d147d11bdef9360adc`。本页规则必须从当前代码/构建配置中核实得出；社区通用规范仅在与本仓实际一致时引用。

## 命名与风格

- DDK公共C API前缀按总线域固定：`OH_DDK_`（Base）、`OH_Usb_`、`OH_Hid_`、`OH_ScsiPeripheral_`、`OH_UsbSerial_`；新增API必须在既有前缀族内，不得新造前缀。
- Inner API（C++）方法PascalCase、成员camelCase加下划线后缀，示例见 `interfaces/innerkits/driver_ext_mgr_client.h`。
- 文件命名snake_case；头文件守卫为全大写文件名形式（实例：`interfaces/ddk/base/ddk_api.h` 用DDK_API_H、`interfaces/innerkits/driver_ext_mgr_client.h` 用DRIVER_EXTENSION_MANAGER_CLIENT_H——注意与AGENTS.md记载的OHOS_EXTERNAL_DEVICE_MANAGER_前缀格式不一致，以现存头文件实际为准）。
- IDL文件命名I<Interface>.idl（ `interfaces/innerkits/IDriverExtMgr.idl` 、 `interfaces/innerkits/IDriverExtMgrCallback.idl` ）；IPC码枚举成员UPPER_SNAKE_CASE且与IDL方法一一对应（ `interfaces/innerkits/hdf_ext_devmgr_interface_code.h` ）。
- 头文件放置：公共DDK C API必须在 `interfaces/ddk/<bus>/` 的<bus>_api.h与<bus>_types.h成对出现；innerkits导出面在 `interfaces/innerkits/` 并同步bundle.json inner_kits声明。

## 错误码

- 三套错误码体系并存，按API面选用，禁止混用（术语见 [../knowledge/glossary.md](../knowledge/glossary.md)）：
  1. Inner/IPC面：UsbErrCode（ `utils/include/edm_errors.h` ），EDM_OK=0，其余自ErrCodeOffset(SUBSYS_DRIVERS, 1)偏移；**只允许在枚举末尾追加，禁止在既有值之前插入**（插入会使后续全部错误码值漂移）。
  2. DDK面：各总线独立错误码枚举，值为"公共码+段值"两段式：201（NO_PERM）、401（INVALID_PARAMETER）为公共段；模块段各不相同——Base 28600001段、HID 27300001段、USB 27400001段、USB Serial 31600000段、SCSI 31700000段。新增DDK错误码在该DDK的types.h枚举末尾追加。
  3. 代理翻译层：客户端将IPC框架错误翻译为UsbErrCode（ `frameworks/native/driver_ext_mgr_client.cpp` 的ProxyRetTranslate），新增代理侧错误映射须在此登记。
- 返回码值、枚举成员名是公共契约：DDK头文件内错误码数值已对外发布（如USB_DDK_NO_PERM=201），改值即破坏兼容。

## 权限与安全

- 客户端控制面权限（声明即校验，位于 `services/native/driver_extension_manager/src/driver_ext_mgr.cpp` 顶部常量）：绑定/解绑交易 `ohos.permission.ACCESS_EXTENSIONAL_DEVICE_DRIVER` ；信息查询 `ohos.permission.ACCESS_DDK_DRIVERS` 。
- DDK数据面权限（各 `interfaces/ddk/<bus>/<bus>_api.h` 的@permission标注）：`ohos.permission.ACCESS_DDK_USB` 、 `ohos.permission.ACCESS_DDK_HID` 、 `ohos.permission.ACCESS_DDK_SCSI_PERIPHERAL` 、 `ohos.permission.ACCESS_DDK_USB_SERIAL` ；Base DDK未声明权限。
- 新增权限需同步三处并过安全评审：调用点校验、 `sa_profile/hdf_ext_devmgr.cfg` 的permission列表、权限定义（跨仓）。**不得移除或放宽既有权限校验**。
- SA进程身份与标签冻结：UID hdf_ext_devmgr、SELinux u:r:hdf_ext_devmgr:s0、APL system_basic（ `sa_profile/hdf_ext_devmgr.cfg` ），变更需安全评审。
- 敏感信息约束：日志不得明文输出设备序列号、token ID、权限值（日志规范见 [../knowledge/coding-standards.md](../knowledge/coding-standards.md)）。

## 兼容性与版本

- **IPC与序列化**： `interfaces/innerkits/hdf_ext_devmgr_interface_code.h` 接口码1-8冻结——禁删、禁改、禁重排；码9预留、INVALID_CODE=10为哨兵；新方法=新IDL方法+末尾追加新码。Proxy/Stub为idl_gen_interface生成物（ `interfaces/innerkits/BUILD.gn` ），**禁止手改生成代码，改IDL后重新生成两侧**。sequenceable类型（ `interfaces/innerkits/driver_ext_mgr_types.h` 的Marshalling/Unmarshalling）字段变更即序列化兼容破坏，需评审。
- **DDL导出边界**： `interfaces/innerkits/driver_ext_mgr_client.map` 与 `frameworks/ddk/base/libddk_base.map` 的version_script限制动态库导出符号；新增导出符号须同步map文件。
- **DDK公共API**：签名、参数类型、返回码值、@since版本均冻结；增量只能追加新API并标注新@since（现存@since分布：USB 10/12/14/16/26.0.0/26.1.0、HID 11/18、Base 12、SCSI 16、Serial 16）。每个新API的注释必须含syscap、@permission、错误码语义与@since。
- **生成物**： `frameworks/js/ani/` 与 `frameworks/js/taihe/` 为taihe_ffi_gen生成，改绑定须改源头后重新生成，禁止手改；三绑定技术（NAPI/ANI/Taihe）API面必须同步。
- **HDI代理版本**：各DDK BUILD.gn依赖的代理库版本（ `libusb_ddk_proxy_1.1` 、 `libusb_ddk_proxy_1.2` 、 `libhid_ddk_proxy_1.0` 、 `libhid_ddk_proxy_1.1` 、 `libscsi_ddk_proxy_1.0` 、 `libusb_serial_ddk_proxy_1.0` ）升级须同步 `sa_profile/5110.json` 的min_hdi_proxy_version（现为libusb_proxy_2.0.z.so与libusb_ddk_proxy_1.2.z.so），该字段影响HDI版本兼容判定。
- **NAPI/d.ts**：应用侧API声明在跨仓interface/sdk_c，走公共API评审流程；本仓只改绑定实现。

## syscap与产品适配

- syscap声明于 `bundle.json` ：六项与API面一一对应——SystemCapability.Driver.ExternalDevice（控制面）、Driver.DDK.Extension（Base）、Driver.USB.Extension、Driver.HID.Extension、Driver.SCSI.Extension、Driver.UsbSerial.Extension。新增DDK总线必须新增对应syscap并走部件评审。
- adapted_system_type仅standard。
- 特性开关（ `extdevmgr.gni` ，declare_args）：extdevmgr_usb_pass_through=true（USB代理2.0/1.0切换，影响测试mock选择）、external_device_manager_enable_service=true（服务与测试构建总开关，同时决定ENABLE_EXTERNAL_DEVICE_DDK_SERVICE宏）、extdevmgr_feature_metrics_enable（由global_parts_info.hiviewdfx_api_metrics自动置位）、external_device_manager_enable_app_launch=false、external_device_manager_enable_pcie=false（含部件不在构建图时强制关闭的兜底）、extdevmgr_benchmarktest_enable=false。**修改默认值会影响全产品构建配置，需评审**。
- IS_EMULATOR编译宏影响DDK行为（模拟器路径返回EMULATOR_NOT_SUPPORT_CODE，见 `test/unittest/ddk_usb_test/ddk_usb_emulator_test.cpp` 用例预期）。

## DFX要求

- HiSysEvent事件schema在 `hisysevent.yaml` （domain EXTERNAL_DEVICE，5个事件：DRIVER_PACKAGE_CYCLE_MANAGER、EXT_DEVICE_EVENT、PCIE_MATCH_EVENT、EXTERNAL_DEVICE_SA_EVENT、EXTERNAL_DEVICE_DDK_EVENT）。**事件字段名/类型/级别是对外观测契约，变更即兼容破坏，需DFX评审**（注意：AGENTS.md记载为4事件，未含PCIE_MATCH_EVENT，以 `hisysevent.yaml` 当前源码为准）。
- 新增API的错误/耗时路径应接入既有事件族（上报实现 `services/native/driver_extension_manager/src/drivers_hisysevent/` ），必要时在 `hisysevent.yaml` 走评审新增事件而非私改既有字段。
- 日志：EDM_LOG*宏、模块ID与domain规范见 [../knowledge/coding-standards.md](../knowledge/coding-standards.md)（log_domainid=0xD002551，见 `interfaces/innerkits/BUILD.gn` ）。

## 变更检查清单

### 新增API

- [ ] 声明位置符合"命名与风格"规则（DDK在 `interfaces/ddk/<bus>/` 成对api+types，注释含syscap/permission/错误码/@since）
- [ ] 错误码已在对应头文件枚举**末尾**追加（UsbErrCode或该DDK的types.h）
- [ ] 权限/syscap/适配范围已评估：调用点校验、 `sa_profile/hdf_ext_devmgr.cfg` 、 `bundle.json` syscap同步
- [ ] 模块特有同步点：IPC码仅追加（ `interfaces/innerkits/hdf_ext_devmgr_interface_code.h` ）；version_script map文件；HDI代理依赖与min_hdi_proxy_version；ANI/Taihe重新生成
- [ ] 单测/接口测试已新增（测试目标见 `test/unittest/BUILD.gn` ，组目标external_device_manager_ut）
- [ ] [api-inventory.md](api-inventory.md) 与 [external_device_manager-Api.md](external_device_manager-Api.md) 已同步新条目

### 修改API

- [ ] 签名/语义/返回值变化的影响域已核对（消费者视图中的已知消费方：本仓NAPI与USB DDK框架层、外部DDK调用方）
- [ ] 兼容性评估完成（公共DDK API与inner_kits导出面需兼容或明确不兼容结论）
- [ ] 序列化/协议变更的两侧（Proxy/Stub经IDL重新生成）已同步
- [ ] 相关知识条目已更新到新语义

### 删除/废弃API

- [ ] 消费方已确认（无消费或已迁移）；deprecated标注与替代说明已给出（DDK头文件按@since版本化废弃）
- [ ] [api-inventory.md](api-inventory.md) 稳定性边界声明未违反（IPC码与DDK公共API原则上不删不废弃）
