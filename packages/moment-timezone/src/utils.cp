// Packing, link deduplication, year filtering, and civil date helpers
// Ported from moment-timezone-utils.js (v0.6.6) with cap:time reuse

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { INF_UNTIL_MS, TzError, packBase60, packPopulation } from "./base60.cp";
import { Country, UnpackedZone } from "./zone.cp";

pub fn daysFromCivil(y_in: i32, m_in: u8, d_in: u8): i64 {
    const y: i64 = @as(i64, y_in) - (if (m_in <= 2) @as(i64, 1) else @as(i64, 0));
    const era: i64 = @divFloor(y, 400);
    const yoe: u64 = @as(u64, @intCast(y - era * 400));
    const mp: u64 = @as(u64, if (m_in > 2) m_in - 3 else m_in + 9);
    const doy: u64 = (153 * mp + 2) / 5 + @as(u64, d_in) - 1;
    const doe: u64 = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + @as(i64, @intCast(doe)) - 719468;
}

pub fn weekdayFromDays(z: i64): u8 {
    return @as(u8, @intCast(@mod(z + 4, 7)));
}

pub const MS_PER_SECOND: i64 = 1000;
pub const MS_PER_MINUTE: i64 = 60_000;
pub const MS_PER_HOUR: i64 = 3_600_000;
pub const MS_PER_DAY: i64 = 86_400_000;

pub struct CivilParts {
    pub year: i32,
    pub month: u8,
    pub day: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,
    pub millisecond: u16,
    pub weekday: u8,
}

pub fn civilFromDays(z_in: i64): struct { year: i32, month: u8, day: u8 } {
    const z = z_in + 719468;
    const era: i64 = @divFloor(z, 146097);
    const doe: u64 = @as(u64, @intCast(z - era * 146097));
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const y: i64 = @as(i64, @intCast(yoe)) + era * 400;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u64 = (5 * doy + 2) / 153;
    const d: u8 = @as(u8, @intCast(doy - (153 * mp + 2) / 5 + 1));
    const m: u8 = @as(u8, @intCast(if (mp < 10) mp + 3 else mp - 9));
    const year_adj: i32 = @as(i32, @intCast(y + (if (m <= 2) @as(i64, 1) else @as(i64, 0))));
    return .{ .year = year_adj, .month = m, .day = d };
}

pub fn civilFromEpochMs(epoch_ms: i64): CivilParts {
    const days = @divFloor(epoch_ms, MS_PER_DAY);
    const rem_day = epoch_ms - days * MS_PER_DAY;
    const ymd = civilFromDays(days);
    const hour = @as(u8, @intCast(@divTrunc(rem_day, MS_PER_HOUR)));
    const rem_h = rem_day - @as(i64, hour) * MS_PER_HOUR;
    const minute = @as(u8, @intCast(@divTrunc(rem_h, MS_PER_MINUTE)));
    const rem_m = rem_h - @as(i64, minute) * MS_PER_MINUTE;
    const second = @as(u8, @intCast(@divTrunc(rem_m, MS_PER_SECOND)));
    const ms = @as(u16, @intCast(rem_m - @as(i64, second) * MS_PER_SECOND));
    return CivilParts{
        .year = ymd.year,
        .month = ymd.month,
        .day = ymd.day,
        .hour = hour,
        .minute = minute,
        .second = second,
        .millisecond = ms,
        .weekday = weekdayFromDays(days),
    };
}

pub fn epochMsFromCivil(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8, millisecond: u16): i64 {
    return daysFromCivil(year, month, day) * MS_PER_DAY +
        @as(i64, hour) * MS_PER_HOUR +
        @as(i64, minute) * MS_PER_MINUTE +
        @as(i64, second) * MS_PER_SECOND +
        @as(i64, millisecond);
}

pub fn utcYearFromMs(ms: f64): i32 {
    return civilFromEpochMs(@as(i64, @intFromFloat(@floor(ms)))).year;
}

