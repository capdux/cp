// Type definitions for CP

export class FixedTimespan {
    utc_offset: i32,
    dst_offset: i32,
    name: &[]u8,
    fn init(utc_offset: i32, dst_offset: i32, name: &[]u8): FixedTimespan;
    fn totalOffset(): i32;
    fn isPercentZ(): bool;
}

export class Transition {
    timestamp: i64,
    span: FixedTimespan,
}

export class ZoneRecord {
    name: &[]u8,
    first: FixedTimespan,
    rest: std.ArrayListUnmanaged(Transition),
    fn init(name: &[]u8, first: FixedTimespan): ZoneRecord;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addTransition(_: auto, allocator: std.mem.Allocator, timestamp: i64, span: FixedTimespan): !void;
}

export class LinkRecord {
    target: &[]u8,
    alias: &[]u8,
}

export fn stripComments(line: &[]u8): &[]u8;
export fn convertBadChars(allocator: std.mem.Allocator, name: &[]u8): ![]u8;
export fn parseOffsetSeconds(raw: &[]u8): !i32;
export fn formatRest(allocator: std.mem.Allocator, rest: &[]Transition): ![]u8;
export class TzTable {
    allocator: std.mem.Allocator,
    zones: std.ArrayListUnmanaged(ZoneRecord),
    links: std.ArrayListUnmanaged(LinkRecord),
    tzdb_version: &[]u8,
    fn init(allocator: std.mem.Allocator, tzdb_version: &[]u8): TzTable;
    fn deinit(_: auto);
    fn addZone(_: auto, rec: ZoneRecord): !void;
    fn addLink(_: auto, target: &[]u8, alias: &[]u8): !void;
    fn findZone(name: &[]u8): ZoneRecord?;
    fn resolveLink(alias: &[]u8): (&[]u8)?;
    fn resolveZone(name: &[]u8): ZoneRecord?;
    fn totalZoneCount(): usize;
    fn parseTzdbText(_: auto, text: &[]u8): !void;
    fn generateTimezoneSource(allocator: std.mem.Allocator, uncased: bool): ![]u8;
}

export fn filterZones(allocator: std.mem.Allocator, table: &TzTable, prefix: &[]u8): ![]&[]u8;
export fn extractTopLevelRegions(allocator: std.mem.Allocator, table: &TzTable): ![]&[]u8;
export fn formatUtcOffset(allocator: std.mem.Allocator, total_seconds: i32): ![]u8;
export fn validateLinks(table: &TzTable): !void;
export fn generateDirectorySource(allocator: std.mem.Allocator, table: &TzTable): ![]u8;
export fn sortedZoneNames(allocator: std.mem.Allocator, table: &TzTable): ![]&[]u8;
export fn countZonesWithTransitions(table: &TzTable): usize;
export fn timespanAt(zone: &ZoneRecord, timestamp: i64): FixedTimespan;
export fn isCanonicalZone(table: &TzTable, name: &[]u8): bool;
export fn isLinkAlias(table: &TzTable, name: &[]u8): bool;
export fn countZonesInRegion(table: &TzTable, prefix: &[]u8): usize;
export fn normalizeOffsetString(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
