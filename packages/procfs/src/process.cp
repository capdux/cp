// Process & ProcTask inspection under /proc/<pid>/* and /proc/<pid>/task/<tid>/*.
// Port of crates.io/procfs@0.18.0 src/process/{mod,task,namespaces,pagemap}.rs.

const std = @import("std");
const builtin = @import("builtin");
import { bytesEq, findByteInBytes } from "cap:bin";
import {
    ProcError, readProcFile, readProcLink, readProcString, readProcU16, readProcI16, readProcU32,
    currentPid, pageSize, isLittleEndian, trimAscii, parseDecU64, parseDecI64, parseDecU32,
    parseDecI32, nextToken, nextLine, isAllDigits,
} from "./error.cp";
import {
    TcpNetEntry, UdpNetEntry, UnixNetEntry, DeviceStatus, ARPEntry, RouteEntry, SnmpTable,
    parseTcpTable, parseUdpTable, parseUnixTable, parseDevStatus, parseArpTable, parseRouteTable,
    parseSnmpPaired, parseSnmp6,
} from "./net.cp";
import {
    MemoryMap, SmapsRollup, FDInfo, FDTarget, MountInfoEntry, Namespace, PageMap, EnvEntry,
    parseMaps, parseMountInfo, parseEnviron, parseCmdlineNull,
} from "./process_extra.cp";

pub enum ProcState {
    Running, Sleeping, Waiting, Zombie, Stopped, Tracing, Dead, Wakekill, Waking, Parked, Idle,

    pub static fn fromChar(c: u8): ProcState? {
        return switch (c) {
            'R' => .Running, 'S' => .Sleeping, 'D' => .Waiting, 'Z' => .Zombie, 'T' => .Stopped,
            't' => .Tracing, 'X', 'x' => .Dead, 'K' => .Wakekill, 'W' => .Waking, 'P' => .Parked, 'I' => .Idle,
            else => null,
        };
    }
}

pub struct Stat {
    pid: i32, comm: []u8, state: u8, ppid: i32, pgrp: i32, session: i32, tty_nr: i32, tpgid: i32,
    flags: u32, minflt: u64, cminflt: u64, majflt: u64, cmajflt: u64, utime: u64, stime: u64,
    cutime: i64, cstime: i64, priority: i64, nice: i64, num_threads: i64, itrealvalue: i64,
    starttime: u64, vsize: u64, rss: i64, rsslim: u64, processor: i32?,

