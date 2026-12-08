// Comprehensive test suite for packages/moment-timezone (npm/moment-timezone@0.6.6)
// Tests base60 pack/unpack, Zone transitions/DST/parse policy, pack/createLinks/filterYears/filterLinkPack,
// TzRegistry zones/links/countries/guessing/conversion/ISO formatting.

const std = @import("std");
import {
    VERSION,
    INF_UNTIL_MS,
    ParsePolicy,
    UnpackedZone,
    Zone,
    Country,
    OffsetSample,
    ZonedMoment,
    TzDataBundle,
    TzRegistry,
    charCodeToInt,
    unpackBase60,
    packBase60,
    normalizeName,
    packPopulation,
    closest,
    unpack,
    pack,
    packCountry,
    zonesAreEqual,
    createLinks,
    filterYears,
    filterLinkPack,
    civilFromEpochMs,
    epochMsFromCivil,
    formatZonedIso,
} from "../../packages/moment-timezone/src/index.cp";

fn expectTrue(cond: bool, msg: string): void! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{ msg });
        return error.TestExpectedEqual;
    }
}

fn expectNear(a: f64, b: f64, eps: f64, msg: string): void! {
    if (@abs(a - b) > eps) {
        std.debug.print("FAIL: {s} (got {d}, expected {d})\n", .{ msg, a, b });
        return error.TestExpectedEqual;
    }
}

fn testBase60(allocator: std.mem.Allocator): void! {
    try expectTrue(std.mem.eql(u8, VERSION, "0.6.6"), "VERSION should be 0.6.6");
    try expectTrue(charCodeToInt('0') == 0, "charCodeToInt('0')");
    try expectTrue(charCodeToInt('a') == 10, "charCodeToInt('a')");
    try expectTrue(charCodeToInt('A') == 36, "charCodeToInt('A')");
    try expectTrue(charCodeToInt('X') == 59, "charCodeToInt('X')");

    try expectNear(unpackBase60("0"), 0.0, 1e-9, "unpackBase60 0");
    try expectNear(unpackBase60("10"), 60.0, 1e-9, "unpackBase60 10");
    try expectNear(unpackBase60("-50"), -300.0, 1e-9, "unpackBase60 -50");
    try expectNear(unpackBase60("-5u"), -330.0, 1e-9, "unpackBase60 -5u (IST -5:30)");
    try expectNear(unpackBase60("1.u"), 1.5, 1e-9, "unpackBase60 1.u");
    try expectNear(unpackBase60("-1.u"), -1.5, 1e-9, "unpackBase60 -1.u");

    const p0 = try packBase60(allocator, 0.0, 1);
    defer allocator.free(p0);
    try expectTrue(std.mem.eql(u8, p0, "0"), "packBase60(0)");

    const p300 = try packBase60(allocator, 300.0, 1);
    defer allocator.free(p300);
    try expectTrue(std.mem.eql(u8, p300, "50"), "packBase60(300) == 50");

    const p_ist = try packBase60(allocator, -330.0, 1);
    defer allocator.free(p_ist);
    try expectTrue(std.mem.eql(u8, p_ist, "-5u"), "packBase60(-330) == -5u");

    const p_frac = try packBase60(allocator, 1.5, 2);
    defer allocator.free(p_frac);
    try expectTrue(std.mem.eql(u8, p_frac, "1.u"), "packBase60(1.5) == 1.u");

    const norm = try normalizeName(allocator, "America/New_York");
    defer allocator.free(norm);
    try expectTrue(std.mem.eql(u8, norm, "america_new_york"), "normalizeName");

    const pop = try packPopulation(allocator, 21_000_000);
    defer allocator.free(pop);
    try expectTrue(std.mem.eql(u8, pop, "21e6"), "packPopulation 21e6");
}

