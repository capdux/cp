// Battery status, capacity, voltage, cycle count, and AC power detection.
// Ported from systeminformation/lib/battery.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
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
    toU64,
    toFloat,
    roundTo,
} from "./util.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct BatteryData {
    pub has_battery: bool = false,
    pub cycle_count: u32 = 0,
    pub is_charging: bool = false,
    pub designed_capacity: u64 = 0,
    pub max_capacity: u64 = 0,
    pub current_capacity: u64 = 0,
    pub voltage: f64 = 0.0,
    pub capacity_unit: SmallStr = SmallStr.empty(),
    pub percent: f64 = 0.0,
    pub time_remaining: i32 = -1,
    pub ac_connected: bool = false,
    pub bat_type: SmallStr = SmallStr.empty(),
    pub model: SmallStr = SmallStr.empty(),
    pub manufacturer: SmallStr = SmallStr.empty(),
    pub serial: SmallStr = SmallStr.empty(),
}

// ============================================================================
// Linux `/sys/class/power_supply/*` Live Reader
// ============================================================================

/// Reads live battery and AC adapter status from Linux `/sys/class/power_supply/*`.
pub fn battery(allocator: std.mem.Allocator): BatteryData {
    let data = BatteryData{};
    if (comptime builtin.os.tag != .linux) return data;

    const entries = listDirNamesAlloc(allocator, "/sys/class/power_supply") catch return data;
    defer freeStringSlice(allocator, entries);

    for (entry of entries) {
        let pbuf: [256]u8 = undefined;
        let vbuf: [128]u8 = undefined;

        const type_path = joinPath3Buf("/sys/class/power_supply", entry, "type", &pbuf) orelse continue;
        const ptype = readFileTrimmedBuf(type_path, &vbuf) orelse continue;

        if (eqlIgnoreCase(ptype, "Mains") or eqlIgnoreCase(ptype, "USB")) {
            if (op := joinPath3Buf("/sys/class/power_supply", entry, "online", &pbuf)) {
                if (ov := readFileTrimmedBuf(op, &vbuf)) {
                    if (eqlIgnoreCase(ov, "1")) data.ac_connected = true;
                }
            }
            continue;
        }

        if (!eqlIgnoreCase(ptype, "Battery")) continue;

        data.has_battery = true;
        if (p := joinPath3Buf("/sys/class/power_supply", entry, "status", &pbuf)) {
            if (v := readFileTrimmedBuf(p, &vbuf)) {
                data.is_charging = eqlIgnoreCase(v, "Charging");
                if (eqlIgnoreCase(v, "Charging") or eqlIgnoreCase(v, "Full")) {
                    data.ac_connected = true;
                }
            }
        }
        if (p := joinPath3Buf("/sys/class/power_supply", entry, "cycle_count", &pbuf)) {
            if (v := readFileTrimmedBuf(p, &vbuf)) data.cycle_count = toU32(v, 0);
        }
        if (p := joinPath3Buf("/sys/class/power_supply", entry, "capacity", &pbuf)) {
            if (v := readFileTrimmedBuf(p, &vbuf)) data.percent = roundTo(toFloat(v, 0.0), 1);
        }
        if (p := joinPath3Buf("/sys/class/power_supply", entry, "voltage_now", &pbuf)) {
            if (v := readFileTrimmedBuf(p, &vbuf)) {
                data.voltage = roundTo(toFloat(v, 0.0) / 1_000_000.0, 2);
            }
        }
        if (p := joinPath3Buf("/sys/class/power_supply", entry, "energy_full_design", &pbuf)) {
            if (v := readFileTrimmedBuf(p, &vbuf)) {
                data.designed_capacity = toU64(v, 0) / 1000;
                data.capacity_unit.set("mWh");
            }
        } else if (p2 := joinPath3Buf("/sys/class/power_supply", entry, "charge_full_design", &pbuf)) {
            if (v := readFileTrimmedBuf(p2, &vbuf)) {
                data.designed_capacity = toU64(v, 0) / 1000;
                data.capacity_unit.set("mAh");
            }
        }
        if (p := joinPath3Buf("/sys/class/power_supply", entry, "energy_full", &pbuf)) {
            if (v := readFileTrimmedBuf(p, &vbuf)) data.max_capacity = toU64(v, 0) / 1000;
        } else if (p2 := joinPath3Buf("/sys/class/power_supply", entry, "charge_full", &pbuf)) {
            if (v := readFileTrimmedBuf(p2, &vbuf)) data.max_capacity = toU64(v, 0) / 1000;
        }
        if (p := joinPath3Buf("/sys/class/power_supply", entry, "energy_now", &pbuf)) {
            if (v := readFileTrimmedBuf(p, &vbuf)) data.current_capacity = toU64(v, 0) / 1000;
        } else if (p2 := joinPath3Buf("/sys/class/power_supply", entry, "charge_now", &pbuf)) {
            if (v := readFileTrimmedBuf(p2, &vbuf)) data.current_capacity = toU64(v, 0) / 1000;
        }
        if (p := joinPath3Buf("/sys/class/power_supply", entry, "technology", &pbuf)) {
            if (v := readFileTrimmedBuf(p, &vbuf)) data.bat_type.set(v);
        }
        if (p := joinPath3Buf("/sys/class/power_supply", entry, "model_name", &pbuf)) {
            if (v := readFileTrimmedBuf(p, &vbuf)) data.model.set(v);
        }
        if (p := joinPath3Buf("/sys/class/power_supply", entry, "manufacturer", &pbuf)) {
            if (v := readFileTrimmedBuf(p, &vbuf)) data.manufacturer.set(v);
        }
        if (p := joinPath3Buf("/sys/class/power_supply", entry, "serial_number", &pbuf)) {
            if (v := readFileTrimmedBuf(p, &vbuf)) data.serial.set(v);
        }
        break;
    }

    if (data.has_battery and data.percent == 0.0 and data.max_capacity > 0) {
        data.percent = roundTo(@as(f64, @floatFromInt(data.current_capacity)) * 100.0 / @as(f64, @floatFromInt(data.max_capacity)), 1);
    }
    return data;
}

