// CPU hardware info, flags, caches, frequencies, temperatures, and load statistics.
// Ported from systeminformation/lib/cpu.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    LongStr,
    readFileIntoBuf,
    readFileTrimmedBuf,
    readFileAlloc,
    listDirNamesAlloc,
    freeStringSlice,
    joinPathBuf,
    joinPath3Buf,
    getValue,
    splitKeyValue,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toInt,
    toU16,
    toU32,
    toU64,
    toFloat,
    roundTo,
    clampF64,
} from "./util.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct CpuCacheData {
    pub l1d: u64 = 0,
    pub l1i: u64 = 0,
    pub l2: u64 = 0,
    pub l3: u64 = 0,
}

pub struct CpuData {
    pub manufacturer: SmallStr = SmallStr.empty(),
    pub brand: MedStr = MedStr.empty(),
    pub vendor: SmallStr = SmallStr.empty(),
    pub family: SmallStr = SmallStr.empty(),
    pub model: SmallStr = SmallStr.empty(),
    pub stepping: SmallStr = SmallStr.empty(),
    pub revision: SmallStr = SmallStr.empty(),
    pub voltage: SmallStr = SmallStr.empty(),
    pub speed: f64 = 0.0,
    pub speed_min: f64 = 0.0,
    pub speed_max: f64 = 0.0,
    pub governor: SmallStr = SmallStr.empty(),
    pub cores: u32 = 0,
    pub physical_cores: u32 = 0,
    pub performance_cores: u32 = 0,
    pub efficiency_cores: u32 = 0,
    pub processors: u32 = 1,
    pub socket: SmallStr = SmallStr.empty(),
    pub flags: LongStr = LongStr.empty(),
    pub virtualization: bool = false,
    pub cache: CpuCacheData = CpuCacheData{},
}

pub struct CpuCurrentSpeedData {
    pub avg: f64 = 0.0,
    pub min: f64 = 0.0,
    pub max: f64 = 0.0,
    pub cores: [256]f64 = std.mem.zeroes([256]f64),
    pub core_count: usize = 0,
}

pub struct CpuTemperatureData {
    pub main: f64 = -1.0,
    pub cores: [128]f64 = std.mem.zeroes([128]f64),
    pub core_count: usize = 0,
    pub max: f64 = -1.0,
    pub socket: [16]f64 = std.mem.zeroes([16]f64),
    pub socket_count: usize = 0,
    pub chipset: f64 = -1.0,
}

pub struct CpuStatTicks {
    pub user: u64 = 0,
    pub nice: u64 = 0,
    pub system: u64 = 0,
    pub idle: u64 = 0,
    pub iowait: u64 = 0,
    pub irq: u64 = 0,
    pub softirq: u64 = 0,
    pub steal: u64 = 0,
    pub guest: u64 = 0,
    pub guest_nice: u64 = 0,

    pub fn total(): u64 {
        return _.user + _.nice + _.system + _.idle + _.iowait + _.irq + _.softirq + _.steal;
    }

    pub fn active(): u64 {
        return _.user + _.nice + _.system + _.irq + _.softirq + _.steal;
    }
}

pub struct CurrentLoadCpuData {
    pub load: f64 = 0.0,
    pub load_user: f64 = 0.0,
    pub load_system: f64 = 0.0,
    pub load_nice: f64 = 0.0,
    pub load_idle: f64 = 0.0,
    pub load_irq: f64 = 0.0,
    pub load_steal: f64 = 0.0,
    pub load_guest: f64 = 0.0,
    pub raw_load: u64 = 0,
    pub raw_load_user: u64 = 0,
    pub raw_load_system: u64 = 0,
    pub raw_load_nice: u64 = 0,
    pub raw_load_idle: u64 = 0,
    pub raw_load_irq: u64 = 0,
    pub raw_load_steal: u64 = 0,
    pub raw_load_guest: u64 = 0,
}

