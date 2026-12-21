// Mounts, partitions, diskstats, devices, file locks, and SysV IPC shared memory.
// Mirrors crates.io/procfs-core/src/mounts.rs, partitions.rs, diskstats.rs, devices.rs, locks.rs, sysvipc_shm.rs.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { startsWith } from "cap:ascii";
import {
    LineIter,
    SplitWhitespace,
    trimAscii,
    splitOnce,
    parseU64,
    parseI64,
    parseU32,
    parseI32,
    parseHexU64,
    unescapeOctalPath,
} from "./error.cp";

// ============================================================================
// MountEntry & Mounts (/proc/mounts)
// ============================================================================

/// A mount table entry from `/proc/mounts`.
pub struct MountEntry {
    fs_spec: []u8,
    fs_file: []u8,
    fs_vfstype: []u8,
    fs_mntops: std.ArrayListUnmanaged([]u8),
    fs_freq: u8,
    fs_passno: u8,

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !MountEntry {
        let sp = SplitWhitespace.init(line);
        const spec_s = sp.next() orelse return error.Incomplete;
        const file_s = sp.next() orelse return error.Incomplete;
        const type_s = sp.next() orelse return error.Incomplete;
        const opts_s = sp.next() orelse return error.Incomplete;
        const freq_s = sp.next() orelse return error.Incomplete;
        const pass_s = sp.next() orelse return error.Incomplete;

        const spec_c = try unescapeOctalPath(alloc, spec_s);
        errdefer { unsafe { alloc.free(spec_c); } }
        const file_c = try unescapeOctalPath(alloc, file_s);
        errdefer { unsafe { alloc.free(file_c); } }
        const type_c = try unsafe { alloc.dupe(u8, type_s) };
        errdefer { unsafe { alloc.free(type_c); } }

        let opts = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (o of opts.items) { unsafe { alloc.free(o); } }
            opts.deinit();
        }
        let start: usize = 0;
        while (start < opts_s.len) {
            let end = start;
            while (end < opts_s.len and opts_s[end] != ',') { end += 1; }
            if (end > start) {
                try opts.push(try unsafe { alloc.dupe(u8, opts_s[start..end]) });
            }
            start = if (end < opts_s.len) end + 1 else opts_s.len;
        }

        return MountEntry {
            fs_spec: spec_c,
            fs_file: file_c,
            fs_vfstype: type_c,
            fs_mntops: opts,
            fs_freq: @intCast(try parseU32(freq_s)),
            fs_passno: @intCast(try parseU32(pass_s)),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.fs_spec.len > 0) { unsafe { alloc.free(_.fs_spec); } _.fs_spec = &.{}; }
        if (_.fs_file.len > 0) { unsafe { alloc.free(_.fs_file); } _.fs_file = &.{}; }
        if (_.fs_vfstype.len > 0) { unsafe { alloc.free(_.fs_vfstype); } _.fs_vfstype = &.{}; }
        for (o of _.fs_mntops.items) { unsafe { alloc.free(o); } }
        _.fs_mntops.deinit(alloc);
    }

    pub fn hasOption(opt: []const u8): bool {
        for (o of _.fs_mntops.items) {
            if (std.mem.eql(u8, o, opt)) { return true; }
        }
        return false;
    }
}

