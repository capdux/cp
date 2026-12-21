// Running processes, per-process load, and system services.
// Ported from systeminformation/lib/processes.js.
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
    splitWhitespace,
    getValue,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    isAsciiDigit,
    toInt,
    toU32,
    toU64,
    toFloat,
    roundTo,
} from "./util.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct ProcessesProcessData {
    pub pid: u32 = 0,
    pub parent_pid: u32 = 0,
    pub name: SmallStr = SmallStr.empty(),
    pub cpu: f64 = 0.0,
    pub cpuu: f64 = 0.0,
    pub cpus: f64 = 0.0,
    pub mem: f64 = 0.0,
    pub priority: i32 = 0,
    pub mem_vsz: u64 = 0,
    pub mem_rss: u64 = 0,
    pub nice: i32 = 0,
    pub started: SmallStr = SmallStr.empty(),
    pub state: SmallStr = SmallStr.empty(),
    pub tty: SmallStr = SmallStr.empty(),
    pub user: SmallStr = SmallStr.empty(),
    pub command: MedStr = MedStr.empty(),
    pub params: MedStr = MedStr.empty(),
    pub path: MedStr = MedStr.empty(),
    pub threads: u32 = 1,
}

pub struct ProcessesData {
    pub all: u32 = 0,
    pub running: u32 = 0,
    pub blocked: u32 = 0,
    pub sleeping: u32 = 0,
    pub unknown: u32 = 0,
    pub list: []ProcessesProcessData = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.list.len > 0) {
            unsafe { allocator.free(_.list); }
            _.list = &.{};
        }
    }
}

pub struct ProcessLoadData {
    pub proc: SmallStr = SmallStr.empty(),
    pub pid: u32 = 0,
    pub pids: [64]u32 = std.mem.zeroes([64]u32),
    pub pid_count: usize = 0,
    pub cpu: f64 = 0.0,
    pub mem: f64 = 0.0,
}

pub struct ServicesData {
    pub name: SmallStr = SmallStr.empty(),
    pub running: bool = false,
    pub startmode: SmallStr = SmallStr.empty(),
    pub pids: [16]u32 = std.mem.zeroes([16]u32),
    pub pid_count: usize = 0,
    pub cpu: f64 = 0.0,
    pub mem: f64 = 0.0,
}

// ============================================================================
// Linux `/proc/<pid>/stat` & `/proc/<pid>/status` Parsers
// ============================================================================

/// Maps single-char Linux `/proc/<pid>/stat` state code to normalized `systeminformation` state string.
pub fn normalizeProcState(code: u8): []const u8 {
    return switch (code) {
        'R' => "running",
        'S', 'I', 't', 'T' => "sleeping",
        'D', 'W' => "blocked",
        'Z' => "zombie",
        else => "unknown",
    };
}

/// Parses a single Linux `/proc/<pid>/stat` line into `ProcessesProcessData`.
pub fn parseProcPidStat(stat_line: []const u8): ProcessesProcessData? {
    const lparen = std.mem.indexOfScalar(u8, stat_line, '(') orelse return null;
    const rparen = std.mem.lastIndexOfScalar(u8, stat_line, ')') orelse return null;
    if (rparen <= lparen) return null;

    let p = ProcessesProcessData{};
    p.pid = toU32(trimSpaces(stat_line[0..lparen]), 0);
    p.name.set(stat_line[lparen + 1 .. rparen]);

    const rest = if (rparen + 1 < stat_line.len) stat_line[rparen + 1 ..] else "";
    let toks: [28][]const u8 = undefined;
    const n = splitWhitespace(rest, &toks);
    if (n < 22) return p;

    if (toks[0].len > 0) {
        p.state.set(normalizeProcState(toks[0][0]));
    }
    p.parent_pid = toU32(toks[1], 0);
    p.priority = toInt(toks[15]);
    p.nice = toInt(toks[16]);
    p.threads = toU32(toks[17], 1);
    p.mem_vsz = toU64(toks[20], 0) / 1024;
    p.mem_rss = toU64(toks[21], 0) * 4;
    return p;
}

