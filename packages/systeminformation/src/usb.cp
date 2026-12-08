// USB devices and controllers (`/sys/bus/usb/devices/*`, `lsusb`, macOS, Windows).
// Ported from systeminformation/lib/usb.js.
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
    toU32,
    parseHexU16,
} from "./util.cp";
import { lookupUsbVendor, lookupUsbClassName } from "./util_tables.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct UsbData {
    pub bus: u32 = 0,
    pub device_id: u32 = 0,
    pub id: SmallStr = SmallStr.empty(),
    pub name: MedStr = MedStr.empty(),
    pub usb_type: SmallStr = SmallStr.empty(),
    pub removable: bool = false,
    pub vendor: SmallStr = SmallStr.empty(),
    pub manufacturer: SmallStr = SmallStr.empty(),
    pub max_power: SmallStr = SmallStr.empty(),
    pub serial_number: SmallStr = SmallStr.empty(),
}

// ============================================================================
// Linux `/sys/bus/usb/devices/*` Live Collector
// ============================================================================

/// Scans Linux `/sys/bus/usb/devices/*` for attached USB devices.
pub fn usb(allocator: std.mem.Allocator): ![]UsbData {
    let list = std.ArrayListUnmanaged(UsbData).empty;
    errdefer list.deinit(allocator);

    if (comptime builtin.os.tag == .linux) {
        const entries = listDirNamesAlloc(allocator, "/sys/bus/usb/devices") catch return list.toOwnedSlice(allocator);
        defer freeStringSlice(allocator, entries);

        for (entry of entries) {
            // Skip interface sub-entries containing ':' (e.g. 1-1:1.0)
            if (std.mem.indexOfScalar(u8, entry, ':') != null) continue;

            let pbuf: [256]u8 = undefined;
            let vbuf: [128]u8 = undefined;

            const vid_path = joinPath3Buf("/sys/bus/usb/devices", entry, "idVendor", &pbuf) orelse continue;
            const vid_s = readFileTrimmedBuf(vid_path, &vbuf) orelse continue;

            let item = UsbData{};
            item.id.set(vid_s);

            let pid_buf: [64]u8 = undefined;
            if (p := joinPath3Buf("/sys/bus/usb/devices", entry, "idProduct", &pbuf)) {
                if (pid_s := readFileTrimmedBuf(p, &pid_buf)) {
                    item.id.append(":");
                    item.id.append(pid_s);
                }
            }

            const vid = parseHexU16(vid_s, 0);
            const vname = lookupUsbVendor(vid);
            if (vname.len > 0) item.vendor.set(vname);

            if (p := joinPath3Buf("/sys/bus/usb/devices", entry, "busnum", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.bus = toU32(v, 0);
            }
            if (p := joinPath3Buf("/sys/bus/usb/devices", entry, "devnum", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.device_id = toU32(v, 0);
            }
            if (p := joinPath3Buf("/sys/bus/usb/devices", entry, "product", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.name.set(v);
            }
            if (p := joinPath3Buf("/sys/bus/usb/devices", entry, "manufacturer", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.manufacturer.set(v);
            }
            if (p := joinPath3Buf("/sys/bus/usb/devices", entry, "serial", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.serial_number.set(v);
            }
            if (p := joinPath3Buf("/sys/bus/usb/devices", entry, "bMaxPower", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.max_power.set(v);
            }
            if (p := joinPath3Buf("/sys/bus/usb/devices", entry, "bDeviceClass", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    const cls = parseHexU16(v, 0);
                    item.usb_type.set(lookupUsbClassName(@intCast(@min(cls, 255))));
                }
            }
            if (p := joinPath3Buf("/sys/bus/usb/devices", entry, "removable", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    item.removable = eqlIgnoreCase(v, "removable");
                }
            }
            list.append(allocator, item)?;
        }
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// Cross-platform Parsers (`lsusb` / macOS `SPUSBDataType`)
// ============================================================================

/// Parses standard `lsusb` output (`Bus 001 Device 002: ID 046d:c52b Logitech, Inc. ...`).
pub fn parseLsusbOutput(allocator: std.mem.Allocator, text: []const u8): ![]UsbData {
    let list = std.ArrayListUnmanaged(UsbData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (!startsWithIgnoreCase(line, "Bus ")) continue;

        let item = UsbData{};
        item.bus = toU32(line[4..], 0);
        if (dev_idx := std.mem.indexOf(u8, line, "Device ")) {
            item.device_id = toU32(line[dev_idx + 7 ..], 0);
        }
        if (id_idx := std.mem.indexOf(u8, line, "ID ")) {
            const after = trimSpaces(line[id_idx + 3 ..]);
            if (sp := std.mem.indexOfScalar(u8, after, ' ')) {
                const vid_pid = after[0..sp];
                item.id.set(vid_pid);
                item.name.set(trimSpaces(after[sp + 1 ..]));
                if (colon := std.mem.indexOfScalar(u8, vid_pid, ':')) {
                    const vid = parseHexU16(vid_pid[0..colon], 0);
                    const vname = lookupUsbVendor(vid);
                    if (vname.len > 0) item.vendor.set(vname);
                }
            } else {
                item.id.set(after);
            }
        }
        if (containsIgnoreCase(item.name.slice(), "Hub")) {
            item.usb_type.set("Hub");
        } else if (containsIgnoreCase(item.name.slice(), "Keyboard") or containsIgnoreCase(item.name.slice(), "Mouse")) {
            item.usb_type.set("HID");
        }
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}