    pub static fn parse(alloc: std.mem.Allocator, content: []const u8): !Stat {
        const s = trimAscii(content);
        const open_p = findByteInBytes(s, '(', 0) ?? return ProcError.ParseError;
        let close_p: usize = s.len;
        let idx = s.len;
        while (idx > open_p) {
            idx -= 1;
            if (s[idx] == ')') { close_p = idx; break; }
        }
        if (close_p == s.len || close_p <= open_p) return ProcError.ParseError;
        const pid = try parseDecI32(s[0..open_p]);
        const comm = try unsafe { alloc.dupe(u8, s[open_p + 1 .. close_p]) };
        errdefer { unsafe { alloc.free(comm); } }
        const rest = s[close_p + 1 .. s.len];
        let c: usize = 0;
        const st_tok = nextToken(rest, &c) ?? return ProcError.ParseError;
        if (st_tok.len == 0) return ProcError.ParseError;

        const ppid = try parseDecI32(nextToken(rest, &c) ?? return ProcError.ParseError);
        const pgrp = try parseDecI32(nextToken(rest, &c) ?? return ProcError.ParseError);
        const session = try parseDecI32(nextToken(rest, &c) ?? return ProcError.ParseError);
        const tty_nr = try parseDecI32(nextToken(rest, &c) ?? return ProcError.ParseError);
        const tpgid = try parseDecI32(nextToken(rest, &c) ?? return ProcError.ParseError);
        const flags = try parseDecU32(nextToken(rest, &c) ?? return ProcError.ParseError);
        const minflt = try parseDecU64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const cminflt = try parseDecU64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const majflt = try parseDecU64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const cmajflt = try parseDecU64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const utime = try parseDecU64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const stime = try parseDecU64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const cutime = try parseDecI64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const cstime = try parseDecI64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const priority = try parseDecI64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const nice = try parseDecI64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const num_threads = try parseDecI64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const itrealvalue = try parseDecI64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const starttime = try parseDecU64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const vsize = try parseDecU64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const rss = try parseDecI64(nextToken(rest, &c) ?? return ProcError.ParseError);
        const rsslim = try parseDecU64(nextToken(rest, &c) ?? return ProcError.ParseError);
        let processor: i32? = null;
        let skip: usize = 0;
        while (skip < 13) : (skip += 1) { if (nextToken(rest, &c) == null) break; }
        if (proc_tok := nextToken(rest, &c)) { processor = parseDecI32(proc_tok) catch null; }
        return Stat {
            pid: pid, comm: comm, state: st_tok[0], ppid: ppid, pgrp: pgrp, session: session,
            tty_nr: tty_nr, tpgid: tpgid, flags: flags, minflt: minflt, cminflt: cminflt,
            majflt: majflt, cmajflt: cmajflt, utime: utime, stime: stime, cutime: cutime,
            cstime: cstime, priority: priority, nice: nice, num_threads: num_threads,
            itrealvalue: itrealvalue, starttime: starttime, vsize: vsize, rss: rss,
            rsslim: rsslim, processor: processor,
        };
    }
    pub fn stateEnum(): ProcState? { return ProcState.fromChar(_.state); }
    pub fn rssBytes(): u64 { return if (_.rss <= 0) 0 else @as(u64, @intCast(_.rss)) * pageSize(); }
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.comm); } }
}

pub struct StatM {
    size: u64, resident: u64, shared: u64, text: u64, lib: u64, data: u64, dt: u64,
    pub static fn parse(content: []const u8): !StatM {
        let c: usize = 0;
        return StatM {
            size: try parseDecU64(nextToken(content, &c) ?? return ProcError.ParseError),
            resident: try parseDecU64(nextToken(content, &c) ?? return ProcError.ParseError),
            shared: try parseDecU64(nextToken(content, &c) ?? return ProcError.ParseError),
            text: try parseDecU64(nextToken(content, &c) ?? return ProcError.ParseError),
            lib: try parseDecU64(nextToken(content, &c) ?? return ProcError.ParseError),
            data: try parseDecU64(nextToken(content, &c) ?? return ProcError.ParseError),
            dt: try parseDecU64(nextToken(content, &c) ?? return ProcError.ParseError),
        };
    }
}

pub struct Status {
    name: []u8, state: []u8, tgid: i32 = 0, pid: i32 = 0, ppid: i32 = 0, tracerpid: i32 = 0,
    ruid: u32 = 0, euid: u32 = 0, suid: u32 = 0, fsuid: u32 = 0,
    rgid: u32 = 0, egid: u32 = 0, sgid: u32 = 0, fsgid: u32 = 0,
    fdsize: u32 = 0, vmpeak: u64? = null, vmsize: u64? = null, vmrss: u64? = null,
    vmdata: u64? = null, vmstk: u64? = null, vmexe: u64? = null, vmlib: u64? = null,
    vmswap: u64? = null, threads: i32 = 0, voluntary_ctxt_switches: u64? = null, nonvoluntary_ctxt_switches: u64? = null,

