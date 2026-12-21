// Detailed NFS mountstats counters, FDInfo, UID/GID maps, environ, cmdline, and OOM scores.
// Mirrors crates.io/procfs-core/src/process/{mount.rs,mod.rs}.

const std = @import("std");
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
} from "./error.cp";

// ============================================================================
// Detailed NFS Mountstats Counters (from /proc/<pid>/mountstats)
// ============================================================================

/// NFS client event counters (`events:` line in `/proc/<pid>/mountstats`).
pub struct NfsEventCounters {
    inode_revalidate: u64,
    dnode_revalidate: u64,
    data_invalidate: u64,
    attribute_invalidate: u64,
    vfs_open: u64,
    vfs_lookup: u64,
    vfs_access: u64,
    vfs_update_page: u64,
    vfs_read_page: u64,
    vfs_read_pages: u64,
    vfs_write_page: u64,
    vfs_write_pages: u64,
    vfs_getdents: u64,
    vfs_setattr: u64,
    vfs_flush: u64,
    vfs_fsync: u64,
    vfs_lock: u64,
    vfs_file_release: u64,
    congestion_wait: u64,
    setattr_trunc: u64,
    extend_write: u64,
    silly_rename: u64,
    short_read: u64,
    short_write: u64,
    delay: u64,
    pnfs_read: u64,
    pnfs_write: u64,

    pub static fn parse(line: []const u8): !NfsEventCounters {
        let sp = SplitWhitespace.init(line);
        return NfsEventCounters {
            inode_revalidate: parseU64(sp.next() orelse "0") catch 0,
            dnode_revalidate: parseU64(sp.next() orelse "0") catch 0,
            data_invalidate: parseU64(sp.next() orelse "0") catch 0,
            attribute_invalidate: parseU64(sp.next() orelse "0") catch 0,
            vfs_open: parseU64(sp.next() orelse "0") catch 0,
            vfs_lookup: parseU64(sp.next() orelse "0") catch 0,
            vfs_access: parseU64(sp.next() orelse "0") catch 0,
            vfs_update_page: parseU64(sp.next() orelse "0") catch 0,
            vfs_read_page: parseU64(sp.next() orelse "0") catch 0,
            vfs_read_pages: parseU64(sp.next() orelse "0") catch 0,
            vfs_write_page: parseU64(sp.next() orelse "0") catch 0,
            vfs_write_pages: parseU64(sp.next() orelse "0") catch 0,
            vfs_getdents: parseU64(sp.next() orelse "0") catch 0,
            vfs_setattr: parseU64(sp.next() orelse "0") catch 0,
            vfs_flush: parseU64(sp.next() orelse "0") catch 0,
            vfs_fsync: parseU64(sp.next() orelse "0") catch 0,
            vfs_lock: parseU64(sp.next() orelse "0") catch 0,
            vfs_file_release: parseU64(sp.next() orelse "0") catch 0,
            congestion_wait: parseU64(sp.next() orelse "0") catch 0,
            setattr_trunc: parseU64(sp.next() orelse "0") catch 0,
            extend_write: parseU64(sp.next() orelse "0") catch 0,
            silly_rename: parseU64(sp.next() orelse "0") catch 0,
            short_read: parseU64(sp.next() orelse "0") catch 0,
            short_write: parseU64(sp.next() orelse "0") catch 0,
            delay: parseU64(sp.next() orelse "0") catch 0,
            pnfs_read: parseU64(sp.next() orelse "0") catch 0,
            pnfs_write: parseU64(sp.next() orelse "0") catch 0,
        };
    }
}

/// NFS client byte counters (`bytes:` line in `/proc/<pid>/mountstats`).
pub struct NfsByteCounters {
    normal_read: u64,
    normal_write: u64,
    direct_read: u64,
    direct_write: u64,
    server_read: u64,
    server_write: u64,
    read_pages: u64,
    write_pages: u64,

