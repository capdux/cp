// Extended Linux /proc parsers: /proc/swaps, /proc/filesystems, /proc/slabinfo,
// /proc/buddyinfo, /proc/interrupts, /proc/softirqs, /proc/net/netstat, /proc/sys/{fs,vm}.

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
} from "./error.cp";

// ============================================================================
// /proc/swaps
// ============================================================================

/// A swap area entry from `/proc/swaps`.
pub struct SwapEntry {
    filename: []u8,
    swap_type: []u8,
    size_kb: u64,
    used_kb: u64,
    priority: i32,

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !SwapEntry {
        let sp = SplitWhitespace.init(line);
        const fn_s = sp.next() orelse return error.Incomplete;
        const ty_s = sp.next() orelse return error.Incomplete;
        const sz_s = sp.next() orelse return error.Incomplete;
        const us_s = sp.next() orelse return error.Incomplete;
        const pr_s = sp.next() orelse return error.Incomplete;

        const fn_c = try unsafe { alloc.dupe(u8, fn_s) };
        errdefer { unsafe { alloc.free(fn_c); } }
        const ty_c = try unsafe { alloc.dupe(u8, ty_s) };
        return SwapEntry {
            filename: fn_c,
            swap_type: ty_c,
            size_kb: try parseU64(sz_s),
            used_kb: try parseU64(us_s),
            priority: try parseI32(pr_s),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.filename.len > 0) { unsafe { alloc.free(_.filename); } _.filename = &.{}; }
        if (_.swap_type.len > 0) { unsafe { alloc.free(_.swap_type); } _.swap_type = &.{}; }
    }
}