    pub static fn parse(alloc: std.mem.Allocator, content: []const u8): !Status {
        let st = Status { name: try unsafe { alloc.dupe(u8, "") }, state: try unsafe { alloc.dupe(u8, "") } };
        errdefer st.deinit(alloc);
        let lc: usize = 0;
        while (line := nextLine(content, &lc)) {
            const colon = findByteInBytes(line, ':', 0) ?? continue;
            const k = trimAscii(line[0..colon]);
            const v = trimAscii(line[colon + 1 .. line.len]);
            let c: usize = 0;
            if (bytesEq(k, "Name")) { unsafe { alloc.free(st.name); } st.name = try unsafe { alloc.dupe(u8, v) }; }
            else if (bytesEq(k, "State")) { unsafe { alloc.free(st.state); } st.state = try unsafe { alloc.dupe(u8, v) }; }
            else if (bytesEq(k, "Tgid")) { st.tgid = parseDecI32(v) catch 0; }
            else if (bytesEq(k, "Pid")) { st.pid = parseDecI32(v) catch 0; }
            else if (bytesEq(k, "PPid")) { st.ppid = parseDecI32(v) catch 0; }
            else if (bytesEq(k, "TracerPid")) { st.tracerpid = parseDecI32(v) catch 0; }
            else if (bytesEq(k, "FDSize")) { st.fdsize = parseDecU32(v) catch 0; }
            else if (bytesEq(k, "Threads")) { st.threads = parseDecI32(v) catch 0; }
            else if (bytesEq(k, "Uid")) {
                st.ruid = parseDecU32(nextToken(v, &c) ?? "0") catch 0;
                st.euid = parseDecU32(nextToken(v, &c) ?? "0") catch 0;
                st.suid = parseDecU32(nextToken(v, &c) ?? "0") catch 0;
                st.fsuid = parseDecU32(nextToken(v, &c) ?? "0") catch 0;
            } else if (bytesEq(k, "Gid")) {
                st.rgid = parseDecU32(nextToken(v, &c) ?? "0") catch 0;
                st.egid = parseDecU32(nextToken(v, &c) ?? "0") catch 0;
                st.sgid = parseDecU32(nextToken(v, &c) ?? "0") catch 0;
                st.fsgid = parseDecU32(nextToken(v, &c) ?? "0") catch 0;
            } else if (bytesEq(k, "VmPeak")) { st.vmpeak = parseDecU64(nextToken(v, &c) ?? "0") catch null; }
            else if (bytesEq(k, "VmSize")) { st.vmsize = parseDecU64(nextToken(v, &c) ?? "0") catch null; }
            else if (bytesEq(k, "VmRSS")) { st.vmrss = parseDecU64(nextToken(v, &c) ?? "0") catch null; }
            else if (bytesEq(k, "VmData")) { st.vmdata = parseDecU64(nextToken(v, &c) ?? "0") catch null; }
            else if (bytesEq(k, "VmStk")) { st.vmstk = parseDecU64(nextToken(v, &c) ?? "0") catch null; }
            else if (bytesEq(k, "VmExe")) { st.vmexe = parseDecU64(nextToken(v, &c) ?? "0") catch null; }
            else if (bytesEq(k, "VmLib")) { st.vmlib = parseDecU64(nextToken(v, &c) ?? "0") catch null; }
            else if (bytesEq(k, "VmSwap")) { st.vmswap = parseDecU64(nextToken(v, &c) ?? "0") catch null; }
            else if (bytesEq(k, "voluntary_ctxt_switches")) { st.voluntary_ctxt_switches = parseDecU64(v) catch null; }
            else if (bytesEq(k, "nonvoluntary_ctxt_switches")) { st.nonvoluntary_ctxt_switches = parseDecU64(v) catch null; }
        }
        return st;
    }
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } unsafe { alloc.free(_.state); } }
}

pub struct Io {
    rchar: u64 = 0, wchar: u64 = 0, syscr: u64 = 0, syscw: u64 = 0,
    read_bytes: u64 = 0, write_bytes: u64 = 0, cancelled_write_bytes: u64 = 0,

