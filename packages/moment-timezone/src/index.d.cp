// Type definitions for CP

export error TzError { InvalidBase60, InvalidPackedZone, MissingName, MissingAbbrs, MissingUntils, MissingOffsets, MismatchedArrayLengths, ZoneNotFound, InvalidDateTime, OutOfMemory }

export fn charCodeToInt(char_code: u8): i32;
export fn unpackBase60(input: string): f64;
export fn packBase60Fraction(allocator: std.mem.Allocator, fraction_in: f64, precision_in: i32): ![]u8;
export fn packBase60(allocator: std.mem.Allocator, number: f64, precision_in: i32): ![]u8;
export fn decodeBase60SpaceList(allocator: std.mem.Allocator, text: string): ![]f64;
export fn intToUntil(allocator: std.mem.Allocator, deltas: &[]f64, length: usize): ![]f64;
export fn normalizeName(allocator: std.mem.Allocator, name: string): ![]u8;
export fn toUpperCopy(allocator: std.mem.Allocator, text: string): ![]u8;
export fn parsePopulation(text: string): i64;
export fn packPopulation(allocator: std.mem.Allocator, number: i64): ![]u8;
export fn extractUpperLetters(allocator: std.mem.Allocator, text: string): ![]u8;
export class ParsePolicy {
    move_invalid_forward: bool,
    move_ambiguous_forward: bool,
}

export class UnpackedZone {
    name: []u8,
    abbrs: [][]u8,
    offsets: []f64,
    untils: []f64,
    population: i64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !UnpackedZone;
}

export fn closest(num: f64, arr: &[]f64): isize;
export fn splitByChar(allocator: std.mem.Allocator, text: string, delim: u8): ![]&[]u8;
export fn unpack(allocator: std.mem.Allocator, packed_str: string): !UnpackedZone;
export class Zone {
    name: []u8,
    abbrs: [][]u8,
    offsets: []f64,
    untils: []f64,
    population: i64,
    fn fromPacked(allocator: std.mem.Allocator, packed_str: string): !Zone;
    fn fromUnpacked(allocator: std.mem.Allocator, u: UnpackedZone): !Zone;
    fn createUtcDefault(allocator: std.mem.Allocator): !Zone;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn transitionIndex(timestamp_ms: f64): usize?;
    fn abbr(timestamp_ms: f64): string;
    fn utcOffset(timestamp_ms: f64): f64;
    fn offset(timestamp_ms: f64): f64;
    fn parseWithPolicy(local_timestamp_ms: f64, policy: ParsePolicy): f64;
    fn parse(local_timestamp_ms: f64): f64;
    fn isDst(timestamp_ms: f64): bool;
}

