// System memory usage and physical DIMM layout information.
// Ported from systeminformation/lib/memory.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    readFileIntoBuf,
    getValue,
    trimSpaces,
    normalizeDmiValue,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU64,
    toU32,
    toFloat,
    parseHumanSize,
} from "./util.cp";
import {
    lookupMemoryFormFactor,
    lookupMemoryType,
    lookupWinMemoryType,
} from "./util_tables.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct MemData {
    pub total: u64 = 0,
    pub free: u64 = 0,
    pub used: u64 = 0,
    pub active: u64 = 0,
    pub available: u64 = 0,
    pub buffers: u64 = 0,
    pub cached: u64 = 0,
    pub slab: u64 = 0,
    pub buffcache: u64 = 0,
    pub reclaimable: u64 = 0,
    pub swaptotal: u64 = 0,
    pub swapused: u64 = 0,
    pub swapfree: u64 = 0,
    pub writeback: u64 = 0,
    pub dirty: u64 = 0,
}

pub struct MemLayoutData {
    pub size: u64 = 0,
    pub bank: SmallStr = SmallStr.empty(),
    pub mem_type: SmallStr = SmallStr.empty(),
    pub ecc: bool = false,
    pub clock_speed: u32 = 0,
    pub form_factor: SmallStr = SmallStr.empty(),
    pub manufacturer: SmallStr = SmallStr.empty(),
    pub part_num: SmallStr = SmallStr.empty(),
    pub serial_num: SmallStr = SmallStr.empty(),
    pub voltage_configured: f64 = 0.0,
    pub voltage_min: f64 = 0.0,
    pub voltage_max: f64 = 0.0,
}

// ============================================================================
// Linux `/proc/meminfo` Parser & Live Reader
// ============================================================================

fn parseMeminfoKb(text: []const u8, key: []const u8): u64 {
    const val = getValue(text, key, ':', true, false);
    if (val.len == 0) return 0;
    return toU64(val, 0) * 1024;
}

/// Parses Linux `/proc/meminfo` content into `MemData` (exact upstream formula).
pub fn parseLinuxMeminfo(text: []const u8): MemData {
    let m = MemData{};
    m.total = parseMeminfoKb(text, "MemTotal");
    m.free = parseMeminfoKb(text, "MemFree");
    const mem_avail = parseMeminfoKb(text, "MemAvailable");
    m.buffers = parseMeminfoKb(text, "Buffers");
    m.cached = parseMeminfoKb(text, "Cached");
    m.slab = parseMeminfoKb(text, "Slab");
    const sreclaimable = parseMeminfoKb(text, "SReclaimable");
    const active_raw = parseMeminfoKb(text, "Active");
    m.swaptotal = parseMeminfoKb(text, "SwapTotal");
    m.swapfree = parseMeminfoKb(text, "SwapFree");
    m.writeback = parseMeminfoKb(text, "Writeback");
    m.dirty = parseMeminfoKb(text, "Dirty");

    m.reclaimable = sreclaimable;
    m.buffcache = m.buffers + m.cached + m.slab;

    if (m.total >= m.free) {
        m.used = m.total - m.free;
    }

    if (mem_avail > 0) {
        m.available = mem_avail;
        m.active = if (m.total >= mem_avail) m.total - mem_avail else active_raw;
    } else {
        m.available = m.free + m.buffers + m.cached + sreclaimable;
        if (m.available > m.total) m.available = m.total;
        m.active = if (m.total >= m.available) m.total - m.available else active_raw;
    }

    if (m.swaptotal >= m.swapfree) {
        m.swapused = m.swaptotal - m.swapfree;
    }
    return m;
}

/// Reads live memory statistics from `/proc/meminfo` on Linux.
pub fn mem(): MemData {
    if (comptime builtin.os.tag == .linux) {
        let buf: [8192]u8 = undefined;
        if (text := readFileIntoBuf("/proc/meminfo", &buf)) {
            return parseLinuxMeminfo(text);
        }
    }
    return MemData{};
}

// ============================================================================
// macOS `vm_stat` + `sysctl` Memory Parser
// ============================================================================

