/*
 * Copyright (C) 2023-2025 Huawei Device Co., Ltd.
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

import deviceManager from '@ohos.driver.deviceManager'
import {describe, beforeAll, beforeEach, afterEach, afterAll, it, expect} from 'deccjsunit/index'

describe("DeviceManagerJsTest", function () {
    var deviceId = null;

    function callback(data) {
        console.info("callback" + JSON.stringify(data));
        expect(typeof(data.x)).assertEqual("number");
    }

    function callback2() {
        console.info("callback2" + JSON.stringify(data));
        expect(typeof(data.x)).assertEqual("number");
    }

    beforeAll(function() {
        console.info('beforeAll called');
        try {
            var devices = deviceManager.queryDevices(deviceManager.BusType.USB);
            if (devices != null && devices.length > 0 && devices[0] != null) {
                deviceId = BigInt(devices[0].deviceId);
                console.log('Device ID:', deviceId.toString());
            } else {
                console.log('No devices found.');
            }
        } catch (err) {
            console.error('Error occurred:', err);
        }

        if (deviceId == null) {
            console.log('Device ID has not been set.');
        }
        console.info('beforeAll called end');
    })

    afterAll(function() {
        console.info('afterAll called')
    })

    beforeEach(function() {
        console.info('beforeEach called')
    })

    afterEach(function() {
        console.info('afterEach called')
    })

    const PARAMETER_ERROR_CODE = 401
    const SERVICE_EXCEPTION_CODE = 22900001
    const SERVICE_EXCEPTION_CODE_NEW = 26300001
    const SERVICE_NOT_BOUND = 26300003

    /*
     * @tc.name:DeviceManager_queryDevices_001
     * @tc.desc:verify queryDevice result
     * @tc.type: FUNC
     */
    it("DeviceManager_queryDevices_001", 0, function () {
        console.info('----------------------DeviceManager_queryDevices_001---------------------------');
        try {
            var devices = deviceManager.queryDevices(deviceManager.BusType.USB);
            expect(devices != null).assertEqual(true);
            if (devices.length > 0) {
                expect(devices[0] != null).assertEqual(true);
                expect(devices[0].vendorId != null).assertEqual(true);
                expect(devices[0].productId != null).assertEqual(true);
            }
        } catch (err) {
            expect(err.code).assertEqual(SERVICE_EXCEPTION_CODE);
        }
    })

    /*
     * @tc.name:DeviceManager_queryDevices_002
     * @tc.desc:verify queryDevice no param result
     * @tc.type: FUNC
     */
    it("DeviceManager_queryDevices_002", 0, function () {
        console.info('----------------------DeviceManager_queryDevices_002---------------------------');
        try {
            var devices = deviceManager.queryDevices();
            expect(devices != null).assertEqual(true);
        } catch (err) {
            expect(err.code).assertEqual(SERVICE_EXCEPTION_CODE);
        }
    })

    /*
     * @tc.name:DeviceManager_bindDevices_003
     * @tc.desc:verify bindDevice invalid param
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDevices_003", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDevices_003---------------------------');
        try {
            deviceManager.bindDevice('fakeid', (error, data) => {
                expect(false).assertTrue();
                done();
            }, (error, data) => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_bindDevices_004
     * @tc.desc:verify bindDevice any device
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDevices_004", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDevices_004---------------------------');
        try {
            deviceManager.bindDevice(12345, (error, data) => {
                expect(false).assertTrue();
                done();
            }, (error, data) => {
                expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_bindDeviceDriver_005
     * @tc.desc:verify bindDeviceDriver any device
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDeviceDriver_005", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDeviceDriver_005---------------------------');
        try {
            deviceManager.bindDeviceDriver(12345, (error, data) => {
                expect(false).assertTrue();
                done();
            }, (error, data) => {
                expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_bindDevices_006
     * @tc.desc:verify bindDevice invalid param count
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDevices_006", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDevices_006---------------------------');
        try {
            deviceManager.bindDevice();
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_bindDevices_007
     * @tc.desc:verify bindDevice invalid param
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDevices_007", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDevices_007---------------------------');
        try {
            deviceManager.bindDevice(12345);
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_bindDevices_008
     * @tc.desc:verify bindDevice invalid param
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDevices_008", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDevices_008---------------------------');
        try {
            deviceManager.bindDevice(12345, 23456);
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_bindDevices_009
     * @tc.desc:verify bindDevice promise
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDevices_009", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDevices_009---------------------------');
        try {
            deviceManager.bindDevice('fakeid', (error, data) => {
                expect(false).assertTrue();
                done();
            }).then(data => {
                expect(false).assertTrue();
                done();
            }, error => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_bindDevices_010
     * @tc.desc:verify bindDevice promise
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDevices_010", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDevices_010---------------------------');
        try {
            deviceManager.bindDevice(12345, (error, data) => {
                expect(false).assertTrue();
                done();
            }).then(data => {
                expect(false).assertTrue();
                done();
            }, error => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_bindDevices_cleanup_001
     * @tc.desc:verify bindDevice failure cleans up without invoking onDisconnect
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDevices_cleanup_001", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDevices_cleanup_001---------------------------');
        let onDisconnectCalled = false;
        try {
            deviceManager.bindDevice(12345, (error, data) => {
                onDisconnectCalled = true;
                done();
            }, (error, data) => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(onDisconnectCalled).assertEqual(false);
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_bindDevices_cleanup_002
     * @tc.desc:verify repeated bindDevice failure on same device stays clean
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDevices_cleanup_002", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDevices_cleanup_002---------------------------');
        let codes = [];
        for (let i = 0; i < 2; i++) {
            try {
                deviceManager.bindDevice(12345, (error, data) => {});
            } catch (error) {
                codes.push(error.code);
            }
        }
        expect(codes.length).assertEqual(2);
        expect(codes[0]).assertEqual(SERVICE_EXCEPTION_CODE);
        expect(codes[1]).assertEqual(SERVICE_EXCEPTION_CODE);
        done();
    })

    /*
     * @tc.name:DeviceManager_bindDeviceDriver_011
     * @tc.desc:verify bindDeviceDriver promise
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDeviceDriver_011", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDeviceDriver_011---------------------------');
        try {
            deviceManager.bindDeviceDriver(12345, (error, data) => {
                expect(false).assertTrue();
                done();
            }).then(data => {
                expect(data != null).assertTrue();
                let remoteDeviceDriver = data;
                expect(remoteDeviceDriver.deviceId != null).assertTrue();
                expect(remoteDeviceDriver.remote != null).assertTrue();
                done();
            }, error => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_unbindDevices_012
     * @tc.desc:verify unbindDevice any device
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDevices_012", 0, async function (done) {
        console.info('----------------------DeviceManager_unbindDevices_012---------------------------');
        try {
            deviceManager.unbindDevice('fakeid', (error, data) => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_unbindDevices_013
     * @tc.desc:verify unbindDevice any device
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDevices_013", 0, async function (done) {
        console.info('----------------------DeviceManager_unbindDevices_013---------------------------');
        try {
            deviceManager.unbindDevice(12345, (error, data) => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_unbindDevices_014
     * @tc.desc:verify unbindDevice invalid param
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDevices_014", 0, async function (done) {
        console.info('----------------------DeviceManager_unbindDevices_014---------------------------');
        try {
            deviceManager.unbindDevice();
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_unbindDevices_015
     * @tc.desc:verify unbindDevice promise
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDevices_015", 0, async function (done) {
        console.info('----------------------DeviceManager_unbindDevices_015---------------------------');
        try {
            deviceManager.unbindDevice(12345).then(data => {
                expect(false).assertTrue();
                done();
            }, error => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_unbindDevices_016
     * @tc.desc:verify unbindDevice with non-function second param falls back to promise
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDevices_016", 0, async function (done) {
        console.info('----------------------DeviceManager_unbindDevices_016---------------------------');
        try {
            deviceManager.unbindDevice(12345, 23456);
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_bindDriverWithDeviceId_001
     * @tc.desc:verify bindDriverWithDeviceId invalid param count
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDriverWithDeviceId_001", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDriverWithDeviceId_001---------------------------');
        try {
            deviceManager.bindDriverWithDeviceId();
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

	/*
     * @tc.name:DeviceManager_bindDriverWithDeviceId_002
     * @tc.desc:verify bindDriverWithDeviceId invalid param
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDriverWithDeviceId_002", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDriverWithDeviceId_002---------------------------');
        try {
            deviceManager.bindDriverWithDeviceId(12345);
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_bindDriverWithDeviceId_003
     * @tc.desc:verify bindDriverWithDeviceId invalid param
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDriverWithDeviceId_003", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDriverWithDeviceId_003---------------------------');
        try {
            deviceManager.bindDriverWithDeviceId(12345, 23456);
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

	/*
     * @tc.name:DeviceManager_bindDriverWithDeviceId_004
     * @tc.desc:verify bindDriverWithDeviceId promise
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDriverWithDeviceId_004", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDriverWithDeviceId_004---------------------------');
        try {
            deviceManager.bindDriverWithDeviceId('fakeid', (error, data) => {
                expect(false).assertTrue();
                done();
            }).then(data => {
                expect(false).assertTrue();
                done();
            }, error => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

	/*
     * @tc.name:DeviceManager_bindDriverWithDeviceId_005
     * @tc.desc:verify bindDriverWithDeviceId promise
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDriverWithDeviceId_005", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDriverWithDeviceId_005---------------------------');
        try {
            deviceManager.bindDriverWithDeviceId(12345, (error, data) => {
                expect(false).assertTrue();
                done();
            }).then(data => {
                expect(false).assertTrue();
                done();
            }, error => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE_NEW);
            done();
        }
    })

	/*
     * @tc.name:DeviceManager_unbindDriverWithDeviceId_001
     * @tc.desc:verify unbindDriverWithDeviceId invalid param
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDriverWithDeviceId_001", 0, async function (done) {
        console.info('----------------------DeviceManager_unbindDriverWithDeviceId_001---------------------------');
        try {
            deviceManager.unbindDriverWithDeviceId();
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_unbindDriverWithDeviceId_002
     * @tc.desc:verify unbindDriverWithDeviceId promise
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDriverWithDeviceId_002", 0, async function (done) {
        console.info('----------------------DeviceManager_unbindDriverWithDeviceId_002---------------------------');
        try {
            deviceManager.unbindDriverWithDeviceId(12345).then(data => {
                expect(false).assertTrue();
                done();
            }, error => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE_NEW);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_unbindDriverWithDeviceId_003
     * @tc.desc:verify unbindDriverWithDeviceId promise
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDriverWithDeviceId_003", 0, async function (done) {
        console.info('----------------------DeviceManager_unbindDriverWithDeviceId_003---------------------------');
        try {
            if (deviceId == null) {
                console.log('Device ID has not been set.');
                expect(true).assertTrue();
                done();
                return;
            }
            deviceManager.unbindDriverWithDeviceId(deviceId).then(data => {
                expect(false).assertTrue();
                done();
            }, error => {
                expect(false).assertTrue();
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code === SERVICE_NOT_BOUND).assertTrue();
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_unbindDriverWithDeviceId_004
     * @tc.desc:verify unbindDriverWithDeviceId callback not invoked on failure
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDriverWithDeviceId_004", 0, async function (done) {
        console.info('----------------------DeviceManager_unbindDriverWithDeviceId_004---------------------------');
        let callbackCalled = false;
        try {
            deviceManager.unbindDriverWithDeviceId(12345, (error, data) => {
                callbackCalled = true;
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(callbackCalled).assertEqual(false);
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE_NEW);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_unbindDriverWithDeviceId_005
     * @tc.desc:verify unbindDriverWithDeviceId with non-function second param
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDriverWithDeviceId_005", 0, async function (done) {
        console.info('----------------------DeviceManager_unbindDriverWithDeviceId_005---------------------------');
        try {
            deviceManager.unbindDriverWithDeviceId(12345, 23456);
            expect(false).assertTrue();
            done();
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE_NEW);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_queryDeviceInfo_001
     * @tc.desc:verify queryDeviceInfo invalid param
     * @tc.type: FUNC
     */
    it("DeviceManager_queryDeviceInfo_001", 0, async function () {
        console.info('----------------------DeviceManager_queryDeviceInfo_001---------------------------');
        try {
            deviceManager.queryDeviceInfo('invalidDeviceId');
            expect(false).assertTrue();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
        }
    })

    function isUsbDevice(deviceId) {
        return (deviceId & 0x00000000FFFFFFFF) === deviceManager.BusType.USB;
    }

    function assertInterfaceDesc(interfaceDesc) {
        expect(Object.prototype.toString.call(interfaceDesc)).assertEqual('[object Object]');
        console.log('interfaceDesc.bInterfaceNumber:' + interfaceDesc.bInterfaceNumber);
        expect(typeof(interfaceDesc.bInterfaceNumber)).assertEqual('number');
        console.log('interfaceDesc.bClass:' + interfaceDesc.bClass);
        expect(typeof(interfaceDesc.bClass)).assertEqual('number');
        console.log('interfaceDesc.bSubClass:' + interfaceDesc.bSubClass);
        expect(typeof(interfaceDesc.bSubClass)).assertEqual('number');
        console.log('interfaceDesc.bProtocol:' + interfaceDesc.bProtocol);
        expect(typeof(interfaceDesc.bProtocol)).assertEqual('number');
    }

    function assertUsbDeviceInfoExt(usbDeviceInfo) {
        expect(Object.prototype.toString.call(usbDeviceInfo)).assertEqual('[object Object]');
        console.log('usbDeviceInfo.vendorId:' + usbDeviceInfo.vendorId);
        expect(typeof(usbDeviceInfo.vendorId)).assertEqual('number');
        console.log('usbDeviceInfo.productId:' + usbDeviceInfo.productId);
        expect(typeof(usbDeviceInfo.productId)).assertEqual('number');
        expect(Array.isArray(usbDeviceInfo.interfaceDescList)).assertTrue();
        for (const desc of usbDeviceInfo.interfaceDescList) {
            assertInterfaceDesc(desc);
        }
    }

    function assertDeviceInfo(deviceInfo) {
        expect(Object.prototype.toString.call(deviceInfo)).assertEqual('[object Object]');
        console.log('deviceInfo.deviceId:' + deviceInfo.deviceId);
        expect(typeof(deviceInfo.deviceId)).assertEqual('number');
        console.log('deviceInfo.isDriverMatched:' + deviceInfo.isDriverMatched);
        expect(typeof(deviceInfo.isDriverMatched)).assertEqual('boolean');
        if (deviceInfo.isDriverMatched) {
            console.log('deviceInfo.driverUid:' + deviceInfo.driverUid);
            expect(typeof(deviceInfo.driverUid)).assertEqual('string');
        }
        if (isUsbDevice(deviceInfo.deviceId)) {
            assertUsbDeviceInfoExt(deviceInfo)
        }
    }

    /*
     * @tc.name:DeviceManager_queryDeviceInfo_002
     * @tc.desc:verify queryDeviceInfo none deviceId
     * @tc.type: FUNC
     */
    it("DeviceManager_queryDeviceInfo_002", 0, async function () {
        console.info('----------------------DeviceManager_queryDeviceInfo_002---------------------------');
        try {
            const deviceInfos = deviceManager.queryDeviceInfo();
            expect(Array.isArray(deviceInfos)).assertTrue();
            for (const deviceInfo of deviceInfos) {
                assertDeviceInfo(deviceInfo);
            }
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE_NEW);
        }
    })

    /*
     * @tc.name:DeviceManager_queryDeviceInfo_003
     * @tc.desc:verify queryDeviceInfo has deviceId
     * @tc.type: FUNC
     */
    it("DeviceManager_queryDeviceInfo_003", 0, async function () {
        console.info('----------------------DeviceManager_queryDeviceInfo_003---------------------------');
        try {
            const deviceInfos = deviceManager.queryDeviceInfo(12345);
            expect(Array.isArray(deviceInfos)).assertTrue();
            for (const deviceInfo of deviceInfos) {
                assertDeviceInfo(deviceInfo);
            }
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE_NEW);
        }
    })

    /*
     * @tc.name:DeviceManager_queryDriverInfo_001
     * @tc.desc:verify queryDriverInfo invalid param
     * @tc.type: FUNC
     */
    it("DeviceManager_queryDriverInfo_001", 0, async function () {
        console.info('----------------------DeviceManager_queryDriverInfo_001---------------------------');
        try {
            deviceManager.queryDriverInfo(12345);
            expect(false).assertTrue();
        } catch (error) {
            expect(error.code).assertEqual(PARAMETER_ERROR_CODE);
        }
    })

    function assertDriverInfo(driverInfo) {
        expect(Object.prototype.toString.call(driverInfo)).assertEqual('[object Object]');
        console.log('driverInfo.busType:' + driverInfo.busType);
        expect(typeof(driverInfo.busType)).assertEqual('number');
        console.log('driverInfo.driverUid:' + driverInfo.driverUid);
        expect(typeof(driverInfo.driverUid)).assertEqual('string');
        console.log('driverInfo.driverName:' + driverInfo.driverName);
        expect(typeof(driverInfo.driverName)).assertEqual('string');
        console.log('driverInfo.driverVersion:' + driverInfo.driverVersion);
        expect(typeof(driverInfo.driverVersion)).assertEqual('string');
        console.log('driverInfo.driverSize:' + driverInfo.driverSize);
        expect(typeof(driverInfo.driverSize)).assertEqual('string');
        console.log('driverInfo.description:' + driverInfo.description);
        expect(typeof(driverInfo.description)).assertEqual('string');
        if (driverInfo.busType === deviceManager.BusType.USB) {
            console.log('driverInfo.productIdList:' + JSON.stringify(driverInfo.productIdList));
            expect(Array.isArray(driverInfo.productIdList)).assertTrue();
            console.log('driverInfo.vendorIdList:' + JSON.stringify(driverInfo.vendorIdList));
            expect(Array.isArray(driverInfo.vendorIdList)).assertTrue();
            for (const productId of driverInfo.productIdList) {
                expect(typeof(productId)).assertEqual('number');
            }
            for (const vendorId of driverInfo.vendorIdList) {
                expect(typeof(vendorId)).assertEqual('number');
            }
        }
    }

    /*
     * @tc.name:DeviceManager_queryDriverInfo_002
     * @tc.desc:verify queryDriverInfo none driverUid
     * @tc.type: FUNC
     */
    it("DeviceManager_queryDriverInfo_002", 0, async function () {
        console.info('----------------------DeviceManager_queryDriverInfo_002---------------------------');
        try {
            const driverInfos = deviceManager.queryDriverInfo();
            expect(Array.isArray(driverInfos)).assertTrue();
            for (const driverInfo of driverInfos) {
                assertDriverInfo(driverInfo);
            }
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE_NEW);
        }
    })

    /*
     * @tc.name:DeviceManager_queryDriverInfo_003
     * @tc.desc:verify queryDriverInfo has driverUid
     * @tc.type: FUNC
     */
    it("DeviceManager_queryDriverInfo_003", 0, async function () {
        console.info('----------------------DeviceManager_queryDriverInfo_003---------------------------');
        try {
            const driverInfos = deviceManager.queryDriverInfo('driver-12345');
            expect(Array.isArray(driverInfos)).assertTrue();
            for (const driverInfo of driverInfos) {
                assertDriverInfo(driverInfo);
            }
        } catch (error) {
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE_NEW);
        }
    })

    /*
     * @tc.name:DeviceManager_bindDevice_callbackErrorCode_001
     * @tc.desc:verify bindDevice(old interface) error code is SERVICE_EXCEPTION(22900001) on both sync throw and async callback
     * @tc.type: FUNC
     */
    it("DeviceManager_bindDevice_callbackErrorCode_001", 0, async function (done) {
        console.info('----------------------DeviceManager_bindDevice_callbackErrorCode_001---------------------------');
        var targetId = (deviceId != null) ? deviceId : BigInt(12345);
        try {
            deviceManager.bindDevice(targetId, function (error, data) {
                // onDisconnect 回调，绑定成功路径不应走到
                expect(false).assertTrue();
                done();
            }, function (error, data) {
                // bindCallback 回调路径：绑定被接受后失败 → 走 serviceErrorCode(旧接口=22900001)
                if (error != null && error.code != null) {
                    expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
                }
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            // 同步失败路径：旧接口 bindDevice 服务异常码保持 22900001
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_unbindDevice_callbackErrorCode_001
     * @tc.desc:verify unbindDevice(old interface) error code is SERVICE_EXCEPTION(22900001)
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDevice_callbackErrorCode_001", 0, async function (done) {
        console.info('----------------------DeviceManager_unbindDevice_callbackErrorCode_001---------------------------');
        var targetId = (deviceId != null) ? deviceId : BigInt(12345);
        try {
            deviceManager.unbindDevice(targetId, function (error, data) {
                // unbindCallback 回调路径：走 serviceErrorCode(旧接口=22900001)
                if (error != null && error.code != null) {
                    expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
                }
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            // 同步失败路径：旧接口 unbindDevice 服务异常码保持 22900001
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE);
            done();
        }
    })

    /*
     * @tc.name:DeviceManager_unbindDriverWithDeviceId_callbackErrorCode_001
     * @tc.desc:verify unbindDriverWithDeviceId(new interface) error code is SERVICE_EXCEPTION_NEW(26300001)
     * @tc.type: FUNC
     */
    it("DeviceManager_unbindDriverWithDeviceId_callbackErrorCode_001", 0, async function (done) {
        console.info('----------------DeviceManager_unbindDriverWithDeviceId_callbackErrorCode_001--------------------');
        var targetId = (deviceId != null) ? deviceId : BigInt(12345);
        try {
            deviceManager.unbindDriverWithDeviceId(targetId, function (error, data) {
                // unbindCallback 回调路径：走 serviceErrorCode(新接口=26300001)
                if (error != null && error.code != null) {
                    expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE_NEW);
                }
                done();
            });
            expect(false).assertTrue();
            done();
        } catch (error) {
            // 同步失败路径：新接口 unbindDriverWithDeviceId 服务异常码为 26300001
            expect(error.code).assertEqual(SERVICE_EXCEPTION_CODE_NEW);
            done();
        }
    })
})