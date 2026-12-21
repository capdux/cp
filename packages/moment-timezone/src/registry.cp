// TzRegistry, ZonedMoment, ZoneScore guessing, country/link lookup, and builtin IANA data
// Ported from moment-timezone.js (v0.6.6)

const std = @import("std");
import { ManagedVec } from "cap:col";

import { TzError, extractUpperLetters, normalizeName, toUpperCopy } from "./base60.cp";
import { Country, ParsePolicy, Zone, ZoneOffsetEntry, splitByChar } from "./zone.cp";
import { CivilParts, MS_PER_MINUTE, civilFromEpochMs, epochMsFromCivil, formatZonedIso } from "./utils.cp";

pub struct OffsetSample {
    pub at_ms: f64,
    pub offset_west_min: f64,
    pub abbr: string,
}

pub struct ZoneScore {
    pub zone_name: string,
    pub population: i64,
    pub offset_score: f64,
    pub abbr_score: u32,

    pub fn scoreOffsetAt(*_, allocator: std.mem.Allocator, zone: *const Zone, sample: OffsetSample): void! {
        _.offset_score += @abs(zone.utcOffset(sample.at_ms) - sample.offset_west_min);
        const upper = try extractUpperLetters(allocator, zone.abbr(sample.at_ms));
        defer { unsafe { allocator.free(upper); } }
        if (sample.abbr.len > 0 && !std.mem.eql(u8, upper, sample.abbr)) _.abbr_score += 1;
    }
}

pub struct ZonedMoment {
    pub epoch_ms: i64,
    pub zone_name: string,
    pub offset_west_min: f64,
    pub abbr_str: string,

    pub fn utcOffsetMinutes(): i32 {
        return -@as(i32, @intFromFloat(@round(_.offset_west_min)));
    }
    pub fn zoneAbbr(): string { return _.abbr_str; }
    pub fn tzName(): string { return _.zone_name; }
    pub fn valueOf(): i64 { return _.epoch_ms; }
    pub fn unix(): i64 { return @divFloor(_.epoch_ms, 1000); }

    pub fn localParts(): CivilParts {
        return civilFromEpochMs(_.epoch_ms - @as(i64, @intFromFloat(@round(_.offset_west_min))) * MS_PER_MINUTE);
    }
    pub fn utcParts(): CivilParts {
        return civilFromEpochMs(_.epoch_ms);
    }
    pub fn formatIso(allocator: std.mem.Allocator): ([]u8)! {
        return try formatZonedIso(allocator, _.epoch_ms, _.offset_west_min, false);
    }
    pub fn toIsoUtc(allocator: std.mem.Allocator): ([]u8)! {
        return try formatZonedIso(allocator, _.epoch_ms, 0.0, true);
    }
}

pub struct TzDataBundle {
    pub version: string,
    pub zones: []const string,
    pub links: []const string,
    pub countries: []const string,
}

fn lessThanConstBytes(_: void, a: []const u8, b: []const u8): bool {
    return std.mem.order(u8, a, b) == .lt;
}

fn lessThanZoneScore(_: void, a: ZoneScore, b: ZoneScore): bool {
    if (a.offset_score != b.offset_score) return a.offset_score < b.offset_score;
    if (a.abbr_score != b.abbr_score) return a.abbr_score < b.abbr_score;
    if (a.population != b.population) return a.population > b.population;
    return std.mem.order(u8, b.zone_name, a.zone_name) == .lt;
}

pub struct TzRegistry {
    allocator: std.mem.Allocator,
    zones: std.StringHashMap(Zone),
    links: std.StringHashMap([]u8),
    names_map: std.StringHashMap([]u8),
    countries_map: std.StringHashMap(Country),
    data_version: []u8,
    default_zone_name: ([]u8)?,
    pub policy: ParsePolicy,