pub struct CurrentLoadData {
    pub avg_load: f64 = 0.0,
    pub current_load: f64 = 0.0,
    pub current_load_user: f64 = 0.0,
    pub current_load_system: f64 = 0.0,
    pub current_load_nice: f64 = 0.0,
    pub current_load_idle: f64 = 0.0,
    pub current_load_irq: f64 = 0.0,
    pub current_load_steal: f64 = 0.0,
    pub current_load_guest: f64 = 0.0,
    pub raw_current_load: u64 = 0,
    pub raw_current_load_user: u64 = 0,
    pub raw_current_load_system: u64 = 0,
    pub raw_current_load_nice: u64 = 0,
    pub raw_current_load_idle: u64 = 0,
    pub raw_current_load_irq: u64 = 0,
    pub raw_current_load_steal: u64 = 0,
    pub raw_current_load_guest: u64 = 0,
    pub cpus: [256]CurrentLoadCpuData = std.mem.zeroes([256]CurrentLoadCpuData),
    pub cpu_count: usize = 0,
}

// ============================================================================
// Brand & Vendor Normalization (mirrors cpu.js cpuBrandManufacturer)
// ============================================================================

/// Normalizes raw CPU vendor strings (e.g. `GenuineIntel` -> `Intel`, `AuthenticAMD` -> `AMD`).
pub fn normalizeCpuManufacturer(raw_vendor: []const u8, model_name: []const u8): []const u8 {
    if (containsIgnoreCase(raw_vendor, "GenuineIntel") or containsIgnoreCase(model_name, "Intel")) {
        return "Intel";
    }
    if (containsIgnoreCase(raw_vendor, "AuthenticAMD") or containsIgnoreCase(model_name, "AMD")) {
        return "AMD";
    }
    if (containsIgnoreCase(model_name, "Apple")) {
        return "Apple";
    }
    if (containsIgnoreCase(raw_vendor, "0x41") or containsIgnoreCase(model_name, "ARM") or containsIgnoreCase(model_name, "Cortex")) {
        return "ARM";
    }
    if (containsIgnoreCase(raw_vendor, "0x51") or containsIgnoreCase(model_name, "Qualcomm") or containsIgnoreCase(model_name, "Snapdragon")) {
        return "Qualcomm";
    }
    if (containsIgnoreCase(model_name, "Ampere")) return "Ampere";
    if (containsIgnoreCase(model_name, "IBM") or containsIgnoreCase(model_name, "POWER")) return "IBM";
    if (containsIgnoreCase(model_name, "RISC-V") or containsIgnoreCase(model_name, "SiFive")) return "RISC-V";
    if (raw_vendor.len > 0) return raw_vendor;
    return "";
}

/// Extracts nominal GHz speed from a CPU brand string like `Intel(R) Xeon(R) ... @ 2.40GHz`.
pub fn parseSpeedFromBrand(brand: []const u8): f64 {
    if (idx := containsGhzIndex(brand)) {
        // Walk backwards from idx to find the start of the number
        let start = idx;
        while (start > 0 and brand[start - 1] == ' ') start -= 1;
        const end = start;
        while (start > 0 and ((brand[start - 1] >= '0' and brand[start - 1] <= '9') or brand[start - 1] == '.')) {
            start -= 1;
        }
        if (start < end) {
            return roundTo(toFloat(brand[start..end], 0.0), 2);
        }
    }
    return 0.0;
}

fn containsGhzIndex(s: []const u8): usize? {
    if (s.len < 3) return null;
    let i: usize = 0;
    while (i + 3 <= s.len) : (i += 1) {
        if ((s[i] == 'G' or s[i] == 'g') and (s[i + 1] == 'H' or s[i + 1] == 'h') and (s[i + 2] == 'z' or s[i + 2] == 'Z')) {
            return i;
        }
    }
    return null;
}

// ============================================================================
// `/proc/cpuinfo` Parser
// ============================================================================