    pub static fn parse(content: []const u8): !Io {
        let io = Io {};
        let lc: usize = 0;
        while (line := nextLine(content, &lc)) {
            const colon = findByteInBytes(line, ':', 0) ?? continue;
            const k = trimAscii(line[0..colon]);
            const v = parseDecU64(line[colon + 1 .. line.len]) catch continue;
            if (bytesEq(k, "rchar")) { io.rchar = v; } else if (bytesEq(k, "wchar")) { io.wchar = v; }
            else if (bytesEq(k, "syscr")) { io.syscr = v; } else if (bytesEq(k, "syscw")) { io.syscw = v; }
            else if (bytesEq(k, "read_bytes")) { io.read_bytes = v; } else if (bytesEq(k, "write_bytes")) { io.write_bytes = v; }
            else if (bytesEq(k, "cancelled_write_bytes")) { io.cancelled_write_bytes = v; }
        }
        return io;
    }
}

pub union(enum) LimitValue {
    Unlimited, Value: u64,
    pub static fn parse(s: []const u8): !LimitValue {
        const t = trimAscii(s);
        if (bytesEq(t, "unlimited")) return .Unlimited;
        return LimitValue { .Value = try parseDecU64(t) };
    }
}
pub struct Limit { soft_limit: LimitValue, hard_limit: LimitValue }
pub struct LimitEntry { name: []u8, limit: Limit, pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } } }

pub fn parseLimits(alloc: std.mem.Allocator, content: []const u8): ![]LimitEntry {
    let list: std.ArrayList(LimitEntry) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    * = nextLine(content, &lc);
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len < 26) continue;
        let c: usize = 25;
        const soft_t = nextToken(trimmed, &c) ?? continue;
        const hard_t = nextToken(trimmed, &c) ?? continue;
        try list.append(alloc, LimitEntry {
            name: try unsafe { alloc.dupe(u8, trimAscii(trimmed[0..25])) },
            limit: Limit { soft_limit: try LimitValue.parse(soft_t), hard_limit: try LimitValue.parse(hard_t) },
        });
    }
    return try list.toOwnedSlice(alloc);
}

pub struct Schedstat {
    sum_exec_runtime: u64, run_delay: u64, pcount: u64,
    pub static fn parse(content: []const u8): !Schedstat {
        let c: usize = 0;
        return Schedstat {
            sum_exec_runtime: try parseDecU64(nextToken(content, &c) ?? return ProcError.ParseError),
            run_delay: try parseDecU64(nextToken(content, &c) ?? return ProcError.ParseError),
            pcount: try parseDecU64(nextToken(content, &c) ?? return ProcError.ParseError),
        };
    }
}

pub struct ProcessCGroup {
    hierarchy: u32, controllers: []u8, pathname: []u8,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.controllers); } unsafe { alloc.free(_.pathname); } }
}

pub fn parseProcessCgroups(alloc: std.mem.Allocator, content: []const u8): ![]ProcessCGroup {
    let list: std.ArrayList(ProcessCGroup) = .empty;
    errdefer { for (g of list.items) g.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0) continue;
        const c1 = findByteInBytes(trimmed, ':', 0) ?? continue;
        const c2 = findByteInBytes(trimmed, ':', c1 + 1) ?? continue;
        const ctrl_o = try unsafe { alloc.dupe(u8, trimmed[c1 + 1 .. c2]) }; errdefer unsafe { alloc.free(ctrl_o); }
        const path_o = try unsafe { alloc.dupe(u8, trimmed[c2 + 1 .. trimmed.len]) }; errdefer unsafe { alloc.free(path_o); }
        try list.append(alloc, ProcessCGroup { hierarchy: try parseDecU32(trimmed[0..c1]), controllers: ctrl_o, pathname: path_o });
    }
    return try list.toOwnedSlice(alloc);
}

pub struct ProcTask {
    pid: i32, tid: i32, root: []u8,

