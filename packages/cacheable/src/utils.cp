// Utilities, enums, TTL math, hashing, and stats for cacheable
import { strEq, isDigit } from "cap:ascii";
import { sha256, sha512 } from "cap:crypto";
const std = @import("std");

pub err CacheableError {
    InvalidTtl,
    InvalidHash,
    StoreError,
    KeyNotFound,
    OutOfMemory,
}

pub enum CacheableHooks {
    BEFORE_SET,
    AFTER_SET,
    BEFORE_SET_MANY,
    AFTER_SET_MANY,
    BEFORE_GET,
    AFTER_GET,
    BEFORE_GET_MANY,
    AFTER_GET_MANY,
    BEFORE_SECONDARY_SETS_PRIMARY,
}

pub enum CacheableEvents {
    ERROR,
    CACHE_HIT,
    CACHE_MISS,
}

pub enum CacheableSyncEvents {
    ERROR,
    SET,
    DELETE,
}

pub enum HashAlgorithm {
    SHA256,
    SHA512,
    DJB2,
    FNV1A,
}

pub struct PerStoreTtl {
    pub primary: u64? = null,
    pub secondary: u64? = null,
}

pub fn nowMs(): i64 {
    const Timespec = std.os.linux.timespec;
    let ts = Timespec{ .sec = 0, .nsec = 0 };
    * = std.os.linux.clock_gettime(.REALTIME, &ts);
    return @as(i64, @intCast(ts.sec)) * 1000 + @divTrunc(@as(i64, @intCast(ts.nsec)), 1_000_000);
}

pub fn shorthandToMilliseconds(input: []const u8): CacheableError!u64 {
    if (input.len == 0) return CacheableError.InvalidTtl;
    let i: usize = 0;
    while (i < input.len and input[i] == ' ') : (i += 1) {}
    const num_start = i;
    while (i < input.len and isDigit(input[i])) : (i += 1) {}
    if (i == num_start) return CacheableError.InvalidTtl;
    const val = std.fmt.parseInt(u64, input[num_start..i], 10) catch return CacheableError.InvalidTtl;
    while (i < input.len and input[i] == ' ') : (i += 1) {}
    const unit = input[i..];
    if (unit.len == 0 or strEq(unit, "ms")) return val;
    if (strEq(unit, "s") or strEq(unit, "sec") or strEq(unit, "secs")) return val * 1000;
    if (strEq(unit, "m") or strEq(unit, "min") or strEq(unit, "mins")) return val * 60 * 1000;
    if (strEq(unit, "h") or strEq(unit, "hr") or strEq(unit, "hrs")) return val * 3600 * 1000;
    if (strEq(unit, "d") or strEq(unit, "day") or strEq(unit, "days")) return val * 86400 * 1000;
    return CacheableError.InvalidTtl;
}

pub fn shorthandToTime(input: []const u8, current_ms: i64): CacheableError!i64 {
    const delta = try shorthandToMilliseconds(input);
    return current_ms + @as(i64, @intCast(delta));
}

pub fn getCascadingTtl(instance_ttl: u64?, store_ttl: u64?, explicit_ttl: u64?): u64? {
    if (e := explicit_ttl) {
        if (e > 0) return e;
    }
    if (s := store_ttl) {
        if (s > 0) return s;
    }
    if (inst := instance_ttl) {
        if (inst > 0) return inst;
    }
    return null;
}

pub fn capTtl(ttl_ms: u64?, max_ttl_ms: u64?): u64? {
    const max_v = max_ttl_ms orelse return ttl_ms;
    if (max_v == 0) return ttl_ms;
    const t_v = ttl_ms orelse return max_v;
    return if (t_v < max_v) t_v else max_v;
}

pub fn calculateTtlFromExpiration(cascade_ttl_ms: u64?, expires_ms: i64?, current_ms: i64): u64? {
    if (exp := expires_ms) {
        if (exp <= current_ms) return 1;
        const remaining: u64 = @intCast(exp - current_ms);
        if (ct := cascade_ttl_ms) {
            return if (remaining < ct) remaining else ct;
        }
        return remaining;
    }
    return cascade_ttl_ms;
}