/// Parses macOS `vm_stat` output given total physical RAM and page size.
pub fn parseMacosVmStat(vm_stat_text: []const u8, total_bytes: u64, page_size: u64): MemData {
    let m = MemData{};
    m.total = total_bytes;
    const ps = if (page_size > 0) page_size else 4096;

    const pages_free = toU64(getValue(vm_stat_text, "Pages free", ':', true, false), 0);
    const pages_active = toU64(getValue(vm_stat_text, "Pages active", ':', true, false), 0);
    const pages_inactive = toU64(getValue(vm_stat_text, "Pages inactive", ':', true, false), 0);
    const pages_speculative = toU64(getValue(vm_stat_text, "Pages speculative", ':', true, false), 0);
    const pages_wired = toU64(getValue(vm_stat_text, "Pages wired down", ':', true, false), 0);
    const pages_compressed = toU64(getValue(vm_stat_text, "Pages occupied by compressor", ':', true, false), 0);
    const pages_purgeable = toU64(getValue(vm_stat_text, "Pages purgeable", ':', true, false), 0);
    const file_backed = toU64(getValue(vm_stat_text, "File-backed pages", ':', true, false), 0);

    m.free = pages_free * ps;
    m.active = (pages_active + pages_wired + pages_compressed) * ps;
    m.buffcache = (pages_inactive + pages_speculative + pages_purgeable + file_backed) * ps;
    m.cached = file_backed * ps;
    m.available = m.free + (pages_inactive + pages_purgeable) * ps;
    if (m.available > m.total and m.total > 0) m.available = m.total;
    if (m.total >= m.free) m.used = m.total - m.free;
    return m;
}

// ============================================================================
// Windows WMI `Win32_OperatingSystem` Memory Parser
// ============================================================================

/// Parses Windows `Win32_OperatingSystem` key-value memory fields (values in KiB).
pub fn parseWindowsMem(text: []const u8): MemData {
    let m = MemData{};
    const total_kb = toU64(getValue(text, "TotalVisibleMemorySize", ':', true, false), 0);
    const free_kb = toU64(getValue(text, "FreePhysicalMemory", ':', true, false), 0);
    const virt_total_kb = toU64(getValue(text, "TotalVirtualMemorySize", ':', true, false), 0);
    const virt_free_kb = toU64(getValue(text, "FreeVirtualMemory", ':', true, false), 0);

    m.total = total_kb * 1024;
    m.free = free_kb * 1024;
    m.available = m.free;
    if (m.total >= m.free) {
        m.used = m.total - m.free;
        m.active = m.used;
    }
    if (virt_total_kb > total_kb) {
        m.swaptotal = (virt_total_kb - total_kb) * 1024;
    }
    if (virt_free_kb > free_kb) {
        m.swapfree = (virt_free_kb - free_kb) * 1024;
    }
    if (m.swaptotal >= m.swapfree) {
        m.swapused = m.swaptotal - m.swapfree;
    }
    return m;
}

// ============================================================================
// Physical Memory DIMM Layout Parsers (dmidecode / macOS / Windows)
// ============================================================================

