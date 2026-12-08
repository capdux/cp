// Source: crates.io/chrono-tz-build@0.5.0 (https://github.com/chronotope/chrono-tz, MIT OR Apache-2.0) | Upstream LOC: 519 -> CP LOC: 432 (83.2%)
// IANA tzdb line parser, timezone identifier sanitizer, transition table builder, and code generator.

const std = @import("std");

pub const FILTER_ENV_VAR_NAME: []const u8 = "CHRONO_TZ_TIMEZONE_FILTER";

pub const TzBuildError = error{
    InvalidLine,
    InvalidOffset,
    DuplicateZone,
    MissingTarget,
    OutOfMemory,
};

pub struct FixedTimespan {
    pub utc_offset: i32,
    pub dst_offset: i32,
    pub name: []const u8,

    pub static fn init(utc_offset: i32, dst_offset: i32, name: []const u8): FixedTimespan {
        return FixedTimespan{
            .utc_offset = utc_offset,
            .dst_offset = dst_offset,
            .name = name,
        };
    }

    pub fn totalOffset(): i32 {
        return _.utc_offset + _.dst_offset;
    }

    pub fn isPercentZ(): bool {
        return std.mem.eql(u8, _.name, "%z");
    }
}

pub struct Transition {
    pub timestamp: i64,
    pub span: FixedTimespan,
}

pub struct ZoneRecord {
    pub name: []const u8,
    pub first: FixedTimespan,
    pub rest: std.ArrayListUnmanaged(Transition),

    pub static fn init(name: []const u8, first: FixedTimespan): ZoneRecord {
        return ZoneRecord{
            .name = name,
            .first = first,
            .rest = std.ArrayListUnmanaged(Transition).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.rest.deinit(allocator);
    }

    pub fn addTransition(*_, allocator: std.mem.Allocator, timestamp: i64, span: FixedTimespan): !void {
        try _.rest.append(allocator, Transition{ .timestamp = timestamp, .span = span });
    }
}

pub struct LinkRecord {
    pub target: []const u8,
    pub alias: []const u8,
}

/// Strip `# ...` comments from a tzdb line.
pub fn stripComments(line: []const u8): []const u8 {
    if (pos := std.mem.indexOfScalar(u8, line, '#')) {
        return std.mem.trimEnd(u8, line[0..pos], " \t\r\n");
    }
    return std.mem.trimEnd(u8, line, " \t\r\n");
}

/// Convert IANA zone names (`America/New_York`, `Etc/GMT+5`, `Etc/GMT-5`, `Asia/Port-au-Prince`)
/// into valid identifier names (`America__New_York`, `Etc__GMTPlus5`, `Etc__GMTMinus5`, `Asia__PortauPrince`).
pub fn convertBadChars(allocator: std.mem.Allocator, name: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c == '/') {
            try out.appendSlice(allocator, "__");
        } else if (c == '+') {
            try out.appendSlice(allocator, "Plus");
        } else if (c == '-') {
            if (i + 1 < name.len and name[i + 1] >= '0' and name[i + 1] <= '9') {
                try out.appendSlice(allocator, "Minus");
            }
        } else {
            try out.append(allocator, c);
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Parse an IANA offset string (`"0"`, `"-5:00"`, `"+05:30"`, `"-04:56:02"`) into seconds.
pub fn parseOffsetSeconds(raw: []const u8): !i32 {
    const s = std.mem.trim(u8, raw, " \t");
    if (s.len == 0) return TzBuildError.InvalidOffset;
    let sign: i32 = 1;
    let body = s;
    if (body[0] == '-') {
        sign = -1;
        body = body[1..];
    } else if (body[0] == '+') {
        body = body[1..];
    }
    let parts: [3]i32 = .{ 0, 0, 0 };
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, body, ':');
    while (tok := it.next()) {
        if (count >= 3) return TzBuildError.InvalidOffset;
        parts[count] = std.fmt.parseInt(i32, tok, 10) catch return TzBuildError.InvalidOffset;
        count += 1;
    }
    if (count == 0) return TzBuildError.InvalidOffset;
    return sign * (parts[0] * 3600 + parts[1] * 60 + parts[2]);
}

/// Format transition list `rest` into generated source slice syntax.
pub fn formatRest(allocator: std.mem.Allocator, rest: []const Transition): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "&[\n");
    let i: usize = 0;
    while (i < rest.len) {
        const tr = rest[i];
        const line = if (tr.span.isPercentZ())
            try std.fmt.allocPrint(allocator, "    ({d}, FixedTimespan {{ utc_offset: {d}, dst_offset: {d}, name: null }}),\n", .{ tr.timestamp, tr.span.utc_offset, tr.span.dst_offset })
        else
            try std.fmt.allocPrint(allocator, "    ({d}, FixedTimespan {{ utc_offset: {d}, dst_offset: {d}, name: \"{s}\" }}),\n", .{ tr.timestamp, tr.span.utc_offset, tr.span.dst_offset, tr.span.name });
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
        i += 1;
    }
    try out.appendSlice(allocator, "]");
    return out.toOwnedSlice(allocator);
}