    fn readSub(alloc: std.mem.Allocator, rel: []const u8, max_b: usize): ![]u8 {
        const p = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ _.root, rel }); defer unsafe { alloc.free(p); }
        return try readProcFile(alloc, p, max_b);
    }
    pub fn stat(alloc: std.mem.Allocator): !Stat { const raw = try _.readSub(alloc, "stat", 65536); defer unsafe { alloc.free(raw); } return try Stat.parse(alloc, raw); }
    pub fn status(alloc: std.mem.Allocator): !Status { const raw = try _.readSub(alloc, "status", 65536); defer unsafe { alloc.free(raw); } return try Status.parse(alloc, raw); }
    pub fn io(alloc: std.mem.Allocator): !Io { const raw = try _.readSub(alloc, "io", 65536); defer unsafe { alloc.free(raw); } return try Io.parse(raw); }
    pub fn schedstat(alloc: std.mem.Allocator): !Schedstat { const raw = try _.readSub(alloc, "schedstat", 4096); defer unsafe { alloc.free(raw); } return try Schedstat.parse(raw); }
    pub fn children(alloc: std.mem.Allocator): ![]u32 {
        const raw = try _.readSub(alloc, "children", 65536); defer unsafe { alloc.free(raw); }
        let list: std.ArrayList(u32) = .empty; errdefer list.deinit(alloc);
        let c: usize = 0;
        while (tok := nextToken(raw, &c)) { try list.append(alloc, try parseDecU32(tok)); }
        return try list.toOwnedSlice(alloc);
    }
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.root); } }
}

pub struct Process {
    pid: i32, root: []u8,

