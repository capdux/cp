// Linux `/sys/class/hwmon/hwmon*` hardware monitoring sensor reader
// (temperatures, fans, voltages, power draw, currents) and driver classifier.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    readFileTrimmedBuf,
    listDirNamesAlloc,
    freeStringSlice,
    joinPath3Buf,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU32,
    toU64,
    toFloat,
    roundTo,
} from "./util.cp";

pub struct HwmonTempReading {
    pub chip: SmallStr = SmallStr.empty(),
    pub label: SmallStr = SmallStr.empty(),
    pub input_c: f64 = 0.0,
    pub max_c: f64 = -1.0,
    pub crit_c: f64 = -1.0,
}

pub struct HwmonFanReading {
    pub chip: SmallStr = SmallStr.empty(),
    pub label: SmallStr = SmallStr.empty(),
    pub rpm: u32 = 0,
}

pub struct HwmonPowerReading {
    pub chip: SmallStr = SmallStr.empty(),
    pub label: SmallStr = SmallStr.empty(),
    pub watts: f64 = 0.0,
}

pub struct HwmonVoltageReading {
    pub chip: SmallStr = SmallStr.empty(),
    pub label: SmallStr = SmallStr.empty(),
    pub volts: f64 = 0.0,
}

pub struct HwmonSnapshot {
    pub temps: []HwmonTempReading = &.{},
    pub fans: []HwmonFanReading = &.{},
    pub powers: []HwmonPowerReading = &.{},
    pub voltages: []HwmonVoltageReading = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.temps.len > 0) unsafe { allocator.free(_.temps); }
        if (_.fans.len > 0) unsafe { allocator.free(_.fans); }
        if (_.powers.len > 0) unsafe { allocator.free(_.powers); }
        if (_.voltages.len > 0) unsafe { allocator.free(_.voltages); }
        _.temps = &.{};
        _.fans = &.{};
        _.powers = &.{};
        _.voltages = &.{};
    }
}

/// Classifies a Linux hwmon driver name into subsystem category (`cpu`, `gpu`, `nvme`, `wifi`, `acpi`, `motherboard`).
pub fn classifyHwmonDriver(driver: []const u8): []const u8 {
    if (eqlIgnoreCase(driver, "coretemp") or eqlIgnoreCase(driver, "k10temp") or
        eqlIgnoreCase(driver, "zenpower") or eqlIgnoreCase(driver, "k8temp") or
        eqlIgnoreCase(driver, "cpu_thermal") or containsIgnoreCase(driver, "x86_pkg_temp"))
    {
        return "cpu";
    }
    if (eqlIgnoreCase(driver, "amdgpu") or eqlIgnoreCase(driver, "radeon") or
        eqlIgnoreCase(driver, "nouveau") or eqlIgnoreCase(driver, "i915") or
        eqlIgnoreCase(driver, "xe"))
    {
        return "gpu";
    }
    if (startsWithIgnoreCase(driver, "nvme") or eqlIgnoreCase(driver, "drivetemp")) {
        return "storage";
    }
    if (startsWithIgnoreCase(driver, "iwlwifi") or containsIgnoreCase(driver, "ath10k") or containsIgnoreCase(driver, "mt7921")) {
        return "wifi";
    }
    if (eqlIgnoreCase(driver, "acpitz")) return "acpi";
    if (startsWithIgnoreCase(driver, "nct") or startsWithIgnoreCase(driver, "it87") or
        startsWithIgnoreCase(driver, "asus") or startsWithIgnoreCase(driver, "dell") or
        startsWithIgnoreCase(driver, "thinkpad") or startsWithIgnoreCase(driver, "gigabyte"))
    {
        return "motherboard";
    }
    return "other";
}

