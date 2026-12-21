// Graphics controllers, displays, PCI GPU identification, and EDID v1.3/v1.4 binary parser.
// Ported from systeminformation/lib/graphics.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    readFileIntoBuf,
    readFileTrimmedBuf,
    listDirNamesAlloc,
    freeStringSlice,
    joinPath3Buf,
    getValue,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU16,
    toU32,
    toU64,
    toFloat,
    parseHexU16,
} from "./util.cp";
import { lookupPciVendor } from "./util_tables.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct GraphicsControllerData {
    pub vendor: SmallStr = SmallStr.empty(),
    pub vendor_id: SmallStr = SmallStr.empty(),
    pub model: MedStr = MedStr.empty(),
    pub bus: SmallStr = SmallStr.empty(),
    pub bus_address: SmallStr = SmallStr.empty(),
    pub vram: u64 = 0,
    pub vram_dynamic: bool = false,
    pub sub_device_id: SmallStr = SmallStr.empty(),
    pub driver_version: SmallStr = SmallStr.empty(),
    pub pci_bus: SmallStr = SmallStr.empty(),
    pub device_id: SmallStr = SmallStr.empty(),
    pub name: MedStr = MedStr.empty(),
    pub utilization_gpu: f64 = 0.0,
    pub utilization_memory: f64 = 0.0,
    pub temperature_gpu: f64 = -1.0,
    pub power_draw: f64 = 0.0,
    pub clock_core: u32 = 0,
    pub clock_memory: u32 = 0,
}

pub struct GraphicsDisplayData {
    pub vendor: SmallStr = SmallStr.empty(),
    pub vendor_id: SmallStr = SmallStr.empty(),
    pub model: SmallStr = SmallStr.empty(),
    pub device_name: SmallStr = SmallStr.empty(),
    pub main: bool = false,
    pub builtin_display: bool = false,
    pub connection: SmallStr = SmallStr.empty(),
    pub size_x: u32 = 0,
    pub size_y: u32 = 0,
    pub pixel_depth: u32 = 0,
    pub resolution_x: u32 = 0,
    pub resolution_y: u32 = 0,
    pub current_res_x: u32 = 0,
    pub current_res_y: u32 = 0,
    pub position_x: i32 = 0,
    pub position_y: i32 = 0,
    pub current_refresh_rate: f64 = 0.0,
    pub serial: SmallStr = SmallStr.empty(),
}

pub struct GraphicsData {
    pub controllers: []GraphicsControllerData = &.{},
    pub displays: []GraphicsDisplayData = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.controllers.len > 0) {
            unsafe { allocator.free(_.controllers); }
            _.controllers = &.{};
        }
        if (_.displays.len > 0) {
            unsafe { allocator.free(_.displays); }
            _.displays = &.{};
        }
    }
}

// ============================================================================
// EDID v1.3 / v1.4 Binary Parser (128-byte base block)
// ============================================================================

pub struct EdidInfo {
    pub valid: bool = false,
    pub manufacturer_id: [3]u8 = std.mem.zeroes([3]u8),
    pub product_code: u16 = 0,
    pub serial_number: u32 = 0,
    pub manufacture_week: u8 = 0,
    pub manufacture_year: u16 = 0,
    pub edid_version: u8 = 0,
    pub edid_revision: u8 = 0,
    pub size_cm_x: u32 = 0,
    pub size_cm_y: u32 = 0,
    pub preferred_res_x: u32 = 0,
    pub preferred_res_y: u32 = 0,
    pub preferred_refresh_hz: f64 = 0.0,
    pub monitor_name: SmallStr = SmallStr.empty(),
    pub monitor_serial: SmallStr = SmallStr.empty(),
}

