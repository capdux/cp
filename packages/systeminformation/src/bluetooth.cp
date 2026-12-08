// Bluetooth adapters and paired devices (Linux / macOS / Windows).
// Ported from systeminformation/lib/bluetooth.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    readFileTrimmedBuf,
    listDirNamesAlloc,
    freeStringSlice,
    joinPath3Buf,
    getValue,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    parseHexU16,
} from "./util.cp";
import { lookupBluetoothVendor } from "./bluetoothVendors.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct BluetoothDeviceData {
    pub device: SmallStr = SmallStr.empty(),
    pub name: MedStr = MedStr.empty(),
    pub manufacturer: SmallStr = SmallStr.empty(),
    pub mac_device: SmallStr = SmallStr.empty(),
    pub mac_host: SmallStr = SmallStr.empty(),
    pub battery_percent: i32 = -1,
    pub dev_type: SmallStr = SmallStr.empty(),
    pub connected: bool = false,
}

// ============================================================================
// Linux `/sys/class/bluetooth/*` Live Reader
// ============================================================================

/// Scans Linux `/sys/class/bluetooth/*` for Bluetooth controllers/devices.
pub fn bluetoothDevices(allocator: std.mem.Allocator): ![]BluetoothDeviceData {
    let list = std.ArrayListUnmanaged(BluetoothDeviceData).empty;
    errdefer list.deinit(allocator);

    if (comptime builtin.os.tag == .linux) {
        const entries = listDirNamesAlloc(allocator, "/sys/class/bluetooth") catch return list.toOwnedSlice(allocator);
        defer freeStringSlice(allocator, entries);

        for (entry of entries) {
            let item = BluetoothDeviceData{};
            item.device.set(entry);
            item.dev_type.set("Adapter");

            let pbuf: [256]u8 = undefined;
            let vbuf: [128]u8 = undefined;

            if (p := joinPath3Buf("/sys/class/bluetooth", entry, "address", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.mac_host.set(v);
            }
            if (p := joinPath3Buf("/sys/class/bluetooth", entry, "name", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.name.set(v);
            }
            if (p := joinPath3Buf("/sys/class/bluetooth", entry, "type", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.dev_type.set(v);
            }
            list.append(allocator, item)?;
        }
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// Cross-platform Parsers (`bluetoothctl info` / macOS `SPBluetoothDataType`)
// ============================================================================

/// Parses `bluetoothctl info <MAC>` output into `BluetoothDeviceData`.
pub fn parseBluetoothctlInfo(text: []const u8): BluetoothDeviceData {
    let item = BluetoothDeviceData{};
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (startsWithIgnoreCase(line, "Device ")) {
            const rest = trimSpaces(line[7..]);
            if (sp := std.mem.indexOfScalar(u8, rest, ' ')) {
                item.mac_device.set(rest[0..sp]);
                item.device.set(trimSpaces(rest[sp + 1 ..]));
            } else {
                item.mac_device.set(rest);
            }
            break;
        }
    }

    const name = getValue(text, "Name", ':', true, false);
    const alias = getValue(text, "Alias", ':', true, false);
    const icon = getValue(text, "Icon", ':', true, false);
    const conn = getValue(text, "Connected", ':', true, false);
    const mfg_key = getValue(text, "ManufacturerData Key", ':', true, false);

    if (name.len > 0) {
        item.name.set(name);
    } else if (alias.len > 0) {
        item.name.set(alias);
    }
    if (icon.len > 0) item.dev_type.set(icon);
    item.connected = eqlIgnoreCase(conn, "yes") or eqlIgnoreCase(conn, "true");

    if (mfg_key.len > 0) {
        const vid = parseHexU16(mfg_key, 0xffff);
        const vname = lookupBluetoothVendor(vid);
        if (vname.len > 0) item.manufacturer.set(vname);
    }
    return item;
}

/// Parses macOS `system_profiler SPBluetoothDataType` device entry text.
pub fn parseMacosBluetoothDevice(text: []const u8): BluetoothDeviceData {
    let item = BluetoothDeviceData{};
    const addr = getValue(text, "Address", ':', true, false);
    const vid_s = getValue(text, "Vendor ID", ':', true, false);
    const minor = getValue(text, "Minor Type", ':', true, false);
    const conn = getValue(text, "Connected", ':', true, false);

    if (addr.len > 0) item.mac_device.set(addr);
    if (minor.len > 0) item.dev_type.set(minor);
    item.connected = eqlIgnoreCase(conn, "Yes");

    if (vid_s.len > 0) {
        const vid = parseHexU16(vid_s, 0xffff);
        const vname = lookupBluetoothVendor(vid);
        if (vname.len > 0) item.manufacturer.set(vname);
    }
    return item;
}