fn testZoneUnpackAndTransitions(allocator: std.mem.Allocator): void! {
    // Simple 2-transition zone: EST (+300) until 2024-03-10 07:00 UTC, EDT (+240) until 2024-11-03 06:00 UTC, then EST (+300)
    const t_spring = @as(f64, @floatFromInt(epochMsFromCivil(2024, 3, 10, 7, 0, 0, 0)));
    const t_fall = @as(f64, @floatFromInt(epochMsFromCivil(2024, 11, 3, 6, 0, 0, 0)));

    let abbrs = try allocator.alloc([]u8, 3);
    abbrs[0] = try allocator.dupe(u8, "EST");
    abbrs[1] = try allocator.dupe(u8, "EDT");
    abbrs[2] = try allocator.dupe(u8, "EST");
    let offsets = try allocator.alloc(f64, 3);
    offsets[0] = 300.0;
    offsets[1] = 240.0;
    offsets[2] = 300.0;
    let untils = try allocator.alloc(f64, 3);
    untils[0] = t_spring;
    untils[1] = t_fall;
    untils[2] = INF_UNTIL_MS;

    let raw = UnpackedZone{
        .name = try allocator.dupe(u8, "America/New_York"),
        .abbrs = abbrs,
        .offsets = offsets,
        .untils = untils,
        .population = 21_000_000,
    };
    defer raw.deinit(allocator);

    const packed_str = try pack(allocator, raw);
    defer allocator.free(packed_str);

    let z = try Zone.fromPacked(allocator, packed_str);
    defer z.deinit(allocator);

    try expectTrue(std.mem.eql(u8, z.name, "America/New_York"), "zone name roundtrip");
    try expectTrue(z.population == 21_000_000, "zone population roundtrip");

    // Winter check: 2024-01-15 12:00 UTC -> EST (+300)
    const jan = @as(f64, @floatFromInt(epochMsFromCivil(2024, 1, 15, 12, 0, 0, 0)));
    try expectNear(z.utcOffset(jan), 300.0, 1e-6, "Jan offset EST");
    try expectTrue(std.mem.eql(u8, z.abbr(jan), "EST"), "Jan abbr EST");
    try expectTrue(!z.isDst(jan), "Jan not DST");

    // Summer check: 2024-07-04 12:00 UTC -> EDT (+240)
    const jul = @as(f64, @floatFromInt(epochMsFromCivil(2024, 7, 4, 12, 0, 0, 0)));
    try expectNear(z.utcOffset(jul), 240.0, 1e-6, "Jul offset EDT");
    try expectTrue(std.mem.eql(u8, z.abbr(jul), "EDT"), "Jul abbr EDT");
    try expectTrue(z.isDst(jul), "Jul is DST");

    // Spring-forward gap: 2024-03-10 02:30 local -> invalid time
    const gap_local = @as(f64, @floatFromInt(epochMsFromCivil(2024, 3, 10, 2, 30, 0, 0)));
    try expectNear(z.parseWithPolicy(gap_local, ParsePolicy{ .move_invalid_forward = true, .move_ambiguous_forward = false }), 300.0, 1e-6, "gap moveInvalidForward=true");
    try expectNear(z.parseWithPolicy(gap_local, ParsePolicy{ .move_invalid_forward = false, .move_ambiguous_forward = false }), 240.0, 1e-6, "gap moveInvalidForward=false");

    // Fall-back overlap: 2024-11-03 01:30 local -> ambiguous time
    const amb_local = @as(f64, @floatFromInt(epochMsFromCivil(2024, 11, 3, 1, 30, 0, 0)));
    try expectNear(z.parseWithPolicy(amb_local, ParsePolicy{ .move_invalid_forward = true, .move_ambiguous_forward = false }), 240.0, 1e-6, "ambiguous default EDT");
    try expectNear(z.parseWithPolicy(amb_local, ParsePolicy{ .move_invalid_forward = true, .move_ambiguous_forward = true }), 300.0, 1e-6, "ambiguous moveAmbiguousForward=true EST");
}

fn testUtilsFilterAndLinks(allocator: std.mem.Allocator): void! {
    let z1 = try unpack(allocator, "Zone/Primary|EST EDT|50 40|010|1Vz90 1zb0|50e5");
    defer z1.deinit(allocator);
    let z2 = try unpack(allocator, "Zone/Alias|EST EDT|50 40|010|1Vz90 1zb0|10e5");
    defer z2.deinit(allocator);

    try expectTrue(zonesAreEqual(z1, z2), "zonesAreEqual true");

    const inputs: [2]UnpackedZone = [z2, z1];
    const no_links: [0][]const u8 = [];
    let linked = try createLinks(allocator, "2026a", &inputs, &no_links);
    defer linked.deinit(allocator);

    try expectTrue(linked.zones.len == 1, "deduped to 1 leader zone");
    try expectTrue(std.mem.eql(u8, linked.zones[0].name, "Zone/Primary"), "higher population becomes leader");
    try expectTrue(linked.links.len == 1, "1 link generated");
    try expectTrue(std.mem.eql(u8, linked.links[0], "Zone/Primary|Zone/Alias"), "link format");

    let filtered = try filterYears(allocator, z1, 2025, 2030);
    defer filtered.deinit(allocator);
    try expectTrue(filtered.untils.len >= 1, "filterYears produces >= 1 transition");
    try expectTrue(std.math.isPositiveInf(filtered.untils[filtered.untils.len - 1]), "filterYears ends with Inf");

    const no_countries: [0]Country = [];
    let bundle = try filterLinkPack(allocator, "2026a", &inputs, &no_links, &no_countries, 2020, 2030);
    defer bundle.deinit(allocator);
    try expectTrue(bundle.zones.len == 1, "filterLinkPack zones");
    try expectTrue(bundle.links.len == 1, "filterLinkPack links");
}

