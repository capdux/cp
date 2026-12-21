// /proc/sys/* subsystem: kernel, vm, fs (binfmt_misc, epoll, dentry-state, file-nr), keys, random.
// Port of crates.io/procfs@0.18.0 src/sys/{mod,vm,kernel/*,fs/*}.rs.

const std = @import("std");
import { isDigit } from "cap:ascii";
import { bytesEq, findByteInBytes } from "cap:bin";
import {
    ProcError, writeProcFile, readProcString, readProcU64, readProcI32, readProcU32, readProcU16,
    trimAscii, stripPrefix, parseDecU64, parseDecU32, parseDecU16, hexToBytes, nextToken, nextLine,
} from "./error.cp";

pub const THREADS_MIN: u32 = 20;
pub const THREADS_MAX: u32 = 0x3fff_ffff;

/// Linux kernel version (`major.minor.patch`) parsed from `/proc/sys/kernel/osrelease`.
pub struct KernelVersion {
    major: u8,
    minor: u8,
    patch: u16,

    pub static fn init(major: u8, minor: u8, patch: u16): KernelVersion {
        return KernelVersion { major: major, minor: minor, patch: patch };
    }

    pub static fn current(alloc: std.mem.Allocator): !KernelVersion {
        const s = try readProcString(alloc, "/proc/sys/kernel/osrelease");
        defer { unsafe { alloc.free(s); } }
        return try KernelVersion.parse(s);
    }

    pub static fn parse(s: []const u8): !KernelVersion {
        const trimmed = trimAscii(s);
        let prefix_end: usize = trimmed.len;
        let i: usize = 0;
        while (i < trimmed.len) : (i += 1) {
            if (trimmed[i] != '.' && !isDigit(trimmed[i])) { prefix_end = i; break; }
        }
        const core = trimmed[0..prefix_end];
        const dot1 = findByteInBytes(core, '.', 0) ?? return ProcError.ParseError;
        const dot2 = findByteInBytes(core, '.', dot1 + 1) ?? return ProcError.ParseError;
        const maj_v = try parseDecU64(core[0..dot1]);
        const min_v = try parseDecU64(core[dot1 + 1..dot2]);
        const pat_s = if (dot3 := findByteInBytes(core, '.', dot2 + 1)) core[dot2 + 1..dot3] else core[dot2 + 1..core.len];
        const pat_v = try parseDecU64(pat_s);
        if (maj_v > 255 || min_v > 255 || pat_v > 65535) return ProcError.ParseError;
        return KernelVersion { major: @as(u8, @intCast(maj_v)), minor: @as(u8, @intCast(min_v)), patch: @as(u16, @intCast(pat_v)) };
    }

    pub fn toU32(): u32 { return (@as(u32, _.major) << 24) | (@as(u32, _.minor) << 16) | @as(u32, _.patch); }
    pub static fn fromU32(val: u32): KernelVersion {
        return KernelVersion { major: @as(u8, @intCast((val >> 24) & 0xFF)), minor: @as(u8, @intCast((val >> 16) & 0xFF)), patch: @as(u16, @intCast(val & 0xFFFF)) };
    }
    pub fn compare(other: KernelVersion): i8 {
        if (_.major != other.major) return if (_.major < other.major) -1 else 1;
        if (_.minor != other.minor) return if (_.minor < other.minor) -1 else 1;
        if (_.patch != other.patch) return if (_.patch < other.patch) -1 else 1;
        return 0;
    }
    pub fn eql(other: KernelVersion): bool { return _.major == other.major && _.minor == other.minor && _.patch == other.patch; }
}

/// Kernel OS type from `/proc/sys/kernel/ostype` (typically `"Linux"`).
pub struct KernelType {
    sysname: []u8,
    pub static fn current(alloc: std.mem.Allocator): !KernelType { return KernelType { sysname: try readProcString(alloc, "/proc/sys/kernel/ostype") }; }
    pub static fn parse(alloc: std.mem.Allocator, s: []const u8): !KernelType { return KernelType { sysname: try unsafe { alloc.dupe(u8, trimAscii(s)) } }; }
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.sysname); } }
}

/// Kernel build information parsed from `/proc/sys/kernel/version`.
pub struct KernelBuildInfo {
    version: []u8,
    flags: [][]u8,
    extra: []u8,