pub fn formatZonedIso(allocator: std.mem.Allocator, utc_epoch_ms: i64, offset_west_min: f64, use_z_for_utc: bool): ([]u8)! {
    const off_min_i = @as(i64, @intFromFloat(@round(offset_west_min)));
    const p = civilFromEpochMs(utc_epoch_ms - off_min_i * MS_PER_MINUTE);
    if (use_z_for_utc && off_min_i == 0) {
        return try std.fmt.allocPrint(allocator, "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}Z", .{
            @as(u32, @intCast(p.year)), p.month, p.day, p.hour, p.minute, p.second,
        });
    }
    const iso_east_min = -off_min_i;
    const sign_ch: u8 = if (iso_east_min < 0) '-' else '+';
    const abs_min: u64 = @as(u64, @intCast(if (iso_east_min < 0) -iso_east_min else iso_east_min));
    return try std.fmt.allocPrint(allocator, "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}{c}{d:0>2}:{d:0>2}", .{
        @as(u32, @intCast(p.year)), p.month, p.day, p.hour, p.minute, p.second, sign_ch, abs_min / 60, abs_min % 60,
    });
}

pub fn validatePackData(source: UnpackedZone): void! {
    if (source.name.len == 0) return error.MissingName;
    if (source.abbrs.len == 0) return error.MissingAbbrs;
    if (source.untils.len == 0) return error.MissingUntils;
    if (source.offsets.len == 0) return error.MissingOffsets;
    if (source.offsets.len != source.untils.len || source.offsets.len != source.abbrs.len) {
        return error.MismatchedArrayLengths;
    }
}

pub fn packUntils(allocator: std.mem.Allocator, untils: []const f64): ([]u8)! {
    let out = OwnedBytes.init(allocator);
    if (untils.len <= 1) return out.toOwnedSlice();
    let last: f64 = 0.0;
    let i: usize = 0;
    while (i + 1 < untils.len) : (i += 1) {
        if (i > 0) try out.appendByte(' ');
        const enc = try packBase60(allocator, @round((untils[i] - last) / 1000.0) / 60.0, 1);
        defer { unsafe { allocator.free(enc); } }
        try out.appendSlice(enc);
        last = untils[i];
    }
    return out.toOwnedSlice();
}

pub fn packAbbrsAndOffsets(allocator: std.mem.Allocator, source: UnpackedZone): ([]u8)! {
    let abbrs = ManagedVec<[]const u8>.init(allocator);
    let offsets = ManagedVec<[]u8>.init(allocator);
    defer {
        for (s of offsets.items) unsafe { allocator.free(s); }
        offsets.deinit();
    }
    let indices = OwnedBytes.init(allocator);
    let key_map = std.StringHashMap(usize).init(allocator);
    defer {
        let it = key_map.keyIterator();
        while (k := it.next()) unsafe { allocator.free(k.*); }
        key_map.deinit();
    }

    let next_index: usize = 0;
    let i: usize = 0;
    while (i < source.abbrs.len) : (i += 1) {
        const key = try std.fmt.allocPrint(allocator, "{s}|{d}", .{ source.abbrs[i], source.offsets[i] });
        if (existing := key_map.get(key)) {
            unsafe { allocator.free(key); }
            const enc_idx = try packBase60(allocator, @as(f64, @floatFromInt(existing)), 0);
            defer { unsafe { allocator.free(enc_idx); } }
            try indices.appendSlice(enc_idx);
        } else {
            try key_map.put(key, next_index);
            try abbrs.push(source.abbrs[i]);
            try offsets.push(try packBase60(allocator, @round(source.offsets[i] * 60.0) / 60.0, 1));
            const enc_idx = try packBase60(allocator, @as(f64, @floatFromInt(next_index)), 0);
            defer { unsafe { allocator.free(enc_idx); } }
            try indices.appendSlice(enc_idx);
            next_index += 1;
        }
    }

    let out = OwnedBytes.init(allocator);
    let ai: usize = 0;
    while (ai < abbrs.items.len) : (ai += 1) {
        if (ai > 0) try out.appendByte(' ');
        try out.appendSlice(abbrs.items[ai]);
    }
    try out.appendByte('|');
    let oi: usize = 0;
    while (oi < offsets.items.len) : (oi += 1) {
        if (oi > 0) try out.appendByte(' ');
        try out.appendSlice(offsets.items[oi]);
    }
    try out.appendByte('|');
    try out.appendSlice(indices.items);
    return out.toOwnedSlice();
}

pub fn pack(allocator: std.mem.Allocator, source: UnpackedZone): ([]u8)! {
    try validatePackData(source);
    const mid = try packAbbrsAndOffsets(allocator, source);
    defer { unsafe { allocator.free(mid); } }
    const untils_str = try packUntils(allocator, source.untils);
    defer { unsafe { allocator.free(untils_str); } }
    const pop_str = try packPopulation(allocator, source.population);
    defer { unsafe { allocator.free(pop_str); } }
    return try std.fmt.allocPrint(allocator, "{s}|{s}|{s}|{s}", .{ source.name, mid, untils_str, pop_str });
}

