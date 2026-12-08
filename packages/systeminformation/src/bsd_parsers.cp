// FreeBSD, OpenBSD, NetBSD, and SunOS/Illumos system, CPU, memory, disk,
// network, battery, and process parsers.
// Ported from systeminformation/lib/{system,cpu,memory,osinfo,filesystem,network,battery,processes}.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
    splitKeyValue,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toInt,
    toU32,
    toU64,
    toFloat,
    roundTo,
    parseHumanSize,
} from "./util.cp";
import { CpuData, CpuTemperatureData, normalizeCpuManufacturer, parseSpeedFromBrand } from "./cpu.cp";
import { MemData } from "./memory.cp";
import { BatteryData } from "./battery.cp";
import { DiskLayoutData } from "./filesystem.cp";
import { NetworkStatsData } from "./network.cp";
import { OsData } from "./osinfo.cp";

// ============================================================================
// FreeBSD / OpenBSD / NetBSD `sysctl` CPU & Memory Parsers
// ============================================================================

/// Parses FreeBSD/OpenBSD/NetBSD `sysctl hw.model hw.ncpu hw.clockrate ...` output into `CpuData`.
pub fn parseBsdCpuSysctl(text: []const u8): CpuData {
    let c = CpuData{};
    const model = getValue(text, "hw.model", ':', true, false);
    const ncpu = toU32(getValue(text, "hw.ncpu", ':', true, false), 0);
    const clock_mhz = toFloat(getValue(text, "hw.clockrate", ':', true, false), 0.0);
    const cpuspeed = toFloat(getValue(text, "hw.cpuspeed", ':', true, false), 0.0);

    if (model.len > 0) {
        c.brand.set(model);
        c.manufacturer.set(normalizeCpuManufacturer("", model));
    }
    c.cores = ncpu;
    c.physical_cores = ncpu;
    c.performance_cores = ncpu;
    if (clock_mhz > 0.0) {
        c.speed = roundTo(clock_mhz / 1000.0, 2);
    } else if (cpuspeed > 0.0) {
        c.speed = roundTo(cpuspeed / 1000.0, 2);
    } else {
        c.speed = parseSpeedFromBrand(model);
    }
    return c;
}

/// Parses FreeBSD `sysctl dev.cpu.*.temperature` (e.g. `dev.cpu.0.temperature: 45.0C`) into `CpuTemperatureData`.
pub fn parseFreebsdCpuTemp(text: []const u8): CpuTemperatureData {
    let t = CpuTemperatureData{};
    let sum: f64 = 0.0;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (!containsIgnoreCase(line, ".temperature")) continue;
        const colon = std.mem.indexOfScalar(u8, line, ':') orelse continue;
        const deg = roundTo(toFloat(line[colon + 1 ..], -1.0), 1);
        if (deg <= 0.0 or deg > 150.0) continue;
        if (t.core_count < t.cores.len) {
            t.cores[t.core_count] = deg;
            t.core_count += 1;
        }
        sum += deg;
        if (deg > t.max) t.max = deg;
    }
    if (t.core_count > 0) {
        t.main = roundTo(sum / @as(f64, @floatFromInt(t.core_count)), 1);
    }
    return t;
}

/// Parses FreeBSD `sysctl hw.physmem hw.pagesize vm.stats.vm.*` into `MemData`.
pub fn parseFreebsdMemSysctl(text: []const u8): MemData {
    let m = MemData{};
    const total = toU64(getValue(text, "hw.physmem", ':', true, false), 0);
    const page_size = toU64(getValue(text, "hw.pagesize", ':', true, false), 4096);
    const free_pages = toU64(getValue(text, "vm.stats.vm.v_free_count", ':', true, false), 0);
    const inactive_pages = toU64(getValue(text, "vm.stats.vm.v_inactive_count", ':', true, false), 0);
    const cache_pages = toU64(getValue(text, "vm.stats.vm.v_cache_count", ':', true, false), 0);
    const active_pages = toU64(getValue(text, "vm.stats.vm.v_active_count", ':', true, false), 0);
    const wire_pages = toU64(getValue(text, "vm.stats.vm.v_wire_count", ':', true, false), 0);

    m.total = total;
    m.free = free_pages * page_size;
    m.cached = (cache_pages + inactive_pages) * page_size;
    m.buffcache = m.cached;
    m.active = (active_pages + wire_pages) * page_size;
    m.available = m.free + m.cached;
    if (m.available > m.total and m.total > 0) m.available = m.total;
    if (m.total >= m.free) m.used = m.total - m.free;
    return m;
}

/// Parses FreeBSD `swapinfo -k` output and populates swap fields on `MemData`.
pub fn applyFreebsdSwapinfo(text: []const u8, m: *MemData) {
    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (first) {
            first = false;
            if (startsWithIgnoreCase(line, "Device")) continue;
        }
        let toks: [6][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 4) continue;
        m.swaptotal += toU64(toks[1], 0) * 1024;
        m.swapused += toU64(toks[2], 0) * 1024;
        m.swapfree += toU64(toks[3], 0) * 1024;
    }
}

// ============================================================================
// FreeBSD `acpiconf -i 0` & OpenBSD `apm` Battery Parsers
// ============================================================================