pub struct TzTable {
    pub allocator: std.mem.Allocator,
    pub zones: std.ArrayListUnmanaged(ZoneRecord),
    pub links: std.ArrayListUnmanaged(LinkRecord),
    pub tzdb_version: []const u8,

    pub static fn init(allocator: std.mem.Allocator, tzdb_version: []const u8): TzTable {
        return TzTable{
            .allocator = allocator,
            .zones = std.ArrayListUnmanaged(ZoneRecord).empty,
            .links = std.ArrayListUnmanaged(LinkRecord).empty,
            .tzdb_version = tzdb_version,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.zones.items.len) {
            _.zones.items[i].deinit(_.allocator);
            i += 1;
        }
        _.zones.deinit(_.allocator);
        _.links.deinit(_.allocator);
    }

    pub fn addZone(*_, rec: ZoneRecord): !void {
        if (_.findZone(rec.name) != null) return TzBuildError.DuplicateZone;
        try _.zones.append(_.allocator, rec);
    }

    pub fn addLink(*_, target: []const u8, alias: []const u8): !void {
        try _.links.append(_.allocator, LinkRecord{ .target = target, .alias = alias });
    }

    pub fn findZone(name: []const u8): ZoneRecord? {
        let i: usize = 0;
        while (i < _.zones.items.len) {
            if (std.mem.eql(u8, _.zones.items[i].name, name)) {
                return _.zones.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn resolveLink(alias: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.links.items.len) {
            if (std.mem.eql(u8, _.links.items[i].alias, alias)) {
                return _.links.items[i].target;
            }
            i += 1;
        }
        return null;
    }

    pub fn resolveZone(name: []const u8): ZoneRecord? {
        if (z := _.findZone(name)) return z;
        if (target := _.resolveLink(name)) {
            return _.findZone(target);
        }
        return null;
    }

    pub fn totalZoneCount(): usize {
        return _.zones.items.len + _.links.items.len;
    }

    /// Parse simplified IANA Zone/Link lines into the table.
    pub fn parseTzdbText(*_, text: []const u8): !void {
        let it = std.mem.splitScalar(u8, text, '\n');
        while (raw_line := it.next()) {
            const line = stripComments(raw_line);
            if (line.len == 0) continue;
            let tok_it = std.mem.tokenizeAny(u8, line, " \t");
            const kind = tok_it.next() orelse continue;
            if (std.mem.eql(u8, kind, "Zone")) {
                const zname = tok_it.next() orelse return TzBuildError.InvalidLine;
                const offset_str = tok_it.next() orelse return TzBuildError.InvalidLine;
                * = tok_it.next(); // rules field
                const fmt_name = tok_it.next() orelse "%z";
                const utc_sec = try parseOffsetSeconds(offset_str);
                try _.addZone(ZoneRecord.init(zname, FixedTimespan.init(utc_sec, 0, fmt_name)));
            } else if (std.mem.eql(u8, kind, "Link")) {
                const target = tok_it.next() orelse return TzBuildError.InvalidLine;
                const alias = tok_it.next() orelse return TzBuildError.InvalidLine;
                try _.addLink(target, alias);
            }
        }
    }

    /// Emit generated timezone enum & lookup source code.
    pub fn generateTimezoneSource(allocator: std.mem.Allocator, uncased: bool): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);

        try out.appendSlice(allocator, "// Auto-generated by chrono-tz-build\n");
        const ver_line = try std.fmt.allocPrint(allocator, "pub const IANA_TZDB_VERSION: []const u8 = \"{s}\";\n\n", .{_.tzdb_version});
        defer allocator.free(ver_line);
        try out.appendSlice(allocator, ver_line);

        try out.appendSlice(allocator, "pub const Tz = enum {\n");
        let i: usize = 0;
        while (i < _.zones.items.len) {
            const id = try convertBadChars(allocator, _.zones.items[i].name);
            defer allocator.free(id);
            const entry = try std.fmt.allocPrint(allocator, "    // {s}\n    {s},\n", .{ _.zones.items[i].name, id });
            defer allocator.free(entry);
            try out.appendSlice(allocator, entry);
            i += 1;
        }
        let li: usize = 0;
        while (li < _.links.items.len) {
            const id = try convertBadChars(allocator, _.links.items[li].alias);
            defer allocator.free(id);
            const entry = try std.fmt.allocPrint(allocator, "    // {s} -> {s}\n    {s},\n", .{ _.links.items[li].alias, _.links.items[li].target, id });
            defer allocator.free(entry);
            try out.appendSlice(allocator, entry);
            li += 1;
        }
        try out.appendSlice(allocator, "};\n\n");

        if (uncased) {
            try out.appendSlice(allocator, "pub const CASE_INSENSITIVE_LOOKUP: bool = true;\n");
        } else {
            try out.appendSlice(allocator, "pub const CASE_INSENSITIVE_LOOKUP: bool = false;\n");
        }

        const count_line = try std.fmt.allocPrint(allocator, "pub const TZ_VARIANTS_LEN: usize = {d};\n", .{_.totalZoneCount()});
        defer allocator.free(count_line);
        try out.appendSlice(allocator, count_line);

        return out.toOwnedSlice(allocator);
    }
}

