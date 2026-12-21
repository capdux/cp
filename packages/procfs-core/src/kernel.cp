// Kernel statistics, loadavg, uptime, cpuinfo, vmstat, modules, cmdline, sys/kernel.
// Mirrors crates.io/procfs-core/src/lib.rs, uptime.rs, cpuinfo.rs, and sys/kernel/mod.rs.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { startsWith } from "cap:ascii";
import {
    LineIter,
    SplitWhitespace,
    ExplicitSystemInfo,
    trimAscii,
    splitOnce,
    parseU64,
    parseI64,
    parseU32,
    parseI32,
    parseF64,
    parseF32,
    parseHexU64,
} from "./error.cp";

// ============================================================================
// LoadAverage (/proc/loadavg)
// ============================================================================

/// Represents the data from `/proc/loadavg`.
pub struct LoadAverage {
    one: f32,
    five: f32,
    fifteen: f32,
    cur: u32,
    max: u32,
    latest_pid: i32,

    pub static fn parse(data: []const u8): !LoadAverage {
        let sp = SplitWhitespace.init(data);
        const s1 = sp.next() orelse return error.Incomplete;
        const s5 = sp.next() orelse return error.Incomplete;
        const s15 = sp.next() orelse return error.Incomplete;
        const procs = sp.next() orelse return error.Incomplete;
        const pid_s = sp.next() orelse return error.Incomplete;

        const pair = splitOnce(procs, '/') orelse return error.Incomplete;
        return LoadAverage {
            one: try parseF32(s1),
            five: try parseF32(s5),
            fifteen: try parseF32(s15),
            cur: try parseU32(pair.left),
            max: try parseU32(pair.right),
            latest_pid: try parseI32(pid_s),
        };
    }
}

// ============================================================================
// Uptime (/proc/uptime)
// ============================================================================

/// Represents the data from `/proc/uptime`.
pub struct Uptime {
    uptime: f64,
    idle: f64,

    pub static fn parse(data: []const u8): !Uptime {
        let sp = SplitWhitespace.init(data);
        const up_s = sp.next() orelse return error.Incomplete;
        const idle_s = sp.next() orelse return error.Incomplete;
        return Uptime {
            uptime: try parseF64(up_s),
            idle: try parseF64(idle_s),
        };
    }

    pub fn uptimeMillis(): u64 {
        if (_.uptime <= 0.0) { return 0; }
        return @intFromFloat(_.uptime * 1000.0);
    }

    pub fn idleMillis(): u64 {
        if (_.idle <= 0.0) { return 0; }
        return @intFromFloat(_.idle * 1000.0);
    }
}

// ============================================================================
// KernelConfig (/proc/config.gz decompressed text)
// ============================================================================

pub enum ConfigSettingKind: u8 {
    yes,
    module,
    value,
}

pub struct ConfigSetting {
    kind: ConfigSettingKind,
    val: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.val.len > 0) {
            unsafe { alloc.free(_.val); }
            _.val = &.{};
        }
    }
}

pub struct ConfigEntry {
    key: []u8,
    setting: ConfigSetting,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) {
            unsafe { alloc.free(_.key); }
            _.key = &.{};
        }
        _.setting.deinit(alloc);
    }
}

/// Parsed kernel configuration (`CONFIG_*=y|m|val`).
pub struct KernelConfig {
    entries: std.ArrayListUnmanaged(ConfigEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !KernelConfig {
        let out = KernelConfig { entries: std.ArrayListUnmanaged(ConfigEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0 or trimmed[0] == '#') {
                continue;
            }
            if (pair := splitOnce(trimmed, '=')) {
                const k_copy = try unsafe { alloc.dupe(u8, pair.left) };
                errdefer { unsafe { alloc.free(k_copy); } }
                let setting: ConfigSetting = undefined;
                if (std.mem.eql(u8, pair.right, "y")) {
                    setting = ConfigSetting { kind: ConfigSettingKind.yes, val: &.{} };
                } else if (std.mem.eql(u8, pair.right, "m")) {
                    setting = ConfigSetting { kind: ConfigSettingKind.module, val: &.{} };
                } else {
                    setting = ConfigSetting {
                        kind: ConfigSettingKind.value,
                        val: try unsafe { alloc.dupe(u8, pair.right) },
                    };
                }
                try out.entries.append(alloc, ConfigEntry { key: k_copy, setting: setting });
            }
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) {
            e.deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn get(key: []const u8): ConfigSetting? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                return e.setting;
            }
        }
        return null;
    }
}