pub struct Swaps {
    entries: std.ArrayListUnmanaged(SwapEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Swaps {
        let out = Swaps { entries: std.ArrayListUnmanaged(SwapEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        * = lines.next(); // skip header
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try SwapEntry.parseLine(alloc, trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) { e.deinit(alloc); }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize { return _.entries.items.len; }

    pub fn totalSizeKb(): u64 {
        let sum: u64 = 0;
        for (e of _.entries.items) { sum += e.size_kb; }
        return sum;
    }

    pub fn totalUsedKb(): u64 {
        let sum: u64 = 0;
        for (e of _.entries.items) { sum += e.used_kb; }
        return sum;
    }
}

// ============================================================================
// /proc/filesystems
// ============================================================================

/// A supported filesystem entry from `/proc/filesystems`.
pub struct FilesystemEntry {
    nodev: bool,
    name: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
    }
}

pub struct Filesystems {
    entries: std.ArrayListUnmanaged(FilesystemEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Filesystems {
        let out = Filesystems { entries: std.ArrayListUnmanaged(FilesystemEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            let sp = SplitWhitespace.init(trimmed);
            const first = sp.next() orelse continue;
            if (std.mem.eql(u8, first, "nodev")) {
                const name_s = sp.next() orelse continue;
                try out.entries.append(alloc, FilesystemEntry {
                    nodev: true,
                    name: try unsafe { alloc.dupe(u8, name_s) },
                });
            } else {
                try out.entries.append(alloc, FilesystemEntry {
                    nodev: false,
                    name: try unsafe { alloc.dupe(u8, first) },
                });
            }
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) { e.deinit(alloc); }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize { return _.entries.items.len; }

    pub fn supports(fs_name: []const u8): bool {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, fs_name)) { return true; }
        }
        return false;
    }
}

// ============================================================================
// /proc/slabinfo
// ============================================================================

/// A kernel slab cache entry from `/proc/slabinfo`.
pub struct SlabEntry {
    name: []u8,
    active_objs: u64,
    num_objs: u64,
    objsize: u64,
    objperslab: u64,
    pagesperslab: u64,
    limit: u64,
    batchcount: u64,
    sharedfactor: u64,
    active_slabs: u64,
    num_slabs: u64,
    sharedavail: u64,

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !SlabEntry {
        let sp = SplitWhitespace.init(line);
        const name_s = sp.next() orelse return error.Incomplete;
        const active_objs = try parseU64(sp.next() orelse return error.Incomplete);
        const num_objs = try parseU64(sp.next() orelse return error.Incomplete);
        const objsize = try parseU64(sp.next() orelse return error.Incomplete);
        const objperslab = try parseU64(sp.next() orelse return error.Incomplete);
        const pagesperslab = try parseU64(sp.next() orelse return error.Incomplete);

        let limit: u64 = 0;
        let batchcount: u64 = 0;
        let sharedfactor: u64 = 0;
        let active_slabs: u64 = 0;
        let num_slabs: u64 = 0;
        let sharedavail: u64 = 0;

        while (tok := sp.next()) {
            if (std.mem.eql(u8, tok, "tunables")) {
                limit = parseU64(sp.next() orelse "0") catch 0;
                batchcount = parseU64(sp.next() orelse "0") catch 0;
                sharedfactor = parseU64(sp.next() orelse "0") catch 0;
            } else if (std.mem.eql(u8, tok, "slabdata")) {
                active_slabs = parseU64(sp.next() orelse "0") catch 0;
                num_slabs = parseU64(sp.next() orelse "0") catch 0;
                sharedavail = parseU64(sp.next() orelse "0") catch 0;
            }
        }

        return SlabEntry {
            name: try unsafe { alloc.dupe(u8, name_s) },
            active_objs: active_objs,
            num_objs: num_objs,
            objsize: objsize,
            objperslab: objperslab,
            pagesperslab: pagesperslab,
            limit: limit,
            batchcount: batchcount,
            sharedfactor: sharedfactor,
            active_slabs: active_slabs,
            num_slabs: num_slabs,
            sharedavail: sharedavail,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
    }

    pub fn activeBytes(): u64 {
        return _.active_objs * _.objsize;
    }
}

pub struct SlabInfo {
    entries: std.ArrayListUnmanaged(SlabEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !SlabInfo {
        let out = SlabInfo { entries: std.ArrayListUnmanaged(SlabEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0 or trimmed[0] == '#' or startsWith(trimmed, "slabinfo ")) {
                continue;
            }
            try out.entries.append(alloc, try SlabEntry.parseLine(alloc, trimmed));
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
// /proc/buddyinfo
// ============================================================================

/// Buddy allocator free page counts per order for a NUMA node/zone from `/proc/buddyinfo`.
pub struct BuddyZone {
    node: u32,
    zone: []u8,
    free_counts: std.ArrayListUnmanaged(u64),

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !BuddyZone {
        let sp = SplitWhitespace.init(line);
        * = sp.next() orelse return error.Incomplete; // "Node"
        let node_s = sp.next() orelse return error.Incomplete;
        if (node_s.len > 0 and node_s[node_s.len - 1] == ',') {
            node_s = node_s[0..node_s.len - 1];
        }
        const node_id = try parseU32(node_s);
        * = sp.next() orelse return error.Incomplete; // "zone"
        const zone_s = sp.next() orelse return error.Incomplete;

        const zone_c = try unsafe { alloc.dupe(u8, zone_s) };
        errdefer { unsafe { alloc.free(zone_c); } }

        let counts = ManagedVec<u64>.init(alloc);
        while (tok := sp.next()) {
            try counts.push(try parseU64(tok));
        }
        return BuddyZone {
            node: node_id,
            zone: zone_c,
            free_counts: counts,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.zone.len > 0) { unsafe { alloc.free(_.zone); } _.zone = &.{}; }
        _.free_counts.deinit(alloc);
    }

    pub fn totalFreePages(): u64 {
        let total: u64 = 0;
        let order: u6 = 0;
        for (c of _.free_counts.items) {
            total += c * (@as(u64, 1) << order);
            if (order < 60) { order += 1; }
        }
        return total;
    }
}

pub struct BuddyInfo {
    zones: std.ArrayListUnmanaged(BuddyZone),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !BuddyInfo {
        let out = BuddyInfo { zones: std.ArrayListUnmanaged(BuddyZone).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.zones.append(alloc, try BuddyZone.parseLine(alloc, trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*z of _.zones.items) { z.deinit(alloc); }
        _.zones.deinit(alloc);
    }

    pub fn len(): usize { return _.zones.items.len; }
}

// ============================================================================
// /proc/net/netstat (TcpExt & IpExt)
// ============================================================================

/// Extended TCP/IP statistics from `/proc/net/netstat`.
pub struct NetstatExt {
    syncookies_sent: u64,
    syncookies_recv: u64,
    syncookies_failed: u64,
    tw_recycled: u64,
    tw_killed: u64,
    listen_overflows: u64,
    listen_drops: u64,
    tcp_timeouts: u64,
    tcp_retrans_fail: u64,
    tcp_syn_retrans: u64,
    ip_in_no_routes: u64,
    ip_in_truncated_pkts: u64,
    ip_in_mcast_pkts: u64,
    ip_out_mcast_pkts: u64,
    ip_in_bcast_pkts: u64,
    ip_out_bcast_pkts: u64,
    ip_in_octets: u64,
    ip_out_octets: u64,
    ip_in_mcast_octets: u64,
    ip_out_mcast_octets: u64,
    ip_in_bcast_octets: u64,
    ip_out_bcast_octets: u64,

    pub static fn zeroed(): NetstatExt {
        return NetstatExt {
            syncookies_sent: 0, syncookies_recv: 0, syncookies_failed: 0,
            tw_recycled: 0, tw_killed: 0, listen_overflows: 0, listen_drops: 0,
            tcp_timeouts: 0, tcp_retrans_fail: 0, tcp_syn_retrans: 0,
            ip_in_no_routes: 0, ip_in_truncated_pkts: 0, ip_in_mcast_pkts: 0,
            ip_out_mcast_pkts: 0, ip_in_bcast_pkts: 0, ip_out_bcast_pkts: 0,
            ip_in_octets: 0, ip_out_octets: 0, ip_in_mcast_octets: 0,
            ip_out_mcast_octets: 0, ip_in_bcast_octets: 0, ip_out_bcast_octets: 0,
        };
    }

    pub static fn parse(data: []const u8): !NetstatExt {
        let ns = NetstatExt.zeroed();
        let lines = LineIter.init(data);
        while (hdr_line := lines.next()) {
            const val_line = lines.next() orelse break;
            const h_pair = splitOnce(trimAscii(hdr_line), ':') orelse continue;
            const v_pair = splitOnce(trimAscii(val_line), ':') orelse continue;
            const grp = trimAscii(h_pair.left);

            let h_sp = SplitWhitespace.init(h_pair.right);
            let v_sp = SplitWhitespace.init(v_pair.right);
            while (k := h_sp.next()) {
                const v_s = v_sp.next() orelse break;
                const v = parseU64(v_s) catch 0;
                if (std.mem.eql(u8, grp, "TcpExt")) {
                    if (std.mem.eql(u8, k, "SyncookiesSent")) { ns.syncookies_sent = v; }
                    if (std.mem.eql(u8, k, "SyncookiesRecv")) { ns.syncookies_recv = v; }
                    if (std.mem.eql(u8, k, "SyncookiesFailed")) { ns.syncookies_failed = v; }
                    if (std.mem.eql(u8, k, "TWRecycled")) { ns.tw_recycled = v; }
                    if (std.mem.eql(u8, k, "TWKilled")) { ns.tw_killed = v; }
                    if (std.mem.eql(u8, k, "ListenOverflows")) { ns.listen_overflows = v; }
                    if (std.mem.eql(u8, k, "ListenDrops")) { ns.listen_drops = v; }
                    if (std.mem.eql(u8, k, "TCPTimeouts")) { ns.tcp_timeouts = v; }
                    if (std.mem.eql(u8, k, "TCPRetransFail")) { ns.tcp_retrans_fail = v; }
                    if (std.mem.eql(u8, k, "TCPSynRetrans")) { ns.tcp_syn_retrans = v; }
                }
                if (std.mem.eql(u8, grp, "IpExt")) {
                    if (std.mem.eql(u8, k, "InNoRoutes")) { ns.ip_in_no_routes = v; }
                    if (std.mem.eql(u8, k, "InTruncatedPkts")) { ns.ip_in_truncated_pkts = v; }
                    if (std.mem.eql(u8, k, "InMcastPkts")) { ns.ip_in_mcast_pkts = v; }
                    if (std.mem.eql(u8, k, "OutMcastPkts")) { ns.ip_out_mcast_pkts = v; }
                    if (std.mem.eql(u8, k, "InBcastPkts")) { ns.ip_in_bcast_pkts = v; }
                    if (std.mem.eql(u8, k, "OutBcastPkts")) { ns.ip_out_bcast_pkts = v; }
                    if (std.mem.eql(u8, k, "InOctets")) { ns.ip_in_octets = v; }
                    if (std.mem.eql(u8, k, "OutOctets")) { ns.ip_out_octets = v; }
                    if (std.mem.eql(u8, k, "InMcastOctets")) { ns.ip_in_mcast_octets = v; }
                    if (std.mem.eql(u8, k, "OutMcastOctets")) { ns.ip_out_mcast_octets = v; }
                    if (std.mem.eql(u8, k, "InBcastOctets")) { ns.ip_in_bcast_octets = v; }
                    if (std.mem.eql(u8, k, "OutBcastOctets")) { ns.ip_out_bcast_octets = v; }
                }
            }
        }
        return ns;
    }
}

// ============================================================================
// /proc/sys/fs & /proc/sys/vm helpers
// ============================================================================

/// Parsed `/proc/sys/fs/file-nr` (allocated, unused, max file handles).
pub struct FileNr {
    allocated: u64,
    unused: u64,
    max_handles: u64,

    pub static fn parse(data: []const u8): !FileNr {
        let sp = SplitWhitespace.init(data);
        return FileNr {
            allocated: try parseU64(sp.next() orelse return error.Incomplete),
            unused: try parseU64(sp.next() orelse return error.Incomplete),
            max_handles: try parseU64(sp.next() orelse return error.Incomplete),
        };
    }
}

/// Parsed `/proc/sys/fs/inode-nr` (nr_inodes, nr_free_inodes).
pub struct InodeNr {
    nr_inodes: u64,
    nr_free_inodes: u64,

    pub static fn parse(data: []const u8): !InodeNr {
        let sp = SplitWhitespace.init(data);
        return InodeNr {
            nr_inodes: try parseU64(sp.next() orelse return error.Incomplete),
            nr_free_inodes: try parseU64(sp.next() orelse return error.Incomplete),
        };
    }
}

/// Parsed `/proc/sys/fs/dentry-state` (6 fields).
pub struct DentryState {
    nr_dentry: u64,
    nr_unused: u64,
    age_limit: u64,
    want_pages: u64,
    nr_negative: u64,
    dummy: u64,

    pub static fn parse(data: []const u8): !DentryState {
        let sp = SplitWhitespace.init(data);
        return DentryState {
            nr_dentry: try parseU64(sp.next() orelse return error.Incomplete),
            nr_unused: try parseU64(sp.next() orelse return error.Incomplete),
            age_limit: try parseU64(sp.next() orelse return error.Incomplete),
            want_pages: try parseU64(sp.next() orelse return error.Incomplete),
            nr_negative: parseU64(sp.next() orelse "0") catch 0,
            dummy: parseU64(sp.next() orelse "0") catch 0,
        };
    }
}

/// Parsed `/proc/sys/vm/overcommit_memory` mode.
pub enum OvercommitMemory: u8 {
    heuristic = 0,
    always = 1,
    never = 2,
    unknown = 255,

    pub static fn parse(data: []const u8): !OvercommitMemory {
        const v = try parseU32(data);
        return switch (v) {
            0 => OvercommitMemory.heuristic,
            1 => OvercommitMemory.always,
            2 => OvercommitMemory.never,
            else => OvercommitMemory.unknown,
        };
    }
}

/// Parsed `/proc/sys/net/ipv4/ip_local_port_range` (`min max`).
pub struct LocalPortRange {
    min_port: u16,
    max_port: u16,

    pub static fn parse(data: []const u8): !LocalPortRange {
        let sp = SplitWhitespace.init(data);
        return LocalPortRange {
            min_port: @intCast(try parseU32(sp.next() orelse return error.Incomplete)),
            max_port: @intCast(try parseU32(sp.next() orelse return error.Incomplete)),
        };
    }

    pub fn count(): u32 {
        if (_.max_port >= _.min_port) {
            return (@as(u32, _.max_port) - @as(u32, _.min_port)) + 1;
        }
        return 0;
    }
}

/// Parsed `/proc/interrupts` or `/proc/softirqs` row.
pub struct IrqRow {
    name: []u8,
    per_cpu: std.ArrayListUnmanaged(u64),
    description: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
        _.per_cpu.deinit(alloc);
        if (_.description.len > 0) { unsafe { alloc.free(_.description); } _.description = &.{}; }
    }

    pub fn totalCount(): u64 {
        let sum: u64 = 0;
        for (c of _.per_cpu.items) { sum += c; }
        return sum;
    }
}

/// Parsed `/proc/softirqs` table.
pub struct Softirqs {
    cpu_count: usize,
    rows: std.ArrayListUnmanaged(IrqRow),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Softirqs {
        let out = Softirqs {
            cpu_count: 0,
            rows: std.ArrayListUnmanaged(IrqRow).empty,
        };
        errdefer out.deinit(alloc);

        let lines = LineIter.init(data);
        if (hdr := lines.next()) {
            let sp = SplitWhitespace.init(hdr);
            while (sp.next() != null) {
                out.cpu_count += 1;
            }
        }
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            const pair = splitOnce(trimmed, ':') orelse continue;
            const name_c = try unsafe { alloc.dupe(u8, trimAscii(pair.left)) };
            errdefer { unsafe { alloc.free(name_c); } }

            let counts = ManagedVec<u64>.init(alloc);
            let sp = SplitWhitespace.init(pair.right);
            let idx: usize = 0;
            while (idx < out.cpu_count) {
                const tok = sp.next() orelse break;
                try counts.push(parseU64(tok) catch 0);
                idx += 1;
            }
            const desc = sp.restTrimmed();
            const desc_c = try unsafe { alloc.dupe(u8, desc) };
            try out.rows.append(alloc, IrqRow {
                name: name_c,
                per_cpu: counts,
                description: desc_c,
            });
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.rows.items) { r.deinit(alloc); }
        _.rows.deinit(alloc);
    }

    pub fn len(): usize { return _.rows.items.len; }
}