    pub static fn init(allocator: std.mem.Allocator): TzRegistry {
        return TzRegistry{
            .allocator = allocator,
            .zones = std.StringHashMap(Zone).init(allocator),
            .links = std.StringHashMap([]u8).init(allocator),
            .names_map = std.StringHashMap([]u8).init(allocator),
            .countries_map = std.StringHashMap(Country).init(allocator),
            .data_version = "",
            .default_zone_name = null,
            .policy = ParsePolicy{},
        };
    }

    pub fn deinit(*_) {
        let zit = _.zones.iterator();
        while (entry := zit.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
            entry.value_ptr.deinit(_.allocator);
        }
        _.zones.deinit();

        let lit = _.links.iterator();
        while (entry := lit.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
            unsafe { _.allocator.free(entry.value_ptr.*); }
        }
        _.links.deinit();

        let nit = _.names_map.iterator();
        while (entry := nit.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
            unsafe { _.allocator.free(entry.value_ptr.*); }
        }
        _.names_map.deinit();

        let cit = _.countries_map.iterator();
        while (entry := cit.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
            entry.value_ptr.deinit(_.allocator);
        }
        _.countries_map.deinit();

        if (_.data_version.len > 0) unsafe { _.allocator.free(_.data_version); }
        if (dn := _.default_zone_name) unsafe { _.allocator.free(dn); }
    }

    pub fn dataVersion(): string { return _.data_version; }

    pub fn addZone(*_, packed_str: string): void! {
        let z = try Zone.fromPacked(_.allocator, packed_str);
        errdefer z.deinit(_.allocator);
        const norm = try normalizeName(_.allocator, z.name);
        errdefer { unsafe { _.allocator.free(norm); } }
        if (old := _.zones.fetchRemove(norm)) {
            unsafe { _.allocator.free(old.key); }
            let old_z = old.value;
            old_z.deinit(_.allocator);
        }
        try _.zones.put(norm, z);

        const name_key = try unsafe { _.allocator.dupe(u8, norm) };
        errdefer { unsafe { _.allocator.free(name_key); } }
        const name_val = try unsafe { _.allocator.dupe(u8, z.name) };
        errdefer { unsafe { _.allocator.free(name_val); } }
        if (old_n := _.names_map.fetchRemove(name_key)) {
            unsafe { _.allocator.free(old_n.key); }
            unsafe { _.allocator.free(old_n.value); }
        }
        try _.names_map.put(name_key, name_val);
    }

    pub fn addZones(*_, packed_list: []const string): void! {
        for (p of packed_list) try _.addZone(p);
    }

    pub fn addLink(*_, link_str: string): void! {
        const parts = try splitByChar(_.allocator, link_str, '|');
        defer { unsafe { _.allocator.free(parts); } }
        if (parts.len < 2) return;
        const n0 = try normalizeName(_.allocator, parts[0]);
        defer { unsafe { _.allocator.free(n0); } }
        const n1 = try normalizeName(_.allocator, parts[1]);
        defer { unsafe { _.allocator.free(n1); } }
        try _.putLinkPair(n0, n1, parts[0]);
        try _.putLinkPair(n1, n0, parts[1]);
    }

    fn putLinkPair(*_, src_norm: string, dst_norm: string, orig_name: string): void! {
        const lk = try unsafe { _.allocator.dupe(u8, src_norm) };
        errdefer { unsafe { _.allocator.free(lk); } }
        const lv = try unsafe { _.allocator.dupe(u8, dst_norm) };
        errdefer { unsafe { _.allocator.free(lv); } }
        if (old := _.links.fetchRemove(lk)) {
            unsafe { _.allocator.free(old.key); }
            unsafe { _.allocator.free(old.value); }
        }
        try _.links.put(lk, lv);

        const nk = try unsafe { _.allocator.dupe(u8, src_norm) };
        errdefer { unsafe { _.allocator.free(nk); } }
        const nv = try unsafe { _.allocator.dupe(u8, orig_name) };
        errdefer { unsafe { _.allocator.free(nv); } }
        if (old_n := _.names_map.fetchRemove(nk)) {
            unsafe { _.allocator.free(old_n.key); }
            unsafe { _.allocator.free(old_n.value); }
        }
        try _.names_map.put(nk, nv);
    }

