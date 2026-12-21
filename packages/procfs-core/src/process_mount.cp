// /proc/<pid>/{mountinfo,mountstats} and extended /proc/net/{netstat,sockstat,softnet_stat,wireless}.
// Mirrors crates.io/procfs-core/src/process/mount.rs and extended net.rs parsers.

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
    parseHexU32,
    unescapeOctalPath,
} from "./error.cp";

// ============================================================================
// MountInfo (/proc/<pid>/mountinfo)
// ============================================================================

pub enum MountOptFieldKind: u8 {
    shared,
    master,
    propagate_from,
    unbindable,
}

pub struct MountOptField {
    kind: MountOptFieldKind,
    group_id: u32,

    pub static fn parse(tok: []const u8): !MountOptField {
        if (std.mem.eql(u8, tok, "unbindable")) {
            return MountOptField { kind: MountOptFieldKind.unbindable, group_id: 0 };
        }
        const pair = splitOnce(tok, ':') orelse return error.InvalidOptField;
        const gid = try parseU32(pair.right);
        if (std.mem.eql(u8, pair.left, "shared")) {
            return MountOptField { kind: MountOptFieldKind.shared, group_id: gid };
        }
        if (std.mem.eql(u8, pair.left, "master")) {
            return MountOptField { kind: MountOptFieldKind.master, group_id: gid };
        }
        if (std.mem.eql(u8, pair.left, "propagate_from")) {
            return MountOptField { kind: MountOptFieldKind.propagate_from, group_id: gid };
        }
        return error.InvalidOptField;
    }
}

/// Detailed mount table entry from `/proc/<pid>/mountinfo`.
pub struct MountInfo {
    mnt_id: i32,
    pid: i32,
    maj_dev: u32,
    min_dev: u32,
    root: []u8,
    mount_point: []u8,
    mount_options: std.ArrayListUnmanaged([]u8),
    opt_fields: std.ArrayListUnmanaged(MountOptField),
    fs_type: []u8,
    mount_source: ([]u8)?,
    super_options: std.ArrayListUnmanaged([]u8),

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !MountInfo {
        let sp = SplitWhitespace.init(line);
        const mnt_id = try parseI32(sp.next() orelse return error.Incomplete);
        const parent_id = try parseI32(sp.next() orelse return error.Incomplete);
        const dev_s = sp.next() orelse return error.Incomplete;
        const root_s = sp.next() orelse return error.Incomplete;
        const mp_s = sp.next() orelse return error.Incomplete;
        const mopts_s = sp.next() orelse return error.Incomplete;

        const dev_pair = splitOnce(dev_s, ':') orelse return error.Incomplete;
        const maj = try parseU32(dev_pair.left);
        const min = try parseU32(dev_pair.right);

        const root_c = try unescapeOctalPath(alloc, root_s);
        errdefer { unsafe { alloc.free(root_c); } }
        const mp_c = try unescapeOctalPath(alloc, mp_s);
        errdefer { unsafe { alloc.free(mp_c); } }

        let mopts = try splitCommaOwned(alloc, mopts_s);
        errdefer freeStringList(alloc, &mopts);

        let opt_fields = ManagedVec<MountOptField>.init(alloc);

        // Read optional fields until "-" separator
        while (tok := sp.next()) {
            if (std.mem.eql(u8, tok, "-")) {
                break;
            }
            if (f := MountOptField.parse(tok) catch null) {
                try opt_fields.push(f);
            }
        }

        const fstype_s = sp.next() orelse return error.Incomplete;
        const src_s = sp.next() orelse return error.Incomplete;
        const sopts_s = sp.next() orelse "";

        const fstype_c = try unsafe { alloc.dupe(u8, fstype_s) };
        errdefer { unsafe { alloc.free(fstype_c); } }

        let src_opt: ([]u8)? = null;
        if (!std.mem.eql(u8, src_s, "none")) {
            src_opt = try unescapeOctalPath(alloc, src_s);
        }
        errdefer {
            if (s := src_opt) { unsafe { alloc.free(s); } }
        }

        const sopts = try splitCommaOwned(alloc, sopts_s);

        return MountInfo {
            mnt_id: mnt_id,
            pid: parent_id,
            maj_dev: maj,
            min_dev: min,
            root: root_c,
            mount_point: mp_c,
            mount_options: mopts,
            opt_fields: opt_fields,
            fs_type: fstype_c,
            mount_source: src_opt,
            super_options: sopts,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.root.len > 0) { unsafe { alloc.free(_.root); } _.root = &.{}; }
        if (_.mount_point.len > 0) { unsafe { alloc.free(_.mount_point); } _.mount_point = &.{}; }
        freeStringList(alloc, &_.mount_options);
        _.opt_fields.deinit(alloc);
        if (_.fs_type.len > 0) { unsafe { alloc.free(_.fs_type); } _.fs_type = &.{}; }
        if (s := _.mount_source) { unsafe { alloc.free(s); } _.mount_source = null; }
        freeStringList(alloc, &_.super_options);
    }
}