/// Validates and decodes a 128-byte VESA EDID v1.3/v1.4 block.
pub fn parseEdid(raw: []const u8): EdidInfo {
    let info = EdidInfo{};
    if (raw.len < 128) return info;

    // Standard EDID header: 00 FF FF FF FF FF FF 00
    const hdr: []const u8 = "\x00\xff\xff\xff\xff\xff\xff\x00";
    if (!std.mem.eql(u8, raw[0..8], hdr)) return info;

    // Verify 128-byte checksum mod 256 == 0
    let sum: u32 = 0;
    let i: usize = 0;
    while (i < 128) : (i += 1) {
        sum += raw[i];
    }
    if ((sum & 0xff) != 0) return info;

    info.valid = true;

    // Bytes 8..9: Big-endian packed 5-bit PnP manufacturer ID (A=1..Z=26)
    const mfg_be: u16 = (@as(u16, raw[8]) << 8) | @as(u16, raw[9]);
    info.manufacturer_id[0] = @intCast(((mfg_be >> 10) & 0x1f) + 'A' - 1);
    info.manufacturer_id[1] = @intCast(((mfg_be >> 5) & 0x1f) + 'A' - 1);
    info.manufacturer_id[2] = @intCast((mfg_be & 0x1f) + 'A' - 1);

    info.product_code = std.mem.readInt(u16, raw[10..12], .little);
    info.serial_number = std.mem.readInt(u32, raw[12..16], .little);
    info.manufacture_week = raw[16];
    info.manufacture_year = 1990 + @as(u16, raw[17]);
    info.edid_version = raw[18];
    info.edid_revision = raw[19];
    info.size_cm_x = raw[21];
    info.size_cm_y = raw[22];

    // Parse 4 18-byte descriptor blocks at offsets 54, 72, 90, 108
    let d: usize = 0;
    while (d < 4) : (d += 1) {
        const off = 54 + d * 18;
        const pix_clk = std.mem.readInt(u16, raw[off .. off + 2][0..2], .little);
        if (pix_clk != 0) {
            if (info.preferred_res_x == 0) {
                const h_active: u32 = @as(u32, raw[off + 2]) | (@as(u32, (raw[off + 4] >> 4) & 0x0f) << 8);
                const h_blank: u32 = @as(u32, raw[off + 3]) | (@as(u32, raw[off + 4] & 0x0f) << 8);
                const v_active: u32 = @as(u32, raw[off + 5]) | (@as(u32, (raw[off + 7] >> 4) & 0x0f) << 8);
                const v_blank: u32 = @as(u32, raw[off + 6]) | (@as(u32, raw[off + 7] & 0x0f) << 8);
                info.preferred_res_x = h_active;
                info.preferred_res_y = v_active;
                const total_px = (h_active + h_blank) * (v_active + v_blank);
                if (total_px > 0) {
                    const clk_hz: f64 = @as(f64, @floatFromInt(pix_clk)) * 10000.0;
                    info.preferred_refresh_hz = @round(clk_hz / @as(f64, @floatFromInt(total_px)));
                }
            }
        } else if (raw[off + 2] == 0) {
            const tag = raw[off + 3];
            const text_slice = std.mem.trimEnd(u8, raw[off + 5 .. off + 18], " \n\r\x00");
            if (tag == 0xfc) {
                info.monitor_name.set(text_slice);
            } else if (tag == 0xff) {
                info.monitor_serial.set(text_slice);
            }
        }
    }

    return info;
}