    pub fn addLinks(*_, link_list: []const string): void! {
        for (l of link_list) try _.addLink(l);
    }

    pub fn addCountries(*_, entries: []const string): void! {
        for (entry of entries) {
            const parts = try splitByChar(_.allocator, entry, '|');
            defer { unsafe { _.allocator.free(parts); } }
            if (parts.len < 2) continue;
            const cc = try toUpperCopy(_.allocator, parts[0]);
            errdefer { unsafe { _.allocator.free(cc); } }
            const zparts = try splitByChar(_.allocator, parts[1], ' ');
            defer { unsafe { _.allocator.free(zparts); } }
            let zlist = try unsafe { _.allocator.alloc([]u8, zparts.len) };
            let filled: usize = 0;
            errdefer {
                let k: usize = 0;
                while (k < filled) : (k += 1) unsafe { _.allocator.free(zlist[k]); }
                unsafe { _.allocator.free(zlist); }
            }
            let idx: usize = 0;
            while (idx < zparts.len) : (idx += 1) {
                zlist[idx] = try unsafe { _.allocator.dupe(u8, zparts[idx]) };
                filled += 1;
            }
            const key_copy = try unsafe { _.allocator.dupe(u8, cc) };
            errdefer { unsafe { _.allocator.free(key_copy); } }
            if (old := _.countries_map.fetchRemove(key_copy)) {
                unsafe { _.allocator.free(old.key); }
                let old_c = old.value;
                old_c.deinit(_.allocator);
            }
            try _.countries_map.put(key_copy, Country{ .name = cc, .zones = zlist });
        }
    }

    pub fn loadData(*_, data: TzDataBundle): void! {
        try _.addZones(data.zones);
        try _.addLinks(data.links);
        try _.addCountries(data.countries);
        if (_.data_version.len > 0) unsafe { _.allocator.free(_.data_version); }
        _.data_version = try unsafe { _.allocator.dupe(u8, data.version) };
    }

    pub fn zone(name: string): (*const Zone)? {
        const norm = normalizeName(_.allocator, name) catch return null;
        defer { unsafe { _.allocator.free(norm); } }
        if (zp := _.zones.getPtr(norm)) return zp;
        if (target := _.links.get(norm)) {
            if (zp := _.zones.getPtr(target)) return zp;
        }
        return null;
    }

    pub fn zoneExists(name: string): bool { return _.zone(name) != null; }