/// Parses Linux `/proc/cpuinfo` text into `CpuData`.
pub fn parseLinuxCpuInfo(text: []const u8): CpuData {
    let data = CpuData{};
    let logical_count: u32 = 0;
    let max_phys_id: i32 = -1;
    let cpu_cores_field: u32 = 0;
    let mhz_sum: f64 = 0.0;
    let mhz_count: u32 = 0;

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (kv := splitKeyValue(line, ':')) {
            if (eqlIgnoreCase(kv.key, "processor")) {
                logical_count += 1;
            } else if (eqlIgnoreCase(kv.key, "vendor_id") or eqlIgnoreCase(kv.key, "CPU implementer")) {
                if (data.vendor.isEmpty()) data.vendor.set(kv.value);
            } else if (eqlIgnoreCase(kv.key, "model name") or eqlIgnoreCase(kv.key, "Processor") or eqlIgnoreCase(kv.key, "Hardware")) {
                if (data.brand.isEmpty()) data.brand.set(kv.value);
            } else if (eqlIgnoreCase(kv.key, "cpu family") or eqlIgnoreCase(kv.key, "CPU architecture")) {
                if (data.family.isEmpty()) data.family.set(kv.value);
            } else if (eqlIgnoreCase(kv.key, "model") or eqlIgnoreCase(kv.key, "CPU part")) {
                if (data.model.isEmpty()) data.model.set(kv.value);
            } else if (eqlIgnoreCase(kv.key, "stepping") or eqlIgnoreCase(kv.key, "CPU variant")) {
                if (data.stepping.isEmpty()) data.stepping.set(kv.value);
            } else if (eqlIgnoreCase(kv.key, "Revision") or eqlIgnoreCase(kv.key, "CPU revision")) {
                if (data.revision.isEmpty()) data.revision.set(kv.value);
            } else if (eqlIgnoreCase(kv.key, "flags") or eqlIgnoreCase(kv.key, "Features")) {
                if (data.flags.isEmpty()) {
                    data.flags.set(kv.value);
                    if (containsIgnoreCase(kv.value, "vmx") or containsIgnoreCase(kv.value, "svm")) {
                        data.virtualization = true;
                    }
                }
            } else if (eqlIgnoreCase(kv.key, "physical id")) {
                const pid = toInt(kv.value);
                if (pid > max_phys_id) max_phys_id = pid;
            } else if (eqlIgnoreCase(kv.key, "cpu cores")) {
                const c = toU32(kv.value, 0);
                if (c > cpu_cores_field) cpu_cores_field = c;
            } else if (eqlIgnoreCase(kv.key, "cpu MHz") or eqlIgnoreCase(kv.key, "BogoMIPS")) {
                if (eqlIgnoreCase(kv.key, "cpu MHz")) {
                    const mhz = toFloat(kv.value, 0.0);
                    if (mhz > 0.0) {
                        mhz_sum += mhz;
                        mhz_count += 1;
                    }
                }
            } else if (eqlIgnoreCase(kv.key, "cache size")) {
                if (data.cache.l3 == 0) {
                    const kb = toU64(kv.value, 0);
                    if (kb > 0) data.cache.l3 = kb * 1024;
                }
            }
        }
    }

    data.cores = logical_count;
    data.processors = if (max_phys_id >= 0) @intCast(max_phys_id + 1) else 1;
    if (cpu_cores_field > 0) {
        data.physical_cores = cpu_cores_field * data.processors;
    } else {
        data.physical_cores = logical_count;
    }
    data.performance_cores = data.physical_cores;

    const mfg = normalizeCpuManufacturer(data.vendor.slice(), data.brand.slice());
    if (mfg.len > 0) data.manufacturer.set(mfg);

    const brand_speed = parseSpeedFromBrand(data.brand.slice());
    if (brand_speed > 0.0) {
        data.speed = brand_speed;
    } else if (mhz_count > 0) {
        data.speed = roundTo((mhz_sum / @as(f64, @floatFromInt(mhz_count))) / 1000.0, 2);
    }

    return data;
}

// ============================================================================
// `/sys/devices/system/cpu/cpu0/cache/*` Reader
// ============================================================================

fn parseCacheSizeBytes(s: []const u8): u64 {
    const t = trimSpaces(s);
    if (t.len == 0) return 0;
    const val = toU64(t, 0);
    if (containsIgnoreCase(t, "M")) return val * 1024 * 1024;
    if (containsIgnoreCase(t, "K")) return val * 1024;
    return val;
}