/// Enriches a `ProcessesProcessData` with `/proc/<pid>/cmdline` (NUL-separated argv).
pub fn applyProcCmdline(proc: *ProcessesProcessData, cmdline_raw: []const u8) {
    if (cmdline_raw.len == 0) {
        proc.command.set(proc.name.slice());
        return;
    }
    let first_end: usize = 0;
    while (first_end < cmdline_raw.len and cmdline_raw[first_end] != 0) {
        first_end += 1;
    }
    const argv0 = cmdline_raw[0..first_end];
    proc.command.set(argv0);

    // Extract directory path if argv0 contains '/'
    if (slash := std.mem.lastIndexOfScalar(u8, argv0, '/')) {
        proc.path.set(argv0[0..slash]);
    }

    // Join remaining arguments into params
    let i = first_end + 1;
    let first_param = true;
    while (i < cmdline_raw.len) {
        let end = i;
        while (end < cmdline_raw.len and cmdline_raw[end] != 0) end += 1;
        if (end > i) {
            if (!first_param) proc.params.append(" ");
            proc.params.append(cmdline_raw[i..end]);
            first_param = false;
        }
        i = end + 1;
    }
}

/// Enriches a `ProcessesProcessData` with `/proc/<pid>/status` fields (Uid, VmRSS, Threads).
pub fn applyProcStatus(proc: *ProcessesProcessData, status_text: []const u8) {
    const uid_line = getValue(status_text, "Uid", ':', true, false);
    if (uid_line.len > 0) {
        let toks: [4][]const u8 = undefined;
        if (splitWhitespace(uid_line, &toks) > 0) {
            proc.user.set(toks[0]);
        }
    }
    const vmrss = getValue(status_text, "VmRSS", ':', true, false);
    if (vmrss.len > 0) {
        proc.mem_rss = toU64(vmrss, proc.mem_rss);
    }
    const vmsize = getValue(status_text, "VmSize", ':', true, false);
    if (vmsize.len > 0) {
        proc.mem_vsz = toU64(vmsize, proc.mem_vsz);
    }
}

fn isAllDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isAsciiDigit(s[i])) return false;
    }
    return true;
}

// ============================================================================
// Live Linux Process Scanner (`/proc/<pid>/*`)
// ============================================================================

/// Scans live running processes from `/proc` on Linux.
pub fn processes(allocator: std.mem.Allocator): !ProcessesData {
    let result = ProcessesData{};
    if (comptime builtin.os.tag != .linux) return result;

    const entries = listDirNamesAlloc(allocator, "/proc") catch return result;
    defer freeStringSlice(allocator, entries);

    let list = std.ArrayListUnmanaged(ProcessesProcessData).empty;
    errdefer list.deinit(allocator);

    for (entry of entries) {
        if (!isAllDigits(entry)) continue;
        let pbuf: [128]u8 = undefined;
        let sbuf: [2048]u8 = undefined;

        const stat_path = joinPath3Buf("/proc", entry, "stat", &pbuf) orelse continue;
        const stat_raw = readFileTrimmedBuf(stat_path, &sbuf) orelse continue;
        let proc = parseProcPidStat(stat_raw) orelse continue;

        if (cmd_path := joinPath3Buf("/proc", entry, "cmdline", &pbuf)) {
            let cbuf: [1024]u8 = undefined;
            if (cmd_raw := readFileIntoBuf(cmd_path, &cbuf)) {
                applyProcCmdline(&proc, cmd_raw);
            }
        }
        if (st_path := joinPath3Buf("/proc", entry, "status", &pbuf)) {
            let st_buf: [2048]u8 = undefined;
            if (st_raw := readFileIntoBuf(st_path, &st_buf)) {
                applyProcStatus(&proc, st_raw);
            }
        }

        result.all += 1;
        if (proc.state.eql("running")) {
            result.running += 1;
        } else if (proc.state.eql("blocked")) {
            result.blocked += 1;
        } else if (proc.state.eql("sleeping")) {
            result.sleeping += 1;
        } else {
            result.unknown += 1;
        }
        list.append(allocator, proc)?;
    }

    result.list = list.toOwnedSlice(allocator)?;
    return result;
}