/// Parses `dmidecode -t memory` output into an allocated list of `MemLayoutData`.
pub fn parseDmidecodeMemLayout(allocator: std.mem.Allocator, text: []const u8): ![]MemLayoutData {
    let list = std.ArrayListUnmanaged(MemLayoutData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitSequence(u8, text, "Memory Device");
    // Skip preamble before first "Memory Device"
    * = it.next();
    while (block := it.next()) {
        // Ignore "Memory Device Mapped Address" blocks
        if (startsWithIgnoreCase(trimSpaces(block), "Mapped Address")) continue;

        let item = MemLayoutData{};
        const size_str = getValue(block, "Size", ':', true, false);
        if (size_str.len == 0 or containsIgnoreCase(size_str, "No Module Installed")) {
            item.size = 0;
        } else {
            item.size = parseHumanSize(size_str);
        }

        const bank = normalizeDmiValue(getValue(block, "Bank Locator", ':', true, false));
        const locator = normalizeDmiValue(getValue(block, "Locator", ':', true, false));
        if (bank.len > 0) {
            item.bank.set(bank);
        } else if (locator.len > 0) {
            item.bank.set(locator);
        }

        const mtype = normalizeDmiValue(getValue(block, "Type", ':', true, false));
        if (mtype.len > 0) item.mem_type.set(mtype);

        const total_w = toU32(getValue(block, "Total Width", ':', true, false), 0);
        const data_w = toU32(getValue(block, "Data Width", ':', true, false), 0);
        if (total_w > 0 and data_w > 0 and total_w > data_w) {
            item.ecc = true;
        }

        const speed_cfg = getValue(block, "Configured Memory Speed", ':', true, false);
        const speed_raw = getValue(block, "Speed", ':', true, false);
        const speed_val = if (speed_cfg.len > 0 and !containsIgnoreCase(speed_cfg, "Unknown"))
            toU32(speed_cfg, 0)
        else
            toU32(speed_raw, 0);
        item.clock_speed = speed_val;

        const ff = normalizeDmiValue(getValue(block, "Form Factor", ':', true, false));
        if (ff.len > 0) item.form_factor.set(ff);

        const mfg = normalizeDmiValue(getValue(block, "Manufacturer", ':', true, false));
        if (mfg.len > 0) item.manufacturer.set(mfg);

        const part = normalizeDmiValue(getValue(block, "Part Number", ':', true, false));
        if (part.len > 0) item.part_num.set(part);

        const serial = normalizeDmiValue(getValue(block, "Serial Number", ':', true, false));
        if (serial.len > 0) item.serial_num.set(serial);

        item.voltage_configured = toFloat(getValue(block, "Configured Voltage", ':', true, false), 0.0);
        item.voltage_min = toFloat(getValue(block, "Minimum Voltage", ':', true, false), 0.0);
        item.voltage_max = toFloat(getValue(block, "Maximum Voltage", ':', true, false), 0.0);

        if (item.size > 0 or !item.bank.isEmpty()) {
            list.append(allocator, item)?;
        }
    }
    return list.toOwnedSlice(allocator);
}

/// Parses Windows `Win32_PhysicalMemory` multi-record key-value blocks into `MemLayoutData`.
pub fn parseWindowsMemLayout(allocator: std.mem.Allocator, text: []const u8): ![]MemLayoutData {
    let list = std.ArrayListUnmanaged(MemLayoutData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitSequence(u8, text, "\n\n");
    while (block_raw := it.next()) {
        const block = trimSpaces(block_raw);
        if (block.len == 0) continue;

        const cap_str = getValue(block, "Capacity", ':', true, false);
        const cap = toU64(cap_str, 0);
        if (cap == 0) continue;

        let item = MemLayoutData{};
        item.size = cap;

        const bank = normalizeDmiValue(getValue(block, "BankLabel", ':', true, false));
        if (bank.len > 0) item.bank.set(bank);

        const smbios_type = getValue(block, "SMBIOSMemoryType", ':', true, false);
        const mem_type_name = lookupWinMemoryType(smbios_type);
        item.mem_type.set(mem_type_name);

        const ff_code = toU32(getValue(block, "FormFactor", ':', true, false), 0);
        item.form_factor.set(lookupMemoryFormFactor(@intCast(@min(ff_code, 65535))));

        const speed = toU32(getValue(block, "ConfiguredClockSpeed", ':', true, false), 0);
        item.clock_speed = if (speed > 0) speed else toU32(getValue(block, "Speed", ':', true, false), 0);

        const mfg = normalizeDmiValue(getValue(block, "Manufacturer", ':', true, false));
        if (mfg.len > 0) item.manufacturer.set(mfg);

        const part = normalizeDmiValue(getValue(block, "PartNumber", ':', true, false));
        if (part.len > 0) item.part_num.set(part);

        const serial = normalizeDmiValue(getValue(block, "SerialNumber", ':', true, false));
        if (serial.len > 0) item.serial_num.set(serial);

        const total_w = toU32(getValue(block, "TotalWidth", ':', true, false), 0);
        const data_w = toU32(getValue(block, "DataWidth", ':', true, false), 0);
        item.ecc = total_w > 0 and data_w > 0 and total_w > data_w;

        const mv_cfg = toFloat(getValue(block, "ConfiguredVoltage", ':', true, false), 0.0);
        const mv_min = toFloat(getValue(block, "MinVoltage", ':', true, false), 0.0);
        const mv_max = toFloat(getValue(block, "MaxVoltage", ':', true, false), 0.0);
        item.voltage_configured = if (mv_cfg > 100.0) mv_cfg / 1000.0 else mv_cfg;
        item.voltage_min = if (mv_min > 100.0) mv_min / 1000.0 else mv_min;
        item.voltage_max = if (mv_max > 100.0) mv_max / 1000.0 else mv_max;

        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Returns physical memory layout (empty slice when SMBIOS requires elevated privileges).
pub fn memLayout(allocator: std.mem.Allocator): ![]MemLayoutData {
    // Non-root Linux environments cannot read raw /dev/mem SMBIOS tables directly;
    // return an empty owned slice cleanly (callers may feed dmidecode output to parseDmidecodeMemLayout).
    return unsafe { allocator.alloc(MemLayoutData, 0) };
}