pub struct MountInfos {
    entries: std.ArrayListUnmanaged(MountInfo),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !MountInfos {
        let out = MountInfos { entries: std.ArrayListUnmanaged(MountInfo).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try MountInfo.parseLine(alloc, trimmed));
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
// MountStat (/proc/<pid>/mountstats)
// ============================================================================

/// A mountstats entry from `/proc/<pid>/mountstats`.
pub struct MountStat {
    device: ([]u8)?,
    mount_point: []u8,
    fs_type: []u8,
    nfs_age_secs: u64?,
    nfs_normal_read_bytes: u64?,
    nfs_normal_write_bytes: u64?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (d := _.device) { unsafe { alloc.free(d); } _.device = null; }
        if (_.mount_point.len > 0) { unsafe { alloc.free(_.mount_point); } _.mount_point = &.{}; }
        if (_.fs_type.len > 0) { unsafe { alloc.free(_.fs_type); } _.fs_type = &.{}; }
    }
}

pub struct MountStats {
    entries: std.ArrayListUnmanaged(MountStat),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !MountStats {
        let out = MountStats { entries: std.ArrayListUnmanaged(MountStat).empty };
        errdefer out.deinit(alloc);

        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            if (startsWith(trimmed, "device ")) {
                // Format: "device <dev> mounted on <mp> with fstype <fs> ..."
                const mounted_idx = std.mem.indexOf(u8, trimmed, " mounted on ") orelse continue;
                const dev_raw = trimAscii(trimmed[7..mounted_idx]);
                const after_mp = trimmed[mounted_idx + 12..];
                const fstype_idx = std.mem.indexOf(u8, after_mp, " with fstype ") orelse continue;
                const mp_raw = trimAscii(after_mp[0..fstype_idx]);
                const after_fs = after_mp[fstype_idx + 13..];
                let sp_fs = SplitWhitespace.init(after_fs);
                const fs_raw = sp_fs.next() orelse continue;

                let dev_opt: ([]u8)? = null;
                if (dev_raw.len > 0 and !std.mem.eql(u8, dev_raw, "none")) {
                    dev_opt = try unsafe { alloc.dupe(u8, dev_raw) };
                }
                errdefer { if (d := dev_opt) { unsafe { alloc.free(d); } } }
                const mp_c = try unsafe { alloc.dupe(u8, mp_raw) };
                errdefer { unsafe { alloc.free(mp_c); } }
                const fs_c = try unsafe { alloc.dupe(u8, fs_raw) };

                try out.entries.append(alloc, MountStat {
                    device: dev_opt,
                    mount_point: mp_c,
                    fs_type: fs_c,
                    nfs_age_secs: null,
                    nfs_normal_read_bytes: null,
                    nfs_normal_write_bytes: null,
                });
            } else if (out.entries.items.len > 0) {
                const idx = out.entries.items.len - 1;
                if (startsWith(trimmed, "age:")) {
                    let sp = SplitWhitespace.init(trimmed[4..]);
                    if (tok := sp.next()) {
                        out.entries.items[idx].nfs_age_secs = parseU64(tok) catch null;
                    }
                } else if (startsWith(trimmed, "bytes:")) {
                    let sp = SplitWhitespace.init(trimmed[6..]);
                    if (r := sp.next()) { out.entries.items[idx].nfs_normal_read_bytes = parseU64(r) catch null; }
                    if (w := sp.next()) { out.entries.items[idx].nfs_normal_write_bytes = parseU64(w) catch null; }
                }
            }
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
// Extended /proc/net/{sockstat,softnet_stat}
// ============================================================================

/// Socket usage summary from `/proc/net/sockstat`.
pub struct Sockstat {
    sockets_used: u64,
    tcp_inuse: u64,
    tcp_orphan: u64,
    tcp_tw: u64,
    tcp_alloc: u64,
    tcp_mem: u64,
    udp_inuse: u64,
    udp_mem: u64,
    raw_inuse: u64,
    frag_inuse: u64,
    frag_memory: u64,

    pub static fn parse(data: []const u8): !Sockstat {
        let s = Sockstat {
            sockets_used: 0, tcp_inuse: 0, tcp_orphan: 0, tcp_tw: 0,
            tcp_alloc: 0, tcp_mem: 0, udp_inuse: 0, udp_mem: 0,
            raw_inuse: 0, frag_inuse: 0, frag_memory: 0,
        };
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const pair = splitOnce(trimAscii(line), ':') orelse continue;
            const grp = trimAscii(pair.left);
            let sp = SplitWhitespace.init(pair.right);
            while (k := sp.next()) {
                const v_s = sp.next() orelse break;
                const v = parseU64(v_s) catch 0;
                if (std.mem.eql(u8, grp, "sockets") and std.mem.eql(u8, k, "used")) {
                    s.sockets_used = v;
                } else if (std.mem.eql(u8, grp, "TCP")) {
                    if (std.mem.eql(u8, k, "inuse")) { s.tcp_inuse = v; }
                    else if (std.mem.eql(u8, k, "orphan")) { s.tcp_orphan = v; }
                    else if (std.mem.eql(u8, k, "tw")) { s.tcp_tw = v; }
                    else if (std.mem.eql(u8, k, "alloc")) { s.tcp_alloc = v; }
                    else if (std.mem.eql(u8, k, "mem")) { s.tcp_mem = v; }
                } else if (std.mem.eql(u8, grp, "UDP")) {
                    if (std.mem.eql(u8, k, "inuse")) { s.udp_inuse = v; }
                    else if (std.mem.eql(u8, k, "mem")) { s.udp_mem = v; }
                } else if (std.mem.eql(u8, grp, "RAW") and std.mem.eql(u8, k, "inuse")) {
                    s.raw_inuse = v;
                } else if (std.mem.eql(u8, grp, "FRAG")) {
                    if (std.mem.eql(u8, k, "inuse")) { s.frag_inuse = v; }
                    else if (std.mem.eql(u8, k, "memory")) { s.frag_memory = v; }
                }
            }
        }
        return s;
    }
}

/// Per-CPU softnet packet statistics from `/proc/net/softnet_stat`.
pub struct SoftnetEntry {
    processed: u32,
    dropped: u32,
    time_squeeze: u32,
    cpu_collision: u32,
    received_rps: u32,
    flow_limit_count: u32,