// ============================================================================
// CpuTime & KernelStats (/proc/stat)
// ============================================================================

/// CPU time accounting from a single `cpu` or `cpuN` line in `/proc/stat`.
pub struct CpuTime {
    user: u64,
    nice: u64,
    system: u64,
    idle: u64,
    iowait: u64?,
    irq: u64?,
    softirq: u64?,
    steal: u64?,
    guest: u64?,
    guest_nice: u64?,

    pub static fn parse(line: []const u8): !CpuTime {
        let sp = SplitWhitespace.init(line);
        * = sp.next() orelse return error.Incomplete; // skip "cpu" / "cpu0"
        const user = try parseU64(sp.next() orelse return error.Incomplete);
        const nice = try parseU64(sp.next() orelse return error.Incomplete);
        const system = try parseU64(sp.next() orelse return error.Incomplete);
        const idle = try parseU64(sp.next() orelse return error.Incomplete);
        let iowait: u64? = null;
        let irq: u64? = null;
        let softirq: u64? = null;
        let steal: u64? = null;
        let guest: u64? = null;
        let guest_nice: u64? = null;

        if (tok := sp.next()) { iowait = try parseU64(tok); }
        if (tok := sp.next()) { irq = try parseU64(tok); }
        if (tok := sp.next()) { softirq = try parseU64(tok); }
        if (tok := sp.next()) { steal = try parseU64(tok); }
        if (tok := sp.next()) { guest = try parseU64(tok); }
        if (tok := sp.next()) { guest_nice = try parseU64(tok); }

        return CpuTime {
            user: user,
            nice: nice,
            system: system,
            idle: idle,
            iowait: iowait,
            irq: irq,
            softirq: softirq,
            steal: steal,
            guest: guest,
            guest_nice: guest_nice,
        };
    }

    pub fn totalTicks(): u64 {
        let sum = _.user + _.nice + _.system + _.idle;
        if (v := _.iowait) { sum += v; }
        if (v := _.irq) { sum += v; }
        if (v := _.softirq) { sum += v; }
        if (v := _.steal) { sum += v; }
        if (v := _.guest) { sum += v; }
        if (v := _.guest_nice) { sum += v; }
        return sum;
    }

    pub fn activeTicks(): u64 {
        return _.totalTicks() - _.idle - (_.iowait orelse 0);
    }

    pub fn userSeconds(si: ExplicitSystemInfo): f64 {
        return si.ticksToSeconds(_.user);
    }

    pub fn systemSeconds(si: ExplicitSystemInfo): f64 {
        return si.ticksToSeconds(_.system);
    }

    pub fn idleSeconds(si: ExplicitSystemInfo): f64 {
        return si.ticksToSeconds(_.idle);
    }
}

/// Various pieces of kernel/system statistics from `/proc/stat`.
pub struct KernelStats {
    total: CpuTime,
    cpu_time: std.ArrayListUnmanaged(CpuTime),
    ctxt: u64,
    btime: u64,
    processes: u64,
    procs_running: u32?,
    procs_blocked: u32?,

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !KernelStats {
        let has_total = false;
        let total = CpuTime {
            user: 0, nice: 0, system: 0, idle: 0,
            iowait: null, irq: null, softirq: null, steal: null, guest: null, guest_nice: null,
        };
        let cpus = ManagedVec<CpuTime>.init(alloc);
        let ctxt: u64 = 0;
        let btime: u64 = 0;
        let processes: u64 = 0;
        let procs_running: u32? = null;
        let procs_blocked: u32? = null;

        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            if (startsWith(trimmed, "cpu ")) {
                total = try CpuTime.parse(trimmed);
                has_total = true;
            } else if (startsWith(trimmed, "cpu")) {
                const ct = try CpuTime.parse(trimmed);
                try cpus.push(ct);
            } else if (startsWith(trimmed, "ctxt ")) {
                let sp = SplitWhitespace.init(trimmed);
                * = sp.next();
                if (v := sp.next()) { ctxt = try parseU64(v); }
            } else if (startsWith(trimmed, "btime ")) {
                let sp = SplitWhitespace.init(trimmed);
                * = sp.next();
                if (v := sp.next()) { btime = try parseU64(v); }
            } else if (startsWith(trimmed, "processes ")) {
                let sp = SplitWhitespace.init(trimmed);
                * = sp.next();
                if (v := sp.next()) { processes = try parseU64(v); }
            } else if (startsWith(trimmed, "procs_running ")) {
                let sp = SplitWhitespace.init(trimmed);
                * = sp.next();
                if (v := sp.next()) { procs_running = try parseU32(v); }
            } else if (startsWith(trimmed, "procs_blocked ")) {
                let sp = SplitWhitespace.init(trimmed);
                * = sp.next();
                if (v := sp.next()) { procs_blocked = try parseU32(v); }
            }
        }
        if (!has_total) {
            return error.Incomplete;
        }
        return KernelStats {
            total: total,
            cpu_time: cpus,
            ctxt: ctxt,
            btime: btime,
            processes: processes,
            procs_running: procs_running,
            procs_blocked: procs_blocked,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cpu_time.deinit(alloc);
    }

