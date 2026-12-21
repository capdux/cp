// /proc/<pid>/{stat,status,statm,io,schedstat,syscall} parsers.
// Mirrors crates.io/procfs-core/src/process/{stat.rs,status.rs,schedstat.rs,syscall.rs,mod.rs}.

const std = @import("std");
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
    parseHexU64,
} from "./error.cp";

// ============================================================================
// ProcState & StatFlags
// ============================================================================

/// Process execution state character from `/proc/<pid>/stat` and `/proc/<pid>/status`.
pub enum ProcState: u8 {
    running = 'R',
    sleeping = 'S',
    waiting = 'D',
    zombie = 'Z',
    stopped = 'T',
    tracing = 't',
    dead = 'X',
    wakekill = 'K',
    waking = 'W',
    parked = 'P',
    idle = 'I',
    unknown = '?',

    pub static fn fromChar(c: u8): ProcState {
        return switch (c) {
            'R' => ProcState.running,
            'S' => ProcState.sleeping,
            'D' => ProcState.waiting,
            'Z' => ProcState.zombie,
            'T' => ProcState.stopped,
            't' => ProcState.tracing,
            'X', 'x' => ProcState.dead,
            'K' => ProcState.wakekill,
            'W' => ProcState.waking,
            'P' => ProcState.parked,
            'I' => ProcState.idle,
            else => ProcState.unknown,
        };
    }

    pub fn isAlive(): bool {
        return _ != ProcState.zombie and _ != ProcState.dead and _ != ProcState.unknown;
    }

    pub fn label(): []const u8 {
        return switch (_) {
            ProcState.running => "Running",
            ProcState.sleeping => "Sleeping",
            ProcState.waiting => "Waiting (uninterruptible)",
            ProcState.zombie => "Zombie",
            ProcState.stopped => "Stopped",
            ProcState.tracing => "Tracing stop",
            ProcState.dead => "Dead",
            ProcState.wakekill => "Wakekill",
            ProcState.waking => "Waking",
            ProcState.parked => "Parked",
            ProcState.idle => "Idle",
            ProcState.unknown => "Unknown",
        };
    }
}

/// Kernel PF_* task flags from `/proc/<pid>/stat` field 9 (`flags`).
pub struct StatFlags {
    bits: u32,

    pub const PF_IDLE: u32 = 0x00000002;
    pub const PF_EXITING: u32 = 0x00000004;
    pub const PF_VCPU: u32 = 0x00000010;
    pub const PF_WQ_WORKER: u32 = 0x00000020;
    pub const PF_FORKNOEXEC: u32 = 0x00000040;
    pub const PF_MCE_PROCESS: u32 = 0x00000080;
    pub const PF_SUPERPRIV: u32 = 0x00000100;
    pub const PF_DUMPCORE: u32 = 0x00000200;
    pub const PF_SIGNALED: u32 = 0x00000400;
    pub const PF_MEMALLOC: u32 = 0x00000800;
    pub const PF_NPROC_EXCEEDED: u32 = 0x00001000;
    pub const PF_USED_MATH: u32 = 0x00002000;
    pub const PF_NOFREEZE: u32 = 0x00008000;
    pub const PF_KSWAPD: u32 = 0x00020000;
    pub const PF_MEMALLOC_NOFS: u32 = 0x00040000;
    pub const PF_MEMALLOC_NOIO: u32 = 0x00080000;
    pub const PF_KTHREAD: u32 = 0x00200000;
    pub const PF_RANDOMIZE: u32 = 0x00400000;
    pub const PF_NO_SETAFFINITY: u32 = 0x04000000;
    pub const PF_MCE_EARLY: u32 = 0x08000000;
    pub const PF_SUSPEND_TASK: u32 = 0x80000000;