    pub fn names(allocator: std.mem.Allocator): ([][]const u8)! {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);
        let it = _.names_map.iterator();
        while (entry := it.next()) {
            const k = entry.key_ptr.*;
            let has_link = false;
            if (target := _.links.get(k)) has_link = _.zones.contains(target);
            if ((_.zones.contains(k) || has_link) && entry.value_ptr.*.len > 0) {
                try out.append(allocator, entry.value_ptr.*);
            }
        }
        std.mem.sort([]const u8, out.items, {}, lessThanConstBytes);
        return out.toOwnedSlice(allocator);
    }

    pub fn countries(allocator: std.mem.Allocator): ([][]const u8)! {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);
        let it = _.countries_map.keyIterator();
        while (k := it.next()) try out.append(allocator, k.*);
        std.mem.sort([]const u8, out.items, {}, lessThanConstBytes);
        return out.toOwnedSlice(allocator);
    }

    pub fn getCountry(code: string): (*const Country)? {
        const up = toUpperCopy(_.allocator, code) catch return null;
        defer { unsafe { _.allocator.free(up); } }
        return _.countries_map.getPtr(up);
    }

    pub fn zonesForCountry(allocator: std.mem.Allocator, code: string): ([][]const u8)?! {
        const c = _.getCountry(code) ?? return null;
        let out = try unsafe { allocator.alloc([]const u8, c.zones.len) };
        let idx: usize = 0;
        while (idx < c.zones.len) : (idx += 1) out[idx] = c.zones[idx];
        std.mem.sort([]const u8, out, {}, lessThanConstBytes);
        return out;
    }

    pub fn zonesForCountryWithOffset(allocator: std.mem.Allocator, code: string, at_ms: f64): ([]ZoneOffsetEntry)?! {
        const znames = (try _.zonesForCountry(allocator, code)) ?? return null;
        defer { unsafe { allocator.free(znames); } }
        let out = try unsafe { allocator.alloc(ZoneOffsetEntry, znames.len) };
        let idx: usize = 0;
        while (idx < znames.len) : (idx += 1) {
            const zn = znames[idx];
            const off: f64 = if (z := _.zone(zn)) z.utcOffset(at_ms) else 0.0;
            out[idx] = ZoneOffsetEntry{ .name = zn, .offset = off };
        }
        return out;
    }

    pub fn countriesForZone(allocator: std.mem.Allocator, zone_name: string): ([][]const u8)! {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);
        let it = _.countries_map.iterator();
        while (entry := it.next()) {
            for (zn of entry.value_ptr.zones) {
                if (std.mem.eql(u8, zn, zone_name)) {
                    try out.append(allocator, entry.key_ptr.*);
                    break;
                }
            }
        }
        std.mem.sort([]const u8, out.items, {}, lessThanConstBytes);
        return out.toOwnedSlice(allocator);
    }

    pub fn setDefault(*_, name: string?): void! {
        if (old := _.default_zone_name) {
            unsafe { _.allocator.free(old); }
            _.default_zone_name = null;
        }
        if (n := name) _.default_zone_name = try unsafe { _.allocator.dupe(u8, n) };
    }

    pub fn defaultZone(): (*const Zone)? {
        const dn = _.default_zone_name ?? return null;
        return _.zone(dn);
    }

    pub fn guessFromOffsets(allocator: std.mem.Allocator, samples: []const OffsetSample): string?! {
        if (samples.len == 0 || _.zones.count() == 0) return null;
        let scores = ManagedVec<ZoneScore>.init(allocator);
        let it = _.zones.iterator();
        while (entry := it.next()) {
            const z = entry.value_ptr;
            let zs = ZoneScore{ .zone_name = z.name, .population = z.population, .offset_score = 0.0, .abbr_score = 0 };
            for (s of samples) try zs.scoreOffsetAt(allocator, z, s);
            try scores.push(zs);
        }
        std.mem.sort(ZoneScore, scores.items, {}, lessThanZoneScore);
        return if (scores.items.len > 0) scores.items[0].zone_name else null;
    }

    pub fn tz(epoch_ms: i64, zone_name: string): ZonedMoment! {
        const z = _.zone(zone_name) ?? return error.ZoneNotFound;
        const ts_f = @as(f64, @floatFromInt(epoch_ms));
        return ZonedMoment{ .epoch_ms = epoch_ms, .zone_name = z.name, .offset_west_min = z.utcOffset(ts_f), .abbr_str = z.abbr(ts_f) };
    }

    pub fn tzFromCivil(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8, millisecond: u16, zone_name: string): ZonedMoment! {
        const z = _.zone(zone_name) ?? return error.ZoneNotFound;
        const wall_ms = epochMsFromCivil(year, month, day, hour, minute, second, millisecond);
        const off_min = z.parseWithPolicy(@as(f64, @floatFromInt(wall_ms)), _.policy);
        const utc_ms = wall_ms + @as(i64, @intFromFloat(@round(off_min))) * MS_PER_MINUTE;
        const utc_f = @as(f64, @floatFromInt(utc_ms));
        return ZonedMoment{ .epoch_ms = utc_ms, .zone_name = z.name, .offset_west_min = z.utcOffset(utc_f), .abbr_str = z.abbr(utc_f) };
    }

    pub fn convertZone(m: ZonedMoment, target_zone: string, keep_local_time: bool): ZonedMoment! {
        if (!keep_local_time) return try _.tz(m.epoch_ms, target_zone);
        const p = m.localParts();
        return try _.tzFromCivil(p.year, p.month, p.day, p.hour, p.minute, p.second, p.millisecond, target_zone);
    }

    pub fn loadBuiltinCommonZones(*_): void! {
        const builtin_zones: [10]string = [
            "Etc/UTC|UTC|0|0||0",
            "America/New_York|EST EDT|50 40|01010101010101010101010|1Vz90 1zb0 Op0 1zb0 Rd0 1zb0 Op0 1zb0 Op0 1zb0 Op0 1zb0 Op0 1zb0 Rd0 1zb0 Op0 1zb0 Op0 1zb0 Op0 1zb0|21e6",
            "America/Chicago|CST CDT|60 50|01010101010101010101010|1Vza0 1zb0 Op0 1zb0 Rd0 1zb0 Op0 1zb0 Op0 1zb0 Op0 1zb0 Op0 1zb0 Rd0 1zb0 Op0 1zb0 Op0 1zb0 Op0 1zb0|92e5",
            "America/Los_Angeles|PST PDT|80 70|01010101010101010101010|1Vzc0 1zb0 Op0 1zb0 Rd0 1zb0 Op0 1zb0 Op0 1zb0 Op0 1zb0 Op0 1zb0 Rd0 1zb0 Op0 1zb0 Op0 1zb0 Op0 1zb0|15e6",
            "Europe/London|GMT BST|0 -10|01010101010101010101010|1VzH0 1qM0 WM0 1qM0 WM0 1qM0 11A0 1o00 11A0 1o00 11A0 1o00 11A0 1qM0 WM0 1qM0 WM0 1qM0 11A0 1o00 11A0 1o00|10e6",
            "Europe/Berlin|CET CEST|-10 -20|01010101010101010101010|1VzH0 1qM0 WM0 1qM0 WM0 1qM0 11A0 1o00 11A0 1o00 11A0 1o00 11A0 1qM0 WM0 1qM0 WM0 1qM0 11A0 1o00 11A0 1o00|41e5",
            "Asia/Tokyo|JST|-90|0||38e6",
            "Asia/Shanghai|CST|-80|0||23e6",
            "Asia/Kolkata|IST|-5u|0||15e6",
            "Australia/Sydney|AEDT AEST|-b0 -a0|01010101010101010101010|1VzO0 1cM0 1cM0 1cM0 1cM0 1cM0 1cM0 1cM0 1fA0 1cM0 1cM0 1cM0 1cM0 1cM0 1cM0 1cM0 1cM0 1cM0 1cM0 1cM0 1fA0 1cM0|40e5",
        ];
        const builtin_links: [9]string = [
            "Etc/UTC|UTC",
            "Etc/UTC|GMT",
            "America/New_York|US/Eastern",
            "America/Chicago|US/Central",
            "America/Los_Angeles|US/Pacific",
            "Europe/London|GB",
            "Asia/Tokyo|Japan",
            "Asia/Shanghai|PRC",
            "Asia/Kolkata|Asia/Calcutta",
        ];
        const builtin_countries: [7]string = [
            "US|America/New_York America/Chicago America/Los_Angeles",
            "GB|Europe/London",
            "DE|Europe/Berlin",
            "JP|Asia/Tokyo",
            "CN|Asia/Shanghai",
            "IN|Asia/Kolkata",
            "AU|Australia/Sydney",
        ];
        try _.loadData(TzDataBundle{
            .version = "2026a-builtin",
            .zones = &builtin_zones,
            .links = &builtin_links,
            .countries = &builtin_countries,
        });
    }
}