    pub fn cpuCount(): usize {
        return _.cpu_time.items.len;
    }
}

// ============================================================================
// VmStat (/proc/vmstat)
// ============================================================================

pub struct VmStatEntry {
    key: []u8,
    value: i64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) {
            unsafe { alloc.free(_.key); }
            _.key = &.{};
        }
    }
}

/// Virtual memory statistics from `/proc/vmstat`.
pub struct VmStat {
    entries: std.ArrayListUnmanaged(VmStatEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !VmStat {
        let out = VmStat { entries: std.ArrayListUnmanaged(VmStatEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            let sp = SplitWhitespace.init(line);
            const k = sp.next() orelse continue;
            const v_s = sp.next() orelse continue;
            const v = try parseI64(v_s);
            const k_copy = try unsafe { alloc.dupe(u8, k) };
            errdefer { unsafe { alloc.free(k_copy); } }
            try out.entries.append(alloc, VmStatEntry { key: k_copy, value: v });
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) {
            e.deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn get(key: []const u8): i64? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                return e.value;
            }
        }
        return null;
    }
}

// ============================================================================
// KernelModule & KernelModules (/proc/modules)
// ============================================================================

/// A loaded Linux kernel module from `/proc/modules`.
pub struct KernelModule {
    name: []u8,
    size: u32,
    refcount: i32,
    used_by: std.ArrayListUnmanaged([]u8),
    state: []u8,
    memory_offset: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
        for (u of _.used_by.items) { unsafe { alloc.free(u); } }
        _.used_by.deinit(alloc);
        if (_.state.len > 0) { unsafe { alloc.free(_.state); } _.state = &.{}; }
    }
}

/// Collection of loaded kernel modules from `/proc/modules`.
pub struct KernelModules {
    modules: std.ArrayListUnmanaged(KernelModule),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !KernelModules {
        let out = KernelModules { modules: std.ArrayListUnmanaged(KernelModule).empty };
        errdefer out.deinit(alloc);

        let lines = LineIter.init(data);
        while (line := lines.next()) {
            let sp = SplitWhitespace.init(line);
            const name_s = sp.next() orelse continue;
            const size_s = sp.next() orelse return error.Incomplete;
            const ref_s = sp.next() orelse return error.Incomplete;
            const used_s = sp.next() orelse return error.Incomplete;
            const state_s = sp.next() orelse "Live";
            const addr_s = sp.next() orelse "0x0";

            const name_c = try unsafe { alloc.dupe(u8, name_s) };
            errdefer { unsafe { alloc.free(name_c); } }
            const state_c = try unsafe { alloc.dupe(u8, state_s) };
            errdefer { unsafe { alloc.free(state_c); } }

            let used_list = ManagedVec<[]u8>.init(alloc);
            errdefer {
                for (u of used_list.items) { unsafe { alloc.free(u); } }
                used_list.deinit();
            }
            if (!std.mem.eql(u8, used_s, "-")) {
                let start: usize = 0;
                while (start < used_s.len) {
                    let end = start;
                    while (end < used_s.len and used_s[end] != ',') {
                        end += 1;
                    }
                    if (end > start) {
                        const dep = try unsafe { alloc.dupe(u8, used_s[start..end]) };
                        try used_list.push(dep);
                    }
                    start = if (end < used_s.len) end + 1 else used_s.len;
                }
            }

            const mod = KernelModule {
                name: name_c,
                size: try parseU32(size_s),
                refcount: parseI32(ref_s) catch -1,
                used_by: used_list,
                state: state_c,
                memory_offset: parseHexU64(addr_s) catch 0,
            };
            try out.modules.append(alloc, mod);
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*m of _.modules.items) {
            m.deinit(alloc);
        }
        _.modules.deinit(alloc);
    }

