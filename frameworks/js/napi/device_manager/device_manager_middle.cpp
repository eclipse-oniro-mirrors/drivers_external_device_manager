/*
 * Copyright (c) 2023-2025 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <unistd.h>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <set>
#include <string>
#include <map>
#include <vector>
#include <uv.h>

#include "napi_remote_object.h"
#include "device_manager_middle.h"
#include "ddk_emulator_utils.h"
#include "edm_errors.h"
#include "ext_dev_api_metrics.h"

namespace OHOS {
namespace ExternalDeviceManager {
constexpr int32_t PARAM_COUNT_0 = 0;
constexpr int32_t PARAM_COUNT_1 = 1;
constexpr int32_t PARAM_COUNT_2 = 2;
constexpr int32_t PARAM_COUNT_3 = 3;
constexpr uint64_t MAX_JS_NUMBER = 9007199254740991;

static const std::map<int32_t, std::string> ERROR_MESSAGES = {
    {SERVICE_EXCEPTION,         "ExternalDeviceManager service exception."                                   },
    {PERMISSION_DENIED,
     "Permission verification failed. The application does not have the permission required to call the API."},
    {PERMISSION_NOT_SYSTEM_APP, "Permission denied. A non-system application cannot call a system API."      },
    {PARAMETER_ERROR,
     "Parameter error. Possible causes: 1. Mandatory parameters are left unspecified; 2. Incorrect parameter types; "
        "3. Parameter verification failed."                                                                  },
    {SERVICE_EXCEPTION_NEW,     "ExternalDeviceManager service exception."                                   },
    {SERVICE_NOT_ALLOW_ACCESS,  "Driver does not allow application access."                                  },
    {SERVICE_NOT_BOUND,         "There is no binding relationship between the application and the driver."   },
    {DDK_EMULATOR_NOT_SUPPORT,  "The capability is not supported on the emulator at this time."             }
};

static std::mutex g_mapMutex;
static std::map<uint64_t, sptr<AsyncData>> g_callbackMap = {};
static DriverExtMgrClient &g_edmClient = DriverExtMgrClient::GetInstance();
static sptr<DeviceManagerCallback> g_edmCallback = new (std::nothrow) DeviceManagerCallback;
static std::mutex g_envCleanupMutex;
static std::set<napi_env> g_cleanedEnvSet;

static bool IsEnvCleaned(napi_env env)
{
    std::lock_guard<std::mutex> lock(g_envCleanupMutex);
    return g_cleanedEnvSet.find(env) != g_cleanedEnvSet.end();
}

static void MarkEnvActive(napi_env env)
{
    std::lock_guard<std::mutex> lock(g_envCleanupMutex);
    g_cleanedEnvSet.erase(env);
}

static napi_value ConvertToBusinessError(const napi_env &env, const ErrMsg &errMsg,
    const int32_t errorCode = SERVICE_EXCEPTION);
static napi_value ConvertToJsDeviceId(const napi_env &env, uint64_t deviceId);
static napi_value GetCallbackResult(const napi_env &env, uint64_t deviceId, const sptr<IRemoteObject> &drvExtObj);

static void EnvCleanupHook(void *arg)
{
    auto *env = static_cast<napi_env>(arg);
    if (env == nullptr) {
        return;
    }

    std::vector<sptr<AsyncData>> alive;
    {
        std::lock_guard<std::mutex> lock(g_mapMutex);
        for (auto it = g_callbackMap.begin(); it != g_callbackMap.end();) {
            auto data = it->second;
            if (data != nullptr && data->env == env) {
                alive.push_back(data);
                it = g_callbackMap.erase(it);
            } else {
                ++it;
            }
        }
    }
    for (auto &data : alive) {
        data->DeleteNapiRefDirect();
    }
    {
        std::lock_guard<std::mutex> lock(g_envCleanupMutex);
        g_cleanedEnvSet.insert(env);
    }
    EDM_LOGI(MODULE_DEV_MGR, "env cleanup done, active: %{public}zu", alive.size());
}

void AsyncData::DeleteNapiRefDirect()
{
    if (env == nullptr || IsEnvCleaned(env)) {
        return;
    }
    napi_ref bindRef = nullptr;
    napi_ref disconnectRef = nullptr;
    napi_ref unbindRef = nullptr;
    {
        std::lock_guard<std::mutex> lock(dataMutex);
        bindRef = bindCallback;
        disconnectRef = onDisconnect;
        unbindRef = unbindCallback;
        bindCallback = nullptr;
        onDisconnect = nullptr;
        unbindCallback = nullptr;
    }
    if (bindRef != nullptr) {
        (void)napi_delete_reference(env, bindRef);
    }
    if (disconnectRef != nullptr) {
        (void)napi_delete_reference(env, disconnectRef);
    }
    if (unbindRef != nullptr) {
        (void)napi_delete_reference(env, unbindRef);
    }
}

void AsyncData::DeleteNapiRef()
{
    if (env == nullptr || IsEnvCleaned(env)) {
        return;
    }
    napi_ref bindRef = nullptr;
    napi_ref disconnectRef = nullptr;
    napi_ref unbindRef = nullptr;
    {
        std::lock_guard<std::mutex> lock(dataMutex);
        if (bindCallback == nullptr && onDisconnect == nullptr && unbindCallback == nullptr) {
            return;
        }
        bindRef = bindCallback;
        disconnectRef = onDisconnect;
        unbindRef = unbindCallback;
        bindCallback = nullptr;
        onDisconnect = nullptr;
        unbindCallback = nullptr;
    }
    auto env_ = env;
    auto task = [env_, bindRef, disconnectRef, unbindRef]() {
        EDM_LOGE(MODULE_DEV_MGR, "DeleteNapiRef async task is run.");
        if (bindRef != nullptr) {
            napi_delete_reference(env_, bindRef);
        }
        if (disconnectRef != nullptr) {
            napi_delete_reference(env_, disconnectRef);
        }
        if (unbindRef != nullptr) {
            napi_delete_reference(env_, unbindRef);
        }
    };
    if (napi_status::napi_ok != napi_send_event(env, task, napi_eprio_immediate)) {
        EDM_LOGE(MODULE_DEV_MGR,
            "DeleteNapiRef send event failed, leak refs, deviceId: %{public}016" PRIX64, deviceId);
    }
}

ErrCode DeviceManagerCallback::OnConnect(uint64_t deviceId, const sptr<IRemoteObject> &drvExtObj, const ErrMsg &errMsg)
{
    EDM_LOGE(MODULE_DEV_MGR, "bind device callback: %{public}016" PRIX64, deviceId);
    std::lock_guard<std::mutex> mapLock(g_mapMutex);
    if (g_callbackMap.count(deviceId) == 0) {
        EDM_LOGE(MODULE_DEV_MGR, "device OnConnect is null");
        return EDM_NOK;
    }

    auto data = g_callbackMap[deviceId];
    if (!errMsg.IsOk()) {
        g_callbackMap.erase(deviceId);
    }
    auto task = [data, drvExtObj, errMsg]() {
        EDM_LOGE(MODULE_DEV_MGR, "OnConnect async task is run.");
        napi_handle_scope scope = nullptr;
        napi_open_handle_scope(data->env, &scope);
        napi_value result = GetCallbackResult(data->env, data->deviceId, drvExtObj);
        napi_value err = ConvertToBusinessError(data->env, errMsg, data->serviceErrorCode);

        napi_ref bindCallbackRef = nullptr;
        napi_deferred bindDeferredLocal = nullptr;
        {
            std::lock_guard<std::mutex> lock(data->dataMutex);
            bindCallbackRef = data->bindCallback;
            bindDeferredLocal = data->bindDeferred;
            data->bindDeferred = nullptr;
        }

        if (bindCallbackRef != nullptr) {
            napi_value callback;
            napi_get_reference_value(data->env, bindCallbackRef, &callback);
            napi_value argv[PARAM_COUNT_2] = {err, result};
            napi_value callResult;
            napi_call_function(data->env, nullptr, callback, PARAM_COUNT_2, argv, &callResult);
            EDM_LOGI(MODULE_DEV_MGR, "bind device callback finish.");
        } else if (bindDeferredLocal != nullptr) {
            if (errMsg.IsOk()) {
                napi_resolve_deferred(data->env, bindDeferredLocal, result);
            } else {
                napi_reject_deferred(data->env, bindDeferredLocal, err);
            }
            EDM_LOGI(MODULE_DEV_MGR, "bind device promise finish.");
        }
        napi_close_handle_scope(data->env, scope);
    };
    if (napi_status::napi_ok != napi_send_event(data->env, task, napi_eprio_immediate)) {
        EDM_LOGE(MODULE_DEV_MGR, "OnConnect send event failed, deviceId: %{public}016" PRIX64, deviceId);
        return EDM_NOK;
    }
    return EDM_OK;
}

ErrCode DeviceManagerCallback::OnDisconnect(uint64_t deviceId, const ErrMsg &errMsg)
{
    EDM_LOGE(MODULE_DEV_MGR, "device onDisconnect: %{public}016" PRIX64, deviceId);
    std::lock_guard<std::mutex> mapLock(g_mapMutex);
    if (g_callbackMap.count(deviceId) == 0) {
        EDM_LOGE(MODULE_DEV_MGR, "device callback map is null");
        return EDM_NOK;
    }

    auto data = g_callbackMap[deviceId];
    g_callbackMap.erase(deviceId);
    {
        std::lock_guard<std::mutex> lock(data->dataMutex);
        if (data->onDisconnect == nullptr && data->unbindCallback == nullptr && data->unbindDeferred == nullptr) {
            EDM_LOGE(MODULE_DEV_MGR, "device callback is null");
            return EDM_NOK;
        }
    }
    data->IncStrongRef(nullptr);
    auto task = [data, errMsg]() {
        EDM_LOGE(MODULE_DEV_MGR, "OnDisconnect async task is run.");
        data->DecStrongRef(nullptr);
        napi_handle_scope scope = nullptr;
        napi_open_handle_scope(data->env, &scope);
        napi_value disConnCallback = nullptr;
        napi_value result = ConvertToJsDeviceId(data->env, data->deviceId);

        napi_ref onDisconnectRef = nullptr;
        napi_ref unbindCallbackRef = nullptr;
        napi_deferred unbindDeferredLocal = nullptr;
        ErrMsg unBindErrMsgLocal;
        {
            std::lock_guard<std::mutex> lock(data->dataMutex);
            onDisconnectRef = data->onDisconnect;
            unbindCallbackRef = data->unbindCallback;
            unbindDeferredLocal = data->unbindDeferred;
            unBindErrMsgLocal = data->unBindErrMsg;
            data->unbindDeferred = nullptr;
        }

        if (onDisconnectRef != nullptr &&
            napi_get_reference_value(data->env, onDisconnectRef, &disConnCallback) == napi_ok) {
            napi_value err = ConvertToBusinessError(data->env, errMsg, data->serviceErrorCode);
            napi_value argv[PARAM_COUNT_2] = {err, result};
            napi_value callResult;
            napi_call_function(data->env, nullptr, disConnCallback, PARAM_COUNT_2, argv, &callResult);
            EDM_LOGI(MODULE_DEV_MGR, "onDisconnect callback finish.");
        }

        napi_value err = ConvertToBusinessError(data->env, unBindErrMsgLocal, data->serviceErrorCode);
        if (unbindCallbackRef != nullptr) {
            napi_value callback;
            NAPI_CALL_RETURN_VOID(data->env, napi_get_reference_value(data->env, unbindCallbackRef, &callback));
            napi_value argv[PARAM_COUNT_2] = {err, result};
            napi_value callResult;
            napi_call_function(data->env, nullptr, callback, PARAM_COUNT_2, argv, &callResult);
            EDM_LOGI(MODULE_DEV_MGR, "unbind device callback finish.");
        } else if (unbindDeferredLocal != nullptr) {
            unBindErrMsgLocal.IsOk() ? napi_resolve_deferred(data->env, unbindDeferredLocal, result) :
                napi_reject_deferred(data->env, unbindDeferredLocal, err);
            EDM_LOGI(MODULE_DEV_MGR, "unbind device promise finish.");
        }
        napi_close_handle_scope(data->env, scope);
    };
    if (napi_status::napi_ok != napi_send_event(data->env, task, napi_eprio_immediate)) {
        EDM_LOGE(MODULE_DEV_MGR, "OnDisconnect send event failed, deviceId: %{public}016" PRIX64, deviceId);
        data->DecStrongRef(nullptr);
        return EDM_NOK;
    }
    return EDM_OK;
}

ErrCode DeviceManagerCallback::OnUnBind(uint64_t deviceId, const ErrMsg &errMsg)
{
    EDM_LOGI(MODULE_DEV_MGR, "unbind device callback: %{public}016" PRIX64, deviceId);
    std::lock_guard<std::mutex> mapLock(g_mapMutex);
    if (g_callbackMap.count(deviceId) == 0) {
        EDM_LOGE(MODULE_DEV_MGR, "device unbind map is null");
        return EDM_NOK;
    }

    auto asyncData = g_callbackMap[deviceId];
    if (asyncData == nullptr) {
        EDM_LOGE(MODULE_DEV_MGR, "device unbind is null");
        return EDM_NOK;
    }
    {
        std::lock_guard<std::mutex> lock(asyncData->dataMutex);
        if (asyncData->unbindCallback == nullptr && asyncData->unbindDeferred == nullptr) {
            EDM_LOGE(MODULE_DEV_MGR, "device unbind is null");
            return EDM_NOK;
        }
        asyncData->unBindErrMsg = errMsg;
    }
    return EDM_OK;
}

static bool IsMatchType(const napi_env &env, const napi_value &value, const napi_valuetype &type)
{
    napi_valuetype paramType = napi_undefined;
    napi_typeof(env, value, &paramType);
    return paramType == type;
}

static napi_value GetCallbackResult(const napi_env &env, uint64_t deviceId, const sptr<IRemoteObject> &drvExtObj)
{
    napi_value id = ConvertToJsDeviceId(env, deviceId);

    napi_value remoteObj;
    if (drvExtObj == nullptr) {
        napi_get_undefined(env, &remoteObj);
        EDM_LOGE(MODULE_DEV_MGR, "Remote obj is null.");
    } else {
        EDM_LOGI(MODULE_DEV_MGR, "Remote obj create.");
        remoteObj = NAPI_ohos_rpc_CreateJsRemoteObject(env, drvExtObj);
    }

    napi_value result;
    napi_create_object(env, &result);
    napi_set_named_property(env, result, "deviceId", id);
    napi_set_named_property(env, result, "remote", remoteObj);

    return result;
}

static std::optional<std::string> GetNapiError(int32_t errorCode)
{
    auto iter = ERROR_MESSAGES.find(errorCode);
    if (iter != ERROR_MESSAGES.end()) {
        return iter->second;
    }
    return std::nullopt;
}

static napi_value CreateBusinessError(const napi_env &env, const int32_t errCode, const std::string &errMessage)
{
    napi_value businessError = nullptr;
    napi_value code = nullptr;
    napi_value msg = nullptr;
    NAPI_CALL(env, napi_create_int32(env, errCode, &code));
    NAPI_CALL(env, napi_create_string_utf8(env, errMessage.c_str(), NAPI_AUTO_LENGTH, &msg));
    napi_create_error(env, nullptr, msg, &businessError);
    napi_set_named_property(env, businessError, "code", code);
    napi_set_named_property(env, businessError, "message", msg);
    return businessError;
}

static napi_value ConvertToBusinessError(const napi_env &env, const ErrMsg &errMsg,
    const int32_t errorCode)
{
    napi_value businessError = nullptr;
    if (errMsg.IsOk()) {
        napi_get_undefined(env, &businessError);
        return businessError;
    }

    auto msgString = GetNapiError(errorCode);
    if (!msgString) {
        napi_get_undefined(env, &businessError);
        return businessError;
    }

    napi_value code = nullptr;
    napi_value msg = nullptr;
    NAPI_CALL(env, napi_create_int32(env, errorCode, &code));
    NAPI_CALL(env, napi_create_string_utf8(env, msgString.value().c_str(), NAPI_AUTO_LENGTH, &msg));
    napi_create_error(env, nullptr, msg, &businessError);
    napi_set_named_property(env, businessError, "code", code);
    napi_set_named_property(env, businessError, "message", msg);
    return businessError;
}

static napi_value ConvertToJsDeviceId(const napi_env &env, uint64_t deviceId)
{
    napi_value result;
    if (deviceId > MAX_JS_NUMBER) {
        NAPI_CALL(env, napi_create_bigint_uint64(env, deviceId, &result));
    } else {
        NAPI_CALL(env, napi_create_int64(env, deviceId, &result));
    }
    return result;
}

void ThrowErr(const napi_env &env, const int32_t errCode, const std::string &printMsg)
{
    EDM_LOGE(MODULE_DEV_MGR, "message: %{public}s, code: %{public}d", printMsg.c_str(), errCode);
    auto msg = GetNapiError(errCode);
    if (!msg) {
        EDM_LOGE(MODULE_DEV_MGR, "errCode: %{public}d is invalid", errCode);
        return;
    }
    napi_handle_scope scope = nullptr;
    napi_open_handle_scope(env, &scope);
    napi_value error = CreateBusinessError(env, errCode, msg.value());
    napi_throw(env, error);
    napi_close_handle_scope(env, scope);
}

static std::string GetNapiValueTypeString(napi_valuetype type)
{
    switch (type) {
        case napi_undefined:
            return "undefined";
        case napi_null:
            return "null";
        case napi_boolean:
            return "boolean";
        case napi_number:
            return "number";
        case napi_string:
            return "string";
        case napi_symbol:
            return "symbol";
        case napi_object:
            return "object";
        case napi_function:
            return "function";
        case napi_bigint:
            return "bigint";
        default:
            return "unknown";
    }
}

static void ThrowParameterTypeError(
    const napi_env env, size_t index, const std::string &expectedType, napi_valuetype actualType)
{
    std::string actualTypeStr = GetNapiValueTypeString(actualType);
    std::string msg = "Parameter error. Param[" + std::to_string(index) + "] type mismatch. Expected: " + expectedType +
        ", Actual: " + actualTypeStr;
    EDM_LOGE(MODULE_DEV_MGR, "message: %{public}s, code: %{public}d", msg.c_str(), PARAMETER_ERROR);
    napi_handle_scope scope = nullptr;
    napi_open_handle_scope(env, &scope);
    napi_value error = CreateBusinessError(env, PARAMETER_ERROR, msg);
    napi_throw(env, error);
    napi_close_handle_scope(env, scope);
}

static void ThrowParameterCountError(const napi_env env, size_t expectCount, size_t actualCount)
{
    std::string msg = "Parameter error. Incorrect parameter count. Expected: " + std::to_string(expectCount) +
        ", Actual: " + std::to_string(actualCount);
    EDM_LOGE(MODULE_DEV_MGR, "message: %{public}s, code: %{public}d", msg.c_str(), PARAMETER_ERROR);
    napi_handle_scope scope = nullptr;
    napi_open_handle_scope(env, &scope);
    napi_value error = CreateBusinessError(env, PARAMETER_ERROR, msg);
    napi_throw(env, error);
    napi_close_handle_scope(env, scope);
}

static bool CheckEmulatorNotSupported(napi_env env, const std::string &apiName)
{
#ifdef IS_EMULATOR
    EDM_LOGW(MODULE_DEV_MGR, "The capability is not supported on the emulator at this time.");
    ThrowErr(env, DDK_EMULATOR_NOT_SUPPORT, apiName);
    return true;
#else
    (void)env;
    (void)apiName;
    return false;
#endif
}

static napi_value ConvertDeviceToJsDevice(napi_env& env, std::shared_ptr<DeviceData> device)
{
    napi_value object;
    napi_value value;
    NAPI_CALL(env, napi_create_object(env, &object));
    NAPI_CALL(env, napi_create_int32(env, device->busType, &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "busType", value));
    value = ConvertToJsDeviceId(env, device->deviceId);
    NAPI_CALL(env, napi_set_named_property(env, object, "deviceId", value));
    NAPI_CALL(env, napi_create_string_utf8(env, device->descripton.c_str(), device->descripton.size(), &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "description", value));
    if (device->busType == BusType::BUS_TYPE_USB) {
        std::shared_ptr<USBDevice> usb = std::static_pointer_cast<USBDevice>(device);
        NAPI_CALL(env, napi_create_uint32(env, usb->vendorId, &value));
        NAPI_CALL(env, napi_set_named_property(env, object, "vendorId", value));
        NAPI_CALL(env, napi_create_uint32(env, usb->productId, &value));
        NAPI_CALL(env, napi_set_named_property(env, object, "productId", value));
    }

    return object;
}

static napi_value ConvertToJsUSBInterfaceDesc(napi_env& env, std::shared_ptr<USBInterfaceDesc> desc)
{
    if (desc == nullptr) {
        return nullptr;
    }
    napi_value object;
    napi_value value;
    NAPI_CALL(env, napi_create_object(env, &object));
    NAPI_CALL(env, napi_create_uint32(env, desc->bInterfaceNumber, &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "bInterfaceNumber", value));
    NAPI_CALL(env, napi_create_uint32(env, desc->bClass, &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "bClass", value));
    NAPI_CALL(env, napi_create_uint32(env, desc->bSubClass, &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "bSubClass", value));
    NAPI_CALL(env, napi_create_uint32(env, desc->bProtocol, &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "bProtocol", value));
    return object;
}

static napi_value ConvertToJsDeviceInfo(napi_env& env, std::shared_ptr<DeviceInfoData> deviceInfo)
{
    EDM_LOGD(MODULE_DEV_MGR, "ConvertToJsDeviceInfo start");
    if (deviceInfo == nullptr) {
        return nullptr;
    }
    napi_value object;
    napi_value value;
    NAPI_CALL(env, napi_create_object(env, &object));
    value = ConvertToJsDeviceId(env, deviceInfo->deviceId);
    NAPI_CALL(env, napi_set_named_property(env, object, "deviceId", value));
    NAPI_CALL(env, napi_get_boolean(env, deviceInfo->isDriverMatched, &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "isDriverMatched", value));
    if (deviceInfo->isDriverMatched) {
        NAPI_CALL(env, napi_create_string_utf8(env, deviceInfo->driverUid.c_str(),
            deviceInfo->driverUid.size(), &value));
        NAPI_CALL(env, napi_set_named_property(env, object, "driverUid", value));
    }
    BusType busType = DeviceInfoData::GetBusTypeByDeviceId(deviceInfo->deviceId);
    if (busType == BusType::BUS_TYPE_USB) {
        std::shared_ptr<USBDeviceInfoData> usbDeviceInfo = std::static_pointer_cast<USBDeviceInfoData>(deviceInfo);
        NAPI_CALL(env, napi_create_uint32(env, usbDeviceInfo->vendorId, &value));
        NAPI_CALL(env, napi_set_named_property(env, object, "vendorId", value));
        NAPI_CALL(env, napi_create_uint32(env, usbDeviceInfo->productId, &value));
        NAPI_CALL(env, napi_set_named_property(env, object, "productId", value));

        napi_value interfaceDescList;
        NAPI_CALL(env, napi_create_array(env, &interfaceDescList));
        EDM_LOGD(MODULE_DEV_MGR, "interfaceDescList size = %{public}zu", usbDeviceInfo->interfaceDescList.size());
        for (size_t i = 0; i < usbDeviceInfo->interfaceDescList.size(); i++) {
            napi_value element = ConvertToJsUSBInterfaceDesc(env, usbDeviceInfo->interfaceDescList[i]);
            NAPI_CALL(env, napi_set_element(env, interfaceDescList, i, element));
        }
        NAPI_CALL(env, napi_set_named_property(env, object, "interfaceDescList", interfaceDescList));
    }
    EDM_LOGD(MODULE_DEV_MGR, "ConvertToJsDeviceInfo end");
    return object;
}

static napi_value ConvertToJsDriverInfo(napi_env& env, std::shared_ptr<DriverInfoData> driverInfo)
{
    if (driverInfo == nullptr) {
        return nullptr;
    }
    napi_value object;
    napi_value value;
    NAPI_CALL(env, napi_create_object(env, &object));
    NAPI_CALL(env, napi_create_int32(env, driverInfo->busType, &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "busType", value));
    NAPI_CALL(env, napi_create_string_utf8(env, driverInfo->driverUid.c_str(), driverInfo->driverUid.size(), &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "driverUid", value));
    NAPI_CALL(env, napi_create_string_utf8(env, driverInfo->driverName.c_str(), driverInfo->driverName.size(), &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "driverName", value));
    NAPI_CALL(env, napi_create_string_utf8(env, driverInfo->bundleSize.c_str(), driverInfo->bundleSize.size(), &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "driverSize", value));
    NAPI_CALL(env, napi_create_string_utf8(env, driverInfo->version.c_str(), driverInfo->version.size(), &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "driverVersion", value));
    NAPI_CALL(env, napi_create_string_utf8(env, driverInfo->description.c_str(),
        driverInfo->description.size(), &value));
    NAPI_CALL(env, napi_set_named_property(env, object, "description", value));
    if (driverInfo->busType == BusType::BUS_TYPE_USB) {
        std::shared_ptr<USBDriverInfoData> usbDriverInfo = std::static_pointer_cast<USBDriverInfoData>(driverInfo);
        napi_value pids;
        NAPI_CALL(env, napi_create_array(env, &pids));
        for (size_t i = 0; i < usbDriverInfo->pids.size(); i++) {
            NAPI_CALL(env, napi_create_uint32(env, usbDriverInfo->pids[i], &value));
            NAPI_CALL(env, napi_set_element(env, pids, i, value));
        }
        NAPI_CALL(env, napi_set_named_property(env, object, "productIdList", pids));
        napi_value vids;
        NAPI_CALL(env, napi_create_array(env, &vids));
        for (size_t i = 0; i < usbDriverInfo->vids.size(); i++) {
            NAPI_CALL(env, napi_create_uint32(env, usbDriverInfo->vids[i], &value));
            NAPI_CALL(env, napi_set_element(env, vids, i, value));
        }
        NAPI_CALL(env, napi_set_named_property(env, object, "vendorIdList", vids));
    }
    return object;
}

static napi_value QueryDevices(napi_env env, napi_callback_info info)
{
    if (CheckEmulatorNotSupported(env, "queryDevices")) {
        return nullptr;
    }
    EDM_LOGI(MODULE_DEV_MGR, "queryDevices start");
    ExtDevApiMetrics metrics("queryDevices");
    size_t argc = PARAM_COUNT_1;
    napi_value argv[PARAM_COUNT_1] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));

    int32_t busType = BusType::BUS_TYPE_USB;
    if (argc > 0 && IsMatchType(env, argv[0], napi_number)) {
        NAPI_CALL(env, napi_get_value_int32(env, argv[0], &busType));
        EDM_LOGI(MODULE_DEV_MGR, "bus type is %{public}d", busType);
    }

    std::vector<std::shared_ptr<DeviceData>> devices;
    UsbErrCode retCode = g_edmClient.QueryDevice(busType, devices);
    if (retCode != UsbErrCode::EDM_OK) {
        if (retCode == UsbErrCode::EDM_ERR_NO_PERM) {
            metrics.SetErrorCode(PERMISSION_DENIED);
            ThrowErr(env, PERMISSION_DENIED, "queryDevice: no permission");
        } else {
            metrics.SetErrorCode(SERVICE_EXCEPTION);
            ThrowErr(env, SERVICE_EXCEPTION, "Query device service fail");
        }
        return nullptr;
    }

    napi_value resultArray;
    NAPI_CALL(env, napi_create_array(env, &resultArray));
    for (size_t index = 0; index < devices.size(); index++) {
        napi_value element = ConvertDeviceToJsDevice(env, devices[index]);
        NAPI_CALL(env, napi_set_element(env, resultArray, index, element));
    }
    EDM_LOGI(MODULE_DEV_MGR, "query device finish");

    return resultArray;
}

static bool ParseDeviceId(const napi_env& env, const napi_value& value, uint64_t* deviceId)
{
    napi_valuetype type;
    NAPI_CALL_BASE(env, napi_typeof(env, value, &type), false);
    if (type == napi_bigint) {
        bool lossless;
        NAPI_CALL_BASE(env, napi_get_value_bigint_uint64(env, value, deviceId, &lossless), false);
    } else if (type == napi_number) {
        int64_t temp;
        NAPI_CALL_BASE(env, napi_get_value_int64(env, value, &temp), false);
        *deviceId = static_cast<uint64_t>(temp);
    } else {
        return false;
    }
    return true;
}

static void CleanupCallbackData(const sptr<AsyncData> &data, uint64_t deviceId)
{
    {
        std::lock_guard<std::mutex> mapLock(g_mapMutex);
        auto it = g_callbackMap.find(deviceId);
        if (it != g_callbackMap.end() && it->second == data) {
            g_callbackMap.erase(it);
        }
    }
    napi_ref disconnectRef = nullptr;
    {
        std::lock_guard<std::mutex> lock(data->dataMutex);
        disconnectRef = data->onDisconnect;
        data->onDisconnect = nullptr;
    }
    if (disconnectRef != nullptr) {
        napi_delete_reference(data->env, disconnectRef);
    }
}

static void CleanupUnbindCallback(napi_env env, const sptr<AsyncData> &data, int32_t errCode)
{
    napi_ref unbindCallbackRef = nullptr;
    napi_deferred unbindDeferredLocal = nullptr;
    {
        std::lock_guard<std::mutex> lock(data->dataMutex);
        unbindCallbackRef = data->unbindCallback;
        unbindDeferredLocal = data->unbindDeferred;
        data->unbindCallback = nullptr;
        data->unbindDeferred = nullptr;
    }
    if (unbindCallbackRef != nullptr) {
        napi_delete_reference(env, unbindCallbackRef);
    }
    if (unbindDeferredLocal != nullptr) {
        auto errMsg = GetNapiError(errCode);
        napi_value err = CreateBusinessError(env, errCode, errMsg.value_or(""));
        napi_reject_deferred(env, unbindDeferredLocal, err);
    }
}

static void CleanupOldData(const sptr<AsyncData> &oldData, napi_env currentEnv, int32_t errCode)
{
    if (oldData == nullptr) {
        return;
    }
    auto doCleanup = [oldData, errCode]() {
        oldData->DeleteNapiRefDirect();
        napi_deferred bindDeferredLocal = nullptr;
        napi_deferred unbindDeferredLocal = nullptr;
        {
            std::lock_guard<std::mutex> lock(oldData->dataMutex);
            bindDeferredLocal = oldData->bindDeferred;
            unbindDeferredLocal = oldData->unbindDeferred;
            oldData->bindDeferred = nullptr;
            oldData->unbindDeferred = nullptr;
        }
        if (bindDeferredLocal != nullptr || unbindDeferredLocal != nullptr) {
            napi_value err = CreateBusinessError(oldData->env, errCode, GetNapiError(errCode).value_or(""));
            if (bindDeferredLocal != nullptr) {
                napi_reject_deferred(oldData->env, bindDeferredLocal, err);
            }
            if (unbindDeferredLocal != nullptr) {
                napi_reject_deferred(oldData->env, unbindDeferredLocal, err);
            }
        }
    };
    if (oldData->env == currentEnv) {
        doCleanup();
        return;
    }
    if (IsEnvCleaned(oldData->env)) {
        EDM_LOGW(MODULE_DEV_MGR, "replaced binding belongs to a cleaned env, skip cleanup");
        return;
    }
    if (napi_status::napi_ok != napi_send_event(oldData->env, doCleanup, napi_eprio_immediate)) {
        EDM_LOGE(MODULE_DEV_MGR, "CleanupOldData send event failed, deviceId: %{public}016" PRIX64,
            oldData->deviceId);
    }
}

static napi_value BindDevice(napi_env env, napi_callback_info info)
{
    if (CheckEmulatorNotSupported(env, "bindDevice")) {
        return nullptr;
    }
    ExtDevApiMetrics metrics("bindDevice");
    size_t argc = PARAM_COUNT_3;
    napi_value argv[PARAM_COUNT_3] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    if (argc < PARAM_COUNT_2) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        ThrowErr(env, PARAMETER_ERROR, "bindDevice parameter count not match");
        return nullptr;
    }

    uint64_t deviceId;
    if (!ParseDeviceId(env, argv[0], &deviceId)) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        ThrowErr(env, PARAMETER_ERROR, "deviceid type error");
        return nullptr;
    }
    EDM_LOGI(MODULE_DEV_MGR, "Enter bindDevice:%{public}016" PRIX64, deviceId);

    if (!IsMatchType(env, argv[1], napi_function)) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        ThrowErr(env, PARAMETER_ERROR, "onDisconnect param is error");
        return nullptr;
    }

    sptr<AsyncData> data = new (std::nothrow) AsyncData {};
    if (data == nullptr) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        ThrowErr(env, PARAMETER_ERROR, "malloc callback data fail");
        return nullptr;
    }
    data->env = env;
    data->deviceId = deviceId;
    NAPI_CALL(env, napi_create_reference(env, argv[1], 1, &data->onDisconnect));

    sptr<AsyncData> oldData = nullptr;
    {
        std::lock_guard<std::mutex> mapLock(g_mapMutex);
        auto it = g_callbackMap.find(data->deviceId);
        if (it != g_callbackMap.end()) {
            EDM_LOGW(MODULE_DEV_MGR, "device is already bound, replace old callback data");
            oldData = it->second;
            g_callbackMap.erase(it);
        }
        g_callbackMap[data->deviceId] = data;
    }
    CleanupOldData(oldData, env, oldData != nullptr ? oldData->serviceErrorCode : SERVICE_EXCEPTION);

    UsbErrCode retCode = g_edmClient.BindDevice(deviceId, g_edmCallback);
    if (retCode != UsbErrCode::EDM_OK) {
        CleanupCallbackData(data, deviceId);
        if (retCode == UsbErrCode::EDM_ERR_NO_PERM) {
            metrics.SetErrorCode(PERMISSION_DENIED);
            ThrowErr(env, PERMISSION_DENIED, "bindDevice: no permission");
        } else {
            metrics.SetErrorCode(SERVICE_EXCEPTION);
            ThrowErr(env, SERVICE_EXCEPTION, "bindDevice service failed");
        }
        return nullptr;
    }

    napi_value promise = nullptr;
    napi_status status = napi_ok;
    if (argc > PARAM_COUNT_2 && IsMatchType(env, argv[PARAM_COUNT_2], napi_function)) {
        status = napi_create_reference(env, argv[PARAM_COUNT_2], 1, &data->bindCallback);
    } else {
        status = napi_create_promise(env, &data->bindDeferred, &promise);
    }
    if (status != napi_ok) {
        CleanupCallbackData(data, deviceId);
        g_edmClient.UnBindDevice(deviceId);
        metrics.SetErrorCode(SERVICE_EXCEPTION);
        ThrowErr(env, SERVICE_EXCEPTION, "bindDevice: create reference or promise failed");
        return nullptr;
    }
    return promise;
}

static napi_value UnbindDevice(napi_env env, napi_callback_info info)
{
    if (CheckEmulatorNotSupported(env, "unbindDevice")) {
        return nullptr;
    }
    ExtDevApiMetrics metrics("unbindDevice");
    size_t argc = PARAM_COUNT_2;
    napi_value argv[PARAM_COUNT_2] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    if (argc < PARAM_COUNT_1) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        ThrowErr(env, PARAMETER_ERROR, "Param count error");
        return nullptr;
    }

    uint64_t deviceId;
    if (!ParseDeviceId(env, argv[0], &deviceId)) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        ThrowErr(env, PARAMETER_ERROR, "deviceid type error");
        return nullptr;
    }
    EDM_LOGI(MODULE_DEV_MGR, "Enter unbindDevice:%{public}016" PRIX64, deviceId);

    sptr<AsyncData> data = nullptr;
    {
        std::lock_guard<std::mutex> mapLock(g_mapMutex);
        auto it = g_callbackMap.find(deviceId);
        if (it == g_callbackMap.end()) {
            EDM_LOGW(MODULE_DEV_MGR, "unbindDevice: device is not bound: %{public}016" PRIX64, deviceId);
        } else {
            data = it->second;
        }
    }

    napi_value promise = nullptr;
    if (data != nullptr) {
        std::lock_guard<std::mutex> lock(data->dataMutex);
        if (argc > PARAM_COUNT_1 && IsMatchType(env, argv[1], napi_function)) {
            NAPI_CALL(env, napi_create_reference(env, argv[1], 1, &data->unbindCallback));
        } else {
            NAPI_CALL(env, napi_create_promise(env, &data->unbindDeferred, &promise));
        }
    }

    UsbErrCode retCode = g_edmClient.UnBindDevice(deviceId);
    if (retCode != UsbErrCode::EDM_OK) {
        if (data != nullptr) {
            CleanupUnbindCallback(env, data,
                retCode == UsbErrCode::EDM_ERR_NO_PERM ? PERMISSION_DENIED : SERVICE_EXCEPTION);
        }
        if (retCode == UsbErrCode::EDM_ERR_NO_PERM) {
            metrics.SetErrorCode(PERMISSION_DENIED);
            ThrowErr(env, PERMISSION_DENIED, "unbindDevice: no permission");
        } else {
            metrics.SetErrorCode(SERVICE_EXCEPTION);
            ThrowErr(env, SERVICE_EXCEPTION, "unbindDevice service failed");
        }
        return nullptr;
    }

    if (data == nullptr) {
        EDM_LOGW(MODULE_DEV_MGR, "unbindDriver: there is no binding relationship");
    }

    return promise;
}

static napi_value BindDriverWithDeviceId(napi_env env, napi_callback_info info)
{
    if (CheckEmulatorNotSupported(env, "bindDriverWithDeviceId")) {
        return nullptr;
    }
    ExtDevApiMetrics metrics("bindDriverWithDeviceId");
    size_t argc = PARAM_COUNT_3;
    napi_value argv[PARAM_COUNT_3] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    if (argc < PARAM_COUNT_2) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        ThrowParameterCountError(env, PARAM_COUNT_2, argc);
        return nullptr;
    }

    uint64_t deviceId;
    if (!ParseDeviceId(env, argv[0], &deviceId)) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        napi_valuetype actualType = napi_undefined;
        napi_typeof(env, argv[0], &actualType);
        ThrowParameterTypeError(env, 0, "number", actualType);
        return nullptr;
    }
    EDM_LOGI(MODULE_DEV_MGR, "Enter bindDriver:%{public}016" PRIX64, deviceId);

    if (!IsMatchType(env, argv[1], napi_function)) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        napi_valuetype actualType = napi_undefined;
        napi_typeof(env, argv[1], &actualType);
        ThrowParameterTypeError(env, 1, "AsyncCallback<number>", actualType);
        return nullptr;
    }

    sptr<AsyncData> data = new (std::nothrow) AsyncData {};
    if (data == nullptr) {
        metrics.SetErrorCode(SERVICE_EXCEPTION_NEW);
        ThrowErr(env, SERVICE_EXCEPTION_NEW, "malloc callback data fail");
        return nullptr;
    }
    data->env = env;
    data->deviceId = deviceId;
    data->serviceErrorCode = SERVICE_EXCEPTION_NEW;

    NAPI_CALL(env, napi_create_reference(env, argv[1], 1, &data->onDisconnect));

    sptr<AsyncData> oldData = nullptr;
    {
        std::lock_guard<std::mutex> mapLock(g_mapMutex);
        auto it = g_callbackMap.find(data->deviceId);
        if (it != g_callbackMap.end()) {
            EDM_LOGW(MODULE_DEV_MGR, "device is already bound, replace old callback data");
            oldData = it->second;
            g_callbackMap.erase(it);
        }
        g_callbackMap[data->deviceId] = data;
    }
    CleanupOldData(oldData, env, oldData != nullptr ? oldData->serviceErrorCode : SERVICE_EXCEPTION_NEW);

    UsbErrCode retCode = g_edmClient.BindDriverWithDeviceId(deviceId, g_edmCallback);
    if (retCode != UsbErrCode::EDM_OK) {
        CleanupCallbackData(data, deviceId);
        if (retCode == UsbErrCode::EDM_ERR_NO_PERM) {
            metrics.SetErrorCode(PERMISSION_DENIED);
            ThrowErr(env, PERMISSION_DENIED, "bindDriver: no permission");
        } else if (retCode == UsbErrCode::EDM_ERR_SERVICE_NOT_ALLOW_ACCESS) {
            metrics.SetErrorCode(SERVICE_NOT_ALLOW_ACCESS);
            ThrowErr(env, SERVICE_NOT_ALLOW_ACCESS,
                "bindDriver: The driver service does not allow any client to bind.");
        } else {
            metrics.SetErrorCode(SERVICE_EXCEPTION_NEW);
            ThrowErr(env, SERVICE_EXCEPTION_NEW, "bindDriver service failed");
        }
        return nullptr;
    }

    napi_value promise = nullptr;
    napi_status status = napi_ok;
    if (argc > PARAM_COUNT_2 && IsMatchType(env, argv[PARAM_COUNT_2], napi_function)) {
        status = napi_create_reference(env, argv[PARAM_COUNT_2], 1, &data->bindCallback);
    } else {
        status = napi_create_promise(env, &data->bindDeferred, &promise);
    }
    if (status != napi_ok) {
        CleanupCallbackData(data, deviceId);
        g_edmClient.UnbindDriverWithDeviceId(deviceId);
        metrics.SetErrorCode(SERVICE_EXCEPTION_NEW);
        ThrowErr(env, SERVICE_EXCEPTION_NEW, "bindDriver: create reference or promise failed");
        return nullptr;
    }
    return promise;
}

static napi_value UnbindDriverWithDeviceId(napi_env env, napi_callback_info info)
{
    if (CheckEmulatorNotSupported(env, "unbindDriverWithDeviceId")) {
        return nullptr;
    }
    ExtDevApiMetrics metrics("unbindDriverWithDeviceId");
    size_t argc = PARAM_COUNT_2;
    napi_value argv[PARAM_COUNT_2] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    if (argc < PARAM_COUNT_1) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        ThrowParameterCountError(env, PARAM_COUNT_1, argc);
        return nullptr;
    }

    uint64_t deviceId;
    if (!ParseDeviceId(env, argv[0], &deviceId)) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        napi_valuetype actualType = napi_undefined;
        napi_typeof(env, argv[0], &actualType);
        ThrowParameterTypeError(env, 0, "number", actualType);
        return nullptr;
    }
    EDM_LOGI(MODULE_DEV_MGR, "Enter unbindDriver:%{public}016" PRIX64, deviceId);

    sptr<AsyncData> data = nullptr;
    {
        std::lock_guard<std::mutex> mapLock(g_mapMutex);
        auto it = g_callbackMap.find(deviceId);
        if (it == g_callbackMap.end()) {
            EDM_LOGW(MODULE_DEV_MGR, "unbindDriver: device is not bound: %{public}016" PRIX64, deviceId);
        } else {
            data = it->second;
        }
    }

    napi_value promise = nullptr;
    if (data != nullptr) {
        std::lock_guard<std::mutex> lock(data->dataMutex);
        if (argc > PARAM_COUNT_1 && IsMatchType(env, argv[1], napi_function)) {
            NAPI_CALL(env, napi_create_reference(env, argv[1], 1, &data->unbindCallback));
        } else {
            NAPI_CALL(env, napi_create_promise(env, &data->unbindDeferred, &promise));
        }
    }

    UsbErrCode retCode = g_edmClient.UnbindDriverWithDeviceId(deviceId);
    if (retCode != UsbErrCode::EDM_OK) {
        int32_t errCode = SERVICE_EXCEPTION_NEW;
        if (retCode == UsbErrCode::EDM_ERR_NO_PERM) {
            errCode = PERMISSION_DENIED;
        } else if (retCode == UsbErrCode::EDM_ERR_SERVICE_NOT_BOUND) {
            errCode = SERVICE_NOT_BOUND;
        }
        if (data != nullptr) {
            CleanupUnbindCallback(env, data, errCode);
        }
        if (retCode == UsbErrCode::EDM_ERR_NO_PERM) {
            metrics.SetErrorCode(PERMISSION_DENIED);
            ThrowErr(env, PERMISSION_DENIED, "unbindDriver: no permission");
        } else if (retCode == UsbErrCode::EDM_ERR_SERVICE_NOT_BOUND) {
            metrics.SetErrorCode(SERVICE_NOT_BOUND);
            ThrowErr(env, SERVICE_NOT_BOUND, "unbindDriver: there is no binding relationship");
        } else {
            metrics.SetErrorCode(SERVICE_EXCEPTION_NEW);
            ThrowErr(env, SERVICE_EXCEPTION_NEW, "unbindDriver service failed");
        }
        return nullptr;
    }

    if (data == nullptr) {
        metrics.SetErrorCode(SERVICE_EXCEPTION);
        ThrowErr(env, SERVICE_EXCEPTION, "Unbind callback does not exist");
        return nullptr;
    }

    return promise;
}

static napi_value QueryDeviceInfo(napi_env env, napi_callback_info info)
{
    if (CheckEmulatorNotSupported(env, "queryDeviceInfo")) {
        return nullptr;
    }
    size_t argc = PARAM_COUNT_1;
    ExtDevApiMetrics metrics("queryDeviceInfo");
    napi_value argv[PARAM_COUNT_1] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));

    uint64_t deviceId = 0;
    if (argc > PARAM_COUNT_0 && !ParseDeviceId(env, argv[0], &deviceId)) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        napi_valuetype actualType = napi_undefined;
        napi_typeof(env, argv[0], &actualType);
        ThrowParameterTypeError(env, 0, "number", actualType);
        return nullptr;
    }
    std::vector<std::shared_ptr<DeviceInfoData>> deviceInfos;
    int32_t ret;
    if (argc > PARAM_COUNT_0) {
        ret = g_edmClient.QueryDeviceInfo(deviceId, deviceInfos);
    } else {
        ret = g_edmClient.QueryDeviceInfo(deviceInfos);
    }
    if (ret != UsbErrCode::EDM_OK) {
        if (ret == UsbErrCode::EDM_ERR_NOT_SYSTEM_APP) {
            metrics.SetErrorCode(PERMISSION_NOT_SYSTEM_APP);
            ThrowErr(env, PERMISSION_NOT_SYSTEM_APP, "queryDeviceInfo: none system app");
        } else if (ret == UsbErrCode::EDM_ERR_NO_PERM) {
            metrics.SetErrorCode(PERMISSION_DENIED);
            ThrowErr(env, PERMISSION_DENIED, "queryDeviceInfo: no permission");
        } else {
            metrics.SetErrorCode(SERVICE_EXCEPTION_NEW);
            ThrowErr(env, SERVICE_EXCEPTION_NEW, "Query device info service fail");
        }
        return nullptr;
    }

    napi_value resultArray;
    NAPI_CALL(env, napi_create_array(env, &resultArray));
    for (size_t i = 0; i < deviceInfos.size(); i++) {
        napi_value element = ConvertToJsDeviceInfo(env, deviceInfos[i]);
        NAPI_CALL(env, napi_set_element(env, resultArray, i, element));
    }

    return resultArray;
}

static napi_value QueryDriverInfo(napi_env env, napi_callback_info info)
{
    if (CheckEmulatorNotSupported(env, "queryDriverInfo")) {
        return nullptr;
    }
    size_t argc = PARAM_COUNT_1;
    ExtDevApiMetrics metrics("queryDriverInfo");
    napi_value argv[PARAM_COUNT_1] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    if (argc > PARAM_COUNT_0 && !IsMatchType(env, argv[0], napi_string)) {
        metrics.SetErrorCode(PARAMETER_ERROR);
        napi_valuetype actualType = napi_undefined;
        napi_typeof(env, argv[0], &actualType);
        ThrowParameterTypeError(env, 0, "string", actualType);
        return nullptr;
    }

    std::vector<std::shared_ptr<DriverInfoData>> driverInfos;
    int32_t ret;
    if (argc > PARAM_COUNT_0) {
        size_t len;
        NAPI_CALL(env, napi_get_value_string_utf8(env, argv[0], nullptr, 0, &len));
        std::string driverUid;
        driverUid.reserve(len + 1);
        driverUid.resize(len);
        NAPI_CALL(env, napi_get_value_string_utf8(env, argv[0], &driverUid[0], len + 1, &len));
        ret = g_edmClient.QueryDriverInfo(driverUid, driverInfos);
    } else {
        ret = g_edmClient.QueryDriverInfo(driverInfos);
    }

    if (ret != UsbErrCode::EDM_OK) {
        if (ret == UsbErrCode::EDM_ERR_NOT_SYSTEM_APP) {
            metrics.SetErrorCode(PERMISSION_NOT_SYSTEM_APP);
            ThrowErr(env, PERMISSION_NOT_SYSTEM_APP, "queryDriverInfo: none system app");
        } else if (ret == UsbErrCode::EDM_ERR_NO_PERM) {
            metrics.SetErrorCode(PERMISSION_DENIED);
            ThrowErr(env, PERMISSION_DENIED, "queryDriverInfo: no permission");
        } else {
            metrics.SetErrorCode(SERVICE_EXCEPTION_NEW);
            ThrowErr(env, SERVICE_EXCEPTION_NEW, "Query driver info service fail");
        }
        return nullptr;
    }

    napi_value resultArray;
    NAPI_CALL(env, napi_create_array(env, &resultArray));
    for (size_t index = 0; index < driverInfos.size(); index++) {
        napi_value element = ConvertToJsDriverInfo(env, driverInfos[index]);
        NAPI_CALL(env, napi_set_element(env, resultArray, index, element));
    }

    return resultArray;
}

static napi_value EnumBusTypeConstructor(napi_env env, napi_callback_info info)
{
    napi_value thisArg = nullptr;
    void* data = nullptr;

    NAPI_CALL(env, napi_get_cb_info(env, info, nullptr, nullptr, &thisArg, &data));
    return thisArg;
}

static void CreateEnumBusType(napi_env env, napi_value exports)
{
    napi_value usb = nullptr;
    napi_create_int32(env, 1, &usb);

    napi_property_descriptor desc[] = {
        DECLARE_NAPI_STATIC_PROPERTY("USB", usb),
    };

    napi_value result = nullptr;
    napi_define_class(env, "BusType", NAPI_AUTO_LENGTH, EnumBusTypeConstructor, nullptr,
        sizeof(desc) / sizeof(*desc), desc, &result);
    napi_set_named_property(env, exports, "BusType", result);
}

EXTERN_C_START
/*
 * function for module exports
 */
