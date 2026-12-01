// Source: Absorbed from _ref/puppeteer/packages/puppeteer-core/src/common/Device.ts (155 KnownDevices) | Synced: 2026-11-28
// ============================================================================
// packages/puppeteer/src/devices.cp — Thin adapter over cap:web/devices
// Zero-heap-allocation compatibility wrapper preserving puppeteer Device / Viewport types
// ============================================================================

import { Viewport } from "./types";
import {
    DeviceDescriptor,
    KNOWN_DEVICES,
    findKnownDevice,
    KnownDevices as WebKnownDevices,
} from "cap:web/devices";

pub struct Device {
    name: []const u8 = "",
    user_agent: []const u8 = "",
    viewport: Viewport = .{},
}

fn fromWebDevice(d: DeviceDescriptor): Device {
    return Device{
        name: d.name,
        user_agent: d.user_agent,
        viewport: Viewport{
            width: d.viewport.width,
            height: d.viewport.height,
            device_scale_factor: d.viewport.device_scale_factor,
            is_mobile: d.viewport.is_mobile,
            has_touch: d.viewport.has_touch,
            is_landscape: d.viewport.is_landscape,
        },
    };
}

fn buildDevicesTable(): [155]Device {
    let table: [155]Device = undefined;
    let i: usize = 0;
    while (i < KNOWN_DEVICES.len) {
        table[i] = fromWebDevice(KNOWN_DEVICES[i]);
        i += 1;
    }
    return table;
}

const KNOWN_DEVICES_TABLE: [155]Device = buildDevicesTable();

pub struct KnownDevices {
    pub static fn count(): usize {
        return WebKnownDevices.count();
    }

    pub static fn all(): []const Device {
        return &KNOWN_DEVICES_TABLE;
    }

    pub static fn get(name: []const u8): Device? {
        if (dev := findKnownDevice(name)) {
            return fromWebDevice(dev);
        }
        return null;
    }

    pub static fn iPhone12(): Device { return fromWebDevice(WebKnownDevices.iPhone12()); }
    pub static fn iPhone13(): Device { return fromWebDevice(WebKnownDevices.iPhone13()); }
    pub static fn iPhone14(): Device { return fromWebDevice(WebKnownDevices.iPhone14()); }
    pub static fn iPhone15Pro(): Device { return fromWebDevice(WebKnownDevices.iPhone15Pro()); }
    pub static fn iPhone16Pro(): Device { return fromWebDevice(WebKnownDevices.iPhone16Pro()); }
    pub static fn iPhone17Pro(): Device { return fromWebDevice(WebKnownDevices.iPhone17Pro()); }
    pub static fn iPad(): Device { return fromWebDevice(WebKnownDevices.iPad()); }
    pub static fn iPadPro(): Device { return fromWebDevice(WebKnownDevices.iPadPro()); }
    pub static fn pixel5(): Device { return fromWebDevice(WebKnownDevices.pixel5()); }
    pub static fn desktop1080p(): Device { return fromWebDevice(WebKnownDevices.desktop1080p()); }
}
