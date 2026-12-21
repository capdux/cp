// Zone, UnpackedZone, Country, binary search, unpack, and transition lookup
// Ported from moment-timezone.js (v0.6.6)

const std = @import("std");
import {
    INF_UNTIL_MS,
    TzError,
    charCodeToInt,
    decodeBase60SpaceList,
    intToUntil,
    parsePopulation,
} from "./base60.cp";

pub struct ParsePolicy {
    pub move_invalid_forward: bool = true;
    pub move_ambiguous_forward: bool = false;
}

pub struct UnpackedZone {
    pub name: []u8,
    pub abbrs: [][]u8,
    pub offsets: []f64,
    pub untils: []f64,
    pub population: i64,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (a of _.abbrs) unsafe { allocator.free(a); }
        unsafe { allocator.free(_.abbrs); }
        unsafe { allocator.free(_.offsets); }
        unsafe { allocator.free(_.untils); }
    }

    pub fn clone(allocator: std.mem.Allocator): UnpackedZone! {
        const name_copy = try unsafe { allocator.dupe(u8, _.name) };
        errdefer { unsafe { allocator.free(name_copy); } }
        let abbrs_copy = try unsafe { allocator.alloc([]u8, _.abbrs.len) };
        let filled: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < filled) : (k += 1) unsafe { allocator.free(abbrs_copy[k]); }
            unsafe { allocator.free(abbrs_copy); }
        }
        let idx: usize = 0;
        while (idx < _.abbrs.len) : (idx += 1) {
            abbrs_copy[idx] = try unsafe { allocator.dupe(u8, _.abbrs[idx]) };
            filled += 1;
        }
        const offsets_copy = try unsafe { allocator.dupe(f64, _.offsets) };
        errdefer { unsafe { allocator.free(offsets_copy); } }
        const untils_copy = try unsafe { allocator.dupe(f64, _.untils) };
        return UnpackedZone{
            .name = name_copy,
            .abbrs = abbrs_copy,
            .offsets = offsets_copy,
            .untils = untils_copy,
            .population = _.population,
        };
    }
}

/// Binary search matching upstream `closest(num, arr)` in moment-timezone.js.
pub fn closest(num: f64, arr: []const f64): isize {
    const len = arr.len;
    if (len == 0) return -1;
    if (num < arr[0]) return 0;
    if (len > 1 && std.math.isPositiveInf(arr[len - 1]) && num >= arr[len - 2]) {
        return @as(isize, @intCast(len - 1));
    }
    if (num >= arr[len - 1]) return -1;

    let lo: usize = 0;
    let hi: usize = len - 1;
    while (hi - lo > 1) {
        const mid = (lo + hi) / 2;
        if (arr[mid] <= num) lo = mid else hi = mid;
    }
    return @as(isize, @intCast(hi));
}

pub fn splitByChar(allocator: std.mem.Allocator, text: string, delim: u8): ([][]const u8)! {
    let parts = std.ArrayList([]const u8).empty;
    errdefer parts.deinit(allocator);
    let start: usize = 0;
    let i: usize = 0;
    while (i <= text.len) : (i += 1) {
        if (i == text.len || text[i] == delim) {
            try parts.append(allocator, text[start .. i]);
            start = i + 1;
        }
    }
    return parts.toOwnedSlice(allocator);
}

/// Unpack a Moment Timezone packed string: `"Name|ABBRS|OFFSETS|INDICES|UNTILS|POP"`.
pub fn unpack(allocator: std.mem.Allocator, packed_str: string): UnpackedZone! {
    const fields = try splitByChar(allocator, packed_str, '|');
    defer { unsafe { allocator.free(fields); } }
    if (fields.len < 5) return error.InvalidPackedZone;

    const abbr_pool = try splitByChar(allocator, fields[1], ' ');
    defer { unsafe { allocator.free(abbr_pool); } }
    const offset_pool = try decodeBase60SpaceList(allocator, fields[2]);
    defer { unsafe { allocator.free(offset_pool); } }
    const idx_str = fields[3];
    const count = idx_str.len;
    if (count == 0) return error.InvalidPackedZone;

    const until_deltas = try decodeBase60SpaceList(allocator, fields[4]);
    defer { unsafe { allocator.free(until_deltas); } }
    const pop: i64 = if (fields.len > 5) parsePopulation(fields[5]) else 0;

    const name_copy = try unsafe { allocator.dupe(u8, fields[0]) };
    errdefer { unsafe { allocator.free(name_copy); } }
    let abbrs = try unsafe { allocator.alloc([]u8, count) };
    let filled: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < filled) : (k += 1) unsafe { allocator.free(abbrs[k]); }
        unsafe { allocator.free(abbrs); }
    }
    let offsets = try unsafe { allocator.alloc(f64, count) };
    errdefer { unsafe { allocator.free(offsets); } }

    let i: usize = 0;
    while (i < count) : (i += 1) {
        const raw_idx = charCodeToInt(idx_str[i]);
        if (raw_idx < 0) return error.InvalidPackedZone;
        const pool_idx = @as(usize, @intCast(raw_idx));
        if (pool_idx >= abbr_pool.len || pool_idx >= offset_pool.len) return error.InvalidPackedZone;
        abbrs[i] = try unsafe { allocator.dupe(u8, abbr_pool[pool_idx]) };
        filled += 1;
        offsets[i] = offset_pool[pool_idx];
    }
    const untils = try intToUntil(allocator, until_deltas, count);
    return UnpackedZone{
        .name = name_copy,
        .abbrs = abbrs,
        .offsets = offsets,
        .untils = untils,
        .population = pop,
    };
}