    pub fn len(): usize {
        return _.modules.items.len;
    }

    pub fn find(name: []const u8): KernelModule? {
        for (m of _.modules.items) {
            if (std.mem.eql(u8, m.name, name)) {
                return m;
            }
        }
        return null;
    }
}

// ============================================================================
// KernelCmdline (/proc/cmdline)
// ============================================================================

/// Kernel boot command line arguments from `/proc/cmdline`.
pub struct KernelCmdline {
    args: std.ArrayListUnmanaged([]u8),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !KernelCmdline {
        let out = KernelCmdline { args: std.ArrayListUnmanaged([]u8).empty };
        errdefer out.deinit(alloc);
        let sp = SplitWhitespace.init(data);
        while (tok := sp.next()) {
            const copy = try unsafe { alloc.dupe(u8, tok) };
            try out.args.append(alloc, copy);
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (a of _.args.items) {
            unsafe { alloc.free(a); }
        }
        _.args.deinit(alloc);
    }

    pub fn len(): usize {
        return _.args.items.len;
    }

    pub fn contains(flag: []const u8): bool {
        for (a of _.args.items) {
            if (std.mem.eql(u8, a, flag)) {
                return true;
            }
        }
        return false;
    }

    pub fn getParam(key: []const u8): ([]const u8)? {
        for (a of _.args.items) {
            if (pair := splitOnce(a, '=')) {
                if (std.mem.eql(u8, pair.left, key)) {
                    return pair.right;
                }
            }
        }
        return null;
    }
}

// ============================================================================
// CpuInfo (/proc/cpuinfo)
// ============================================================================

pub struct CpuField {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) { unsafe { alloc.free(_.key); } _.key = &.{}; }
        if (_.value.len > 0) { unsafe { alloc.free(_.value); } _.value = &.{}; }
    }
}

pub struct CpuRecord {
    fields: std.ArrayListUnmanaged(CpuField),

    pub static fn empty(): CpuRecord {
        return CpuRecord { fields: std.ArrayListUnmanaged(CpuField).empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.fields.items) { f.deinit(alloc); }
        _.fields.deinit(alloc);
    }

    pub fn get(key: []const u8): ([]const u8)? {
        for (f of _.fields.items) {
            if (std.mem.eql(u8, f.key, key)) {
                return f.value;
            }
        }
        return null;
    }
}

/// CPU architecture and per-core details from `/proc/cpuinfo`.
pub struct CpuInfo {
    cpus: std.ArrayListUnmanaged(CpuRecord),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !CpuInfo {
        let out = CpuInfo { cpus: std.ArrayListUnmanaged(CpuRecord).empty };
        errdefer out.deinit(alloc);

        let current = CpuRecord.empty();
        errdefer current.deinit(alloc);

        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) {
                if (current.fields.items.len > 0) {
                    try out.cpus.append(alloc, current);
                    current = CpuRecord.empty();
                }
                continue;
            }
            if (pair := splitOnce(trimmed, ':')) {
                const k = trimAscii(pair.left);
                const v = trimAscii(pair.right);
                const k_c = try unsafe { alloc.dupe(u8, k) };
                errdefer { unsafe { alloc.free(k_c); } }
                const v_c = try unsafe { alloc.dupe(u8, v) };
                try current.fields.append(alloc, CpuField { key: k_c, value: v_c });
            }
        }
        if (current.fields.items.len > 0) {
            try out.cpus.append(alloc, current);
        } else {
            current.deinit(alloc);
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.cpus.items) { c.deinit(alloc); }
        _.cpus.deinit(alloc);
    }

    pub fn numCores(): usize {
        return _.cpus.items.len;
    }

    pub fn getField(cpu_num: usize, key: []const u8): ([]const u8)? {
        if (cpu_num >= _.cpus.items.len) { return null; }
        return _.cpus.items[cpu_num].get(key);
    }

    pub fn modelName(cpu_num: usize): ([]const u8)? {
        return _.getField(cpu_num, "model name");
    }

    pub fn vendorId(cpu_num: usize): ([]const u8)? {
        return _.getField(cpu_num, "vendor_id");
    }

    pub fn flags(cpu_num: usize): ([]const u8)? {
        return _.getField(cpu_num, "flags");
    }
}