    pub static fn fromBits(raw: u32): StatFlags {
        return StatFlags { bits: raw };
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn isKthread(): bool {
        return _.contains(StatFlags.PF_KTHREAD);
    }
}

// ============================================================================
// Stat (/proc/<pid>/stat — all 52 Linux fields)
// ============================================================================

/// Complete process statistics parsed from `/proc/<pid>/stat`.
pub struct Stat {
    pid: i32,
    comm: []u8,
    state: ProcState,
    ppid: i32,
    pgrp: i32,
    session: i32,
    tty_nr: i32,
    tpgid: i32,
    flags: u32,
    minflt: u64,
    cminflt: u64,
    majflt: u64,
    cmajflt: u64,
    utime: u64,
    stime: u64,
    cutime: i64,
    cstime: i64,
    priority: i64,
    nice: i64,
    num_threads: i64,
    itrealvalue: i64,
    starttime: u64,
    vsize: u64,
    rss: u64,
    rsslim: u64,
    startcode: u64,
    endcode: u64,
    startstack: u64,
    kstkesp: u64,
    kstkeip: u64,
    signal: u64,
    blocked: u64,
    sigignore: u64,
    sigcatch: u64,
    wchan: u64,
    nswap: u64,
    cnswap: u64,
    exit_signal: i32?,
    processor: i32?,
    rt_priority: u32?,
    policy: u32?,
    delayacct_blkio_ticks: u64?,
    guest_time: u64?,
    cguest_time: i64?,
    start_data: u64?,
    end_data: u64?,
    start_brk: u64?,
    arg_start: u64?,
    arg_end: u64?,
    env_start: u64?,
    env_end: u64?,
    exit_code: i32?,