    pub static fn parseLine(line: []const u8): !SoftnetEntry {
        let sp = SplitWhitespace.init(line);
        const processed = try parseHexU32(sp.next() orelse return error.Incomplete);
        const dropped = try parseHexU32(sp.next() orelse return error.Incomplete);
        const time_squeeze = try parseHexU32(sp.next() orelse return error.Incomplete);
        * = sp.next(); // zero
        * = sp.next(); // zero
        * = sp.next(); // zero
        * = sp.next(); // zero
        * = sp.next(); // zero
        const cpu_collision = parseHexU32(sp.next() orelse "0") catch 0;
        const received_rps = parseHexU32(sp.next() orelse "0") catch 0;
        const flow_limit_count = parseHexU32(sp.next() orelse "0") catch 0;
        return SoftnetEntry {
            processed: processed,
            dropped: dropped,
            time_squeeze: time_squeeze,
            cpu_collision: cpu_collision,
            received_rps: received_rps,
            flow_limit_count: flow_limit_count,
        };
    }
}

pub struct SoftnetStats {
    cpus: std.ArrayListUnmanaged(SoftnetEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !SoftnetStats {
        let out = SoftnetStats { cpus: std.ArrayListUnmanaged(SoftnetEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.cpus.append(alloc, try SoftnetEntry.parseLine(trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.cpus.deinit(alloc); }
    pub fn len(): usize { return _.cpus.items.len; }
}

fn splitCommaOwned(alloc: std.mem.Allocator, s: []const u8): !std.ArrayListUnmanaged([]u8) {
    let list = std.ArrayListUnmanaged([]u8).empty;
    errdefer freeStringList(alloc, &list);
    let start: usize = 0;
    while (start < s.len) {
        let end = start;
        while (end < s.len and s[end] != ',') { end += 1; }
        if (end > start) {
            try list.append(alloc, try unsafe { alloc.dupe(u8, s[start..end]) });
        }
        start = if (end < s.len) end + 1 else s.len;
    }
    return list;
}

fn freeStringList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged([]u8)) {
    for (item of list.items) { unsafe { alloc.free(item); } }
    list.deinit(alloc);
}