// ============================================================================
// Cross-platform Parsers (macOS ioreg / Windows Win32_Battery)
// ============================================================================

/// Parses macOS `ioreg -n AppleSmartBattery -r` output into `BatteryData`.
pub fn parseMacosBattery(text: []const u8): BatteryData {
    let data = BatteryData{};
    const installed = getValue(text, "\"BatteryInstalled\"", '=', true, true);
    if (!containsIgnoreCase(installed, "Yes") and !containsIgnoreCase(installed, "true")) {
        return data;
    }
    data.has_battery = true;
    data.capacity_unit.set("mAh");
    data.cycle_count = toU32(getValue(text, "\"CycleCount\"", '=', true, true), 0);
    data.is_charging = containsIgnoreCase(getValue(text, "\"IsCharging\"", '=', true, true), "Yes");
    data.ac_connected = containsIgnoreCase(getValue(text, "\"ExternalConnected\"", '=', true, true), "Yes");
    data.designed_capacity = toU64(getValue(text, "\"DesignCapacity\"", '=', true, true), 0);
    data.max_capacity = toU64(getValue(text, "\"MaxCapacity\"", '=', true, true), 0);
    data.current_capacity = toU64(getValue(text, "\"CurrentCapacity\"", '=', true, true), 0);
    const mv = toFloat(getValue(text, "\"Voltage\"", '=', true, true), 0.0);
    data.voltage = roundTo(mv / 1000.0, 2);
    if (data.max_capacity > 0) {
        data.percent = roundTo(@as(f64, @floatFromInt(data.current_capacity)) * 100.0 / @as(f64, @floatFromInt(data.max_capacity)), 1);
    }
    return data;
}

/// Parses Windows `Win32_Battery` key-value text into `BatteryData`.
pub fn parseWindowsBattery(text: []const u8): BatteryData {
    let data = BatteryData{};
    const pct_str = getValue(text, "EstimatedChargeRemaining", ':', true, false);
    const status_str = getValue(text, "BatteryStatus", ':', true, false);
    if (pct_str.len == 0 and status_str.len == 0) return data;

    data.has_battery = true;
    data.percent = roundTo(toFloat(pct_str, 0.0), 1);
    const status = toU32(status_str, 0);
    data.is_charging = status == 2 or status == 6 or status == 7 or status == 8 or status == 9;
    data.ac_connected = status == 2 or status == 3 or status == 6 or status == 7 or status == 8 or status == 9;
    const mv = toFloat(getValue(text, "DesignVoltage", ':', true, false), 0.0);
    if (mv > 0.0) data.voltage = roundTo(mv / 1000.0, 2);
    const name = getValue(text, "Name", ':', true, false);
    if (name.len > 0) data.model.set(name);
    return data;
}