    /// Parse `/proc/<pid>/stat`, safely handling spaces and parentheses inside `(comm)`.
    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Stat {
        const trimmed = trimAscii(data);
        const open_paren = std.mem.indexOfScalar(u8, trimmed, '(') orelse return error.Incomplete;
        const close_paren = std.mem.lastIndexOfScalar(u8, trimmed, ')') orelse return error.Incomplete;
        if (close_paren <= open_paren) {
            return error.Incomplete;
        }

        const pid_val = try parseI32(trimmed[0..open_paren]);
        const comm_slice = trimmed[open_paren + 1..close_paren];
        const comm_copy = try unsafe { alloc.dupe(u8, comm_slice) };
        errdefer { unsafe { alloc.free(comm_copy); } }

        const after = if (close_paren + 1 < trimmed.len) trimmed[close_paren + 1..] else "";
        let sp = SplitWhitespace.init(after);

        const st_tok = sp.next() orelse return error.Incomplete;
        const state_val = if (st_tok.len > 0) ProcState.fromChar(st_tok[0]) else ProcState.unknown;

        const ppid = try parseI32(sp.next() orelse return error.Incomplete);
        const pgrp = try parseI32(sp.next() orelse return error.Incomplete);
        const session = try parseI32(sp.next() orelse return error.Incomplete);
        const tty_nr = try parseI32(sp.next() orelse return error.Incomplete);
        const tpgid = try parseI32(sp.next() orelse return error.Incomplete);
        const flags = try parseU32(sp.next() orelse return error.Incomplete);
        const minflt = try parseU64(sp.next() orelse return error.Incomplete);
        const cminflt = try parseU64(sp.next() orelse return error.Incomplete);
        const majflt = try parseU64(sp.next() orelse return error.Incomplete);
        const cmajflt = try parseU64(sp.next() orelse return error.Incomplete);
        const utime = try parseU64(sp.next() orelse return error.Incomplete);
        const stime = try parseU64(sp.next() orelse return error.Incomplete);
        const cutime = try parseI64(sp.next() orelse return error.Incomplete);
        const cstime = try parseI64(sp.next() orelse return error.Incomplete);
        const priority = try parseI64(sp.next() orelse return error.Incomplete);
        const nice = try parseI64(sp.next() orelse return error.Incomplete);
        const num_threads = try parseI64(sp.next() orelse return error.Incomplete);
        const itrealvalue = try parseI64(sp.next() orelse return error.Incomplete);
        const starttime = try parseU64(sp.next() orelse return error.Incomplete);
        const vsize = try parseU64(sp.next() orelse return error.Incomplete);
        const rss = try parseU64(sp.next() orelse return error.Incomplete);
        const rsslim = try parseU64(sp.next() orelse return error.Incomplete);
        const startcode = try parseU64(sp.next() orelse return error.Incomplete);
        const endcode = try parseU64(sp.next() orelse return error.Incomplete);
        const startstack = try parseU64(sp.next() orelse return error.Incomplete);
        const kstkesp = try parseU64(sp.next() orelse return error.Incomplete);
        const kstkeip = try parseU64(sp.next() orelse return error.Incomplete);
        const signal = try parseU64(sp.next() orelse return error.Incomplete);
        const blocked = try parseU64(sp.next() orelse return error.Incomplete);
        const sigignore = try parseU64(sp.next() orelse return error.Incomplete);
        const sigcatch = try parseU64(sp.next() orelse return error.Incomplete);
        const wchan = try parseU64(sp.next() orelse return error.Incomplete);
        const nswap = try parseU64(sp.next() orelse return error.Incomplete);
        const cnswap = try parseU64(sp.next() orelse return error.Incomplete);

        let exit_signal: i32? = null;
        let processor: i32? = null;
        let rt_priority: u32? = null;
        let policy: u32? = null;
        let delayacct_blkio_ticks: u64? = null;
        let guest_time: u64? = null;
        let cguest_time: i64? = null;
        let start_data: u64? = null;
        let end_data: u64? = null;
        let start_brk: u64? = null;
        let arg_start: u64? = null;
        let arg_end: u64? = null;
        let env_start: u64? = null;
        let env_end: u64? = null;
        let exit_code: i32? = null;

        if (t := sp.next()) { exit_signal = try parseI32(t); }
        if (t := sp.next()) { processor = try parseI32(t); }
        if (t := sp.next()) { rt_priority = try parseU32(t); }
        if (t := sp.next()) { policy = try parseU32(t); }
        if (t := sp.next()) { delayacct_blkio_ticks = try parseU64(t); }
        if (t := sp.next()) { guest_time = try parseU64(t); }
        if (t := sp.next()) { cguest_time = try parseI64(t); }
        if (t := sp.next()) { start_data = try parseU64(t); }
        if (t := sp.next()) { end_data = try parseU64(t); }
        if (t := sp.next()) { start_brk = try parseU64(t); }
        if (t := sp.next()) { arg_start = try parseU64(t); }
        if (t := sp.next()) { arg_end = try parseU64(t); }
        if (t := sp.next()) { env_start = try parseU64(t); }
        if (t := sp.next()) { env_end = try parseU64(t); }
        if (t := sp.next()) { exit_code = try parseI32(t); }

        return Stat {
            pid: pid_val,
            comm: comm_copy,
            state: state_val,
            ppid: ppid,
            pgrp: pgrp,
            session: session,
            tty_nr: tty_nr,
            tpgid: tpgid,
            flags: flags,
            minflt: minflt,
            cminflt: cminflt,
            majflt: majflt,
            cmajflt: cmajflt,
            utime: utime,
            stime: stime,
            cutime: cutime,
            cstime: cstime,
            priority: priority,
            nice: nice,
            num_threads: num_threads,
            itrealvalue: itrealvalue,
            starttime: starttime,
            vsize: vsize,
            rss: rss,
            rsslim: rsslim,
            startcode: startcode,
            endcode: endcode,
            startstack: startstack,
            kstkesp: kstkesp,
            kstkeip: kstkeip,
            signal: signal,
            blocked: blocked,
            sigignore: sigignore,
            sigcatch: sigcatch,
            wchan: wchan,
            nswap: nswap,
            cnswap: cnswap,
            exit_signal: exit_signal,
            processor: processor,
            rt_priority: rt_priority,
            policy: policy,
            delayacct_blkio_ticks: delayacct_blkio_ticks,
            guest_time: guest_time,
            cguest_time: cguest_time,
            start_data: start_data,
            end_data: end_data,
            start_brk: start_brk,
            arg_start: arg_start,
            arg_end: arg_end,
            env_start: env_start,
            env_end: env_end,
            exit_code: exit_code,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.comm.len > 0) {
            unsafe { alloc.free(_.comm); }
            _.comm = &.{};
        }
    }

    pub fn statFlags(): StatFlags {
        return StatFlags.fromBits(_.flags);
    }

    pub fn rssBytes(si: ExplicitSystemInfo): u64 {
        return si.pagesToBytes(_.rss);
    }

    pub fn totalCpuSeconds(si: ExplicitSystemInfo): f64 {
        return si.ticksToSeconds(_.utime + _.stime);
    }

    pub fn ttyMajor(): i32 {
        return (_.tty_nr >> 8) & 0xff;
    }