pub fn resolvePerStoreTtl(scalar_ttl: u64?, per_store: PerStoreTtl?): PerStoreTtl {
    if (ps := per_store) return ps;
    return PerStoreTtl{ .primary = scalar_ttl, .secondary = scalar_ttl };
}

pub fn hash(alloc: std.mem.Allocator, data: []const u8, alg: HashAlgorithm): CacheableError![]u8 {
    if (alg == HashAlgorithm.SHA256) {
        const digest = sha256(data);
        return unsafe { alloc.dupe(u8, digest) } catch return CacheableError.OutOfMemory;
    }
    if (alg == HashAlgorithm.SHA512) {
        const digest = sha512(data);
        return unsafe { alloc.dupe(u8, digest) } catch return CacheableError.OutOfMemory;
    }
    if (alg == HashAlgorithm.DJB2) {
        let h: u32 = 5381;
        for (b of data) {
            h = ((h << 5) +% h) +% @as(u32, b);
        }
        return std.fmt.allocPrint(alloc, "{x:0>8}", .{h}) catch return CacheableError.OutOfMemory;
    }
    let h: u64 = 14695981039346656037;
    for (b of data) {
        h ^= @as(u64, b);
        h *%= 1099511628211;
    }
    return std.fmt.allocPrint(alloc, "{x:0>16}", .{h}) catch return CacheableError.OutOfMemory;
}

pub struct CacheableStats {
    pub enabled: bool = false,
    pub hits: u64 = 0,
    pub misses: u64 = 0,
    pub gets: u64 = 0,
    pub sets: u64 = 0,
    pub deletes: u64 = 0,
    pub clears: u64 = 0,
    pub count: usize = 0,
    pub ksize: usize = 0,
    pub vsize: usize = 0,

    pub static fn init(enabled: bool): CacheableStats {
        return CacheableStats{ .enabled = enabled };
    }

    pub fn incrementHits(*_) {
        if (_.enabled) _.hits += 1;
    }
    pub fn incrementMisses(*_) {
        if (_.enabled) _.misses += 1;
    }
    pub fn incrementGets(*_) {
        if (_.enabled) _.gets += 1;
    }
    pub fn incrementSets(*_) {
        if (_.enabled) _.sets += 1;
    }
    pub fn incrementDeletes(*_) {
        if (_.enabled) _.deletes += 1;
    }
    pub fn incrementClears(*_) {
        if (_.enabled) _.clears += 1;
    }
    pub fn incrementKSize(*_, delta: usize) {
        if (_.enabled) _.ksize += delta;
    }
    pub fn decrementKSize(*_, delta: usize) {
        if (_.enabled) _.ksize = if (delta >= _.ksize) 0 else _.ksize - delta;
    }
    pub fn incrementVSize(*_, delta: usize) {
        if (_.enabled) _.vsize += delta;
    }
    pub fn decrementVSize(*_, delta: usize) {
        if (_.enabled) _.vsize = if (delta >= _.vsize) 0 else _.vsize - delta;
    }
    pub fn incrementCount(*_) {
        if (_.enabled) _.count += 1;
    }
    pub fn decrementCount(*_) {
        if (_.enabled and _.count > 0) _.count -= 1;
    }

    pub fn hitRate(): f64 {
        const total = _.hits + _.misses;
        if (total == 0) return 0.0;
        return @as(f64, @floatFromInt(_.hits)) / @as(f64, @floatFromInt(total));
    }

    pub fn reset(*_) {
        _.hits = 0;
        _.misses = 0;
        _.gets = 0;
        _.sets = 0;
        _.deletes = 0;
        _.clears = 0;
        _.count = 0;
        _.ksize = 0;
        _.vsize = 0;
    }
}
