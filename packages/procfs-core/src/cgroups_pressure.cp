// /proc/cgroups, /proc/<pid>/cgroup, /proc/pressure/* (PSI), and /proc/crypto parsers.
// Mirrors crates.io/procfs-core/src/cgroups.rs, pressure.rs, and crypto.rs.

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
    parseF32,
} from "./error.cp";

// ============================================================================
// Cgroups (/proc/cgroups & /proc/<pid>/cgroup)
// ============================================================================

/// A cgroup controller entry from `/proc/cgroups`.
pub struct CGroupController {
    name: []u8,
    hierarchy: u32,
    num_cgroups: u32,
    enabled: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
    }
}

pub struct CGroupControllers {
    entries: std.ArrayListUnmanaged(CGroupController),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !CGroupControllers {
        let out = CGroupControllers { entries: std.ArrayListUnmanaged(CGroupController).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0 or trimmed[0] == '#') { continue; }
            let sp = SplitWhitespace.init(trimmed);
            const name_s = sp.next() orelse continue;
            const hier_s = sp.next() orelse return error.Incomplete;
            const num_s = sp.next() orelse return error.Incomplete;
            const en_s = sp.next() orelse return error.Incomplete;
            try out.entries.append(alloc, CGroupController {
                name: try unsafe { alloc.dupe(u8, name_s) },
                hierarchy: try parseU32(hier_s),
                num_cgroups: try parseU32(num_s),
                enabled: (try parseU32(en_s)) != 0,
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

/// A process cgroup membership line from `/proc/<pid>/cgroup`.
pub struct ProcessCGroup {
    hierarchy: u32,
    controllers: std.ArrayListUnmanaged([]u8),
    pathname: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (c of _.controllers.items) { unsafe { alloc.free(c); } }
        _.controllers.deinit(alloc);
        if (_.pathname.len > 0) { unsafe { alloc.free(_.pathname); } _.pathname = &.{}; }
    }
}

pub struct ProcessCGroups {
    entries: std.ArrayListUnmanaged(ProcessCGroup),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !ProcessCGroups {
        let out = ProcessCGroups { entries: std.ArrayListUnmanaged(ProcessCGroup).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            const p1 = splitOnce(trimmed, ':') orelse return error.Incomplete;
            const p2 = splitOnce(p1.right, ':') orelse return error.Incomplete;
            const hier = try parseU32(p1.left);

            let ctrls = ManagedVec<[]u8>.init(alloc);
            errdefer {
                for (c of ctrls.items) { unsafe { alloc.free(c); } }
                ctrls.deinit();
            }
            if (p2.left.len > 0) {
                let start: usize = 0;
                while (start < p2.left.len) {
                    let end = start;
                    while (end < p2.left.len and p2.left[end] != ',') { end += 1; }
                    if (end > start) {
                        try ctrls.push(try unsafe { alloc.dupe(u8, p2.left[start..end]) });
                    }
                    start = if (end < p2.left.len) end + 1 else p2.left.len;
                }
            }
            const path_c = try unsafe { alloc.dupe(u8, p2.right) };
            try out.entries.append(alloc, ProcessCGroup {
                hierarchy: hier,
                controllers: ctrls,
                pathname: path_c,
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
// Pressure Stall Information (/proc/pressure/{cpu,memory,io})
// ============================================================================

/// A single PSI line (`some avg10=0.00 avg60=0.00 avg300=0.00 total=12345`).
pub struct PressureRecord {
    avg10: f32,
    avg60: f32,
    avg300: f32,
    total: u64,

    pub static fn parseLine(line: []const u8): !PressureRecord {
        let sp = SplitWhitespace.init(line);
        * = sp.next() orelse return error.Incomplete; // "some" or "full"
        let avg10: f32 = 0.0;
        let avg60: f32 = 0.0;
        let avg300: f32 = 0.0;
        let total: u64 = 0;
        let seen: u32 = 0;

        while (tok := sp.next()) {
            const pair = splitOnce(tok, '=') orelse continue;
            if (std.mem.eql(u8, pair.left, "avg10")) {
                avg10 = try parseF32(pair.right);
                seen += 1;
            }
            if (std.mem.eql(u8, pair.left, "avg60")) {
                avg60 = try parseF32(pair.right);
                seen += 1;
            }
            if (std.mem.eql(u8, pair.left, "avg300")) {
                avg300 = try parseF32(pair.right);
                seen += 1;
            }
            if (std.mem.eql(u8, pair.left, "total")) {
                total = try parseU64(pair.right);
                seen += 1;
            }
        }
        if (seen < 4) {
            return error.Incomplete;
        }
        return PressureRecord {
            avg10: avg10,
            avg60: avg60,
            avg300: avg300,
            total: total,
        };
    }
}

/// CPU pressure stall information (`/proc/pressure/cpu`).
pub struct CpuPressure {
    some: PressureRecord,
    full: PressureRecord?,

    pub static fn parse(data: []const u8): !CpuPressure {
        let lines = LineIter.init(data);
        let some_opt: PressureRecord? = null;
        let full_opt: PressureRecord? = null;
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (startsWith(trimmed, "some ")) {
                some_opt = try PressureRecord.parseLine(trimmed);
            } else if (startsWith(trimmed, "full ")) {
                full_opt = try PressureRecord.parseLine(trimmed);
            }
        }
        const some_val = some_opt orelse return error.Incomplete;
        return CpuPressure { some: some_val, full: full_opt };
    }
}

/// Memory pressure stall information (`/proc/pressure/memory`).
pub struct MemoryPressure {
    some: PressureRecord,
    full: PressureRecord,

    pub static fn parse(data: []const u8): !MemoryPressure {
        let lines = LineIter.init(data);
        let some_opt: PressureRecord? = null;
        let full_opt: PressureRecord? = null;
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (startsWith(trimmed, "some ")) {
                some_opt = try PressureRecord.parseLine(trimmed);
            } else if (startsWith(trimmed, "full ")) {
                full_opt = try PressureRecord.parseLine(trimmed);
            }
        }
        return MemoryPressure {
            some: some_opt orelse return error.Incomplete,
            full: full_opt orelse return error.Incomplete,
        };
    }
}

/// IO pressure stall information (`/proc/pressure/io`).
pub struct IoPressure {
    some: PressureRecord,
    full: PressureRecord,

    pub static fn parse(data: []const u8): !IoPressure {
        let lines = LineIter.init(data);
        let some_opt: PressureRecord? = null;
        let full_opt: PressureRecord? = null;
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (startsWith(trimmed, "some ")) {
                some_opt = try PressureRecord.parseLine(trimmed);
            } else if (startsWith(trimmed, "full ")) {
                full_opt = try PressureRecord.parseLine(trimmed);
            }
        }
        return IoPressure {
            some: some_opt orelse return error.Incomplete,
            full: full_opt orelse return error.Incomplete,
        };
    }
}

// ============================================================================
// Crypto Table (/proc/crypto)
// ============================================================================

pub enum SelfTest: u8 {
    passed,
    unknown,
    failed,
}

pub enum CryptoAlgType: u8 {
    skcipher,
    cipher,
    shash,
    ahash,
    aead,
    rng,
    larval,
    akcipher,
    kpp,
    compression,
    scomp,
    unknown,
}

/// A single algorithm stanza from `/proc/crypto`.
pub struct CryptoBlock {
    name: []u8,
    driver: []u8,
    module: []u8,
    priority: i64,
    refcnt: i64,
    selftest: SelfTest,
    internal: bool,
    fips_allowed: bool,
    alg_type: CryptoAlgType,
    blocksize: u64?,
    min_keysize: u64?,
    max_keysize: u64?,
    ivsize: u64?,
    chunksize: u64?,
    walksize: u64?,
    digestsize: u64?,
    maxauthsize: u64?,
    seedsize: u64?,
    is_async: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
        if (_.driver.len > 0) { unsafe { alloc.free(_.driver); } _.driver = &.{}; }
        if (_.module.len > 0) { unsafe { alloc.free(_.module); } _.module = &.{}; }
    }
}

/// Parsed `/proc/crypto` table of kernel cryptographic algorithms.
pub struct CryptoTable {
    blocks: std.ArrayListUnmanaged(CryptoBlock),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !CryptoTable {
        let out = CryptoTable { blocks: std.ArrayListUnmanaged(CryptoBlock).empty };
        errdefer out.deinit(alloc);

        let cur = emptyCryptoBlock();
        let has_fields = false;
        errdefer cur.deinit(alloc);

        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) {
                if (has_fields) {
                    try out.blocks.append(alloc, cur);
                    cur = emptyCryptoBlock();
                    has_fields = false;
                }
                continue;
            }
            const pair = splitOnce(trimmed, ':') orelse continue;
            const k = trimAscii(pair.left);
            const v = trimAscii(pair.right);
            has_fields = true;

            if (std.mem.eql(u8, k, "name")) {
                if (cur.name.len > 0) { unsafe { alloc.free(cur.name); } }
                cur.name = try unsafe { alloc.dupe(u8, v) };
            }
            if (std.mem.eql(u8, k, "driver")) {
                if (cur.driver.len > 0) { unsafe { alloc.free(cur.driver); } }
                cur.driver = try unsafe { alloc.dupe(u8, v) };
            }
            if (std.mem.eql(u8, k, "module")) {
                if (cur.module.len > 0) { unsafe { alloc.free(cur.module); } }
                cur.module = try unsafe { alloc.dupe(u8, v) };
            }
            if (std.mem.eql(u8, k, "priority")) {
                cur.priority = parseI64(v) catch 0;
            }
            if (std.mem.eql(u8, k, "refcnt")) {
                cur.refcnt = parseI64(v) catch 0;
            }
            if (std.mem.eql(u8, k, "selftest")) {
                cur.selftest = if (std.mem.eql(u8, v, "passed")) SelfTest.passed
                    else if (std.mem.eql(u8, v, "unknown")) SelfTest.unknown
                    else SelfTest.failed;
            }
            if (std.mem.eql(u8, k, "internal")) {
                cur.internal = std.mem.eql(u8, v, "yes");
            }
            if (std.mem.eql(u8, k, "fips")) {
                cur.fips_allowed = std.mem.eql(u8, v, "yes");
            }
            if (std.mem.eql(u8, k, "async")) {
                cur.is_async = std.mem.eql(u8, v, "yes");
            }
            if (std.mem.eql(u8, k, "type")) {
                cur.alg_type = parseCryptoType(v);
            }
            if (std.mem.eql(u8, k, "blocksize")) {
                cur.blocksize = parseU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "min keysize")) {
                cur.min_keysize = parseU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "max keysize")) {
                cur.max_keysize = parseU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "ivsize")) {
                cur.ivsize = parseU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "chunksize")) {
                cur.chunksize = parseU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "walksize")) {
                cur.walksize = parseU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "digestsize")) {
                cur.digestsize = parseU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "maxauthsize")) {
                cur.maxauthsize = parseU64(v) catch null;
            }
            if (std.mem.eql(u8, k, "seedsize")) {
                cur.seedsize = parseU64(v) catch null;
            }
        }
        if (has_fields) {
            try out.blocks.append(alloc, cur);
        } else {
            cur.deinit(alloc);
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*b of _.blocks.items) { b.deinit(alloc); }
        _.blocks.deinit(alloc);
    }

    pub fn len(): usize { return _.blocks.items.len; }

    pub fn findByName(name: []const u8): CryptoBlock? {
        for (b of _.blocks.items) {
            if (std.mem.eql(u8, b.name, name)) {
                return b;
            }
        }
        return null;
    }
}