    pub fn ttyMinor(): i32 {
        return (_.tty_nr & 0xff) | ((_.tty_nr >> 12) & 0xfff00);
    }
}

// ============================================================================
// Status (/proc/<pid>/status)
// ============================================================================

/// Complete process status parsed from `/proc/<pid>/status`.
pub struct Status {
    name: []u8,
    umask: u32?,
    state: ProcState,
    tgid: i32,
    ngid: i32?,
    pid: i32,
    ppid: i32,
    tracerpid: i32,
    ruid: u32,
    euid: u32,
    suid: u32,
    fsuid: u32,
    rgid: u32,
    egid: u32,
    sgid: u32,
    fsgid: u32,
    fdsize: u32,
    groups: std.ArrayListUnmanaged(u32),
    vmpeak: u64?,
    vmsize: u64?,
    vmlck: u64?,
    vmpin: u64?,
    vmhwm: u64?,
    vmrss: u64?,
    rssanon: u64?,
    rssfile: u64?,
    rssshmem: u64?,
    vmdata: u64?,
    vmstk: u64?,
    vmexe: u64?,
    vmlib: u64?,
    vmpte: u64?,
    vmswap: u64?,
    hugetlbpages: u64?,
    coredumping: bool?,
    thp_enabled: bool?,
    threads: u64,
    sigq_cur: u64,
    sigq_max: u64,
    sigpnd: u64,
    shdpnd: u64,
    sigblk: u64,
    sigign: u64,
    sigcgt: u64,
    capinh: u64,
    capprm: u64,
    capeff: u64,
    capbnd: u64?,
    capamb: u64?,
    nonewprivs: u64?,
    seccomp: u32?,
    voluntary_ctxt_switches: u64?,
    nonvoluntary_ctxt_switches: u64?,

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Status {
        let st = Status {
            name: &.{},
            umask: null,
            state: ProcState.unknown,
            tgid: 0,
            ngid: null,
            pid: 0,
            ppid: 0,
            tracerpid: 0,
            ruid: 0, euid: 0, suid: 0, fsuid: 0,
            rgid: 0, egid: 0, sgid: 0, fsgid: 0,
            fdsize: 0,
            groups: std.ArrayListUnmanaged(u32).empty,
            vmpeak: null, vmsize: null, vmlck: null, vmpin: null,
            vmhwm: null, vmrss: null, rssanon: null, rssfile: null,
            rssshmem: null, vmdata: null, vmstk: null, vmexe: null,
            vmlib: null, vmpte: null, vmswap: null, hugetlbpages: null,
            coredumping: null, thp_enabled: null,
            threads: 0, sigq_cur: 0, sigq_max: 0,
            sigpnd: 0, shdpnd: 0, sigblk: 0, sigign: 0, sigcgt: 0,
            capinh: 0, capprm: 0, capeff: 0, capbnd: null, capamb: null,
            nonewprivs: null, seccomp: null,
            voluntary_ctxt_switches: null, nonvoluntary_ctxt_switches: null,
        };
        errdefer st.deinit(alloc);

        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            const pair = splitOnce(trimmed, ':') orelse continue;
            const k = trimAscii(pair.left);
            const v = trimAscii(pair.right);

            if (std.mem.eql(u8, k, "Name")) {
                if (st.name.len > 0) { unsafe { alloc.free(st.name); } }
                st.name = try unsafe { alloc.dupe(u8, v) };
            }
            if (std.mem.eql(u8, k, "Umask")) {
                st.umask = std.fmt.parseInt(u32, v, 8) catch null;
            }
            if (std.mem.eql(u8, k, "State")) {
                if (v.len > 0) { st.state = ProcState.fromChar(v[0]); }
            }
            if (std.mem.eql(u8, k, "Tgid")) {
                st.tgid = try parseI32(v);
            }
            if (std.mem.eql(u8, k, "Ngid")) {
                st.ngid = parseI32(v) catch null;
            }
            if (std.mem.eql(u8, k, "Pid")) {
                st.pid = try parseI32(v);
            }
            if (std.mem.eql(u8, k, "PPid")) {
                st.ppid = try parseI32(v);
            }
            if (std.mem.eql(u8, k, "TracerPid")) {
                st.tracerpid = try parseI32(v);
            }
            if (std.mem.eql(u8, k, "Uid")) {
                let sp = SplitWhitespace.init(v);
                if (t := sp.next()) { st.ruid = try parseU32(t); }
                if (t := sp.next()) { st.euid = try parseU32(t); }
                if (t := sp.next()) { st.suid = try parseU32(t); }
                if (t := sp.next()) { st.fsuid = try parseU32(t); }
            }
            if (std.mem.eql(u8, k, "Gid")) {
                let sp = SplitWhitespace.init(v);
                if (t := sp.next()) { st.rgid = try parseU32(t); }
                if (t := sp.next()) { st.egid = try parseU32(t); }
                if (t := sp.next()) { st.sgid = try parseU32(t); }
                if (t := sp.next()) { st.fsgid = try parseU32(t); }
            }
            if (std.mem.eql(u8, k, "FDSize")) {
                st.fdsize = try parseU32(v);
            }
            if (std.mem.eql(u8, k, "Groups")) {
                let sp = SplitWhitespace.init(v);
                while (t := sp.next()) {
                    try st.groups.append(alloc, try parseU32(t));
                }
            }
            if (std.mem.eql(u8, k, "VmPeak")) {
                st.vmpeak = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "VmSize")) {
                st.vmsize = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "VmLck")) {
                st.vmlck = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "VmPin")) {
                st.vmpin = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "VmHWM")) {
                st.vmhwm = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "VmRSS")) {
                st.vmrss = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "RssAnon")) {
                st.rssanon = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "RssFile")) {
                st.rssfile = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "RssShmem")) {
                st.rssshmem = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "VmData")) {
                st.vmdata = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "VmStk")) {
                st.vmstk = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "VmExe")) {
                st.vmexe = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "VmLib")) {
                st.vmlib = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "VmPTE")) {
                st.vmpte = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "VmSwap")) {
                st.vmswap = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "HugetlbPages")) {
                st.hugetlbpages = parseStatusKb(v);
            }
            if (std.mem.eql(u8, k, "CoreDumping")) {
                st.coredumping = std.mem.eql(u8, v, "1");
            }
            if (std.mem.eql(u8, k, "THP_enabled")) {
                st.thp_enabled = std.mem.eql(u8, v, "1");
            }
            if (std.mem.eql(u8, k, "Threads")) {
                st.threads = try parseU64(v);
            }
            if (std.mem.eql(u8, k, "SigQ")) {
                if (spq := splitOnce(v, '/')) {
                    st.sigq_cur = parseU64(spq.left) catch 0;
                    st.sigq_max = parseU64(spq.right) catch 0;
                }
            }
            if (std.mem.eql(u8, k, "SigPnd")) {
                st.sigpnd = parseHexU64(v) catch 0;
            }
            if (std.mem.eql(u8, k, "ShdPnd")) {
                st.shdpnd = parseHexU64(v) catch 0;
            }
            if (std.mem.eql(u8, k, "SigBlk")) {
                st.sigblk = parseHexU64(v) catch 0;
            }
            if (std.mem.eql(u8, k, "SigIgn")) {
                st.sigign = parseHexU64(v) catch 0;
            }
            if (std.mem.eql(u8, k, "SigCgt")) {
                st.sigcgt = parseHexU64(v) catch 0;
            }
            if (std.mem.eql(u8, k, "CapInh")) {
                st.capinh = parseHexU64(v) catch 0;
            }
            if (std.mem.eql(u8, k, "CapPrm")) {
                st.capprm = parseHexU64(v) catch 0;
            }
            if (std.mem.eql(u8, k, "CapEff")) {
                st.capeff = parseHexU64(v) catch 0;
            }
            if (std.mem.eql(u8, k, "CapBnd")) {
                st.capbnd = parseHexU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "CapAmb")) {
                st.capamb = parseHexU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "NoNewPrivs")) {
                st.nonewprivs = parseU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "Seccomp")) {
                st.seccomp = parseU32(v) catch null;
            }
            if (std.mem.eql(u8, k, "voluntary_ctxt_switches")) {
                st.voluntary_ctxt_switches = parseU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "nonvoluntary_ctxt_switches")) {
                st.nonvoluntary_ctxt_switches = parseU64(v) catch null;
            }
        }
        return st;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
        _.groups.deinit(alloc);
    }
}