/// Reads L1d, L1i, L2, and L3 cache sizes from Linux sysfs (`/sys/devices/system/cpu/cpu0/cache/`).
pub fn cpuCache(): CpuCacheData {
    let cache = CpuCacheData{};
    if (comptime builtin.os.tag != .linux) return cache;

    let idx: usize = 0;
    while (idx < 8) : (idx += 1) {
        let base_buf: [96]u8 = undefined;
        const base = std.fmt.bufPrint(&base_buf, "/sys/devices/system/cpu/cpu0/cache/index{d}", .{idx}) catch break;

        let lvl_path_buf: [128]u8 = undefined;
        let type_path_buf: [128]u8 = undefined;
        let size_path_buf: [128]u8 = undefined;
        const lvl_path = joinPathBuf(base, "level", &lvl_path_buf) orelse continue;
        const type_path = joinPathBuf(base, "type", &type_path_buf) orelse continue;
        const size_path = joinPathBuf(base, "size", &size_path_buf) orelse continue;

        let lvl_val_buf: [32]u8 = undefined;
        let type_val_buf: [32]u8 = undefined;
        let size_val_buf: [32]u8 = undefined;

        const lvl_s = readFileTrimmedBuf(lvl_path, &lvl_val_buf) orelse continue;
        const type_s = readFileTrimmedBuf(type_path, &type_val_buf) orelse continue;
        const size_s = readFileTrimmedBuf(size_path, &size_val_buf) orelse continue;

        const lvl = toU32(lvl_s, 0);
        const bytes = parseCacheSizeBytes(size_s);
        if (lvl == 1) {
            if (eqlIgnoreCase(type_s, "Data")) {
                cache.l1d = bytes;
            } else if (eqlIgnoreCase(type_s, "Instruction")) {
                cache.l1i = bytes;
            }
        } else if (lvl == 2) {
            cache.l2 = bytes;
        } else if (lvl == 3) {
            cache.l3 = bytes;
        }
    }
    return cache;
}

// ============================================================================
// Live CPU Info, Flags, Speed, and Temperature
// ============================================================================

/// Collects live CPU hardware information.
pub fn cpu(allocator: std.mem.Allocator): CpuData {
    let data = CpuData{};
    if (comptime builtin.os.tag == .linux) {
        const text = readFileAlloc(allocator, "/proc/cpuinfo", 1024 * 1024) catch "";
        defer if (text.len > 0) unsafe { allocator.free(text); }
        if (text.len > 0) {
            data = parseLinuxCpuInfo(text);
        }

        // Enrich with sysfs cache and cpufreq min/max/governor
        const sc = cpuCache();
        if (sc.l1d > 0) data.cache.l1d = sc.l1d;
        if (sc.l1i > 0) data.cache.l1i = sc.l1i;
        if (sc.l2 > 0) data.cache.l2 = sc.l2;
        if (sc.l3 > 0) data.cache.l3 = sc.l3;

        let buf: [64]u8 = undefined;
        if (min_khz := readFileTrimmedBuf("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_min_freq", &buf)) {
            data.speed_min = roundTo(toFloat(min_khz, 0.0) / 1_000_000.0, 2);
        }
        if (max_khz := readFileTrimmedBuf("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq", &buf)) {
            data.speed_max = roundTo(toFloat(max_khz, 0.0) / 1_000_000.0, 2);
        }
        if (gov := readFileTrimmedBuf("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor", &buf)) {
            data.governor.set(gov);
        }
    }
    return data;
}

/// Returns CPU instruction set flags (e.g. `fpu vme de pse tsc msr pae ...`).
pub fn cpuFlags(allocator: std.mem.Allocator): LongStr {
    const info = cpu(allocator);
    return info.flags;
}

