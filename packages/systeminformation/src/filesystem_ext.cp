// Extended filesystem & storage parsers: delta rate calculators (FsStats / DisksIo),
// `/etc/fstab`, `nvme list`, `nvme smart-log`, `parted -m`, `iostat -dx`, and LVM (`pvs`/`vgs`/`lvs`).
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU32,
    toU64,
    toFloat,
    roundTo,
    parseHumanSize,
} from "./util.cp";
import { FsStatsData, DisksIoData, DiskLayoutData } from "./filesystem.cp";

// ============================================================================
// Delta Throughput & IOPS Rate Calculators
// ============================================================================

/// Computes `rx_sec`, `wx_sec`, and `tx_sec` between two `FsStatsData` snapshots.
pub fn computeFsStatsRates(prev: FsStatsData, curr: FsStatsData): FsStatsData {
    let rx_s: f64 = curr.rx_sec;
    let wx_s: f64 = curr.wx_sec;
    let tx_s: f64 = curr.tx_sec;
    if (curr.ms > prev.ms) {
        const dt: f64 = @as(f64, @floatFromInt(curr.ms - prev.ms)) / 1000.0;
        if (dt > 0.0) {
            if (curr.rx >= prev.rx) rx_s = roundTo(@as(f64, @floatFromInt(curr.rx - prev.rx)) / dt, 2);
            if (curr.wx >= prev.wx) wx_s = roundTo(@as(f64, @floatFromInt(curr.wx - prev.wx)) / dt, 2);
            tx_s = roundTo(rx_s + wx_s, 2);
        }
    }
    return FsStatsData{
        .rx = curr.rx,
        .wx = curr.wx,
        .tx = curr.tx,
        .rx_sec = rx_s,
        .wx_sec = wx_s,
        .tx_sec = tx_s,
        .ms = curr.ms,
    };
}

/// Computes IOPS (`r_io_sec`, `w_io_sec`, `t_io_sec`) and wait percentages between two `DisksIoData` snapshots.
pub fn computeDisksIoRates(prev: DisksIoData, curr: DisksIoData): DisksIoData {
    let r_io_s: f64 = curr.r_io_sec;
    let w_io_s: f64 = curr.w_io_sec;
    let t_io_s: f64 = curr.t_io_sec;
    let r_wp: f64 = curr.r_wait_percent;
    let w_wp: f64 = curr.w_wait_percent;
    let t_wp: f64 = curr.t_wait_percent;
    if (curr.ms > prev.ms) {
        const dt_ms: f64 = @floatFromInt(curr.ms - prev.ms);
        const dt_sec: f64 = dt_ms / 1000.0;
        if (dt_sec > 0.0) {
            if (curr.r_io >= prev.r_io) r_io_s = roundTo(@as(f64, @floatFromInt(curr.r_io - prev.r_io)) / dt_sec, 2);
            if (curr.w_io >= prev.w_io) w_io_s = roundTo(@as(f64, @floatFromInt(curr.w_io - prev.w_io)) / dt_sec, 2);
            t_io_s = roundTo(r_io_s + w_io_s, 2);
        }
        if (dt_ms > 0.0) {
            if (curr.r_wait_time >= prev.r_wait_time) {
                r_wp = roundTo(@as(f64, @floatFromInt(curr.r_wait_time - prev.r_wait_time)) * 100.0 / dt_ms, 2);
            }
            if (curr.w_wait_time >= prev.w_wait_time) {
                w_wp = roundTo(@as(f64, @floatFromInt(curr.w_wait_time - prev.w_wait_time)) * 100.0 / dt_ms, 2);
            }
            t_wp = roundTo(r_wp + w_wp, 2);
        }
    }
    return DisksIoData{
        .r_io = curr.r_io,
        .w_io = curr.w_io,
        .t_io = curr.t_io,
        .r_io_sec = r_io_s,
        .w_io_sec = w_io_s,
        .t_io_sec = t_io_s,
        .r_wait_time = curr.r_wait_time,
        .w_wait_time = curr.w_wait_time,
        .t_wait_time = curr.t_wait_time,
        .r_wait_percent = r_wp,
        .w_wait_percent = w_wp,
        .t_wait_percent = t_wp,
        .ms = curr.ms,
    };
}