    pub static fn current(alloc: std.mem.Allocator): !KernelBuildInfo {
        const raw = try readProcString(alloc, "/proc/sys/kernel/version");
        defer { unsafe { alloc.free(raw); } }
        return try KernelBuildInfo.parse(alloc, raw);
    }

    pub static fn parse(alloc: std.mem.Allocator, s: []const u8): !KernelBuildInfo {
        const trimmed = trimAscii(s);
        let cursor: usize = 0;
        const first = nextToken(trimmed, &cursor) ?? return ProcError.ParseError;
        const ver_part = stripPrefix(first, "#") ?? return ProcError.ParseError;
        const version_owned = try unsafe { alloc.dupe(u8, ver_part) };
        errdefer { unsafe { alloc.free(version_owned); } }
        let flags_list: std.ArrayList([]u8) = .empty;
        errdefer { for (f of flags_list.items) unsafe { alloc.free(f); } flags_list.deinit(alloc); }

        let extra_start: usize = trimmed.len;
        while (true) {
            let saved = cursor;
            const tok = nextToken(trimmed, &cursor) ?? break;
            let all_upper = tok.len > 0;
            for (i of 0..tok.len) { if (!(tok[i] >= 'A' && tok[i] <= 'Z')) { all_upper = false; break; } }
            if (all_upper) {
                try flags_list.append(alloc, try unsafe { alloc.dupe(u8, tok) });
            } else {
                while (saved < trimmed.len && (trimmed[saved] == ' ' || trimmed[saved] == '\t')) : (saved += 1) {}
                extra_start = saved;
                break;
            }
        }
        const extra_owned = try unsafe { alloc.dupe(u8, if (extra_start < trimmed.len) trimAscii(trimmed[extra_start..trimmed.len]) else "") };
        errdefer { unsafe { alloc.free(extra_owned); } }
        return KernelBuildInfo { version: version_owned, flags: try flags_list.toOwnedSlice(alloc), extra: extra_owned };
    }

    pub fn hasFlag(flag: []const u8): bool {
        for (f of _.flags) { if (bytesEq(f, flag)) return true; }
        return false;
    }
    pub fn smp(): bool { return _.hasFlag("SMP"); }
    pub fn preempt(): bool { return _.hasFlag("PREEMPT"); }
    pub fn preemptrt(): bool { return _.hasFlag("PREEMPTRT"); }
    pub fn versionNumber(): !u32 {
        let end: usize = 0;
        while (end < _.version.len && isDigit(_.version[end])) : (end += 1) {}
        if (end == 0) return ProcError.ParseError;
        return try parseDecU32(_.version[0..end]);
    }
    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.version); }
        for (f of _.flags) unsafe { alloc.free(f); }
        unsafe { alloc.free(_.flags); }
        unsafe { alloc.free(_.extra); }
    }
}

/// System V semaphore limits parsed from `/proc/sys/kernel/sem`.
pub struct SemaphoreLimits {
    semmsl: u64,
    semmns: u64,
    semopm: u64,
    semmni: u64,

    pub static fn current(alloc: std.mem.Allocator): !SemaphoreLimits {
        const raw = try readProcString(alloc, "/proc/sys/kernel/sem");
        defer { unsafe { alloc.free(raw); } }
        return try SemaphoreLimits.parse(raw);
    }
    pub static fn parse(s: []const u8): !SemaphoreLimits {
        let c: usize = 0;
        return SemaphoreLimits {
            semmsl: try parseDecU64(nextToken(s, &c) ?? return ProcError.ParseError),
            semmns: try parseDecU64(nextToken(s, &c) ?? return ProcError.ParseError),
            semopm: try parseDecU64(nextToken(s, &c) ?? return ProcError.ParseError),
            semmni: try parseDecU64(nextToken(s, &c) ?? return ProcError.ParseError),
        };
    }
    pub fn eql(other: SemaphoreLimits): bool {
        return _.semmsl == other.semmsl && _.semmns == other.semmns && _.semopm == other.semopm && _.semmni == other.semmni;
    }
}