/// Reads per-core current CPU frequencies in GHz from sysfs cpufreq or `/proc/cpuinfo`.
pub fn cpuCurrentSpeed(allocator: std.mem.Allocator): CpuCurrentSpeedData {
    let out = CpuCurrentSpeedData{};
    if (comptime builtin.os.tag != .linux) return out;

    let min_v: f64 = 1e9;
    let max_v: f64 = 0.0;
    let sum_v: f64 = 0.0;

    // Try sysfs scaling_cur_freq first
    let i: usize = 0;
    while (i < out.cores.len) : (i += 1) {
        let pbuf: [96]u8 = undefined;
        const path = std.fmt.bufPrint(&pbuf, "/sys/devices/system/cpu/cpu{d}/cpufreq/scaling_cur_freq", .{i}) catch break;
        let vbuf: [32]u8 = undefined;
        const raw = readFileTrimmedBuf(path, &vbuf) orelse break;
        const ghz = roundTo(toFloat(raw, 0.0) / 1_000_000.0, 2);
        if (ghz > 0.0) {
            out.cores[out.core_count] = ghz;
            out.core_count += 1;
            sum_v += ghz;
            if (ghz < min_v) min_v = ghz;
            if (ghz > max_v) max_v = ghz;
        }
    }

    // Fallback to /proc/cpuinfo "cpu MHz" lines
    if (out.core_count == 0) {
        const text = readFileAlloc(allocator, "/proc/cpuinfo", 1024 * 1024) catch "";
        defer if (text.len > 0) unsafe { allocator.free(text); }
        let it = std.mem.splitScalar(u8, text, '\n');
        while (raw := it.next()) {
            if (out.core_count >= out.cores.len) break;
            if (kv := splitKeyValue(raw, ':')) {
                if (eqlIgnoreCase(kv.key, "cpu MHz")) {
                    const ghz = roundTo(toFloat(kv.value, 0.0) / 1000.0, 2);
                    if (ghz > 0.0) {
                        out.cores[out.core_count] = ghz;
                        out.core_count += 1;
                        sum_v += ghz;
                        if (ghz < min_v) min_v = ghz;
                        if (ghz > max_v) max_v = ghz;
                    }
                }
            }
        }
    }

    if (out.core_count > 0) {
        out.avg = roundTo(sum_v / @as(f64, @floatFromInt(out.core_count)), 2);
        out.min = roundTo(min_v, 2);
        out.max = roundTo(max_v, 2);
    }
    return out;
}

/// Reads CPU temperatures in Celsius from `/sys/class/thermal/thermal_zone*` and `/sys/class/hwmon/hwmon*`.
pub fn cpuTemperature(): CpuTemperatureData {
    let out = CpuTemperatureData{};
    if (comptime builtin.os.tag != .linux) return out;

    let max_t: f64 = -1.0;
    let sum_t: f64 = 0.0;

    let idx: usize = 0;
    while (idx < 32) : (idx += 1) {
        let pbuf: [96]u8 = undefined;
        const tpath = std.fmt.bufPrint(&pbuf, "/sys/class/thermal/thermal_zone{d}/temp", .{idx}) catch break;
        let vbuf: [32]u8 = undefined;
        const raw = readFileTrimmedBuf(tpath, &vbuf) orelse continue;
        const milli = toFloat(raw, -1000.0);
        if (milli <= 0.0 or milli > 150_000.0) continue;
        const deg = roundTo(milli / 1000.0, 1);
        if (out.core_count < out.cores.len) {
            out.cores[out.core_count] = deg;
            out.core_count += 1;
        }
        sum_t += deg;
        if (deg > max_t) max_t = deg;
    }

    if (out.core_count > 0) {
        out.main = roundTo(sum_t / @as(f64, @floatFromInt(out.core_count)), 1);
        out.max = max_t;
    }
    return out;
}

// ============================================================================
// `/proc/stat` & `/proc/loadavg` Parsers (Current Load & Full Load)
// ============================================================================

/// Parses a single `cpu...` line from `/proc/stat` into `CpuStatTicks`.
pub fn parseProcStatLine(line: []const u8): CpuStatTicks? {
    let toks: [12][]const u8 = undefined;
    const n = splitWhitespace(line, &toks);
    if (n < 5 or !startsWithIgnoreCase(toks[0], "cpu")) return null;
    let t = CpuStatTicks{};
    t.user = toU64(toks[1], 0);
    t.nice = toU64(toks[2], 0);
    t.system = toU64(toks[3], 0);
    t.idle = toU64(toks[4], 0);
    if (n > 5) t.iowait = toU64(toks[5], 0);
    if (n > 6) t.irq = toU64(toks[6], 0);
    if (n > 7) t.softirq = toU64(toks[7], 0);
    if (n > 8) t.steal = toU64(toks[8], 0);
    if (n > 9) t.guest = toU64(toks[9], 0);
    if (n > 10) t.guest_nice = toU64(toks[10], 0);
    return t;
}

