// packages/chromium-bidi/src/extensions_domains.cp
// Pure-CP port of `permissions/`, `bluetooth/`, `autofill/`, `webExtension/`,
// `speculation/`, and `digitalCredentials/` BiDi domain processors.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";

// --- Permissions Domain (`PermissionsProcessor.js`) ---

pub enum PermissionState {
    Granted = 0,
    Denied = 1,
    Prompt = 2,
}

pub struct PermissionGrant {
    pub origin: string = "";
    pub permissionName: string = "";
    pub state: PermissionState = PermissionState.Prompt;
    pub userContextId: string = "default";
}

pub struct PermissionsProcessor {
    pub grants: std.ArrayListUnmanaged(PermissionGrant);

    pub static fn init(): PermissionsProcessor {
        return PermissionsProcessor{ grants: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.grants.deinit(alloc);
    }

    pub fn setPermission(*_, alloc: std.mem.Allocator, origin: string, name: string, state: PermissionState, userContextId: string): void! {
        let i: usize = 0;
        while (i < _.grants.items.len) {
            const g = _.grants.items[i];
            if (std.mem.eql(u8, g.origin, origin) &&
                std.mem.eql(u8, g.permissionName, name) &&
                std.mem.eql(u8, g.userContextId, userContextId)) {
                _.grants.items[i].state = state;
                return;
            }
            i += 1;
        }
        try _.grants.append(alloc, PermissionGrant{
            origin: origin,
            permissionName: name,
            state: state,
            userContextId: userContextId,
        });
    }

    pub fn queryPermission(origin: string, name: string, userContextId: string): PermissionState {
        let i: usize = 0;
        while (i < _.grants.items.len) {
            const g = _.grants.items[i];
            if (std.mem.eql(u8, g.origin, origin) &&
                std.mem.eql(u8, g.permissionName, name) &&
                std.mem.eql(u8, g.userContextId, userContextId)) {
                return g.state;
            }
            i += 1;
        }
        return PermissionState.Prompt;
    }
}

// --- Bluetooth Domain (`BluetoothProcessor.js`) ---

pub enum BluetoothAdapterState {
    Absent = 0,
    PoweredOff = 1,
    PoweredOn = 2,
}

pub struct SimulatedBluetoothPeripheral {
    pub address: string = "";
    pub name: string = "";
    pub connected: bool = false;
    pub rssi: i16 = -50;
}

pub struct BluetoothProcessor {
    pub adapterState: BluetoothAdapterState;
    pub peripherals: std.ArrayListUnmanaged(SimulatedBluetoothPeripheral);

    pub static fn init(): BluetoothProcessor {
        return BluetoothProcessor{
            adapterState: BluetoothAdapterState.Absent,
            peripherals: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.peripherals.deinit(alloc);
    }

    pub fn simulateAdapter(*_, state: BluetoothAdapterState) {
        _.adapterState = state;
    }

    pub fn simulatePreconnectedPeripheral(*_, alloc: std.mem.Allocator, address: string, name: string): void! {
        try _.peripherals.append(alloc, SimulatedBluetoothPeripheral{
            address: address,
            name: name,
            connected: true,
        });
    }

    pub fn findPeripheral(address: string): SimulatedBluetoothPeripheral? {
        let i: usize = 0;
        while (i < _.peripherals.items.len) {
            if (eqIgnoreCase(_.peripherals.items[i].address, address)) return _.peripherals.items[i];
            i += 1;
        }
        return null;
    }
}

// --- WebExtension Domain (`WebExtensionProcessor.js`) ---

pub enum ExtensionInstallKind {
    Path = 0,
    ArchivePath = 1,
    Base64 = 2,
}

pub struct InstalledExtension {
    pub id: string = "";
    pub kind: ExtensionInstallKind = ExtensionInstallKind.Path;
    pub source: string = "";
    pub uninstalled: bool = false;
}

pub struct WebExtensionProcessor {
    pub extensions: std.ArrayListUnmanaged(InstalledExtension);
    pub nextId: u64;

    pub static fn init(): WebExtensionProcessor {
        return WebExtensionProcessor{
            extensions: .empty,
            nextId: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.extensions.deinit(alloc);
    }

    pub fn install(*_, alloc: std.mem.Allocator, extId: string, kind: ExtensionInstallKind, source: string): BidiException?! {
        if (source.len == 0) {
            return BidiException{ errorCode: .InvalidWebExtension, message: "Extension source cannot be empty" };
        }
        try _.extensions.append(alloc, InstalledExtension{
            id: extId,
            kind: kind,
            source: source,
        });
        _.nextId += 1;
        return null;
    }

    pub fn uninstall(*_, extId: string): BidiException? {
        let i: usize = 0;
        while (i < _.extensions.items.len) {
            if (!_.extensions.items[i].uninstalled && std.mem.eql(u8, _.extensions.items[i].id, extId)) {
                _.extensions.items[i].uninstalled = true;
                return null;
            }
            i += 1;
        }
        return BidiException{ errorCode: .NoSuchWebExtension, message: "Web extension not found" };
    }

    pub fn activeCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.extensions.items.len) {
            if (!_.extensions.items[i].uninstalled) cnt += 1;
            i += 1;
        }
        return cnt;
    }
}

// --- Autofill, Speculation, and DigitalCredentials Domains ---

pub struct AutofillAddress {
    pub fullName: string = "";
    pub streetAddress: string = "";
    pub city: string = "";
    pub postalCode: string = "";
    pub country: string = "";
    pub email: string = "";
}

pub struct PrefetchStatusEvent {
    pub contextId: string = "";
    pub url: string = "";
    pub status: string = "pending"; // "pending" | "ready" | "success" | "failure"
}