pub const SYSRQ_ENABLE_CONTROL_LOG_LEVEL: u16 = 2;
pub const SYSRQ_ENABLE_CONTROL_KEYBOARD: u16 = 4;
pub const SYSRQ_ENABLE_DEBUGGING_DUMPS: u16 = 8;
pub const SYSRQ_ENABLE_SYNC_COMMAND: u16 = 16;
pub const SYSRQ_ENABLE_REMOUNT_READ_ONLY: u16 = 32;
pub const SYSRQ_ENABLE_SIGNALING_PROCESSES: u16 = 64;
pub const SYSRQ_ALLOW_REBOOT_POWEROFF: u16 = 128;
pub const SYSRQ_ALLOW_NICING_REAL_TIME_TASKS: u16 = 256;
pub const SYSRQ_ALL_MASK: u16 = 2 | 4 | 8 | 16 | 32 | 64 | 128 | 256;

pub union(enum) SysRq {
    Disable,
    Enable,
    AllowedFunctions: u16,

    pub fn toNumber(): u16 {
        return switch (_) { .Disable => 0, .Enable => 1, .AllowedFunctions => |bits| bits };
    }
    pub static fn parse(s: []const u8): !SysRq {
        const val = try parseDecU16(s);
        if (val == 0) return .Disable;
        if (val == 1) return .Enable;
        if ((val & ~SYSRQ_ALL_MASK) != 0) return ProcError.ParseError;
        return SysRq { .AllowedFunctions = val };
    }
}