/// Scans `/sys/class/hwmon/hwmon*` on Linux for live temperature, fan, power, and voltage sensors.
pub fn readHwmonSensors(allocator: std.mem.Allocator): !HwmonSnapshot {
    let snap = HwmonSnapshot{};
    if (comptime builtin.os.tag != .linux) return snap;

    let temps = std.ArrayListUnmanaged(HwmonTempReading).empty;
    errdefer temps.deinit(allocator);
    let fans = std.ArrayListUnmanaged(HwmonFanReading).empty;
    errdefer fans.deinit(allocator);
    let powers = std.ArrayListUnmanaged(HwmonPowerReading).empty;
    errdefer powers.deinit(allocator);
    let volts = std.ArrayListUnmanaged(HwmonVoltageReading).empty;
    errdefer volts.deinit(allocator);

    const chips = listDirNamesAlloc(allocator, "/sys/class/hwmon") catch return snap;
    defer freeStringSlice(allocator, chips);

    for (chip_dir of chips) {
        let pbuf: [256]u8 = undefined;
        let vbuf: [128]u8 = undefined;

        let chip_name = SmallStr.fromSlice(chip_dir);
        if (np := joinPath3Buf("/sys/class/hwmon", chip_dir, "name", &pbuf)) {
            if (nv := readFileTrimmedBuf(np, &vbuf)) chip_name.set(nv);
        }

        // Probe temp1..temp16
        let ti: usize = 1;
        while (ti <= 16) : (ti += 1) {
            let fname_buf: [32]u8 = undefined;
            const fname = std.fmt.bufPrint(&fname_buf, "temp{d}_input", .{ti}) catch break;
            const tpath = joinPath3Buf("/sys/class/hwmon", chip_dir, fname, &pbuf) orelse continue;
            const raw = readFileTrimmedBuf(tpath, &vbuf) orelse continue;
            const mc = toFloat(raw, -999999.0);
            if (mc < -50_000.0 or mc > 200_000.0) continue;

            let r = HwmonTempReading{};
            r.chip = chip_name;
            r.input_c = roundTo(mc / 1000.0, 1);

            let lbuf: [32]u8 = undefined;
            const lname = std.fmt.bufPrint(&lbuf, "temp{d}_label", .{ti}) catch "";
            if (lp := joinPath3Buf("/sys/class/hwmon", chip_dir, lname, &pbuf)) {
                if (lv := readFileTrimmedBuf(lp, &vbuf)) r.label.set(lv);
            }
            let cbuf: [32]u8 = undefined;
            const cname = std.fmt.bufPrint(&cbuf, "temp{d}_crit", .{ti}) catch "";
            if (cp := joinPath3Buf("/sys/class/hwmon", chip_dir, cname, &pbuf)) {
                if (cv := readFileTrimmedBuf(cp, &vbuf)) r.crit_c = roundTo(toFloat(cv, -1000.0) / 1000.0, 1);
            }
            temps.append(allocator, r)?;
        }

        // Probe fan1..fan8
        let fi: usize = 1;
        while (fi <= 8) : (fi += 1) {
            let fname_buf: [32]u8 = undefined;
            const fname = std.fmt.bufPrint(&fname_buf, "fan{d}_input", .{fi}) catch break;
            const fpath = joinPath3Buf("/sys/class/hwmon", chip_dir, fname, &pbuf) orelse continue;
            const raw = readFileTrimmedBuf(fpath, &vbuf) orelse continue;
            let r = HwmonFanReading{};
            r.chip = chip_name;
            r.rpm = toU32(raw, 0);
            fans.append(allocator, r)?;
        }

        // Probe power1..power4 (microwatts -> watts)
        let pi: usize = 1;
        while (pi <= 4) : (pi += 1) {
            let fname_buf: [32]u8 = undefined;
            const fname = std.fmt.bufPrint(&fname_buf, "power{d}_average", .{pi}) catch break;
            const ppath = joinPath3Buf("/sys/class/hwmon", chip_dir, fname, &pbuf) orelse continue;
            const raw = readFileTrimmedBuf(ppath, &vbuf) orelse continue;
            let r = HwmonPowerReading{};
            r.chip = chip_name;
            r.watts = roundTo(toFloat(raw, 0.0) / 1_000_000.0, 2);
            powers.append(allocator, r)?;
        }

        // Probe in0..in7 (millivolts -> volts)
        let vi: usize = 0;
        while (vi < 8) : (vi += 1) {
            let fname_buf: [32]u8 = undefined;
            const fname = std.fmt.bufPrint(&fname_buf, "in{d}_input", .{vi}) catch break;
            const vpath = joinPath3Buf("/sys/class/hwmon", chip_dir, fname, &pbuf) orelse continue;
            const raw = readFileTrimmedBuf(vpath, &vbuf) orelse continue;
            let r = HwmonVoltageReading{};
            r.chip = chip_name;
            r.volts = roundTo(toFloat(raw, 0.0) / 1000.0, 3);
            volts.append(allocator, r)?;
        }
    }

    snap.temps = temps.toOwnedSlice(allocator)?;
    snap.fans = fans.toOwnedSlice(allocator)?;
    snap.powers = powers.toOwnedSlice(allocator)?;
    snap.voltages = volts.toOwnedSlice(allocator)?;
    return snap;
}