    pub static fn new(alloc: std.mem.Allocator, pid: i32): !Process {
        return Process { pid: pid, root: try std.fmt.allocPrint(alloc, "/proc/{d}", .{ pid }) };
    }
    pub static fn newWithRoot(alloc: std.mem.Allocator, proc_root: []const u8, pid: i32): !Process {
        return Process { pid: pid, root: try std.fmt.allocPrint(alloc, "{s}/{d}", .{ proc_root, pid }) };
    }
    pub static fn myself(alloc: std.mem.Allocator): !Process {
        return Process { pid: currentPid(), root: try unsafe { alloc.dupe(u8, "/proc/self") } };
    }
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.root); } }

    fn subPath(alloc: std.mem.Allocator, rel: []const u8): ![]u8 { return try std.fmt.allocPrint(alloc, "{s}/{s}", .{ _.root, rel }); }
    fn readSub(alloc: std.mem.Allocator, rel: []const u8, max_b: usize): ![]u8 {
        const p = try _.subPath(alloc, rel); defer unsafe { alloc.free(p); }
        return try readProcFile(alloc, p, max_b);
    }

    pub fn stat(alloc: std.mem.Allocator): !Stat { const raw = try _.readSub(alloc, "stat", 65536); defer unsafe { alloc.free(raw); } return try Stat.parse(alloc, raw); }
    pub fn isAlive(alloc: std.mem.Allocator): bool { const st = _.stat(alloc) catch return false; defer st.deinit(alloc); return st.state != 'Z' && st.state != 'X'; }
    pub fn statm(alloc: std.mem.Allocator): !StatM { const raw = try _.readSub(alloc, "statm", 4096); defer unsafe { alloc.free(raw); } return try StatM.parse(raw); }
    pub fn status(alloc: std.mem.Allocator): !Status { const raw = try _.readSub(alloc, "status", 65536); defer unsafe { alloc.free(raw); } return try Status.parse(alloc, raw); }
    pub fn io(alloc: std.mem.Allocator): !Io { const raw = try _.readSub(alloc, "io", 65536); defer unsafe { alloc.free(raw); } return try Io.parse(raw); }
    pub fn limits(alloc: std.mem.Allocator): ![]LimitEntry { const raw = try _.readSub(alloc, "limits", 65536); defer unsafe { alloc.free(raw); } return try parseLimits(alloc, raw); }
    pub fn cmdline(alloc: std.mem.Allocator): ![][]u8 { const raw = try _.readSub(alloc, "cmdline", 256 * 1024); defer unsafe { alloc.free(raw); } return try parseCmdlineNull(alloc, raw); }
    pub fn environ(alloc: std.mem.Allocator): ![]EnvEntry { const raw = try _.readSub(alloc, "environ", 512 * 1024); defer unsafe { alloc.free(raw); } return try parseEnviron(alloc, raw); }
    pub fn exe(alloc: std.mem.Allocator): ![]u8 { const p = try _.subPath(alloc, "exe"); defer unsafe { alloc.free(p); } return try readProcLink(alloc, p); }
    pub fn cwd(alloc: std.mem.Allocator): ![]u8 { const p = try _.subPath(alloc, "cwd"); defer unsafe { alloc.free(p); } return try readProcLink(alloc, p); }
    pub fn rootPath(alloc: std.mem.Allocator): ![]u8 { const p = try _.subPath(alloc, "root"); defer unsafe { alloc.free(p); } return try readProcLink(alloc, p); }
    pub fn wchan(alloc: std.mem.Allocator): ![]u8 { const p = try _.subPath(alloc, "wchan"); defer unsafe { alloc.free(p); } return try readProcString(alloc, p); }
    pub fn autogroup(alloc: std.mem.Allocator): ![]u8 { const p = try _.subPath(alloc, "autogroup"); defer unsafe { alloc.free(p); } return try readProcString(alloc, p); }
    pub fn oomScore(alloc: std.mem.Allocator): !u16 { const p = try _.subPath(alloc, "oom_score"); defer unsafe { alloc.free(p); } return try readProcU16(alloc, p); }
    pub fn oomScoreAdj(alloc: std.mem.Allocator): !i16 { const p = try _.subPath(alloc, "oom_score_adj"); defer unsafe { alloc.free(p); } return try readProcI16(alloc, p); }
    pub fn loginuid(alloc: std.mem.Allocator): !u32 { const p = try _.subPath(alloc, "loginuid"); defer unsafe { alloc.free(p); } return try readProcU32(alloc, p); }
    pub fn sessionid(alloc: std.mem.Allocator): !u32 { const p = try _.subPath(alloc, "sessionid"); defer unsafe { alloc.free(p); } return try readProcU32(alloc, p); }
    pub fn schedstat(alloc: std.mem.Allocator): !Schedstat { const raw = try _.readSub(alloc, "schedstat", 4096); defer unsafe { alloc.free(raw); } return try Schedstat.parse(raw); }
    pub fn cgroups(alloc: std.mem.Allocator): ![]ProcessCGroup { const raw = try _.readSub(alloc, "cgroup", 65536); defer unsafe { alloc.free(raw); } return try parseProcessCgroups(alloc, raw); }
    pub fn maps(alloc: std.mem.Allocator): ![]MemoryMap { const raw = try _.readSub(alloc, "maps", 4 * 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseMaps(alloc, raw); }
    pub fn smapsRollup(alloc: std.mem.Allocator): !SmapsRollup { const raw = try _.readSub(alloc, "smaps_rollup", 65536); defer unsafe { alloc.free(raw); } return try SmapsRollup.parse(raw); }
    pub fn mountinfo(alloc: std.mem.Allocator): ![]MountInfoEntry { const raw = try _.readSub(alloc, "mountinfo", 2 * 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseMountInfo(alloc, raw); }
    pub fn pagemap(alloc: std.mem.Allocator): !PageMap { const p = try _.subPath(alloc, "pagemap"); defer unsafe { alloc.free(p); } return try PageMap.open(p); }
    pub fn tcp(alloc: std.mem.Allocator): ![]TcpNetEntry { const raw = try _.readSub(alloc, "net/tcp", 4 * 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseTcpTable(alloc, raw, isLittleEndian()); }
    pub fn tcp6(alloc: std.mem.Allocator): ![]TcpNetEntry { const raw = try _.readSub(alloc, "net/tcp6", 4 * 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseTcpTable(alloc, raw, isLittleEndian()); }
    pub fn udp(alloc: std.mem.Allocator): ![]UdpNetEntry { const raw = try _.readSub(alloc, "net/udp", 4 * 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseUdpTable(alloc, raw, isLittleEndian()); }
    pub fn udp6(alloc: std.mem.Allocator): ![]UdpNetEntry { const raw = try _.readSub(alloc, "net/udp6", 4 * 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseUdpTable(alloc, raw, isLittleEndian()); }
    pub fn unix(alloc: std.mem.Allocator): ![]UnixNetEntry { const raw = try _.readSub(alloc, "net/unix", 4 * 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseUnixTable(alloc, raw); }
    pub fn devStatus(alloc: std.mem.Allocator): ![]DeviceStatus { const raw = try _.readSub(alloc, "net/dev", 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseDevStatus(alloc, raw); }
    pub fn arp(alloc: std.mem.Allocator): ![]ARPEntry { const raw = try _.readSub(alloc, "net/arp", 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseArpTable(alloc, raw); }
    pub fn route(alloc: std.mem.Allocator): ![]RouteEntry { const raw = try _.readSub(alloc, "net/route", 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseRouteTable(alloc, raw, isLittleEndian()); }
    pub fn snmp(alloc: std.mem.Allocator): !SnmpTable { const raw = try _.readSub(alloc, "net/snmp", 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseSnmpPaired(alloc, raw); }
    pub fn snmp6(alloc: std.mem.Allocator): !SnmpTable { const raw = try _.readSub(alloc, "net/snmp6", 1024 * 1024); defer unsafe { alloc.free(raw); } return try parseSnmp6(alloc, raw); }

    pub fn fd(alloc: std.mem.Allocator): ![]FDInfo {
        if (builtin.os.tag != .linux) return ProcError.NotSupported;
        const dir_path = try _.subPath(alloc, "fd"); defer unsafe { alloc.free(dir_path); }
        if (dir_path.len >= 512) return ProcError.InvalidFormat;
        let zbuf: [513]u8 = undefined;
        @memcpy(zbuf[0..dir_path.len], dir_path); zbuf[dir_path.len] = 0;
        const dir = std.c.opendir(zbuf[0..dir_path.len :0].ptr) ?? return ProcError.NotFound;
        defer * = std.c.closedir(dir);
        let list: std.ArrayList(FDInfo) = .empty;
        errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
        while (entry := std.c.readdir(dir)) {
            let nlen: usize = 0;
            while (nlen < 256 && entry.name[nlen] != 0) : (nlen += 1) {}
            const name = entry.name[0..nlen];
            if (!isAllDigits(name)) continue;
            const fd_num = parseDecI32(name) catch continue;
            const fpath = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ dir_path, name }); defer unsafe { alloc.free(fpath); }
            const target_raw = readProcLink(alloc, fpath) catch continue; defer unsafe { alloc.free(target_raw); }
            try list.append(alloc, FDInfo { fd: fd_num, mode: 0o600, target: try FDTarget.parse(alloc, target_raw) });
        }
        return try list.toOwnedSlice(alloc);
    }

    pub fn namespaces(alloc: std.mem.Allocator): ![]Namespace {
        if (builtin.os.tag != .linux) return ProcError.NotSupported;
        const dir_path = try _.subPath(alloc, "ns"); defer unsafe { alloc.free(dir_path); }
        if (dir_path.len >= 512) return ProcError.InvalidFormat;
        let zbuf: [513]u8 = undefined;
        @memcpy(zbuf[0..dir_path.len], dir_path); zbuf[dir_path.len] = 0;
        const dir = std.c.opendir(zbuf[0..dir_path.len :0].ptr) ?? return ProcError.NotFound;
        defer * = std.c.closedir(dir);
        let list: std.ArrayList(Namespace) = .empty;
        errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
        while (entry := std.c.readdir(dir)) {
            let nlen: usize = 0;
            while (nlen < 256 && entry.name[nlen] != 0) : (nlen += 1) {}
            const name = entry.name[0..nlen];
            if (nlen == 0 || bytesEq(name, ".") || bytesEq(name, "..")) continue;
            const npath = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ dir_path, name }); errdefer unsafe { alloc.free(npath); }
            const link_raw = readProcLink(alloc, npath) catch { unsafe { alloc.free(npath); } continue; };
            defer { unsafe { alloc.free(link_raw); } }
            let id_val: u64 = 0;
            if (lb := findByteInBytes(link_raw, '[', 0)) {
                if (rb := findByteInBytes(link_raw, ']', lb + 1)) { id_val = parseDecU64(link_raw[lb + 1 .. rb]) catch 0; }
            }
            const t_o = try unsafe { alloc.dupe(u8, name) }; errdefer unsafe { alloc.free(t_o); }
            try list.append(alloc, Namespace { ns_type: t_o, path: npath, identifier: id_val });
        }
        return try list.toOwnedSlice(alloc);
    }

    pub fn tasks(alloc: std.mem.Allocator): ![]ProcTask {
        if (builtin.os.tag != .linux) return ProcError.NotSupported;
        const dir_path = try _.subPath(alloc, "task"); defer unsafe { alloc.free(dir_path); }
        if (dir_path.len >= 512) return ProcError.InvalidFormat;
        let zbuf: [513]u8 = undefined;
        @memcpy(zbuf[0..dir_path.len], dir_path); zbuf[dir_path.len] = 0;
        const dir = std.c.opendir(zbuf[0..dir_path.len :0].ptr) ?? return ProcError.NotFound;
        defer * = std.c.closedir(dir);
        let list: std.ArrayList(ProcTask) = .empty;
        errdefer { for (t of list.items) t.deinit(alloc); list.deinit(alloc); }
        while (entry := std.c.readdir(dir)) {
            let nlen: usize = 0;
            while (nlen < 256 && entry.name[nlen] != 0) : (nlen += 1) {}
            const name = entry.name[0..nlen];
            if (!isAllDigits(name)) continue;
            const tid = parseDecI32(name) catch continue;
            try list.append(alloc, ProcTask { pid: _.pid, tid: tid, root: try std.fmt.allocPrint(alloc, "{s}/{s}", .{ dir_path, name }) });
        }
        return try list.toOwnedSlice(alloc);
    }
}

pub fn allProcessesWithRoot(alloc: std.mem.Allocator, proc_root: []const u8): ![]Process {
    if (builtin.os.tag != .linux) return ProcError.NotSupported;
    if (proc_root.len == 0 || proc_root.len >= 512) return ProcError.InvalidFormat;
    let zbuf: [513]u8 = undefined;
    @memcpy(zbuf[0..proc_root.len], proc_root); zbuf[proc_root.len] = 0;
    const dir = std.c.opendir(zbuf[0..proc_root.len :0].ptr) ?? return ProcError.NotFound;
    defer * = std.c.closedir(dir);
    let list: std.ArrayList(Process) = .empty;
    errdefer { for (p of list.items) p.deinit(alloc); list.deinit(alloc); }
    while (entry := std.c.readdir(dir)) {
        let nlen: usize = 0;
        while (nlen < 256 && entry.name[nlen] != 0) : (nlen += 1) {}
        const name = entry.name[0..nlen];
        if (!isAllDigits(name)) continue;
        const pid = parseDecI32(name) catch continue;
        try list.append(alloc, try Process.newWithRoot(alloc, proc_root, pid));
    }
    return try list.toOwnedSlice(alloc);
}

pub fn allProcesses(alloc: std.mem.Allocator): ![]Process {
    return try allProcessesWithRoot(alloc, "/proc");
}
