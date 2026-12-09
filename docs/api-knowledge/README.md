# external_device_manager（外部设备管理器）API知识库

面向SDD需求开发的API知识导航，回答四类问题：本模块**提供哪些API**、每个API的**契约与约束**、典型需求场景**如何组合API**、新增/修改API要遵守**什么规范**。模块内部实现机制见兄弟目录 [knowledge/](../knowledge/)——两者互补：knowledge解释"内部怎么实现"，本目录解释"API怎么用、怎么改"。

> 源码基线：`88d3e022daa624ee7da959d147d11bdef9360adc` | 生成日期：2026-12-09 | 代码路径均相对仓根解析
> 文档与源码冲突时以源码为准，并应同步更新本目录文档。

## 按问题路由

| 问题 | 先读 |
|---|---|
| 本模块对外有哪些API面？各面的消费者与稳定性？ | [API清单](api-inventory.md) |
| 某个API的签名、语义、错误码、线程与权限约束？ | [API实体知识](external_device_manager-Api.md) |
| 一类需求场景应组合哪些API？用法骨架是什么？ | [API场景用法](external_device_manager-Api-Usage.md) |
| 新增/修改API的命名、错误码、兼容性与评审要求？ | [API设计与变更约束](api-conventions.md) |

## 快速定位：按API面入口

| 你在消费…… | 直接看 |
|---|---|
| SA 5110控制面（查询/绑定/解绑，C++ innerkits） | [API实体知识](external_device_manager-Api.md) 的"驱动扩展管理客户端"节 |
| USB/HID/SCSI/Serial/Base DDK（驱动扩展内数据面C API） | [API实体知识](external_device_manager-Api.md) 对应DDK节（错误码、权限、@since逐项核实） |
| 应用侧deviceManager/DriverExtensionAbility（ArkTS） | [API实体知识](external_device_manager-Api.md) 的"NAPI/ArkTS应用侧绑定"节（d.ts本体在跨仓） |
| 服务配置/特性开关/DFX事件schema | [API实体知识](external_device_manager-Api.md) 的"SA profile与构建特性声明"节 |

## 与其他知识的关系

| 依赖 | 说明 |
|---|---|
| [../knowledge/](../knowledge/) | 术语表、架构、业务实体与技术机制（edm-Technology/edm-Entity等）；本目录涉及其术语时直接链接，不重复定义 |
| AGENTS.md | 代码修改的路由入口；本目录可作为其中"API知识路由"的补充章节 |
| bundle.json / extdevmgr.gni | API面的事实来源之一；清单以interfaces实际目录为准，声明与目录不一致时已在清单中注明差异 |

## 维护规则

- **变更同步**：新增/修改/删除API（ `interfaces/ddk/` 头文件、IDL、IPC接口码、NAPI绑定、配置格式）的代码合入时，同步更新对应条目；[API清单](api-inventory.md)每个大版本后复查一次。
- **基线更新**：整目录重新生成时刷新源码基线与生成日期；单条目维护不动基线，但在条目内注明核实日期。
- **禁止编造**：所有条目必须落到真实代码路径；无法定位来源的写"待核实"并说明原因，不得臆测。当前待核实项：@ohos.driver.deviceManager的d.ts具体位置与Kit归属、各DDK的SDK库名（除usb_serial自述libusb_serial.z.so外）、HID_MAX_REPORT_DESCRIPTOR_SIZE定义位置。