/// Filter zone names by a simple substring or prefix filter (mirrors `CHRONO_TZ_TIMEZONE_FILTER`).
pub fn filterZones(allocator: std.mem.Allocator, table: *const TzTable, prefix: []const u8): ![][]const u8 {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < table.zones.items.len) {
        if (prefix.len == 0 or std.mem.startsWith(u8, table.zones.items[i].name, prefix)) {
            try out.append(allocator, table.zones.items[i].name);
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Build directory tree module declarations from slash-separated IANA zone paths.
pub fn extractTopLevelRegions(allocator: std.mem.Allocator, table: *const TzTable): ![][]const u8 {
    let regions = std.ArrayListUnmanaged([]const u8).empty;
    errdefer regions.deinit(allocator);
    let i: usize = 0;
    while (i < table.zones.items.len) {
        const zname = table.zones.items[i].name;
        if (slash := std.mem.indexOfScalar(u8, zname, '/')) {
            const region = zname[0..slash];
            let seen = false;
            let ri: usize = 0;
            while (ri < regions.items.len) {
                if (std.mem.eql(u8, regions.items[ri], region)) {
                    seen = true;
                    break;
                }
                ri += 1;
            }
            if (!seen) try regions.append(allocator, region);
        }
        i += 1;
    }
    return regions.toOwnedSlice(allocator);
}

/// Format a FixedTimespan as a signed `±HH:MM` UTC offset string.
pub fn formatUtcOffset(allocator: std.mem.Allocator, total_seconds: i32): ![]u8 {
    const sign: u8 = if (total_seconds < 0) '-' else '+';
    const abs_sec: u32 = @intCast(if (total_seconds < 0) -total_seconds else total_seconds);
    const hours = abs_sec / 3600;
    const mins = (abs_sec % 3600) / 60;
    return std.fmt.allocPrint(allocator, "{c}{d:0>2}:{d:0>2}", .{ sign, hours, mins });
}

/// Validate that all Link records in `table` reference an existing Zone target.
pub fn validateLinks(table: *const TzTable): !void {
    let i: usize = 0;
    while (i < table.links.items.len) {
        if (table.findZone(table.links.items[i].target) == null) {
            return TzBuildError.MissingTarget;
        }
        i += 1;
    }
}

/// Generate a minimal `directory.cp` region index string listing all top-level regions.
pub fn generateDirectorySource(allocator: std.mem.Allocator, table: *const TzTable): ![]u8 {
    const regions = try extractTopLevelRegions(allocator, table);
    defer allocator.free(regions);
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "// Auto-generated timezone region directory\n");
    let i: usize = 0;
    while (i < regions.len) {
        const line = try std.fmt.allocPrint(allocator, "// region: {s}\n", .{regions[i]});
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Sort zone names lexicographically in place (returning a newly allocated sorted slice).
pub fn sortedZoneNames(allocator: std.mem.Allocator, table: *const TzTable): ![][]const u8 {
    let names = try allocator.alloc([]const u8, table.zones.items.len);
    let i: usize = 0;
    while (i < table.zones.items.len) {
        names[i] = table.zones.items[i].name;
        i += 1;
    }
    // Simple insertion sort (deterministic, no extra allocations)
    let j: usize = 1;
    while (j < names.len) {
        const key = names[j];
        let k: usize = j;
        while (k > 0 and std.mem.order(u8, names[k - 1], key) == .gt) {
            names[k] = names[k - 1];
            k -= 1;
        }
        names[k] = key;
        j += 1;
    }
    return names;
}

/// Count how many zones have at least one DST/offset transition recorded.
pub fn countZonesWithTransitions(table: *const TzTable): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < table.zones.items.len) {
        if (table.zones.items[i].rest.items.len > 0) n += 1;
        i += 1;
    }
    return n;
}

/// Lookup the effective `FixedTimespan` for a zone at a given Unix `timestamp`.
pub fn timespanAt(zone: *const ZoneRecord, timestamp: i64): FixedTimespan {
    let current = zone.first;
    let i: usize = 0;
    while (i < zone.rest.items.len) {
        if (zone.rest.items[i].timestamp <= timestamp) {
            current = zone.rest.items[i].span;
        } else {
            break;
        }
        i += 1;
    }
    return current;
}

/// Check if a zone name is canonical (present in `zones` rather than only `links`).
pub fn isCanonicalZone(table: *const TzTable, name: []const u8): bool {
    return table.findZone(name) != null;
}

/// Check if a zone name is a link alias.
pub fn isLinkAlias(table: *const TzTable, name: []const u8): bool {
    return table.resolveLink(name) != null;
}

/// Count zones matching a given region prefix (e.g., `"Europe/"`).
pub fn countZonesInRegion(table: *const TzTable, prefix: []const u8): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < table.zones.items.len) {
        if (std.mem.startsWith(u8, table.zones.items[i].name, prefix)) n += 1;
        i += 1;
    }
    return n;
}

/// Parse a `Zone` offset and format it directly to `±HH:MM`.
pub fn normalizeOffsetString(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    const secs = try parseOffsetSeconds(raw);
    return formatUtcOffset(allocator, secs);
}