pub struct Mounts {
    entries: std.ArrayListUnmanaged(MountEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Mounts {
        let out = Mounts { entries: std.ArrayListUnmanaged(MountEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0 or trimmed[0] == '#') { continue; }
            try out.entries.append(alloc, try MountEntry.parseLine(alloc, trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) { e.deinit(alloc); }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize { return _.entries.items.len; }
}

// ============================================================================
// PartitionEntry & Partitions (/proc/partitions)
// ============================================================================

/// A partition entry from `/proc/partitions`.
pub struct PartitionEntry {
    major: u16,
    minor: u16,
    blocks: u64,
    name: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
    }
}

pub struct Partitions {
    entries: std.ArrayListUnmanaged(PartitionEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Partitions {
        let out = Partitions { entries: std.ArrayListUnmanaged(PartitionEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0 or startsWith(trimmed, "major")) { continue; }
            let sp = SplitWhitespace.init(trimmed);
            const maj_s = sp.next() orelse continue;
            const min_s = sp.next() orelse return error.Incomplete;
            const blk_s = sp.next() orelse return error.Incomplete;
            const name_s = sp.next() orelse return error.Incomplete;
            try out.entries.append(alloc, PartitionEntry {
                major: @intCast(try parseU32(maj_s)),
                minor: @intCast(try parseU32(min_s)),
                blocks: try parseU64(blk_s),
                name: try unsafe { alloc.dupe(u8, name_s) },
            });
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) { e.deinit(alloc); }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize { return _.entries.items.len; }
}

// ============================================================================
// DiskStat & DiskStats (/proc/diskstats)
// ============================================================================

/// Disk I/O statistics from `/proc/diskstats` (supports Linux 4.18+ and 5.5+ fields).
pub struct DiskStat {
    major: i32,
    minor: i32,
    name: []u8,
    reads: u64,
    merged: u64,
    sectors_read: u64,
    time_reading: u64,
    writes: u64,
    writes_merged: u64,
    sectors_written: u64,
    time_writing: u64,
    in_progress: u64,
    time_in_progress: u64,
    weighted_time_in_progress: u64,
    discards: u64?,
    discards_merged: u64?,
    sectors_discarded: u64?,
    time_discarding: u64?,
    flushes: u64?,
    time_flushing: u64?,

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !DiskStat {
        let sp = SplitWhitespace.init(line);
        const maj = try parseI32(sp.next() orelse return error.Incomplete);
        const min = try parseI32(sp.next() orelse return error.Incomplete);
        const name_s = sp.next() orelse return error.Incomplete;
        const reads = try parseU64(sp.next() orelse return error.Incomplete);
        const merged = try parseU64(sp.next() orelse return error.Incomplete);
        const sec_r = try parseU64(sp.next() orelse return error.Incomplete);
        const time_r = try parseU64(sp.next() orelse return error.Incomplete);
        const writes = try parseU64(sp.next() orelse return error.Incomplete);
        const w_merged = try parseU64(sp.next() orelse return error.Incomplete);
        const sec_w = try parseU64(sp.next() orelse return error.Incomplete);
        const time_w = try parseU64(sp.next() orelse return error.Incomplete);
        const in_prog = try parseU64(sp.next() orelse return error.Incomplete);
        const t_in_prog = try parseU64(sp.next() orelse return error.Incomplete);
        const wt_in_prog = try parseU64(sp.next() orelse return error.Incomplete);

        let discards: u64? = null;
        let discards_merged: u64? = null;
        let sectors_discarded: u64? = null;
        let time_discarding: u64? = null;
        let flushes: u64? = null;
        let time_flushing: u64? = null;

        if (t := sp.next()) { discards = try parseU64(t); }
        if (t := sp.next()) { discards_merged = try parseU64(t); }
        if (t := sp.next()) { sectors_discarded = try parseU64(t); }
        if (t := sp.next()) { time_discarding = try parseU64(t); }
        if (t := sp.next()) { flushes = try parseU64(t); }
        if (t := sp.next()) { time_flushing = try parseU64(t); }

        return DiskStat {
            major: maj,
            minor: min,
            name: try unsafe { alloc.dupe(u8, name_s) },
            reads: reads,
            merged: merged,
            sectors_read: sec_r,
            time_reading: time_r,
            writes: writes,
            writes_merged: w_merged,
            sectors_written: sec_w,
            time_writing: time_w,
            in_progress: in_prog,
            time_in_progress: t_in_prog,
            weighted_time_in_progress: wt_in_prog,
            discards: discards,
            discards_merged: discards_merged,
            sectors_discarded: sectors_discarded,
            time_discarding: time_discarding,
            flushes: flushes,
            time_flushing: time_flushing,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
    }
}

pub struct DiskStats {
    entries: std.ArrayListUnmanaged(DiskStat),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !DiskStats {
        let out = DiskStats { entries: std.ArrayListUnmanaged(DiskStat).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try DiskStat.parseLine(alloc, trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) { e.deinit(alloc); }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize { return _.entries.items.len; }
}

// ============================================================================
// Devices (/proc/devices)
// ============================================================================

pub struct DeviceEntry {
    major: u32,
    name: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
    }
}

/// Character and block devices from `/proc/devices`.
pub struct Devices {
    char_devices: std.ArrayListUnmanaged(DeviceEntry),
    block_devices: std.ArrayListUnmanaged(DeviceEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Devices {
        let out = Devices {
            char_devices: std.ArrayListUnmanaged(DeviceEntry).empty,
            block_devices: std.ArrayListUnmanaged(DeviceEntry).empty,
        };
        errdefer out.deinit(alloc);

        let mode: u8 = 0; // 1 = char, 2 = block
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            if (startsWith(trimmed, "Character devices:")) {
                mode = 1;
                continue;
            }
            if (startsWith(trimmed, "Block devices:")) {
                mode = 2;
                continue;
            }
            let sp = SplitWhitespace.init(trimmed);
            const maj_s = sp.next() orelse continue;
            const name_s = sp.next() orelse continue;
            const entry = DeviceEntry {
                major: try parseU32(maj_s),
                name: try unsafe { alloc.dupe(u8, name_s) },
            };
            if (mode == 1) {
                try out.char_devices.append(alloc, entry);
            } else if (mode == 2) {
                try out.block_devices.append(alloc, entry);
            } else {
                unsafe { alloc.free(entry.name); }
            }
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.char_devices.items) { e.deinit(alloc); }
        _.char_devices.deinit(alloc);
        for (*e of _.block_devices.items) { e.deinit(alloc); }
        _.block_devices.deinit(alloc);
    }
}

// ============================================================================
// File Locks (/proc/locks)
// ============================================================================

pub enum LockType: u8 {
    flock,
    posix,
    ofd,
    lease,
    other,
}

pub enum LockMode: u8 {
    advisory,
    mandatory,
    other,
}

pub enum LockKind: u8 {
    read,
    write,
    other,
}

/// A kernel file lock entry from `/proc/locks`.
pub struct Lock {
    lock_type: LockType,
    mode: LockMode,
    kind: LockKind,
    pid: i32?,
    dev_maj: u32,
    dev_min: u32,
    inode: u64,
    offset_first: u64,
    offset_last: u64?,

    pub static fn parseLine(line: []const u8): !Lock {
        let sp = SplitWhitespace.init(line);
        * = sp.next() orelse return error.Incomplete; // ordinal "1:"
        let tok = sp.next() orelse return error.Incomplete;
        if (std.mem.eql(u8, tok, "->")) {
            tok = sp.next() orelse return error.Incomplete;
        }
        const lt = if (std.mem.eql(u8, tok, "FLOCK")) LockType.flock
            else if (std.mem.eql(u8, tok, "POSIX")) LockType.posix
            else if (std.mem.eql(u8, tok, "OFDLCK")) LockType.ofd
            else if (std.mem.eql(u8, tok, "LEASE")) LockType.lease
            else LockType.other;

        const mode_s = sp.next() orelse return error.Incomplete;
        const lm = if (std.mem.eql(u8, mode_s, "ADVISORY")) LockMode.advisory
            else if (std.mem.eql(u8, mode_s, "MANDATORY")) LockMode.mandatory
            else LockMode.other;

        const kind_s = sp.next() orelse return error.Incomplete;
        const lk = if (std.mem.eql(u8, kind_s, "READ")) LockKind.read
            else if (std.mem.eql(u8, kind_s, "WRITE")) LockKind.write
            else LockKind.other;

        const pid_s = sp.next() orelse return error.Incomplete;
        const pid_val: i32? = if (std.mem.eql(u8, pid_s, "-1")) null else try parseI32(pid_s);

        const dev_ino = sp.next() orelse return error.Incomplete;
        const p1 = splitOnce(dev_ino, ':') orelse return error.Incomplete;
        const p2 = splitOnce(p1.right, ':') orelse return error.Incomplete;
        const dev_maj = @as(u32, @intCast(try parseHexU64(p1.left)));
        const dev_min = @as(u32, @intCast(try parseHexU64(p2.left)));
        const inode = try parseU64(p2.right);

        const off1_s = sp.next() orelse return error.Incomplete;
        const off2_s = sp.next() orelse return error.Incomplete;
        const off1 = try parseU64(off1_s);
        const off2: u64? = if (std.mem.eql(u8, off2_s, "EOF")) null else try parseU64(off2_s);

        return Lock {
            lock_type: lt,
            mode: lm,
            kind: lk,
            pid: pid_val,
            dev_maj: dev_maj,
            dev_min: dev_min,
            inode: inode,
            offset_first: off1,
            offset_last: off2,
        };
    }
}

pub struct Locks {
    entries: std.ArrayListUnmanaged(Lock),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Locks {
        let out = Locks { entries: std.ArrayListUnmanaged(Lock).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try Lock.parseLine(trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.entries.deinit(alloc); }
    pub fn len(): usize { return _.entries.items.len; }
}

// ============================================================================
// SysV IPC Shared Memory (/proc/sysvipc/shm)
// ============================================================================

/// A SysV shared memory segment from `/proc/sysvipc/shm`.
pub struct Shm {
    key: i32,
    shmid: u64,
    perms: u16,
    size: u64,
    cpid: i32,
    lpid: i32,
    nattch: u32,
    uid: u32,
    gid: u32,
    cuid: u32,
    cgid: u32,
    atime: i64,
    dtime: i64,
    ctime: i64,
    rss: u64,
    swap: u64,

    pub static fn parseLine(line: []const u8): !Shm {
        let sp = SplitWhitespace.init(line);
        return Shm {
            key: try parseI32(sp.next() orelse return error.Incomplete),
            shmid: try parseU64(sp.next() orelse return error.Incomplete),
            perms: @intCast(try parseU32(sp.next() orelse return error.Incomplete)),
            size: try parseU64(sp.next() orelse return error.Incomplete),
            cpid: try parseI32(sp.next() orelse return error.Incomplete),
            lpid: try parseI32(sp.next() orelse return error.Incomplete),
            nattch: try parseU32(sp.next() orelse return error.Incomplete),
            uid: try parseU32(sp.next() orelse return error.Incomplete),
            gid: try parseU32(sp.next() orelse return error.Incomplete),
            cuid: try parseU32(sp.next() orelse return error.Incomplete),
            cgid: try parseU32(sp.next() orelse return error.Incomplete),
            atime: try parseI64(sp.next() orelse return error.Incomplete),
            dtime: try parseI64(sp.next() orelse return error.Incomplete),
            ctime: try parseI64(sp.next() orelse return error.Incomplete),
            rss: try parseU64(sp.next() orelse return error.Incomplete),
            swap: try parseU64(sp.next() orelse return error.Incomplete),
        };
    }
}

pub struct SharedMemorySegments {
    entries: std.ArrayListUnmanaged(Shm),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !SharedMemorySegments {
        let out = SharedMemorySegments { entries: std.ArrayListUnmanaged(Shm).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        * = lines.next(); // skip header line
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try Shm.parseLine(trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.entries.deinit(alloc); }
    pub fn len(): usize { return _.entries.items.len; }
}
