// packages/chromium-bidi/src/bluetooth_gatt.cp
// Deep pure-CP port of `src/bidiMapper/modules/bluetooth/BluetoothProcessor.js` (414L upstream):
// Simulated Bluetooth LE GATT services, characteristics, descriptors, device prompts, and GATT responses.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";

/// Bluetooth GATT characteristic property bitflags (`bluetooth.CharacteristicProperties`).
pub struct GattCharProperties {
    pub broadcast: bool = false;
    pub read: bool = false;
    pub writeWithoutResponse: bool = false;
    pub write: bool = false;
    pub notify: bool = false;
    pub indicate: bool = false;
    pub authenticatedSignedWrites: bool = false;
    pub extendedProperties: bool = false;
}

/// Simulated GATT Descriptor (`bluetooth.simulateDescriptor`).
pub struct SimulatedGattDescriptor {
    pub peripheralAddress: string = "";
    pub serviceUuid: string = "";
    pub characteristicUuid: string = "";
    pub descriptorUuid: string = "";
    pub value: []const u8 = "";
    pub removed: bool = false;
}

/// Simulated GATT Characteristic (`bluetooth.simulateCharacteristic`).
pub struct SimulatedGattCharacteristic {
    pub peripheralAddress: string = "";
    pub serviceUuid: string = "";
    pub characteristicUuid: string = "";
    pub properties: GattCharProperties = GattCharProperties{},
    pub value: []const u8 = "";
    pub removed: bool = false;
}

/// Simulated GATT Service (`bluetooth.simulateService`).
pub struct SimulatedGattService {
    pub peripheralAddress: string = "";
    pub serviceUuid: string = "";
    pub removed: bool = false;
}

/// Active Bluetooth device selection prompt (`bluetooth.requestDevicePromptUpdated`).
pub struct DeviceSelectionPrompt {
    pub promptId: string = "";
    pub contextId: string = "";
    pub deviceIds: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub handled: bool = false;
    pub accepted: bool = false;
    pub selectedDeviceId: string = "";

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.deviceIds.deinit();
    }

    pub fn hasDevice(devId: string): bool {
        let i: usize = 0;
        while (i < _.deviceIds.items.len) {
            if (std.mem.eql(u8, _.deviceIds.items[i], devId)) return true;
            i += 1;
        }
        return false;
    }
}

/// GATT operation response code (`0` = success, non-zero = Bluetooth ATT error).
pub struct GattResponseRecord {
    pub peripheralAddress: string = "";
    pub operationType: string = ""; // "connect" | "read" | "write" | "subscribe"
    pub statusCode: u16 = 0;
    pub data: []const u8 = "";
}

/// Full WebDriver BiDi Bluetooth LE GATT simulator (`BluetoothProcessor.js`).
pub struct BluetoothGattSimulator {
    pub services: ManagedVec<SimulatedGattService>;
    pub characteristics: ManagedVec<SimulatedGattCharacteristic>;
    pub descriptors: ManagedVec<SimulatedGattDescriptor>;
    pub prompts: ManagedVec<DeviceSelectionPrompt>;
    pub responses: ManagedVec<GattResponseRecord>;

