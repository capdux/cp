// Extended process telemetry (`/proc/<pid>/io`, `/proc/<pid>/statm`, `/proc/<pid>/cgroup`),
// cross-platform process/service parsers (`launchctl`, `service`, `tasklist`, `sc query`),
// and process tree / top-N aggregation helpers.
// Ported from systeminformation/lib/processes.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
    parseCsvLine,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU32,
    toU64,
    toFloat,
} from "./util.cp";
import { ProcessesProcessData, ServicesData } from "./processes.cp";

// ============================================================================
// `/proc/<pid>/io`, `/proc/<pid>/statm`, and `/proc/<pid>/cgroup` Parsers
// ============================================================================

pub struct ProcIoStats {
    pub rchar: u64 = 0,
    pub wchar: u64 = 0,
    pub syscr: u64 = 0,
    pub syscw: u64 = 0,
    pub read_bytes: u64 = 0,
    pub write_bytes: u64 = 0,
    pub cancelled_write_bytes: u64 = 0,
}

/// Parses Linux `/proc/<pid>/io` key-value counters.
pub fn parseProcPidIo(text: []const u8): ProcIoStats {
    let io = ProcIoStats{};
    io.rchar = toU64(getValue(text, "rchar", ':', true, false), 0);
    io.wchar = toU64(getValue(text, "wchar", ':', true, false), 0);
    io.syscr = toU64(getValue(text, "syscr", ':', true, false), 0);
    io.syscw = toU64(getValue(text, "syscw", ':', true, false), 0);
    io.read_bytes = toU64(getValue(text, "read_bytes", ':', true, false), 0);
    io.write_bytes = toU64(getValue(text, "write_bytes", ':', true, false), 0);
    io.cancelled_write_bytes = toU64(getValue(text, "cancelled_write_bytes", ':', true, false), 0);
    return io;
}

pub struct ProcStatmInfo {
    pub size_pages: u64 = 0,
    pub resident_pages: u64 = 0,
    pub shared_pages: u64 = 0,
    pub text_pages: u64 = 0,
    pub data_pages: u64 = 0,
}

/// Parses Linux `/proc/<pid>/statm` (space-separated page counts).
pub fn parseProcPidStatm(text: []const u8): ProcStatmInfo {
    let out = ProcStatmInfo{};
    let toks: [8][]const u8 = undefined;
    const n = splitWhitespace(text, &toks);
    if (n >= 1) out.size_pages = toU64(toks[0], 0);
    if (n >= 2) out.resident_pages = toU64(toks[1], 0);
    if (n >= 3) out.shared_pages = toU64(toks[2], 0);
    if (n >= 4) out.text_pages = toU64(toks[3], 0);
    if (n >= 6) out.data_pages = toU64(toks[5], 0);
    return out;
}

/// Extracts a 64-hex-char Docker/containerd container ID from `/proc/<pid>/cgroup`, if present.
pub fn extractContainerIdFromCgroup(text: []const u8, out: []u8): []const u8 {
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (idx := std.mem.indexOf(u8, line, "docker-")) {
            const after = line[idx + 7 ..];
            let end: usize = 0;
            while (end < after.len and end < 64 and
                ((after[end] >= '0' and after[end] <= '9') or (after[end] >= 'a' and after[end] <= 'f')))
            {
                end += 1;
            }
            if (end >= 12 and end <= out.len) {
                @memcpy(out[0..end], after[0..end]);
                return out[0..end];
            }
        }
        if (idx2 := std.mem.indexOf(u8, line, "/docker/")) {
            const after = line[idx2 + 8 ..];
            let end: usize = 0;
            while (end < after.len and end < 64 and
                ((after[end] >= '0' and after[end] <= '9') or (after[end] >= 'a' and after[end] <= 'f')))
            {
                end += 1;
            }
            if (end >= 12 and end <= out.len) {
                @memcpy(out[0..end], after[0..end]);
                return out[0..end];
            }
        }
    }
    return "";
}

// ============================================================================
// Cross-platform Service & Process Parsers (`launchctl`, `service`, `tasklist`, `sc`)
// ============================================================================

/// Parses macOS `launchctl list` output (`PID  Status  Label`) into `ServicesData`.
pub fn parseLaunchctlList(allocator: std.mem.Allocator, text: []const u8): ![]ServicesData {
    let list = std.ArrayListUnmanaged(ServicesData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (first) {
            first = false;
            if (startsWithIgnoreCase(line, "PID")) continue;
        }
        let toks: [4][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 3) continue;

        let s = ServicesData{};
        s.name.set(toks[2]);
        if (!eqlIgnoreCase(toks[0], "-")) {
            const pid = toU32(toks[0], 0);
            if (pid > 0) {
                s.running = true;
                s.pids[0] = pid;
                s.pid_count = 1;
            }
        }
        list.append(allocator, s)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses Linux SysV `service --status-all` output (` [ + ]  cron`, ` [ - ]  ufw`).
pub fn parseSysvServiceStatus(allocator: std.mem.Allocator, text: []const u8): ![]ServicesData {
    let list = std.ArrayListUnmanaged(ServicesData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len < 6 or line[0] != '[') continue;
        const rb = std.mem.indexOfScalar(u8, line, ']') orelse continue;
        const flag = trimSpaces(line[1..rb]);
        const name = trimSpaces(line[rb + 1 ..]);
        if (name.len == 0) continue;

        let s = ServicesData{};
        s.name.set(name);
        s.running = eqlIgnoreCase(flag, "+");
        list.append(allocator, s)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses Windows `tasklist /fo csv /nh` output into `ProcessesProcessData`.
pub fn parseWindowsTasklistCsv(allocator: std.mem.Allocator, text: []const u8): ![]ProcessesProcessData {
    let list = std.ArrayListUnmanaged(ProcessesProcessData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        let fields: [8][]const u8 = undefined;
        const n = parseCsvLine(line, ',', &fields);
        if (n < 5) continue;

        let p = ProcessesProcessData{};
        p.name.set(fields[0]);
        p.command.set(fields[0]);
        p.pid = toU32(fields[1], 0);
        p.state.set("running");
        // Strip commas from memory string like "12,340 K"
        let mem_clean: [32]u8 = undefined;
        let mpos: usize = 0;
        for (ch of fields[4]) {
            if (ch >= '0' and ch <= '9' and mpos < mem_clean.len) {
                mem_clean[mpos] = ch;
                mpos += 1;
            }
        }
        p.mem_rss = toU64(mem_clean[0..mpos], 0);
        list.append(allocator, p)?;
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// Process Tree & Aggregation Helpers
// ============================================================================

/// Returns all direct child PIDs of `parent_pid` from a process list.
pub fn findChildPids(allocator: std.mem.Allocator, list: []const ProcessesProcessData, parent_pid: u32): ![]u32 {
    let out = std.ArrayListUnmanaged(u32).empty;
    errdefer out.deinit(allocator);
    for (p of list) {
        if (p.parent_pid == parent_pid and p.pid != parent_pid) {
            out.append(allocator, p.pid)?;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Computes total RSS memory (KiB) across all processes matching `name_substr`.
pub fn sumProcessRssByName(list: []const ProcessesProcessData, name_substr: []const u8): u64 {
    let total: u64 = 0;
    for (p of list) {
        if (containsIgnoreCase(p.name.slice(), name_substr) or containsIgnoreCase(p.command.slice(), name_substr)) {
            total += p.mem_rss;
        }
    }
    return total;
}