/// Computes `CurrentLoadCpuData` percentages from a `CpuStatTicks` delta (or cumulative snapshot).
pub fn computeCpuLoadFromTicks(ticks: CpuStatTicks): CurrentLoadCpuData {
    let c = CurrentLoadCpuData{};
    const total = ticks.total();
    const active = ticks.active();
    c.raw_load = active;
    c.raw_load_user = ticks.user;
    c.raw_load_system = ticks.system;
    c.raw_load_nice = ticks.nice;
    c.raw_load_idle = ticks.idle + ticks.iowait;
    c.raw_load_irq = ticks.irq + ticks.softirq;
    c.raw_load_steal = ticks.steal;
    c.raw_load_guest = ticks.guest + ticks.guest_nice;

    if (total > 0) {
        const tf: f64 = @floatFromInt(total);
        c.load = roundTo(clampF64(@as(f64, @floatFromInt(active)) * 100.0 / tf, 0.0, 100.0), 2);
        c.load_user = roundTo(@as(f64, @floatFromInt(ticks.user)) * 100.0 / tf, 2);
        c.load_system = roundTo(@as(f64, @floatFromInt(ticks.system)) * 100.0 / tf, 2);
        c.load_nice = roundTo(@as(f64, @floatFromInt(ticks.nice)) * 100.0 / tf, 2);
        c.load_idle = roundTo(@as(f64, @floatFromInt(ticks.idle + ticks.iowait)) * 100.0 / tf, 2);
        c.load_irq = roundTo(@as(f64, @floatFromInt(ticks.irq + ticks.softirq)) * 100.0 / tf, 2);
        c.load_steal = roundTo(@as(f64, @floatFromInt(ticks.steal)) * 100.0 / tf, 2);
        c.load_guest = roundTo(@as(f64, @floatFromInt(ticks.guest + ticks.guest_nice)) * 100.0 / tf, 2);
    }
    return c;
}

/// Computes delta between two `CpuStatTicks` snapshots (`curr - prev`).
pub fn diffCpuTicks(prev: CpuStatTicks, curr: CpuStatTicks): CpuStatTicks {
    return CpuStatTicks{
        .user = if (curr.user >= prev.user) curr.user - prev.user else 0,
        .nice = if (curr.nice >= prev.nice) curr.nice - prev.nice else 0,
        .system = if (curr.system >= prev.system) curr.system - prev.system else 0,
        .idle = if (curr.idle >= prev.idle) curr.idle - prev.idle else 0,
        .iowait = if (curr.iowait >= prev.iowait) curr.iowait - prev.iowait else 0,
        .irq = if (curr.irq >= prev.irq) curr.irq - prev.irq else 0,
        .softirq = if (curr.softirq >= prev.softirq) curr.softirq - prev.softirq else 0,
        .steal = if (curr.steal >= prev.steal) curr.steal - prev.steal else 0,
        .guest = if (curr.guest >= prev.guest) curr.guest - prev.guest else 0,
        .guest_nice = if (curr.guest_nice >= prev.guest_nice) curr.guest_nice - prev.guest_nice else 0,
    };
}