static napi_value ExtDeviceManagerInit(napi_env env, napi_value exports)
{
    if (napi_add_env_cleanup_hook(env, EnvCleanupHook, env) != napi_status::napi_ok) {
        EDM_LOGE(MODULE_DEV_MGR, "add env cleanup hook failed");
    }
    MarkEnvActive(env);

    napi_property_descriptor desc[] = {
        DECLARE_NAPI_FUNCTION("queryDevices", QueryDevices),
        DECLARE_NAPI_FUNCTION("bindDevice", BindDevice),
        DECLARE_NAPI_FUNCTION("bindDeviceDriver", BindDevice),
        DECLARE_NAPI_FUNCTION("unbindDevice", UnbindDevice),
        DECLARE_NAPI_FUNCTION("bindDriverWithDeviceId", BindDriverWithDeviceId),
        DECLARE_NAPI_FUNCTION("unbindDriverWithDeviceId", UnbindDriverWithDeviceId),
        DECLARE_NAPI_FUNCTION("queryDeviceInfo", QueryDeviceInfo),
        DECLARE_NAPI_FUNCTION("queryDriverInfo", QueryDriverInfo),
    };
    NAPI_CALL(env, napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc));

    CreateEnumBusType(env, exports);

    return exports;
}
EXTERN_C_END

/*
 * Module definition
 */
static napi_module g_moduleManager = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = ExtDeviceManagerInit,
    .nm_modname = "driver.deviceManager",
    .nm_priv = nullptr,
    .reserved = {nullptr}
};

/*
 * Module registration
 */
extern "C" __attribute__((constructor)) void RegisterModule(void)
{
    napi_module_register(&g_moduleManager);
}
}
}