/// Compiled timezone object holding transitions, offsets (minutes west of UTC), abbreviations, and population.
pub struct Zone {
    pub name: []u8,
    pub abbrs: [][]u8,
    pub offsets: []f64,
    pub untils: []f64,
    pub population: i64,

    pub static fn fromPacked(allocator: std.mem.Allocator, packed_str: string): Zone! {
        const u = try unpack(allocator, packed_str);
        return Zone{ .name = u.name, .abbrs = u.abbrs, .offsets = u.offsets, .untils = u.untils, .population = u.population };
    }

    pub static fn fromUnpacked(allocator: std.mem.Allocator, u: UnpackedZone): Zone! {
        const c = try u.clone(allocator);
        return Zone{ .name = c.name, .abbrs = c.abbrs, .offsets = c.offsets, .untils = c.untils, .population = c.population };
    }

    pub static fn createUtcDefault(allocator: std.mem.Allocator): Zone! {
        const name_copy = try unsafe { allocator.dupe(u8, "UTC") };
        errdefer { unsafe { allocator.free(name_copy); } }
        let abbrs = try unsafe { allocator.alloc([]u8, 1) };
        errdefer { unsafe { allocator.free(abbrs); } }
        abbrs[0] = try unsafe { allocator.dupe(u8, "UTC") };
        errdefer { unsafe { allocator.free(abbrs[0]); } }
        let offsets = try unsafe { allocator.alloc(f64, 1) };
        errdefer { unsafe { allocator.free(offsets); } }
        offsets[0] = 0.0;
        let untils = try unsafe { allocator.alloc(f64, 1) };
        untils[0] = INF_UNTIL_MS;
        return Zone{ .name = name_copy, .abbrs = abbrs, .offsets = offsets, .untils = untils, .population = 0 };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (a of _.abbrs) unsafe { allocator.free(a); }
        unsafe { allocator.free(_.abbrs); }
        unsafe { allocator.free(_.offsets); }
        unsafe { allocator.free(_.untils); }
    }

    pub fn transitionIndex(timestamp_ms: f64): usize? {
        const idx = closest(timestamp_ms, _.untils);
        if (idx < 0) return null;
        return @as(usize, @intCast(idx));
    }

    pub fn abbr(timestamp_ms: f64): string {
        const idx = _.transitionIndex(timestamp_ms) ?? return "";
        return _.abbrs[idx];
    }

    pub fn utcOffset(timestamp_ms: f64): f64 {
        const idx = _.transitionIndex(timestamp_ms) ?? return 0.0;
        return _.offsets[idx];
    }

    pub fn offset(timestamp_ms: f64): f64 {
        return _.utcOffset(timestamp_ms);
    }

    pub fn parseWithPolicy(local_timestamp_ms: f64, policy: ParsePolicy): f64 {
        if (_.untils.len == 0) return 0.0;
        const max = _.untils.len - 1;
        let i: usize = 0;
        while (i < max) : (i += 1) {
            let off = _.offsets[i];
            const off_next = _.offsets[i + 1];
            if (off < off_next && policy.move_ambiguous_forward) {
                off = off_next;
            } else if (off > off_next && policy.move_invalid_forward) {
                off = off_next;
            }
            if (local_timestamp_ms < _.untils[i] - (off * 60000.0)) {
                return _.offsets[i];
            }
        }
        return _.offsets[max];
    }

    pub fn parse(local_timestamp_ms: f64): f64 {
        return _.parseWithPolicy(local_timestamp_ms, ParsePolicy{});
    }

    pub fn isDst(timestamp_ms: f64): bool {
        if (_.offsets.len <= 1) return false;
        const cur = _.utcOffset(timestamp_ms);
        let max_off = _.offsets[0];
        for (o of _.offsets) {
            if (o > max_off) max_off = o;
        }
        return cur < max_off;
    }
}

pub struct Country {
    pub name: []u8,
    pub zones: [][]u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (z of _.zones) unsafe { allocator.free(z); }
        unsafe { allocator.free(_.zones); }
    }
}

pub struct ZoneOffsetEntry {
    pub name: string,
    pub offset: f64,
}