// ============================================================================
// `/etc/fstab` Parser
// ============================================================================

pub struct FstabEntry {
    pub spec: MedStr = MedStr.empty(),
    pub mount_point: MedStr = MedStr.empty(),
    pub fs_type: SmallStr = SmallStr.empty(),
    pub options: MedStr = MedStr.empty(),
    pub dump: u32 = 0,
    pub pass: u32 = 0,
}

/// Parses `/etc/fstab` into an allocated slice of `FstabEntry`.
pub fn parseFstab(allocator: std.mem.Allocator, text: []const u8): ![]FstabEntry {
    let list = std.ArrayListUnmanaged(FstabEntry).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0 or line[0] == '#') continue;
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 4) continue;

        let e = FstabEntry{};
        e.spec.set(toks[0]);
        e.mount_point.set(toks[1]);
        e.fs_type.set(toks[2]);
        e.options.set(toks[3]);
        if (n >= 5) e.dump = toU32(toks[4], 0);
        if (n >= 6) e.pass = toU32(toks[5], 0);
        list.append(allocator, e)?;
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// NVMe SMART Log (`nvme smart-log`) & Partition Table (`parted -m`) Parsers
// ============================================================================

pub struct NvmeSmartLog {
    pub critical_warning: u32 = 0,
    pub temperature_c: f64 = -1.0,
    pub available_spare_pct: u32 = 0,
    pub percentage_used: u32 = 0,
    pub data_units_read: u64 = 0,
    pub data_units_written: u64 = 0,
    pub power_cycles: u64 = 0,
    pub power_on_hours: u64 = 0,
    pub unsafe_shutdowns: u64 = 0,
    pub media_errors: u64 = 0,
}

fn stripCommasToU64(s: []const u8): u64 {
    let buf: [32]u8 = undefined;
    let pos: usize = 0;
    for (c of s) {
        if (c >= '0' and c <= '9' and pos < buf.len) {
            buf[pos] = c;
            pos += 1;
        } else if (c == ' ' and pos > 0) {
            break;
        }
    }
    return toU64(buf[0..pos], 0);
}

/// Parses Linux `nvme smart-log /dev/nvme0` output into `NvmeSmartLog`.
pub fn parseNvmeSmartLog(text: []const u8): NvmeSmartLog {
    let s = NvmeSmartLog{};
    s.critical_warning = toU32(getValue(text, "critical_warning", ':', true, false), 0);
    s.temperature_c = roundTo(toFloat(getValue(text, "temperature", ':', true, false), -1.0), 1);
    s.available_spare_pct = toU32(getValue(text, "available_spare", ':', true, false), 0);
    s.percentage_used = toU32(getValue(text, "percentage_used", ':', true, false), 0);
    s.data_units_read = stripCommasToU64(getValue(text, "data_units_read", ':', true, false));
    s.data_units_written = stripCommasToU64(getValue(text, "data_units_written", ':', true, false));
    s.power_cycles = stripCommasToU64(getValue(text, "power_cycles", ':', true, false));
    s.power_on_hours = stripCommasToU64(getValue(text, "power_on_hours", ':', true, false));
    s.unsafe_shutdowns = stripCommasToU64(getValue(text, "unsafe_shutdowns", ':', true, false));
    s.media_errors = stripCommasToU64(getValue(text, "media_errors", ':', true, false));
    return s;
}