export class Country {
    name: []u8,
    zones: [][]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ZoneOffsetEntry {
    name: string,
    offset: f64,
}

export class CivilParts {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    millisecond: u16,
    weekday: u8,
}

export fn civilFromDays(z_in: i64): struct { year: i32, month: u8, day: u8 };
export fn civilFromEpochMs(epoch_ms: i64): CivilParts;
export fn epochMsFromCivil(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8, millisecond: u16): i64;
export fn utcYearFromMs(ms: f64): i32;
export fn formatZonedIso(allocator: std.mem.Allocator, utc_epoch_ms: i64, offset_west_min: f64, use_z_for_utc: bool): ![]u8;
export fn validatePackData(source: UnpackedZone): !void;
export fn packUntils(allocator: std.mem.Allocator, untils: &[]f64): ![]u8;
export fn packAbbrsAndOffsets(allocator: std.mem.Allocator, source: UnpackedZone): ![]u8;
export fn pack(allocator: std.mem.Allocator, source: UnpackedZone): ![]u8;
export fn packCountry(allocator: std.mem.Allocator, country: Country): ![]u8;
export fn f64SlicesEqual(a: &[]f64, b: &[]f64): bool;
export fn strSlicesEqual(a: &[][]u8, b: &[][]u8): bool;
export fn zonesAreEqual(a: UnpackedZone, b: UnpackedZone): bool;
export class LinkBundle {
    version: []u8,
    zones: []UnpackedZone,
    links: [][]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn createLinks(allocator: std.mem.Allocator, version: string, input_zones: &[]UnpackedZone, existing_links: &[]&[]u8): !LinkBundle;
export fn findStartAndEndIndex(untils: &[]f64, start_in: i32, end_in: i32): struct { start: usize, end: usize };
export fn filterYears(allocator: std.mem.Allocator, source: UnpackedZone, start_year: i32, end_year: i32): !UnpackedZone;
export class PackedBundle {
    version: []u8,
    zones: [][]u8,
    links: [][]u8,
    countries: [][]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn filterLinkPack(allocator: std.mem.Allocator, version: string, input_zones: &[]UnpackedZone, input_links: &[]&[]u8, input_countries: &[]Country, start_year: i32, end_year: i32): !PackedBundle;
export class OffsetSample {
    at_ms: f64,
    offset_west_min: f64,
    abbr: string,
}

export class ZoneScore {
    zone_name: string,
    population: i64,
    offset_score: f64,
    abbr_score: u32,
    fn scoreOffsetAt(_: auto, allocator: std.mem.Allocator, zone: &Zone, sample: OffsetSample): !void;
}

export class ZonedMoment {
    epoch_ms: i64,
    zone_name: string,
    offset_west_min: f64,
    abbr_str: string,
    fn utcOffsetMinutes(): i32;
    fn zoneAbbr(): string;
    fn tzName(): string;
    fn valueOf(): i64;
    fn unix(): i64;
    fn localParts(): CivilParts;
    fn utcParts(): CivilParts;
    fn formatIso(allocator: std.mem.Allocator): ![]u8;
    fn toIsoUtc(allocator: std.mem.Allocator): ![]u8;
}

export class TzDataBundle {
    version: string,
    zones: &[]string,
    links: &[]string,
    countries: &[]string,
}

export class TzRegistry {
    allocator: std.mem.Allocator,
    zones: std.StringHashMap(Zone),
    links: std.StringHashMap([]u8),
    names_map: std.StringHashMap([]u8),
    countries_map: std.StringHashMap(Country),
    data_version: []u8,
    default_zone_name: ([]u8)?,
    policy: ParsePolicy,
    fn init(allocator: std.mem.Allocator): TzRegistry;
    fn deinit(_: auto);
    fn dataVersion(): string;
    fn addZone(_: auto, packed_str: string): !void;
    fn addZones(_: auto, packed_list: &[]string): !void;
    fn addLink(_: auto, link_str: string): !void;
    fn putLinkPair(_: auto, src_norm: string, dst_norm: string, orig_name: string): !void;
    fn addLinks(_: auto, link_list: &[]string): !void;
    fn addCountries(_: auto, entries: &[]string): !void;
    fn loadData(_: auto, data: TzDataBundle): !void;
    fn zone(name: string): (&Zone)?;
    fn zoneExists(name: string): bool;
    fn names(allocator: std.mem.Allocator): ![]&[]u8;
    fn countries(allocator: std.mem.Allocator): ![]&[]u8;
    fn getCountry(code: string): (&Country)?;
    fn zonesForCountry(allocator: std.mem.Allocator, code: string): !([]&[]u8)?;
    fn zonesForCountryWithOffset(allocator: std.mem.Allocator, code: string, at_ms: f64): !([]ZoneOffsetEntry)?;
    fn countriesForZone(allocator: std.mem.Allocator, zone_name: string): ![]&[]u8;
    fn setDefault(_: auto, name: string?): !void;
    fn defaultZone(): (&Zone)?;
    fn guessFromOffsets(allocator: std.mem.Allocator, samples: &[]OffsetSample): !string?;
    fn tz(epoch_ms: i64, zone_name: string): !ZonedMoment;
    fn tzFromCivil(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8, millisecond: u16, zone_name: string): !ZonedMoment;
    fn convertZone(m: ZonedMoment, target_zone: string, keep_local_time: bool): !ZonedMoment;
    fn loadBuiltinCommonZones(_: auto): !void;
}