// ============================================================================
// sys/kernel (/proc/sys/kernel/*)
// ============================================================================

pub const THREADS_MIN: u32 = 20;
pub const THREADS_MAX: u32 = 0x3fff_ffff;

/// Kernel version triplet (`major.minor.patch`) from `/proc/sys/kernel/osrelease`.
pub struct KernelVersion {
    major: u8,
    minor: u8,
    patch: u16,

    pub static fn init(major: u8, minor: u8, patch: u16): KernelVersion {
        return KernelVersion { major: major, minor: minor, patch: patch };
    }

    pub static fn parse(s: []const u8): !KernelVersion {
        const trimmed = trimAscii(s);
        // Stop at first '-' or '+' or space
        let end: usize = 0;
        while (end < trimmed.len and trimmed[end] != '-' and trimmed[end] != '+' and trimmed[end] != ' ') {
            end += 1;
        }
        const core = trimmed[0..end];
        const p1 = splitOnce(core, '.') orelse return error.InvalidVersion;
        const p2 = splitOnce(p1.right, '.') orelse return error.InvalidVersion;
        const maj = try std.fmt.parseInt(u8, p1.left, 10);
        const min = try std.fmt.parseInt(u8, p2.left, 10);
        let pat_str = p2.right;
        if (p3 := splitOnce(pat_str, '.')) {
            pat_str = p3.left;
        }
        const pat = try std.fmt.parseInt(u16, pat_str, 10);
        return KernelVersion { major: maj, minor: min, patch: pat };
    }

    pub fn isAtLeast(maj: u8, min: u8, pat: u16): bool {
        if (_.major != maj) { return _.major > maj; }
        if (_.minor != min) { return _.minor > min; }
        return _.patch >= pat;
    }
}

/// Kernel build info from `/proc/sys/kernel/version`.
pub struct BuildInfo {
    version: []u8,
    smp: bool,
    preempt: bool,
    preempt_rt: bool,

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !BuildInfo {
        const trimmed = trimAscii(data);
        const copy = try unsafe { alloc.dupe(u8, trimmed) };
        return BuildInfo {
            version: copy,
            smp: std.mem.indexOf(u8, trimmed, "SMP") != null,
            preempt: std.mem.indexOf(u8, trimmed, "PREEMPT") != null,
            preempt_rt: std.mem.indexOf(u8, trimmed, "PREEMPT_RT") != null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.version.len > 0) {
            unsafe { alloc.free(_.version); }
            _.version = &.{};
        }
    }
}

/// Semaphore limits from `/proc/sys/kernel/sem`.
pub struct SemaphoreLimits {
    semmsl: u64,
    semmns: u64,
    semopm: u64,
    semmni: u64,

    pub static fn parse(data: []const u8): !SemaphoreLimits {
        let sp = SplitWhitespace.init(data);
        return SemaphoreLimits {
            semmsl: try parseU64(sp.next() orelse return error.Incomplete),
            semmns: try parseU64(sp.next() orelse return error.Incomplete),
            semopm: try parseU64(sp.next() orelse return error.Incomplete),
            semmni: try parseU64(sp.next() orelse return error.Incomplete),
        };
    }
}

/// SysRq bitmask flags from `/proc/sys/kernel/sysrq`.
pub struct SysRq {
    bits: u32,

    pub static fn parse(data: []const u8): !SysRq {
        return SysRq { bits: try parseU32(data) };
    }

    pub fn isDisabled(): bool { return _.bits == 0; }
    pub fn isFullyEnabled(): bool { return _.bits == 1; }
    pub fn allowLogLevel(): bool { return _.bits == 1 or (_.bits & 2) != 0; }
    pub fn allowKeyboard(): bool { return _.bits == 1 or (_.bits & 4) != 0; }
    pub fn allowDebugging(): bool { return _.bits == 1 or (_.bits & 8) != 0; }
    pub fn allowSync(): bool { return _.bits == 1 or (_.bits & 16) != 0; }
    pub fn allowRemountRo(): bool { return _.bits == 1 or (_.bits & 32) != 0; }
    pub fn allowSignaling(): bool { return _.bits == 1 or (_.bits & 64) != 0; }
    pub fn allowReboot(): bool { return _.bits == 1 or (_.bits & 128) != 0; }
    pub fn allowNicing(): bool { return _.bits == 1 or (_.bits & 256) != 0; }
}