fn emptyCryptoBlock(): CryptoBlock {
    return CryptoBlock {
        name: &.{},
        driver: &.{},
        module: &.{},
        priority: 0,
        refcnt: 0,
        selftest: SelfTest.unknown,
        internal: false,
        fips_allowed: false,
        alg_type: CryptoAlgType.unknown,
        blocksize: null,
        min_keysize: null,
        max_keysize: null,
        ivsize: null,
        chunksize: null,
        walksize: null,
        digestsize: null,
        maxauthsize: null,
        seedsize: null,
        is_async: false,
    };
}

fn parseCryptoType(v: []const u8): CryptoAlgType {
    if (std.mem.eql(u8, v, "skcipher") or std.mem.eql(u8, v, "ablkcipher") or std.mem.eql(u8, v, "blkcipher")) {
        return CryptoAlgType.skcipher;
    }
    if (std.mem.eql(u8, v, "cipher")) { return CryptoAlgType.cipher; }
    if (std.mem.eql(u8, v, "shash")) { return CryptoAlgType.shash; }
    if (std.mem.eql(u8, v, "ahash")) { return CryptoAlgType.ahash; }
    if (std.mem.eql(u8, v, "aead")) { return CryptoAlgType.aead; }
    if (std.mem.eql(u8, v, "rng")) { return CryptoAlgType.rng; }
    if (std.mem.eql(u8, v, "larval")) { return CryptoAlgType.larval; }
    if (std.mem.eql(u8, v, "akcipher")) { return CryptoAlgType.akcipher; }
    if (std.mem.eql(u8, v, "kpp")) { return CryptoAlgType.kpp; }
    if (std.mem.eql(u8, v, "compression")) { return CryptoAlgType.compression; }
    if (std.mem.eql(u8, v, "scomp")) { return CryptoAlgType.scomp; }
    return CryptoAlgType.unknown;
}
