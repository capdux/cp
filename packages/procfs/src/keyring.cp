// Additional /proc parsers: /proc/keys, /proc/key-users, /proc/sysvipc/shm,
// /proc/interrupts, /proc/softirqs, /proc/buddyinfo, /proc/slabinfo.
// Port of crates.io/procfs@0.18.0 src/keyring.rs & procfs_core extra tables.

const std = @import("std");
import { bytesEq, findByteInBytes } from "cap:bin";
import {
    ProcError, readProcFile, trimAscii, parseDecU64, parseDecI64, parseDecU32,
    parseDecI32, parseHexU64, parseHexU32, nextToken, nextLine,
} from "./error.cp";

/// A key entry parsed from `/proc/keys`.
pub struct KeyInfo {
    id: u32,
    flags: []u8,
    usage: i32,
    timeout: []u8,
    permissions: u32,
    uid: u32,
    gid: i32,
    key_type: []u8,
    description: []u8,

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.flags); }
        unsafe { alloc.free(_.timeout); }
        unsafe { alloc.free(_.key_type); }
        unsafe { alloc.free(_.description); }
    }
}

/// Parses `/proc/keys` content.
pub fn parseKeys(alloc: std.mem.Allocator, content: []const u8): ![]KeyInfo {
    let list: std.ArrayList(KeyInfo) = .empty;
    errdefer { for (k of list.items) k.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0) continue;
        let c: usize = 0;
        const id_t = nextToken(trimmed, &c) ?? continue;
        const flg_t = nextToken(trimmed, &c) ?? continue;
        const use_t = nextToken(trimmed, &c) ?? continue;
        const to_t = nextToken(trimmed, &c) ?? continue;
        const perm_t = nextToken(trimmed, &c) ?? continue;
        const uid_t = nextToken(trimmed, &c) ?? continue;
        const gid_t = nextToken(trimmed, &c) ?? continue;
        const type_t = nextToken(trimmed, &c) ?? continue;
        const desc_rest = trimAscii(trimmed[c..trimmed.len]);

        const f_o = try unsafe { alloc.dupe(u8, flg_t) }; errdefer unsafe { alloc.free(f_o); }
        const t_o = try unsafe { alloc.dupe(u8, to_t) }; errdefer unsafe { alloc.free(t_o); }
        const kt_o = try unsafe { alloc.dupe(u8, type_t) }; errdefer unsafe { alloc.free(kt_o); }
        const d_o = try unsafe { alloc.dupe(u8, desc_rest) }; errdefer unsafe { alloc.free(d_o); }
        try list.append(alloc, KeyInfo {
            id: parseHexU32(id_t) catch 0,
            flags: f_o,
            usage: parseDecI32(use_t) catch 0,
            timeout: t_o,
            permissions: parseHexU32(perm_t) catch 0,
            uid: parseDecU32(uid_t) catch 0,
            gid: parseDecI32(gid_t) catch -1,
            key_type: kt_o,
            description: d_o,
        });
    }
    return try list.toOwnedSlice(alloc);
}

/// Reads `/proc/keys`.
pub fn keys(alloc: std.mem.Allocator): ![]KeyInfo {
    const raw = try readProcFile(alloc, "/proc/keys", 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseKeys(alloc, raw);
}

/// Per-user key statistics from `/proc/key-users`.
pub struct KeyUser {
    uid: u32,
    usage: u32,
    nkeys: u32,
    nikeys: u32,
    qnkeys: u32,
    maxkeys: u32,
    qnbytes: u32,
    maxbytes: u32,
}

/// Parses `/proc/key-users` content.
pub fn parseKeyUsers(alloc: std.mem.Allocator, content: []const u8): ![]KeyUser {
    let list: std.ArrayList(KeyUser) = .empty;
    errdefer list.deinit(alloc);
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        const colon = findByteInBytes(line, ':', 0) ?? continue;
        const uid = parseDecU32(line[0..colon]) catch continue;
        const rest = line[colon + 1 .. line.len];
        let c: usize = 0;
        const usage_t = nextToken(rest, &c) ?? continue;
        const nk_t = nextToken(rest, &c) ?? continue;
        const qk_t = nextToken(rest, &c) ?? continue;
        const qb_t = nextToken(rest, &c) ?? continue;
        const s1 = findByteInBytes(nk_t, '/', 0) ?? continue;
        const s2 = findByteInBytes(qk_t, '/', 0) ?? continue;
        const s3 = findByteInBytes(qb_t, '/', 0) ?? continue;
        try list.append(alloc, KeyUser {
            uid: uid,
            usage: try parseDecU32(usage_t),
            nkeys: try parseDecU32(nk_t[0..s1]),
            nikeys: try parseDecU32(nk_t[s1 + 1 .. nk_t.len]),
            qnkeys: try parseDecU32(qk_t[0..s2]),
            maxkeys: try parseDecU32(qk_t[s2 + 1 .. qk_t.len]),
            qnbytes: try parseDecU32(qb_t[0..s3]),
            maxbytes: try parseDecU32(qb_t[s3 + 1 .. qb_t.len]),
        });
    }
    return try list.toOwnedSlice(alloc);
}