    pub static fn parse(line: []const u8): !NfsByteCounters {
        let sp = SplitWhitespace.init(line);
        return NfsByteCounters {
            normal_read: parseU64(sp.next() orelse "0") catch 0,
            normal_write: parseU64(sp.next() orelse "0") catch 0,
            direct_read: parseU64(sp.next() orelse "0") catch 0,
            direct_write: parseU64(sp.next() orelse "0") catch 0,
            server_read: parseU64(sp.next() orelse "0") catch 0,
            server_write: parseU64(sp.next() orelse "0") catch 0,
            read_pages: parseU64(sp.next() orelse "0") catch 0,
            write_pages: parseU64(sp.next() orelse "0") catch 0,
        };
    }
}

/// Per-operation RPC statistics (`per-op statistics` section in `/proc/<pid>/mountstats`).
pub struct NfsPerOpStats {
    op_name: []u8,
    ops: u64,
    ntrans: u64,
    timeouts: u64,
    bytes_sent: u64,
    bytes_recv: u64,
    queue_time_ms: u64,
    rtt_time_ms: u64,
    execute_time_ms: u64,
    errors: u64?,

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !NfsPerOpStats {
        const pair = splitOnce(trimAscii(line), ':') orelse return error.Incomplete;
        let sp = SplitWhitespace.init(pair.right);
        const ops = try parseU64(sp.next() orelse return error.Incomplete);
        const ntrans = try parseU64(sp.next() orelse return error.Incomplete);
        const timeouts = try parseU64(sp.next() orelse return error.Incomplete);
        const bytes_sent = try parseU64(sp.next() orelse return error.Incomplete);
        const bytes_recv = try parseU64(sp.next() orelse return error.Incomplete);
        const queue_time = try parseU64(sp.next() orelse return error.Incomplete);
        const rtt_time = try parseU64(sp.next() orelse return error.Incomplete);
        const exec_time = try parseU64(sp.next() orelse return error.Incomplete);
        let errs: u64? = null;
        if (t := sp.next()) { errs = parseU64(t) catch null; }

        return NfsPerOpStats {
            op_name: try unsafe { alloc.dupe(u8, trimAscii(pair.left)) },
            ops: ops,
            ntrans: ntrans,
            timeouts: timeouts,
            bytes_sent: bytes_sent,
            bytes_recv: bytes_recv,
            queue_time_ms: queue_time,
            rtt_time_ms: rtt_time,
            execute_time_ms: exec_time,
            errors: errs,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.op_name.len > 0) { unsafe { alloc.free(_.op_name); } _.op_name = &.{}; }
    }
}

// ============================================================================
// FDInfo (/proc/<pid>/fdinfo/<n>)
// ============================================================================

/// Detailed file descriptor metadata from `/proc/<pid>/fdinfo/<n>`.
pub struct FDInfo {
    pos: u64,
    flags: u32,
    mnt_id: u32?,
    ino: u64?,
    eventfd_count: u64?,
    pidfd_pid: i32?,

    pub static fn parse(data: []const u8): !FDInfo {
        let info = FDInfo {
            pos: 0,
            flags: 0,
            mnt_id: null,
            ino: null,
            eventfd_count: null,
            pidfd_pid: null,
        };
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const pair = splitOnce(trimAscii(line), ':') orelse continue;
            const k = trimAscii(pair.left);
            const v = trimAscii(pair.right);
            if (std.mem.eql(u8, k, "pos")) {
                info.pos = parseU64(v) catch 0;
            } else if (std.mem.eql(u8, k, "flags")) {
                info.flags = std.fmt.parseInt(u32, v, 8) catch 0;
            } else if (std.mem.eql(u8, k, "mnt_id")) {
                info.mnt_id = parseU32(v) catch null;
            } else if (std.mem.eql(u8, k, "ino")) {
                info.ino = parseU64(v) catch null;
            } else if (std.mem.eql(u8, k, "eventfd-count")) {
                info.eventfd_count = parseHexU64(v) catch null;
            } else if (std.mem.eql(u8, k, "Pid")) {
                info.pidfd_pid = parseI32(v) catch null;
            }
        }
        return info;
    }
}