/// Maps 3-letter PnP monitor manufacturer IDs to human-readable vendor names.
pub fn lookupMonitorVendor(pnp_id: []const u8): []const u8 {
    if (eqlIgnoreCase(pnp_id, "DEL")) return "Dell";
    if (eqlIgnoreCase(pnp_id, "SAM")) return "Samsung";
    if (eqlIgnoreCase(pnp_id, "GSM")) return "LG Electronics";
    if (eqlIgnoreCase(pnp_id, "APP")) return "Apple";
    if (eqlIgnoreCase(pnp_id, "AUS")) return "ASUS";
    if (eqlIgnoreCase(pnp_id, "ACI")) return "ASUS";
    if (eqlIgnoreCase(pnp_id, "ACR")) return "Acer";
    if (eqlIgnoreCase(pnp_id, "BNQ")) return "BenQ";
    if (eqlIgnoreCase(pnp_id, "HPN") or eqlIgnoreCase(pnp_id, "HWP")) return "HP";
    if (eqlIgnoreCase(pnp_id, "LEN")) return "Lenovo";
    if (eqlIgnoreCase(pnp_id, "MSI")) return "MSI";
    if (eqlIgnoreCase(pnp_id, "PHL")) return "Philips";
    if (eqlIgnoreCase(pnp_id, "SNY")) return "Sony";
    if (eqlIgnoreCase(pnp_id, "VSC")) return "ViewSonic";
    if (eqlIgnoreCase(pnp_id, "AOC")) return "AOC";
    if (eqlIgnoreCase(pnp_id, "NEC")) return "NEC";
    if (eqlIgnoreCase(pnp_id, "EIZ")) return "EIZO";
    if (eqlIgnoreCase(pnp_id, "GBT")) return "Gigabyte";
    if (eqlIgnoreCase(pnp_id, "BOE")) return "BOE";
    if (eqlIgnoreCase(pnp_id, "AUO")) return "AU Optronics";
    if (eqlIgnoreCase(pnp_id, "CMN")) return "Innolux";
    if (eqlIgnoreCase(pnp_id, "LGD")) return "LG Display";
    if (eqlIgnoreCase(pnp_id, "SDC")) return "Samsung Display";
    return pnp_id;
}

// ============================================================================
// Linux `/sys/class/drm/*` Live Collector
// ============================================================================

/// Scans Linux `/sys/class/drm/*` for GPU controllers and connected displays.
pub fn graphics(allocator: std.mem.Allocator): !GraphicsData {
    let data = GraphicsData{};
    if (comptime builtin.os.tag != .linux) return data;

    let ctrls = std.ArrayListUnmanaged(GraphicsControllerData).empty;
    errdefer ctrls.deinit(allocator);
    let disps = std.ArrayListUnmanaged(GraphicsDisplayData).empty;
    errdefer disps.deinit(allocator);

    const entries = listDirNamesAlloc(allocator, "/sys/class/drm") catch return data;
    defer freeStringSlice(allocator, entries);

    for (entry of entries) {
        if (!startsWithIgnoreCase(entry, "card")) continue;
        let pbuf: [256]u8 = undefined;
        let vbuf: [256]u8 = undefined;

        // Connector entries contain a dash, e.g. card0-DP-1, card0-HDMI-A-1
        if (dash := std.mem.indexOfScalar(u8, entry, '-')) {
            const conn_name = entry[dash + 1 ..];
            let status_connected = false;
            if (p := joinPath3Buf("/sys/class/drm", entry, "status", &pbuf)) {
                if (st := readFileTrimmedBuf(p, &vbuf)) {
                    status_connected = eqlIgnoreCase(st, "connected");
                }
            }
            if (!status_connected) continue;

            let disp = GraphicsDisplayData{};
            disp.device_name.set(entry);
            disp.connection.set(conn_name);
            disp.builtin_display = startsWithIgnoreCase(conn_name, "eDP") or startsWithIgnoreCase(conn_name, "LVDS");
            disp.main = disps.items.len == 0;

            if (p := joinPath3Buf("/sys/class/drm", entry, "edid", &pbuf)) {
                let edid_buf: [256]u8 = undefined;
                if (edid_raw := readFileIntoBuf(p, &edid_buf)) {
                    const edid = parseEdid(edid_raw);
                    if (edid.valid) {
                        disp.vendor_id.set(&edid.manufacturer_id);
                        disp.vendor.set(lookupMonitorVendor(&edid.manufacturer_id));
                        if (!edid.monitor_name.isEmpty()) disp.model = edid.monitor_name;
                        if (!edid.monitor_serial.isEmpty()) disp.serial = edid.monitor_serial;
                        disp.size_x = edid.size_cm_x;
                        disp.size_y = edid.size_cm_y;
                        disp.resolution_x = edid.preferred_res_x;
                        disp.resolution_y = edid.preferred_res_y;
                        disp.current_res_x = edid.preferred_res_x;
                        disp.current_res_y = edid.preferred_res_y;
                        disp.current_refresh_rate = edid.preferred_refresh_hz;
                    }
                }
            }
            disps.append(allocator, disp)?;
        } else {
            // Card controller entry, e.g. card0
            let ctrl = GraphicsControllerData{};
            ctrl.name.set(entry);
            ctrl.bus.set("PCI");

            if (p := joinPath3Buf("/sys/class/drm", entry, "device/vendor", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    ctrl.vendor_id.set(v);
                    const vid = parseHexU16(v, 0);
                    const vname = lookupPciVendor(vid);
                    if (vname.len > 0) ctrl.vendor.set(vname);
                }
            }
            if (p := joinPath3Buf("/sys/class/drm", entry, "device/device", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    ctrl.device_id.set(v);
                }
            }
            if (p := joinPath3Buf("/sys/class/drm", entry, "device/mem_info_vram_total", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    ctrl.vram = toU64(v, 0) / (1024 * 1024);
                }
            }
            if (!ctrl.vendor_id.isEmpty() or !ctrl.device_id.isEmpty()) {
                ctrls.append(allocator, ctrl)?;
            }
        }
    }

    data.controllers = ctrls.toOwnedSlice(allocator)?;
    data.displays = disps.toOwnedSlice(allocator)?;
    return data;
}