fn parseStatusKb(v: []const u8): u64? {
    let sp = SplitWhitespace.init(v);
    const num_s = sp.next() orelse return null;
    return parseU64(num_s) catch null;
}

// ============================================================================
// Statm, Io, Schedstat, Syscall
// ============================================================================

/// Memory usage in pages from `/proc/<pid>/statm`.
pub struct Statm {
    size: u64,
    resident: u64,
    shared: u64,
    text: u64,
    lib: u64,
    data: u64,
    dt: u64,

    pub static fn parse(data: []const u8): !Statm {
        let sp = SplitWhitespace.init(data);
        return Statm {
            size: try parseU64(sp.next() orelse return error.Incomplete),
            resident: try parseU64(sp.next() orelse return error.Incomplete),
            shared: try parseU64(sp.next() orelse return error.Incomplete),
            text: try parseU64(sp.next() orelse return error.Incomplete),
            lib: try parseU64(sp.next() orelse return error.Incomplete),
            data: try parseU64(sp.next() orelse return error.Incomplete),
            dt: try parseU64(sp.next() orelse return error.Incomplete),
        };
    }
}

/// Process I/O accounting from `/proc/<pid>/io`.
pub struct ProcessIo {
    rchar: u64,
    wchar: u64,
    syscr: u64,
    syscw: u64,
    read_bytes: u64,
    write_bytes: u64,
    cancelled_write_bytes: u64,