/// Parses `/proc/stat` and optional `/proc/loadavg` text into `CurrentLoadData`.
pub fn parseProcStatLoad(stat_text: []const u8, loadavg_text: []const u8): CurrentLoadData {
    let out = CurrentLoadData{};
    if (loadavg_text.len > 0) {
        out.avg_load = toFloat(loadavg_text, 0.0);
    }

    let it = std.mem.splitScalar(u8, stat_text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (!startsWithIgnoreCase(line, "cpu")) continue;
        if (ticks := parseProcStatLine(line)) {
            const c = computeCpuLoadFromTicks(ticks);
            // Aggregate line is "cpu " (space after cpu)
            if (line.len > 3 and line[3] == ' ') {
                out.current_load = c.load;
                out.current_load_user = c.load_user;
                out.current_load_system = c.load_system;
                out.current_load_nice = c.load_nice;
                out.current_load_idle = c.load_idle;
                out.current_load_irq = c.load_irq;
                out.current_load_steal = c.load_steal;
                out.current_load_guest = c.load_guest;
                out.raw_current_load = c.raw_load;
                out.raw_current_load_user = c.raw_load_user;
                out.raw_current_load_system = c.raw_load_system;
                out.raw_current_load_nice = c.raw_load_nice;
                out.raw_current_load_idle = c.raw_load_idle;
                out.raw_current_load_irq = c.raw_load_irq;
                out.raw_current_load_steal = c.raw_load_steal;
                out.raw_current_load_guest = c.raw_load_guest;
            } else if (out.cpu_count < out.cpus.len) {
                out.cpus[out.cpu_count] = c;
                out.cpu_count += 1;
            }
        }
    }
    return out;
}

/// Reads live CPU load from `/proc/stat` and `/proc/loadavg` on Linux.
pub fn currentLoad(allocator: std.mem.Allocator): CurrentLoadData {
    if (comptime builtin.os.tag == .linux) {
        const stat_text = readFileAlloc(allocator, "/proc/stat", 512 * 1024) catch "";
        defer if (stat_text.len > 0) unsafe { allocator.free(stat_text); }
        let la_buf: [128]u8 = undefined;
        const loadavg = readFileTrimmedBuf("/proc/loadavg", &la_buf) orelse "";
        if (stat_text.len > 0) {
            return parseProcStatLoad(stat_text, loadavg);
        }
    }
    return CurrentLoadData{};
}

/// Returns average CPU load since boot as a percentage (0..100).
pub fn fullLoad(allocator: std.mem.Allocator): f64 {
    const ld = currentLoad(allocator);
    return ld.current_load;
}

/// Parses macOS `sysctl` CPU output (`machdep.cpu.*` / `hw.*`) into `CpuData`.
pub fn parseMacosCpuSysctl(text: []const u8): CpuData {
    let data = CpuData{};
    const brand = getValue(text, "machdep.cpu.brand_string", ':', true, false);
    const vendor = getValue(text, "machdep.cpu.vendor", ':', true, false);
    const cores = toU32(getValue(text, "hw.logicalcpu", ':', true, false), 0);
    const phys = toU32(getValue(text, "hw.physicalcpu", ':', true, false), 0);
    const perf = toU32(getValue(text, "hw.perflevel0.physicalcpu", ':', true, false), 0);
    const eff = toU32(getValue(text, "hw.perflevel1.physicalcpu", ':', true, false), 0);
    const freq_hz = toFloat(getValue(text, "hw.cpufrequency", ':', true, false), 0.0);
    const l1d = toU64(getValue(text, "hw.l1dcachesize", ':', true, false), 0);
    const l1i = toU64(getValue(text, "hw.l1icachesize", ':', true, false), 0);
    const l2 = toU64(getValue(text, "hw.l2cachesize", ':', true, false), 0);
    const l3 = toU64(getValue(text, "hw.l3cachesize", ':', true, false), 0);
    const features = getValue(text, "machdep.cpu.features", ':', true, false);

    if (brand.len > 0) data.brand.set(brand);
    if (vendor.len > 0) data.vendor.set(vendor);
    data.manufacturer.set(normalizeCpuManufacturer(vendor, brand));
    data.cores = cores;
    data.physical_cores = if (phys > 0) phys else cores;
    data.performance_cores = if (perf > 0) perf else data.physical_cores;
    data.efficiency_cores = eff;
    if (freq_hz > 0.0) {
        data.speed = roundTo(freq_hz / 1_000_000_000.0, 2);
    } else {
        data.speed = parseSpeedFromBrand(brand);
    }
    data.cache.l1d = l1d;
    data.cache.l1i = l1i;
    data.cache.l2 = l2;
    data.cache.l3 = l3;
    if (features.len > 0) {
        data.flags.set(features);
        data.virtualization = containsIgnoreCase(features, "VMX");
    }
    return data;
}