pub fn packCountry(allocator: std.mem.Allocator, country: Country): ([]u8)! {
    let out = OwnedBytes.init(allocator);
    try out.appendSlice(country.name);
    try out.appendByte('|');
    let idx: usize = 0;
    while (idx < country.zones.len) : (idx += 1) {
        if (idx > 0) try out.appendByte(' ');
        try out.appendSlice(country.zones[idx]);
    }
    return out.toOwnedSlice();
}

pub fn f64SlicesEqual(a: []const f64, b: []const f64): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (std.math.isPositiveInf(a[i]) && std.math.isPositiveInf(b[i])) continue;
        if (a[i] != b[i]) return false;
    }
    return true;
}

pub fn strSlicesEqual(a: []const []u8, b: []const []u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!std.mem.eql(u8, a[i], b[i])) return false;
    }
    return true;
}

pub fn zonesAreEqual(a: UnpackedZone, b: UnpackedZone): bool {
    return f64SlicesEqual(a.offsets, b.offsets) && strSlicesEqual(a.abbrs, b.abbrs) && f64SlicesEqual(a.untils, b.untils);
}

pub struct LinkBundle {
    pub version: []u8,
    pub zones: []UnpackedZone,
    pub links: [][]u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.version); }
        for (*z of _.zones) z.deinit(allocator);
        unsafe { allocator.free(_.zones); }
        for (l of _.links) unsafe { allocator.free(l); }
        unsafe { allocator.free(_.links); }
    }
}

fn lessThanBytes(_: void, a: []u8, b: []u8): bool {
    return std.mem.order(u8, a, b) == .lt;
}

pub fn createLinks(
    allocator: std.mem.Allocator,
    version: string,
    input_zones: []const UnpackedZone,
    existing_links: []const []const u8,
): LinkBundle! {
    let groups = std.ArrayList(std.ArrayList(usize)).empty;
    defer {
        for (*g of groups.items) g.deinit(allocator);
        groups.deinit(allocator);
    }

    let i: usize = 0;
    while (i < input_zones.len) : (i += 1) {
        const a = input_zones[i];
        let found = false;
        for (*g of groups.items) {
            const b = input_zones[g.items[0]];
            if (zonesAreEqual(a, b)) {
                if (a.population > b.population) try g.insert(allocator, 0, i) else try g.append(allocator, i);
                found = true;
                break;
            }
        }
        if (!found) {
            let new_g = ManagedVec<usize>.init(allocator);
            try new_g.push(i);
            try groups.append(allocator, new_g);
        }
    }

    let out_zones = std.ArrayList(UnpackedZone).empty;
    errdefer {
        for (*z of out_zones.items) z.deinit(allocator);
        out_zones.deinit(allocator);
    }
    let out_links = std.ArrayList([]u8).empty;
    errdefer {
        for (l of out_links.items) unsafe { allocator.free(l); }
        out_links.deinit(allocator);
    }
    for (el of existing_links) try out_links.append(allocator, try unsafe { allocator.dupe(u8, el) });
    for (g of groups.items) {
        const leader = input_zones[g.items[0]];
        try out_zones.append(allocator, try leader.clone(allocator));
        let j: usize = 1;
        while (j < g.items.len) : (j += 1) {
            try out_links.append(allocator, try std.fmt.allocPrint(allocator, "{s}|{s}", .{ leader.name, input_zones[g.items[j]].name }));
        }
    }
    std.mem.sort([]u8, out_links.items, {}, lessThanBytes);
    return LinkBundle{
        .version = try unsafe { allocator.dupe(u8, version) },
        .zones = try out_zones.toOwnedSlice(allocator),
        .links = try out_links.toOwnedSlice(allocator),
    };
}

pub fn findStartAndEndIndex(untils: []const f64, start_in: i32, end_in: i32): struct { start: usize, end: usize } {
    let start_y = start_in;
    let end_y = end_in;
    if (start_y > end_y) {
        const tmp = start_y;
        start_y = end_y;
        end_y = tmp;
    }
    let start_i: usize = 0;
    let end_i: usize = untils.len;
    let i: usize = 0;
    while (i < untils.len) : (i += 1) {
        const u = untils[i];
        if (!std.math.isFinite(u)) continue;
        const until_year = utcYearFromMs(u);
        if (until_year < start_y) start_i = i + 1;
        if (until_year > end_y && i + 1 < end_i) end_i = i + 1;
    }
    if (start_i >= untils.len && untils.len > 0) start_i = untils.len - 1;
    if (end_i <= start_i && untils.len > 0) end_i = start_i + 1;
    return .{ .start = start_i, .end = end_i };
}