    pub static fn parse(data: []const u8): !ProcessIo {
        let io_val = ProcessIo {
            rchar: 0, wchar: 0, syscr: 0, syscw: 0,
            read_bytes: 0, write_bytes: 0, cancelled_write_bytes: 0,
        };
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const pair = splitOnce(trimAscii(line), ':') orelse continue;
            const k = trimAscii(pair.left);
            const v = try parseU64(pair.right);
            if (std.mem.eql(u8, k, "rchar")) { io_val.rchar = v; }
            if (std.mem.eql(u8, k, "wchar")) { io_val.wchar = v; }
            if (std.mem.eql(u8, k, "syscr")) { io_val.syscr = v; }
            if (std.mem.eql(u8, k, "syscw")) { io_val.syscw = v; }
            if (std.mem.eql(u8, k, "read_bytes")) { io_val.read_bytes = v; }
            if (std.mem.eql(u8, k, "write_bytes")) { io_val.write_bytes = v; }
            if (std.mem.eql(u8, k, "cancelled_write_bytes")) { io_val.cancelled_write_bytes = v; }
        }
        return io_val;
    }
}

/// Process scheduler statistics from `/proc/<pid>/schedstat`.
pub struct Schedstat {
    sum_exec_runtime: u64,
    run_delay: u64,
    pcount: u64,

    pub static fn parse(data: []const u8): !Schedstat {
        let sp = SplitWhitespace.init(data);
        return Schedstat {
            sum_exec_runtime: try parseU64(sp.next() orelse return error.Incomplete),
            run_delay: try parseU64(sp.next() orelse return error.Incomplete),
            pcount: try parseU64(sp.next() orelse return error.Incomplete),
        };
    }
}

/// Currently executing system call from `/proc/<pid>/syscall`.
pub enum SyscallKind: u8 {
    running,
    blocked,
    syscall_active,
}

pub struct Syscall {
    kind: SyscallKind,
    syscall_number: i64,
    args: [6]u64,
    stack_pointer: u64,
    instruction_pointer: u64,

    pub static fn parse(data: []const u8): !Syscall {
        const trimmed = trimAscii(data);
        if (std.mem.eql(u8, trimmed, "running")) {
            return Syscall {
                kind: SyscallKind.running,
                syscall_number: -1,
                args: [0, 0, 0, 0, 0, 0],
                stack_pointer: 0,
                instruction_pointer: 0,
            };
        }
        let sp = SplitWhitespace.init(trimmed);
        const nr = try parseI64(sp.next() orelse return error.Incomplete);
        if (nr == -1) {
            const sp_val = parseHexU64(sp.next() orelse "0") catch 0;
            const ip_val = parseHexU64(sp.next() orelse "0") catch 0;
            return Syscall {
                kind: SyscallKind.blocked,
                syscall_number: -1,
                args: [0, 0, 0, 0, 0, 0],
                stack_pointer: sp_val,
                instruction_pointer: ip_val,
            };
        }
        let a: [6]u64 = [0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 6) {
            a[i] = try parseHexU64(sp.next() orelse return error.Incomplete);
            i += 1;
        }
        const sp_val = try parseHexU64(sp.next() orelse return error.Incomplete);
        const ip_val = try parseHexU64(sp.next() orelse return error.Incomplete);
        return Syscall {
            kind: SyscallKind.syscall_active,
            syscall_number: nr,
            args: a,
            stack_pointer: sp_val,
            instruction_pointer: ip_val,
        };
    }
}