    pub static fn init(): BluetoothGattSimulator {
        return BluetoothGattSimulator{
            services: ManagedVec<SimulatedGattService>.init(std.heap.page_allocator),
            characteristics: ManagedVec<SimulatedGattCharacteristic>.init(std.heap.page_allocator),
            descriptors: ManagedVec<SimulatedGattDescriptor>.init(std.heap.page_allocator),
            prompts: ManagedVec<DeviceSelectionPrompt>.init(std.heap.page_allocator),
            responses: ManagedVec<GattResponseRecord>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.services.deinit();
        _.characteristics.deinit();
        _.descriptors.deinit();
        let i: usize = 0;
        while (i < _.prompts.items.len) {
            _.prompts.items[i].deinit(alloc);
            i += 1;
        }
        _.prompts.deinit();
        _.responses.deinit();
    }

    pub fn addService(*_, alloc: std.mem.Allocator, addr: string, svcUuid: string): void! {
        if (_.services.capacity() == 0) _.services.alloc = alloc;
        try _.services.push(SimulatedGattService{
            peripheralAddress: addr,
            serviceUuid: svcUuid,
        });
    }

    pub fn removeService(*_, addr: string, svcUuid: string): bool {
        let i: usize = 0;
        while (i < _.services.items.len) {
            if (!_.services.items[i].removed &&
                eqIgnoreCase(_.services.items[i].peripheralAddress, addr) &&
                eqIgnoreCase(_.services.items[i].serviceUuid, svcUuid)) {
                _.services.items[i].removed = true;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn addCharacteristic(
        *_,
        alloc: std.mem.Allocator,
        addr: string,
        svcUuid: string,
        charUuid: string,
        props: GattCharProperties,
    ): void! {
        if (_.characteristics.capacity() == 0) _.characteristics.alloc = alloc;
        try _.characteristics.push(SimulatedGattCharacteristic{
            peripheralAddress: addr,
            serviceUuid: svcUuid,
            characteristicUuid: charUuid,
            properties: props,
        });
    }

    pub fn addDescriptor(
        *_,
        alloc: std.mem.Allocator,
        addr: string,
        svcUuid: string,
        charUuid: string,
        descUuid: string,
    ): void! {
        if (_.descriptors.capacity() == 0) _.descriptors.alloc = alloc;
        try _.descriptors.push(SimulatedGattDescriptor{
            peripheralAddress: addr,
            serviceUuid: svcUuid,
            characteristicUuid: charUuid,
            descriptorUuid: descUuid,
        });
    }

    pub fn openDevicePrompt(*_, alloc: std.mem.Allocator, promptId: string, contextId: string, devices: []const string): void! {
        let pr = DeviceSelectionPrompt{
            promptId: promptId,
            contextId: contextId,
            deviceIds: ManagedVec<string>.init(alloc),
        };
        errdefer pr.deinit(alloc);
        try pr.deviceIds.appendSlice(devices);
        if (_.prompts.capacity() == 0) _.prompts.alloc = alloc;
        try _.prompts.push(pr);
    }

    /// Handle `bluetooth.handleRequestDevicePrompt` (`accept` with `device`, or `cancel`).
    pub fn handleDevicePrompt(*_, promptId: string, accept: bool, deviceId: string): BidiException? {
        let i: usize = 0;
        while (i < _.prompts.items.len) {
            if (!_.prompts.items[i].handled && std.mem.eql(u8, _.prompts.items[i].promptId, promptId)) {
                if (accept) {
                    if (!_.prompts.items[i].hasDevice(deviceId)) {
                        return BidiException.invalidArgument("Selected Bluetooth device not found in prompt");
                    }
                    _.prompts.items[i].accepted = true;
                    _.prompts.items[i].selectedDeviceId = deviceId;
                }
                _.prompts.items[i].handled = true;
                return null;
            }
            i += 1;
        }
        return BidiException.invalidArgument("Bluetooth device prompt not found");
    }

    pub fn recordGattResponse(*_, alloc: std.mem.Allocator, addr: string, opType: string, code: u16, data: []const u8): void! {
        if (_.responses.capacity() == 0) _.responses.alloc = alloc;
        try _.responses.push(GattResponseRecord{
            peripheralAddress: addr,
            operationType: opType,
            statusCode: code,
            data: data,
        });
    }

    pub fn activeServiceCount(addr: string): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.services.items.len) {
            if (!_.services.items[i].removed && eqIgnoreCase(_.services.items[i].peripheralAddress, addr)) {
                cnt += 1;
            }
            i += 1;
        }
        return cnt;
    }

    pub fn activeCharacteristicCount(addr: string, svcUuid: string): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.characteristics.items.len) {
            const c = _.characteristics.items[i];
            if (!c.removed && eqIgnoreCase(c.peripheralAddress, addr) && eqIgnoreCase(c.serviceUuid, svcUuid)) {
                cnt += 1;
            }
            i += 1;
        }
        return cnt;
    }
}