fn testRegistryAndGuessing(allocator: std.mem.Allocator): void! {
    let reg = TzRegistry.init(allocator);
    defer reg.deinit();
    try reg.loadBuiltinCommonZones();

    try expectTrue(std.mem.eql(u8, reg.dataVersion(), "2026a-builtin"), "dataVersion");
    try expectTrue(reg.zoneExists("America/New_York"), "America/New_York exists");
    try expectTrue(reg.zoneExists("US/Eastern"), "US/Eastern link exists");
    try expectTrue(reg.zoneExists("america/new_york"), "case-insensitive lookup");
    try expectTrue(reg.zoneExists("UTC"), "UTC link exists");
    try expectTrue(!reg.zoneExists("Mars/Olympus"), "unknown zone returns false");

    const all_names = try reg.names(allocator);
    defer allocator.free(all_names);
    try expectTrue(all_names.len >= 18, "names includes zones and links");

    const us_zones = (try reg.zonesForCountry(allocator, "us")) orelse return error.TestExpectedEqual;
    defer allocator.free(us_zones);
    try expectTrue(us_zones.len == 3, "US has 3 builtin zones");

    const ny_countries = try reg.countriesForZone(allocator, "America/New_York");
    defer allocator.free(ny_countries);
    try expectTrue(ny_countries.len == 1 && std.mem.eql(u8, ny_countries[0], "US"), "countriesForZone");

    // Convert 2024-07-04 12:00:00 UTC -> Asia/Tokyo (+09:00 => 21:00:00+09:00)
    const utc_ms = epochMsFromCivil(2024, 7, 4, 12, 0, 0, 0);
    const tokyo = try reg.tz(utc_ms, "Asia/Tokyo");
    try expectTrue(tokyo.utcOffsetMinutes() == 540, "Tokyo offset +540");
    try expectTrue(std.mem.eql(u8, tokyo.zoneAbbr(), "JST"), "Tokyo abbr JST");
    const tokyo_iso = try tokyo.formatIso(allocator);
    defer allocator.free(tokyo_iso);
    try expectTrue(std.mem.eql(u8, tokyo_iso, "2024-07-04T21:00:00+09:00"), "Tokyo ISO string");

    // Convert instant to Asia/Kolkata (+05:30 => 17:30:00+05:30)
    const kolkata = try reg.convertZone(tokyo, "Asia/Kolkata", false);
    const kol_iso = try kolkata.formatIso(allocator);
    defer allocator.free(kol_iso);
    try expectTrue(std.mem.eql(u8, kol_iso, "2024-07-04T17:30:00+05:30"), "Kolkata ISO string");

    // Guess timezone from Tokyo samples (-540 west min, JST)
    const samples: [2]OffsetSample = [
        OffsetSample{ .at_ms = @as(f64, @floatFromInt(epochMsFromCivil(2024, 1, 1, 0, 0, 0, 0))), .offset_west_min = -540.0, .abbr = "JST" },
        OffsetSample{ .at_ms = @as(f64, @floatFromInt(epochMsFromCivil(2024, 7, 1, 0, 0, 0, 0))), .offset_west_min = -540.0, .abbr = "JST" },
    ];
    const guessed = (try reg.guessFromOffsets(allocator, &samples)) orelse return error.TestExpectedEqual;
    try expectTrue(std.mem.eql(u8, guessed, "Asia/Tokyo"), "guessFromOffsets picks Asia/Tokyo");

    // Default zone
    try reg.setDefault("Europe/London");
    const def_z = reg.defaultZone() orelse return error.TestExpectedEqual;
    try expectTrue(std.mem.eql(u8, def_z.name, "Europe/London"), "setDefault/defaultZone");
}

pub fn main(): void! {
    const allocator = std.heap.page_allocator;

    try testBase60(allocator);
    try testZoneUnpackAndTransitions(allocator);
    try testUtilsFilterAndLinks(allocator);
    try testRegistryAndGuessing(allocator);

    std.debug.print("PASS: moment-timezone@0.6.6 all tests passed!\n", .{});
}