pub fn pidMax(alloc: std.mem.Allocator): !i32 { return try readProcI32(alloc, "/proc/sys/kernel/pid_max"); }
pub fn threadsMax(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/kernel/threads-max"); }
pub fn shmall(alloc: std.mem.Allocator): !u64 { return try readProcU64(alloc, "/proc/sys/kernel/shmall"); }
pub fn shmmax(alloc: std.mem.Allocator): !u64 { return try readProcU64(alloc, "/proc/sys/kernel/shmmax"); }
pub fn shmmni(alloc: std.mem.Allocator): !u64 { return try readProcU64(alloc, "/proc/sys/kernel/shmmni"); }
pub fn hostname(alloc: std.mem.Allocator): ![]u8 { return try readProcString(alloc, "/proc/sys/kernel/hostname"); }
pub fn osrelease(alloc: std.mem.Allocator): ![]u8 { return try readProcString(alloc, "/proc/sys/kernel/osrelease"); }
pub fn corePattern(alloc: std.mem.Allocator): ![]u8 { return try readProcString(alloc, "/proc/sys/kernel/core_pattern"); }
pub fn tainted(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/kernel/tainted"); }
pub fn sysrq(alloc: std.mem.Allocator): !SysRq {
    const s = try readProcString(alloc, "/proc/sys/kernel/sysrq");
    defer { unsafe { alloc.free(s); } }
    return try SysRq.parse(s);
}

// /proc/sys/kernel/keys/* & /proc/sys/kernel/random/*
pub fn keysGcDelay(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/kernel/keys/gc_delay"); }
pub fn keysPersistentKeyringExpiry(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/kernel/keys/persistent_keyring_expiry"); }
pub fn keysMaxbytes(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/kernel/keys/maxbytes"); }
pub fn keysMaxkeys(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/kernel/keys/maxkeys"); }
pub fn keysRootMaxbytes(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/kernel/keys/root_maxbytes"); }
pub fn keysRootMaxkeys(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/kernel/keys/root_maxkeys"); }
pub fn randomEntropyAvail(alloc: std.mem.Allocator): !u16 { return try readProcU16(alloc, "/proc/sys/kernel/random/entropy_avail"); }
pub fn randomPoolsize(alloc: std.mem.Allocator): !u16 { return try readProcU16(alloc, "/proc/sys/kernel/random/poolsize"); }
pub fn randomReadWakeupThreshold(alloc: std.mem.Allocator): !u32 {
    return readProcU32(alloc, "/proc/sys/kernel/random/read_wakeup_threshold") catch |e| {
        if (e == ProcError.NotFound) return try readProcU32(alloc, "/proc/sys/kernel/random/write_wakeup_threshold");
        return e;
    };
}
pub fn randomUuid(alloc: std.mem.Allocator): ![]u8 { return try readProcString(alloc, "/proc/sys/kernel/random/uuid"); }
pub fn randomBootId(alloc: std.mem.Allocator): ![]u8 { return try readProcString(alloc, "/proc/sys/kernel/random/boot_id"); }

// /proc/sys/vm/*
pub enum DropCache {
    Default = 0, PageCache = 1, Inodes = 2, All = 3, Disable = 4,
    pub static fn parse(s: []const u8): !DropCache {
        return switch (try parseDecU64(s)) {
            0 => .Default, 1 => .PageCache, 2 => .Inodes, 3 => .All, 4 => .Disable,
            else => ProcError.ParseError,
        };
    }
    pub fn toU8(): u8 { return @intFromEnum(_); }
}

pub fn vmAdminReserveKbytes(alloc: std.mem.Allocator): !u64 { return try readProcU64(alloc, "/proc/sys/vm/admin_reserve_kbytes"); }
pub fn vmMaxMapCount(alloc: std.mem.Allocator): !u64 { return try readProcU64(alloc, "/proc/sys/vm/max_map_count"); }
pub fn vmSwappiness(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/vm/swappiness"); }
pub fn vmOvercommitMemory(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/vm/overcommit_memory"); }
pub fn vmDirtyRatio(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/vm/dirty_ratio"); }
pub fn vmDirtyBackgroundRatio(alloc: std.mem.Allocator): !u32 { return try readProcU32(alloc, "/proc/sys/vm/dirty_background_ratio"); }
pub fn vmDropCaches(drop: DropCache): !void {
    const ch: [1]u8 = [ @as(u8, '0') + drop.toU8() ];
    try writeProcFile("/proc/sys/vm/drop_caches", &ch);
}

// /proc/sys/fs/*
pub struct DEntryState {
    nr_dentry: u32,
    nr_unused: u32,
    age_limit_secs: u64,
    want_pages: bool,

    pub static fn current(alloc: std.mem.Allocator): !DEntryState {
        const raw = try readProcString(alloc, "/proc/sys/fs/dentry-state");
        defer { unsafe { alloc.free(raw); } }
        return try DEntryState.parse(raw);
    }
    pub static fn parse(s: []const u8): !DEntryState {
        let c: usize = 0;
        const nr_d = try parseDecU32(nextToken(s, &c) ?? return ProcError.ParseError);
        const nr_u = try parseDecU32(nextToken(s, &c) ?? return ProcError.ParseError);
        const age = try parseDecU64(nextToken(s, &c) ?? return ProcError.ParseError);
        const want = try parseDecU32(nextToken(s, &c) ?? return ProcError.ParseError);
        return DEntryState { nr_dentry: nr_d, nr_unused: nr_u, age_limit_secs: age, want_pages: want != 0 };
    }
}

pub struct FileState {
    allocated: u64,
    free: u64,
    max: u64,

    pub static fn current(alloc: std.mem.Allocator): !FileState {
        const raw = try readProcString(alloc, "/proc/sys/fs/file-nr");
        defer { unsafe { alloc.free(raw); } }
        return try FileState.parse(raw);
    }
    pub static fn parse(s: []const u8): !FileState {
        let c: usize = 0;
        return FileState {
            allocated: try parseDecU64(nextToken(s, &c) ?? return ProcError.ParseError),
            free: try parseDecU64(nextToken(s, &c) ?? return ProcError.ParseError),
            max: try parseDecU64(nextToken(s, &c) ?? return ProcError.ParseError),
        };
    }
}

pub fn fsFileMax(alloc: std.mem.Allocator): !u64 { return try readProcU64(alloc, "/proc/sys/fs/file-max"); }
pub fn fsEpollMaxUserWatches(alloc: std.mem.Allocator): !u64 { return try readProcU64(alloc, "/proc/sys/fs/epoll/max_user_watches"); }
pub fn fsPipeMaxSize(alloc: std.mem.Allocator): !u64 { return try readProcU64(alloc, "/proc/sys/fs/pipe-max-size"); }
pub fn fsProtectedHardlinks(alloc: std.mem.Allocator): !bool { return (try readProcU32(alloc, "/proc/sys/fs/protected_hardlinks")) != 0; }
pub fn fsProtectedSymlinks(alloc: std.mem.Allocator): !bool { return (try readProcU32(alloc, "/proc/sys/fs/protected_symlinks")) != 0; }
pub fn fsInotifyMaxUserWatches(alloc: std.mem.Allocator): !u64 { return try readProcU64(alloc, "/proc/sys/fs/inotify/max_user_watches"); }

pub const BINFMT_FLAG_P: u8 = 0x01;
pub const BINFMT_FLAG_O: u8 = 0x02;
pub const BINFMT_FLAG_C: u8 = 0x04;
pub const BINFMT_FLAG_F: u8 = 0x08;

pub fn parseBinFmtFlags(s: []const u8): u8 {
    let bits: u8 = 0;
    for (i of 0..s.len) {
        switch (s[i]) {
            'P' => bits |= BINFMT_FLAG_P, 'O' => bits |= BINFMT_FLAG_O,
            'C' => bits |= BINFMT_FLAG_C, 'F' => bits |= BINFMT_FLAG_F,
            else => {},
        }
    }
    return bits;
}

pub struct BinFmtMagic { offset: u8, magic: []u8, mask: []u8 }

pub union(enum) BinFmtData {
    Extension: []u8,
    Magic: BinFmtMagic,
    pub fn deinit(alloc: std.mem.Allocator) {
        switch (_) {
            .Extension => |ext| unsafe { alloc.free(ext) },
            .Magic => |m| { unsafe { alloc.free(m.magic); } unsafe { alloc.free(m.mask); } },
        }
    }
}

pub struct BinFmtEntry {
    name: []u8,
    enabled: bool,
    interpreter: []u8,
    flags: u8,
    data: BinFmtData,

    pub static fn parse(alloc: std.mem.Allocator, name: []const u8, content: []const u8): !BinFmtEntry {
        const name_owned = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(name_owned); } }
        let is_enabled = false;
        let interp: []u8 = try unsafe { alloc.dupe(u8, "") };
        errdefer { unsafe { alloc.free(interp); } }
        let ext_opt: ([]u8)? = null;
        errdefer if (e := ext_opt) unsafe { alloc.free(e); }
        let offset: u8 = 0;
        let magic_bytes: []u8 = try unsafe { alloc.alloc(u8, 0) };
        errdefer { unsafe { alloc.free(magic_bytes); } }
        let mask_bytes: []u8 = try unsafe { alloc.alloc(u8, 0) };
        errdefer { unsafe { alloc.free(mask_bytes); } }
        let flags: u8 = 0;

        let cursor: usize = 0;
        while (line := nextLine(content, &cursor)) {
            if (bytesEq(line, "enabled")) { is_enabled = true; }
            else if (stripped := stripPrefix(line, "interpreter ")) { unsafe { alloc.free(interp); } interp = try unsafe { alloc.dupe(u8, stripped) }; }
            else if (stripped := stripPrefix(line, "flags:")) { flags = parseBinFmtFlags(stripped); }
            else if (stripped := stripPrefix(line, "extension .")) { if (old := ext_opt) unsafe { alloc.free(old); } ext_opt = try unsafe { alloc.dupe(u8, stripped) }; }
            else if (stripped := stripPrefix(line, "offset ")) {
                const off_v = try parseDecU64(stripped);
                if (off_v > 255) return ProcError.ParseError;
                offset = @as(u8, @intCast(off_v));
            } else if (stripped := stripPrefix(line, "magic ")) { unsafe { alloc.free(magic_bytes); } magic_bytes = try hexToBytes(alloc, stripped); }
            else if (stripped := stripPrefix(line, "mask ")) { unsafe { alloc.free(mask_bytes); } mask_bytes = try hexToBytes(alloc, stripped); }
        }
        if (ext := ext_opt) {
            unsafe { alloc.free(magic_bytes); } unsafe { alloc.free(mask_bytes); }
            return BinFmtEntry { name: name_owned, enabled: is_enabled, interpreter: interp, flags: flags, data: BinFmtData { .Extension = ext } };
        }
        if (magic_bytes.len > 0 && mask_bytes.len == 0) {
            unsafe { alloc.free(mask_bytes); }
            let filled = try unsafe { alloc.alloc(u8, magic_bytes.len) };
            for (i of 0..filled.len) { filled[i] = 0xFF; }
            mask_bytes = filled;
        }
        return BinFmtEntry { name: name_owned, enabled: is_enabled, interpreter: interp, flags: flags, data: BinFmtData { .Magic = BinFmtMagic { offset: offset, magic: magic_bytes, mask: mask_bytes } } };
    }

    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } unsafe { alloc.free(_.interpreter); } _.data.deinit(alloc); }
}

pub fn binfmtMiscEnabled(alloc: std.mem.Allocator): !bool {
    const s = try readProcString(alloc, "/proc/sys/fs/binfmt_misc/status");
    defer { unsafe { alloc.free(s); } }
    return bytesEq(s, "enabled");
}
