// Extended Linux kernel & VM telemetry: `/proc/vmstat`, `/proc/loadavg`,
// `/proc/sys/kernel/*` (boot_id, pid_max, threads_max, entropy_avail), and `/proc/stat` totals.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    readFileIntoBuf,
    readFileTrimmedBuf,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    toU32,
    toU64,
    toFloat,
} from "./util.cp";

pub struct LoadAvgInfo {
    pub load_1m: f64 = 0.0,
    pub load_5m: f64 = 0.0,
    pub load_15m: f64 = 0.0,
    pub running_entities: u32 = 0,
    pub total_entities: u32 = 0,
    pub last_pid: u32 = 0,
}

pub struct KernelSysInfo {
    pub boot_id: SmallStr = SmallStr.empty(),
    pub osrelease: SmallStr = SmallStr.empty(),
    pub hostname: SmallStr = SmallStr.empty(),
    pub pid_max: u64 = 0,
    pub threads_max: u64 = 0,
    pub entropy_avail: u32 = 0,
}

pub struct VmStatSummary {
    pub pgpgin: u64 = 0,
    pub pgpgout: u64 = 0,
    pub pswpin: u64 = 0,
    pub pswpout: u64 = 0,
    pub pgfault: u64 = 0,
    pub pgmajfault: u64 = 0,
    pub oom_kill: u64 = 0,
}

pub struct ProcStatGlobal {
    pub context_switches: u64 = 0,
    pub boot_time_epoch: u64 = 0,
    pub processes_created: u64 = 0,
    pub procs_running: u32 = 0,
    pub procs_blocked: u32 = 0,
    pub interrupts_total: u64 = 0,
}

/// Parses Linux `/proc/loadavg` (`0.42 0.38 0.31 2/512 12345`).
pub fn parseProcLoadavg(text: []const u8): LoadAvgInfo {
    let out = LoadAvgInfo{};
    let toks: [6][]const u8 = undefined;
    const n = splitWhitespace(text, &toks);
    if (n >= 1) out.load_1m = toFloat(toks[0], 0.0);
    if (n >= 2) out.load_5m = toFloat(toks[1], 0.0);
    if (n >= 3) out.load_15m = toFloat(toks[2], 0.0);
    if (n >= 4) {
        if (slash := std.mem.indexOfScalar(u8, toks[3], '/')) {
            out.running_entities = toU32(toks[3][0..slash], 0);
            out.total_entities = toU32(toks[3][slash + 1 ..], 0);
        }
    }
    if (n >= 5) out.last_pid = toU32(toks[4], 0);
    return out;
}

/// Reads live `/proc/loadavg` on Linux.
pub fn readLoadAvg(): LoadAvgInfo {
    if (comptime builtin.os.tag == .linux) {
        let buf: [128]u8 = undefined;
        if (text := readFileTrimmedBuf("/proc/loadavg", &buf)) {
            return parseProcLoadavg(text);
        }
    }
    return LoadAvgInfo{};
}

/// Parses Linux `/proc/vmstat` key-value counters into `VmStatSummary`.
pub fn parseProcVmstat(text: []const u8): VmStatSummary {
    let v = VmStatSummary{};
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        let toks: [2][]const u8 = undefined;
        if (splitWhitespace(line, &toks) < 2) continue;
        if (eqlIgnoreCase(toks[0], "pgpgin")) v.pgpgin = toU64(toks[1], 0)
        else if (eqlIgnoreCase(toks[0], "pgpgout")) v.pgpgout = toU64(toks[1], 0)
        else if (eqlIgnoreCase(toks[0], "pswpin")) v.pswpin = toU64(toks[1], 0)
        else if (eqlIgnoreCase(toks[0], "pswpout")) v.pswpout = toU64(toks[1], 0)
        else if (eqlIgnoreCase(toks[0], "pgfault")) v.pgfault = toU64(toks[1], 0)
        else if (eqlIgnoreCase(toks[0], "pgmajfault")) v.pgmajfault = toU64(toks[1], 0)
        else if (eqlIgnoreCase(toks[0], "oom_kill")) v.oom_kill = toU64(toks[1], 0);
    }
    return v;
}

/// Reads live `/proc/vmstat` on Linux.
pub fn readVmStat(): VmStatSummary {
    if (comptime builtin.os.tag == .linux) {
        let buf: [16384]u8 = undefined;
        if (text := readFileIntoBuf("/proc/vmstat", &buf)) {
            return parseProcVmstat(text);
        }
    }
    return VmStatSummary{};
}

/// Parses global counters (`ctxt`, `btime`, `processes`, `procs_running`, `procs_blocked`, `intr`) from `/proc/stat`.
pub fn parseProcStatGlobal(text: []const u8): ProcStatGlobal {
    let g = ProcStatGlobal{};
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        let toks: [4][]const u8 = undefined;
        if (splitWhitespace(line, &toks) < 2) continue;
        if (eqlIgnoreCase(toks[0], "ctxt")) g.context_switches = toU64(toks[1], 0)
        else if (eqlIgnoreCase(toks[0], "btime")) g.boot_time_epoch = toU64(toks[1], 0)
        else if (eqlIgnoreCase(toks[0], "processes")) g.processes_created = toU64(toks[1], 0)
        else if (eqlIgnoreCase(toks[0], "procs_running")) g.procs_running = toU32(toks[1], 0)
        else if (eqlIgnoreCase(toks[0], "procs_blocked")) g.procs_blocked = toU32(toks[1], 0)
        else if (eqlIgnoreCase(toks[0], "intr")) g.interrupts_total = toU64(toks[1], 0);
    }
    return g;
}

/// Reads live kernel sysctl parameters from `/proc/sys/kernel/*` on Linux.
pub fn readKernelSysInfo(): KernelSysInfo {
    let k = KernelSysInfo{};
    if (comptime builtin.os.tag != .linux) return k;
    let buf: [128]u8 = undefined;
    if (v := readFileTrimmedBuf("/proc/sys/kernel/random/boot_id", &buf)) k.boot_id.set(v);
    if (v := readFileTrimmedBuf("/proc/sys/kernel/osrelease", &buf)) k.osrelease.set(v);
    if (v := readFileTrimmedBuf("/proc/sys/kernel/hostname", &buf)) k.hostname.set(v);
    if (v := readFileTrimmedBuf("/proc/sys/kernel/pid_max", &buf)) k.pid_max = toU64(v, 0);
    if (v := readFileTrimmedBuf("/proc/sys/kernel/threads-max", &buf)) k.threads_max = toU64(v, 0);
    if (v := readFileTrimmedBuf("/proc/sys/kernel/random/entropy_avail", &buf)) k.entropy_avail = toU32(v, 0);
    return k;
}