/// Parses FreeBSD `acpiconf -i 0` output into `BatteryData`.
pub fn parseFreebsdAcpiconf(text: []const u8): BatteryData {
    let b = BatteryData{};
    const state = getValue(text, "State", ':', true, false);
    if (state.len == 0 or containsIgnoreCase(state, "not present")) return b;

    b.has_battery = true;
    b.is_charging = containsIgnoreCase(state, "charging") and !containsIgnoreCase(state, "discharging");
    b.ac_connected = b.is_charging or containsIgnoreCase(state, "high");
    b.percent = roundTo(toFloat(getValue(text, "Remaining capacity", ':', true, false), 0.0), 1);
    b.designed_capacity = toU64(getValue(text, "Design capacity", ':', true, false), 0);
    b.max_capacity = toU64(getValue(text, "Last full capacity", ':', true, false), 0);
    const mv = toFloat(getValue(text, "Present voltage", ':', true, false), 0.0);
    if (mv > 0.0) b.voltage = roundTo(mv / 1000.0, 2);
    b.bat_type.set(getValue(text, "Type", ':', true, false));
    b.manufacturer.set(getValue(text, "OEM info", ':', true, false));
    b.model.set(getValue(text, "Model number", ':', true, false));
    b.serial.set(getValue(text, "Serial number", ':', true, false));
    return b;
}

/// Parses OpenBSD `apm` output into `BatteryData`.
pub fn parseOpenbsdApm(text: []const u8): BatteryData {
    let b = BatteryData{};
    const pct_line = getValue(text, "Battery state", ':', true, false);
    if (pct_line.len == 0 or containsIgnoreCase(pct_line, "absent")) return b;

    b.has_battery = true;
    b.is_charging = containsIgnoreCase(pct_line, "charging");
    if (pct_idx := std.mem.indexOfScalar(u8, pct_line, '%')) {
        // Walk back to number
        let start = pct_idx;
        while (start > 0 and ((pct_line[start - 1] >= '0' and pct_line[start - 1] <= '9') or pct_line[start - 1] == '.')) {
            start -= 1;
        }
        b.percent = roundTo(toFloat(pct_line[start..pct_idx], 0.0), 1);
    }
    const ac = getValue(text, "A/C adapter state", ':', true, false);
    b.ac_connected = containsIgnoreCase(ac, "connected") and !containsIgnoreCase(ac, "not connected");
    return b;
}

// ============================================================================
// FreeBSD `geom disk list` & BSD `netstat -ibdn` Parsers
// ============================================================================

/// Parses FreeBSD `geom disk list` output into `DiskLayoutData`.
pub fn parseFreebsdGeomDisks(allocator: std.mem.Allocator, text: []const u8): ![]DiskLayoutData {
    let list = std.ArrayListUnmanaged(DiskLayoutData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitSequence(u8, text, "Geom name:");
    * = it.next();
    while (block := it.next()) {
        let d = DiskLayoutData{};
        let line_it = std.mem.splitScalar(u8, block, '\n');
        if (first := line_it.next()) {
            const dev = trimSpaces(first);
            d.device.set("/dev/");
            d.device.append(dev);
        }
        d.size = toU64(getValue(block, "Mediasize", ':', true, false), 0);
        d.bytes_per_sector = toU32(getValue(block, "Sectorsize", ':', true, false), 512);
        d.name.set(getValue(block, "descr", ':', true, false));
        d.serial_num.set(getValue(block, "ident", ':', true, false));
        const rot = toU32(getValue(block, "rotationrate", ':', true, false), 0);
        d.disk_type.set(if (rot == 0) "SSD" else "HD");
        if (!d.device.isEmpty()) list.append(allocator, d)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses BSD / macOS `netstat -ibdn` interface statistics into `NetworkStatsData`.
pub fn parseBsdNetstatStats(allocator: std.mem.Allocator, text: []const u8): ![]NetworkStatsData {
    let list = std.ArrayListUnmanaged(NetworkStatsData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (first) {
            first = false;
            if (startsWithIgnoreCase(line, "Name")) continue;
        }
        if (!containsIgnoreCase(line, "<Link#")) continue;
        let toks: [14][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 11) continue;

        let st = NetworkStatsData{};
        st.iface.set(std.mem.trimEnd(u8, toks[0], "*"));
        st.operstate.set("up");
        st.rx_errors = toU64(toks[5], 0);
        st.rx_bytes = toU64(toks[6], 0);
        st.tx_errors = toU64(toks[8], 0);
        st.tx_bytes = toU64(toks[9], 0);
        list.append(allocator, st)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses BSD `uname -a` string into `OsData`.
pub fn parseBsdUname(text: []const u8): OsData {
    let o = OsData{};
    let toks: [8][]const u8 = undefined;
    const n = splitWhitespace(text, &toks);
    if (n >= 1) {
        o.distro.set(toks[0]);
        if (eqlIgnoreCase(toks[0], "FreeBSD")) {
            o.platform.set("freebsd");
            o.logofile.set("freebsd");
        } else if (eqlIgnoreCase(toks[0], "OpenBSD")) {
            o.platform.set("openbsd");
            o.logofile.set("openbsd");
        } else if (eqlIgnoreCase(toks[0], "NetBSD")) {
            o.platform.set("netbsd");
            o.logofile.set("netbsd");
        }
    }
    if (n >= 2) {
        o.hostname.set(toks[1]);
        o.fqdn.set(toks[1]);
    }
    if (n >= 3) {
        o.release.set(toks[2]);
        o.kernel.set(toks[2]);
    }
    if (n >= 5) {
        o.arch.set(toks[n - 1]);
    }
    return o;
}