/// Reads `/proc/key-users`.
pub fn keyUsers(alloc: std.mem.Allocator): ![]KeyUser {
    const raw = try readProcFile(alloc, "/proc/key-users", 256 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseKeyUsers(alloc, raw);
}

/// A System V shared memory segment from `/proc/sysvipc/shm`.
pub struct ShmSegment {
    key: i32,
    shmid: u64,
    perms: u32,
    size: u64,
    cpid: i32,
    lpid: i32,
    nattch: u64,
    uid: u32,
    gid: u32,
    cuid: u32,
    cgid: u32,
    atime: i64,
    dtime: i64,
    ctime: i64,
    rss: u64?,
    swap: u64?,
}

/// Parses `/proc/sysvipc/shm` content.
pub fn parseShmSegments(alloc: std.mem.Allocator, content: []const u8): ![]ShmSegment {
    let list: std.ArrayList(ShmSegment) = .empty;
    errdefer list.deinit(alloc);
    let lc: usize = 0;
    * = nextLine(content, &lc); // header
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0) continue;
        let c: usize = 0;
        const key_v = try parseDecI32(nextToken(trimmed, &c) ?? continue);
        const shmid_v = try parseDecU64(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const perms_v = try parseDecU32(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const size_v = try parseDecU64(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const cpid_v = try parseDecI32(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const lpid_v = try parseDecI32(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const nattch_v = try parseDecU64(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const uid_v = try parseDecU32(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const gid_v = try parseDecU32(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const cuid_v = try parseDecU32(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const cgid_v = try parseDecU32(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const atime_v = try parseDecI64(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const dtime_v = try parseDecI64(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const ctime_v = try parseDecI64(nextToken(trimmed, &c) ?? return ProcError.ParseError);
        const rss_v: u64? = if (t := nextToken(trimmed, &c)) try parseDecU64(t) else null;
        const swap_v: u64? = if (t := nextToken(trimmed, &c)) try parseDecU64(t) else null;
        try list.append(alloc, ShmSegment {
            key: key_v, shmid: shmid_v, perms: perms_v, size: size_v, cpid: cpid_v, lpid: lpid_v,
            nattch: nattch_v, uid: uid_v, gid: gid_v, cuid: cuid_v, cgid: cgid_v,
            atime: atime_v, dtime: dtime_v, ctime: ctime_v, rss: rss_v, swap: swap_v,
        });
    }
    return try list.toOwnedSlice(alloc);
}

/// Reads `/proc/sysvipc/shm`.
pub fn sharedMemorySegments(alloc: std.mem.Allocator): ![]ShmSegment {
    const raw = try readProcFile(alloc, "/proc/sysvipc/shm", 512 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseShmSegments(alloc, raw);
}

/// A buddy allocator free-page line from `/proc/buddyinfo`.
pub struct BuddyInfoEntry {
    node: u32,
    zone: []u8,
    counts: []u64,

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.zone); }
        unsafe { alloc.free(_.counts); }
    }
}

/// Parses `/proc/buddyinfo` content.
pub fn parseBuddyInfo(alloc: std.mem.Allocator, content: []const u8): ![]BuddyInfoEntry {
    let list: std.ArrayList(BuddyInfoEntry) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        let c: usize = 0;
        const t_node = nextToken(line, &c) ?? continue;
        if (!bytesEq(t_node, "Node")) continue;
        const num_tok = nextToken(line, &c) ?? continue;
        const num_clean = if (num_tok.len > 0 && num_tok[num_tok.len - 1] == ',') num_tok[0 .. num_tok.len - 1] else num_tok;
        const node = try parseDecU32(num_clean);
        * = nextToken(line, &c) ?? continue; // "zone"
        const zone_tok = nextToken(line, &c) ?? continue;
        let counts: std.ArrayList(u64) = .empty;
        errdefer counts.deinit(alloc);
        while (cnt_t := nextToken(line, &c)) {
            try counts.append(alloc, parseDecU64(cnt_t) catch break);
        }
        try list.append(alloc, BuddyInfoEntry {
            node: node,
            zone: try unsafe { alloc.dupe(u8, zone_tok) },
            counts: try counts.toOwnedSlice(alloc),
        });
    }
    return try list.toOwnedSlice(alloc);
}

/// Reads `/proc/buddyinfo`.
pub fn buddyinfo(alloc: std.mem.Allocator): ![]BuddyInfoEntry {
    const raw = try readProcFile(alloc, "/proc/buddyinfo", 256 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseBuddyInfo(alloc, raw);
}

/// A softirq counter row from `/proc/softirqs`.
pub struct SoftIrqEntry {
    name: []u8,
    per_cpu: []u64,

    pub fn total(): u64 {
        let sum: u64 = 0;
        for (v of _.per_cpu) { sum += v; }
        return sum;
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.per_cpu); }
    }
}

/// Parses `/proc/softirqs` content.
pub fn parseSoftirqs(alloc: std.mem.Allocator, content: []const u8): ![]SoftIrqEntry {
    let list: std.ArrayList(SoftIrqEntry) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    * = nextLine(content, &lc); // CPU0 CPU1 ...
    while (line := nextLine(content, &lc)) {
        const colon = findByteInBytes(line, ':', 0) ?? continue;
        const name = trimAscii(line[0..colon]);
        if (name.len == 0) continue;
        const rest = line[colon + 1 .. line.len];
        let c: usize = 0;
        let vals: std.ArrayList(u64) = .empty;
        errdefer vals.deinit(alloc);
        while (tok := nextToken(rest, &c)) {
            try vals.append(alloc, parseDecU64(tok) catch break);
        }
        try list.append(alloc, SoftIrqEntry {
            name: try unsafe { alloc.dupe(u8, name) },
            per_cpu: try vals.toOwnedSlice(alloc),
        });
    }
    return try list.toOwnedSlice(alloc);
}

/// Reads `/proc/softirqs`.
pub fn softirqs(alloc: std.mem.Allocator): ![]SoftIrqEntry {
    const raw = try readProcFile(alloc, "/proc/softirqs", 512 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseSoftirqs(alloc, raw);
}