// ============================================================================
// UID/GID Namespace Maps (/proc/<pid>/{uid_map,gid_map})
// ============================================================================

/// A single ID range mapping line (`id_inside  id_outside  length`).
pub struct IdMapEntry {
    id_inside_ns: u32,
    id_outside_ns: u32,
    length: u32,

    pub static fn parseLine(line: []const u8): !IdMapEntry {
        let sp = SplitWhitespace.init(line);
        return IdMapEntry {
            id_inside_ns: try parseU32(sp.next() orelse return error.Incomplete),
            id_outside_ns: try parseU32(sp.next() orelse return error.Incomplete),
            length: try parseU32(sp.next() orelse return error.Incomplete),
        };
    }

    pub fn mapToOutside(inside: u32): u32? {
        if (inside >= _.id_inside_ns and inside - _.id_inside_ns < _.length) {
            return _.id_outside_ns + (inside - _.id_inside_ns);
        }
        return null;
    }
}

pub struct IdMaps {
    entries: std.ArrayListUnmanaged(IdMapEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !IdMaps {
        let out = IdMaps { entries: std.ArrayListUnmanaged(IdMapEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try IdMapEntry.parseLine(trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.entries.deinit(alloc); }
    pub fn len(): usize { return _.entries.items.len; }
}

// ============================================================================
// Process Cmdline & Environ (NUL-delimited /proc/<pid>/{cmdline,environ})
// ============================================================================

/// NUL-delimited argument vector from `/proc/<pid>/cmdline`.
pub struct ProcessCmdline {
    args: std.ArrayListUnmanaged([]u8),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !ProcessCmdline {
        let out = ProcessCmdline { args: std.ArrayListUnmanaged([]u8).empty };
        errdefer out.deinit(alloc);
        let start: usize = 0;
        while (start < data.len) {
            let end = start;
            while (end < data.len and data[end] != 0) { end += 1; }
            if (end > start) {
                try out.args.append(alloc, try unsafe { alloc.dupe(u8, data[start..end]) });
            }
            start = if (end < data.len) end + 1 else data.len;
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (a of _.args.items) { unsafe { alloc.free(a); } }
        _.args.deinit(alloc);
    }

    pub fn len(): usize { return _.args.items.len; }
}

pub struct EnvVar {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) { unsafe { alloc.free(_.key); } _.key = &.{}; }
        if (_.value.len > 0) { unsafe { alloc.free(_.value); } _.value = &.{}; }
    }
}

/// NUL-delimited environment variables from `/proc/<pid>/environ`.
pub struct ProcessEnviron {
    vars: std.ArrayListUnmanaged(EnvVar),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !ProcessEnviron {
        let out = ProcessEnviron { vars: std.ArrayListUnmanaged(EnvVar).empty };
        errdefer out.deinit(alloc);
        let start: usize = 0;
        while (start < data.len) {
            let end = start;
            while (end < data.len and data[end] != 0) { end += 1; }
            if (end > start) {
                if (pair := splitOnce(data[start..end], '=')) {
                    const k_c = try unsafe { alloc.dupe(u8, pair.left) };
                    errdefer { unsafe { alloc.free(k_c); } }
                    const v_c = try unsafe { alloc.dupe(u8, pair.right) };
                    try out.vars.append(alloc, EnvVar { key: k_c, value: v_c });
                }
            }
            start = if (end < data.len) end + 1 else data.len;
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*v of _.vars.items) { v.deinit(alloc); }
        _.vars.deinit(alloc);
    }

    pub fn len(): usize { return _.vars.items.len; }

    pub fn get(key: []const u8): ([]const u8)? {
        for (v of _.vars.items) {
            if (std.mem.eql(u8, v.key, key)) { return v.value; }
        }
        return null;
    }
}