pub fn filterYears(allocator: std.mem.Allocator, source: UnpackedZone, start_year: i32, end_year: i32): UnpackedZone! {
    const range = findStartAndEndIndex(source.untils, start_year, end_year);
    const len = range.end - range.start;
    const name_copy = try unsafe { allocator.dupe(u8, source.name) };
    errdefer { unsafe { allocator.free(name_copy); } }
    let abbrs = try unsafe { allocator.alloc([]u8, len) };
    let filled: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < filled) : (k += 1) unsafe { allocator.free(abbrs[k]); }
        unsafe { allocator.free(abbrs); }
    }
    let offsets = try unsafe { allocator.alloc(f64, len) };
    errdefer { unsafe { allocator.free(offsets); } }
    let untils = try unsafe { allocator.alloc(f64, len) };
    let i: usize = 0;
    while (i < len) : (i += 1) {
        const src_i = range.start + i;
        abbrs[i] = try unsafe { allocator.dupe(u8, source.abbrs[src_i]) };
        filled += 1;
        offsets[i] = source.offsets[src_i];
        untils[i] = if (i + 1 == len) INF_UNTIL_MS else source.untils[src_i];
    }
    return UnpackedZone{ .name = name_copy, .abbrs = abbrs, .offsets = offsets, .untils = untils, .population = source.population };
}

pub struct PackedBundle {
    pub version: []u8,
    pub zones: [][]u8,
    pub links: [][]u8,
    pub countries: [][]u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.version); }
        for (z of _.zones) unsafe { allocator.free(z); }
        unsafe { allocator.free(_.zones); }
        for (l of _.links) unsafe { allocator.free(l); }
        unsafe { allocator.free(_.links); }
        for (c of _.countries) unsafe { allocator.free(c); }
        unsafe { allocator.free(_.countries); }
    }
}

pub fn filterLinkPack(
    allocator: std.mem.Allocator,
    version: string,
    input_zones: []const UnpackedZone,
    input_links: []const []const u8,
    input_countries: []const Country,
    start_year: i32,
    end_year: i32,
): PackedBundle! {
    let filtered = try unsafe { allocator.alloc(UnpackedZone, input_zones.len) };
    let filled: usize = 0;
    defer {
        let k: usize = 0;
        while (k < filled) : (k += 1) filtered[k].deinit(allocator);
        unsafe { allocator.free(filtered); }
    }
    let idx: usize = 0;
    while (idx < input_zones.len) : (idx += 1) {
        filtered[idx] = try filterYears(allocator, input_zones[idx], start_year, end_year);
        filled += 1;
    }
    let linked = try createLinks(allocator, version, filtered, input_links);
    defer linked.deinit(allocator);

    let packed_zones = try unsafe { allocator.alloc([]u8, linked.zones.len) };
    let pz: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < pz) : (k += 1) unsafe { allocator.free(packed_zones[k]); }
        unsafe { allocator.free(packed_zones); }
    }
    let pi: usize = 0;
    while (pi < linked.zones.len) : (pi += 1) {
        packed_zones[pi] = try pack(allocator, linked.zones[pi]);
        pz += 1;
    }

    let links_copy = try unsafe { allocator.alloc([]u8, linked.links.len) };
    let lc: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < lc) : (k += 1) unsafe { allocator.free(links_copy[k]); }
        unsafe { allocator.free(links_copy); }
    }
    let li: usize = 0;
    while (li < linked.links.len) : (li += 1) {
        links_copy[li] = try unsafe { allocator.dupe(u8, linked.links[li]) };
        lc += 1;
    }

    let packed_countries = try unsafe { allocator.alloc([]u8, input_countries.len) };
    let pc: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < pc) : (k += 1) unsafe { allocator.free(packed_countries[k]); }
        unsafe { allocator.free(packed_countries); }
    }
    let ci: usize = 0;
    while (ci < input_countries.len) : (ci += 1) {
        packed_countries[ci] = try packCountry(allocator, input_countries[ci]);
        pc += 1;
    }

    return PackedBundle{
        .version = try unsafe { allocator.dupe(u8, version) },
        .zones = packed_zones,
        .links = links_copy,
        .countries = packed_countries,
    };
}