/// Computes aggregated CPU/memory load for comma-separated process name filters.
pub fn processLoad(allocator: std.mem.Allocator, proc_names: []const u8): ![]ProcessLoadData {
    let all = processes(allocator)?;
    defer all.deinit(allocator);

    let out = std.ArrayListUnmanaged(ProcessLoadData).empty;
    errdefer out.deinit(allocator);

    let it = std.mem.splitScalar(u8, proc_names, ',');
    while (raw := it.next()) {
        const target = trimSpaces(raw);
        if (target.len == 0) continue;
        let item = ProcessLoadData{};
        item.proc.set(target);

        for (p of all.list) {
            if (containsIgnoreCase(p.name.slice(), target) or containsIgnoreCase(p.command.slice(), target)) {
                if (item.pid == 0) item.pid = p.pid;
                if (item.pid_count < item.pids.len) {
                    item.pids[item.pid_count] = p.pid;
                    item.pid_count += 1;
                }
                item.cpu += p.cpu;
                item.mem += p.mem;
            }
        }
        item.cpu = roundTo(item.cpu, 2);
        item.mem = roundTo(item.mem, 2);
        out.append(allocator, item)?;
    }
    return out.toOwnedSlice(allocator);
}

// ============================================================================
// Service Status Parsers (systemctl / ps / Windows Get-Service)
// ============================================================================

/// Checks whether comma-separated services are currently running among active processes.
pub fn services(allocator: std.mem.Allocator, srv_names: []const u8): ![]ServicesData {
    let all = processes(allocator)?;
    defer all.deinit(allocator);

    let out = std.ArrayListUnmanaged(ServicesData).empty;
    errdefer out.deinit(allocator);

    let it = std.mem.splitScalar(u8, srv_names, ',');
    while (raw := it.next()) {
        const target = trimSpaces(raw);
        if (target.len == 0) continue;
        let item = ServicesData{};
        item.name.set(target);

        for (p of all.list) {
            if (eqlIgnoreCase(p.name.slice(), target) or containsIgnoreCase(p.command.slice(), target)) {
                item.running = true;
                if (item.pid_count < item.pids.len) {
                    item.pids[item.pid_count] = p.pid;
                    item.pid_count += 1;
                }
                item.cpu += p.cpu;
                item.mem += p.mem;
            }
        }
        out.append(allocator, item)?;
    }
    return out.toOwnedSlice(allocator);
}

/// Parses `systemctl list-units --type=service --all --no-legend` output into `ServicesData`.
pub fn parseSystemctlServices(allocator: std.mem.Allocator, text: []const u8): ![]ServicesData {
    let out = std.ArrayListUnmanaged(ServicesData).empty;
    errdefer out.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        let toks: [6][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 4) continue;
        let unit = toks[0];
        if (std.mem.endsWith(u8, unit, ".service")) {
            unit = unit[0 .. unit.len - 8];
        }
        let item = ServicesData{};
        item.name.set(unit);
        item.running = eqlIgnoreCase(toks[3], "running");
        item.startmode.set(toks[2]);
        out.append(allocator, item)?;
    }
    return out.toOwnedSlice(allocator);
}

/// Parses `ps -axo pid,ppid,pcpu,pmem,vsz,rss,stat,user,comm` output into `ProcessesProcessData`.
pub fn parsePsOutput(allocator: std.mem.Allocator, text: []const u8): ![]ProcessesProcessData {
    let out = std.ArrayListUnmanaged(ProcessesProcessData).empty;
    errdefer out.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (first) {
            first = false;
            if (containsIgnoreCase(line, "PID")) continue;
        }
        let toks: [10][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 9) continue;
        let p = ProcessesProcessData{};
        p.pid = toU32(toks[0], 0);
        p.parent_pid = toU32(toks[1], 0);
        p.cpu = roundTo(toFloat(toks[2], 0.0), 2);
        p.mem = roundTo(toFloat(toks[3], 0.0), 2);
        p.mem_vsz = toU64(toks[4], 0);
        p.mem_rss = toU64(toks[5], 0);
        if (toks[6].len > 0) p.state.set(normalizeProcState(toks[6][0]));
        p.user.set(toks[7]);
        p.name.set(toks[8]);
        p.command.set(toks[8]);
        out.append(allocator, p)?;
    }
    return out.toOwnedSlice(allocator);
}