pub struct PartitionInfo {
    pub number: u32 = 0,
    pub start: SmallStr = SmallStr.empty(),
    pub end: SmallStr = SmallStr.empty(),
    pub size: SmallStr = SmallStr.empty(),
    pub fs_type: SmallStr = SmallStr.empty(),
    pub name: SmallStr = SmallStr.empty(),
    pub flags: SmallStr = SmallStr.empty(),
}

/// Parses machine-readable `parted -m /dev/sda print` partition rows.
pub fn parsePartedMachine(allocator: std.mem.Allocator, text: []const u8): ![]PartitionInfo {
    let list = std.ArrayListUnmanaged(PartitionInfo).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = std.mem.trimEnd(u8, trimSpaces(raw), ";");
        if (line.len == 0 or startsWithIgnoreCase(line, "BYT") or line[0] == '/') continue;

        let fields: [8][]const u8 = undefined;
        let fcount: usize = 0;
        let fit = std.mem.splitScalar(u8, line, ':');
        while (f := fit.next()) {
            if (fcount >= fields.len) break;
            fields[fcount] = trimSpaces(f);
            fcount += 1;
        }
        if (fcount < 5) continue;
        const num = toU32(fields[0], 0);
        if (num == 0) continue;

        let p = PartitionInfo{};
        p.number = num;
        p.start.set(fields[1]);
        p.end.set(fields[2]);
        p.size.set(fields[3]);
        p.fs_type.set(fields[4]);
        if (fcount > 5) p.name.set(fields[5]);
        if (fcount > 6) p.flags.set(fields[6]);
        list.append(allocator, p)?;
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// LVM (`lvs` / `vgs`) & `iostat -dx` Parsers
// ============================================================================

pub struct LvmVolumeInfo {
    pub lv_name: SmallStr = SmallStr.empty(),
    pub vg_name: SmallStr = SmallStr.empty(),
    pub attr: SmallStr = SmallStr.empty(),
    pub size_bytes: u64 = 0,
}

/// Parses `lvs --noheadings --units b --nosuffix` output into `LvmVolumeInfo`.
pub fn parseLvsOutput(allocator: std.mem.Allocator, text: []const u8): ![]LvmVolumeInfo {
    let list = std.ArrayListUnmanaged(LvmVolumeInfo).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        let toks: [6][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 4) continue;
        let lv = LvmVolumeInfo{};
        lv.lv_name.set(toks[0]);
        lv.vg_name.set(toks[1]);
        lv.attr.set(toks[2]);
        lv.size_bytes = parseHumanSize(toks[3]);
        list.append(allocator, lv)?;
    }
    return list.toOwnedSlice(allocator);
}

pub struct IostatDeviceRow {
    pub device: SmallStr = SmallStr.empty(),
    pub reads_per_sec: f64 = 0.0,
    pub writes_per_sec: f64 = 0.0,
    pub rkbs: f64 = 0.0,
    pub wkbs: f64 = 0.0,
    pub util_pct: f64 = 0.0,
}

/// Parses Linux `iostat -dx` device utilization rows.
pub fn parseIostatDx(allocator: std.mem.Allocator, text: []const u8): ![]IostatDeviceRow {
    let list = std.ArrayListUnmanaged(IostatDeviceRow).empty;
    errdefer list.deinit(allocator);

    let in_table = false;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) {
            in_table = false;
            continue;
        }
        if (startsWithIgnoreCase(line, "Device")) {
            in_table = true;
            continue;
        }
        if (!in_table) continue;
        let toks: [24][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 8) continue;

        let row = IostatDeviceRow{};
        row.device.set(toks[0]);
        row.reads_per_sec = roundTo(toFloat(toks[1], 0.0), 2);
        row.rkbs = roundTo(toFloat(toks[2], 0.0), 2);
        row.writes_per_sec = roundTo(toFloat(toks[n / 2], 0.0), 2);
        row.util_pct = roundTo(toFloat(toks[n - 1], 0.0), 2);
        list.append(allocator, row)?;
    }
    return list.toOwnedSlice(allocator);
}