// ============================================================================
// Cross-platform Parsers (lspci / xrandr / Windows Win32_VideoController)
// ============================================================================

/// Parses `lspci -vmm` or `lspci` VGA/3D/Display lines into `GraphicsControllerData`.
pub fn parseLspciGraphics(allocator: std.mem.Allocator, text: []const u8): ![]GraphicsControllerData {
    let list = std.ArrayListUnmanaged(GraphicsControllerData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (!containsIgnoreCase(line, "VGA") and !containsIgnoreCase(line, "3D controller") and !containsIgnoreCase(line, "Display controller")) {
            continue;
        }
        let ctrl = GraphicsControllerData{};
        ctrl.bus.set("PCI");
        if (sp := std.mem.indexOfScalar(u8, line, ' ')) {
            ctrl.bus_address.set(line[0..sp]);
        }
        if (colon := std.mem.indexOfScalar(u8, line, ':')) {
            const after_bus = line[colon + 1 ..];
            if (colon2 := std.mem.indexOfScalar(u8, after_bus, ':')) {
                const desc = trimSpaces(after_bus[colon2 + 1 ..]);
                ctrl.model.set(desc);
                if (containsIgnoreCase(desc, "NVIDIA")) {
                    ctrl.vendor.set("NVIDIA Corporation");
                } else if (containsIgnoreCase(desc, "AMD") or containsIgnoreCase(desc, "ATI")) {
                    ctrl.vendor.set("AMD/ATI");
                } else if (containsIgnoreCase(desc, "Intel")) {
                    ctrl.vendor.set("Intel Corporation");
                } else if (containsIgnoreCase(desc, "VMware")) {
                    ctrl.vendor.set("VMware");
                } else if (containsIgnoreCase(desc, "Virtio") or containsIgnoreCase(desc, "Red Hat")) {
                    ctrl.vendor.set("Red Hat, Inc. (VirtIO)");
                }
            }
        }
        list.append(allocator, ctrl)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses Windows `Win32_VideoController` key-value blocks into `GraphicsControllerData`.
pub fn parseWindowsVideoController(text: []const u8): GraphicsControllerData {
    let ctrl = GraphicsControllerData{};
    const name = getValue(text, "Name", ':', true, false);
    const compat = getValue(text, "AdapterCompatibility", ':', true, false);
    const ram = toU64(getValue(text, "AdapterRAM", ':', true, false), 0);
    const drv = getValue(text, "DriverVersion", ':', true, false);

    if (name.len > 0) {
        ctrl.model.set(name);
        ctrl.name.set(name);
    }
    if (compat.len > 0) ctrl.vendor.set(compat);
    if (ram > 0) ctrl.vram = ram / (1024 * 1024);
    if (drv.len > 0) ctrl.driver_version.set(drv);
    return ctrl;
}
