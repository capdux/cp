// Port of `parse-zoneinfo/src/table.rs` — Interpreting parsed lines into a `Table`.
//
// Collects `Rule` rulesets, `Zone` / continuation zonesets, and `Link` aliases
// into an owned `Table`, with full abbreviation `Format` expansion (`Constant`,
// `Alternate` `PST/PDT`, `Placeholder` `E%sT`, and `Offset` `%z`).

const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    Year,
    Month,
    DaySpec,
    TimeSpec,
    TimeType,
    ChangeTime,
    UntilDayVal,
    Line,
    LineZoneInfo,
    LineSaving,
    Rule,
    Zone,
    Link,
    LineParser,
} from "./line.cp";

/// Errors that can occur while constructing a `Table`.
export const TableError = error {
    SurpriseContinuationLine,
    UnknownRuleset,
    DuplicateLink,
    DuplicateZone,
    InvalidFormat,
    OutOfMemory,
};

/// Returns a human-readable diagnostic message for a `TableError`.
export fn tableErrorMessage(err: TableError) -> []const u8 {
    return switch (err) {
        TableError.SurpriseContinuationLine => "continuation line follows line that isn't a zone definition line",
        TableError.UnknownRuleset => "zone definition refers to a ruleset that isn't defined",
        TableError.DuplicateLink => "link line with name that already exists",
        TableError.DuplicateZone => "zone line with name that already exists",
        TableError.InvalidFormat => "expected a constant formatting string",
        TableError.OutOfMemory => "out of memory",
    };
}

/// An owned rule definition entry inside `Table.rulesets`.
export struct RuleInfo {
    /// First year the rule applies.
    from_year: Year,
    /// Last year the rule applies (`null` means `only` / same as `from_year`).
    to_year: Year?,
    /// Month in which the rule activates.
    month: Month,
    /// Day-of-month rule activation spec.
    day: DaySpec,
    /// Time of day in seconds from midnight.
    time: i64,
    /// Reference clock frame (`Wall`, `Standard`, or `UTC`).
    time_type: TimeType,
    /// Amount of daylight-saving time to add (in seconds).
    time_to_add: i64,
    /// Optional owned abbreviation substitution letters (e.g. `"S"`, `"D"`).
    letters: ([]u8)?,

    pub static fn fromLineRule(alloc: std.mem.Allocator, rule: Rule) -> !RuleInfo {
        const owned_letters: ([]u8)? = if (l := rule.letters)
            try unsafe { alloc.dupe(u8, l) }
        else
            null;
        return RuleInfo {
            from_year: rule.from_year,
            to_year: rule.to_year,
            month: rule.month,
            day: rule.day,
            time: rule.time.spec.asSeconds(),
            time_type: rule.time.time_type,
            time_to_add: rule.time_to_add.asSeconds(),
            letters: owned_letters,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        if (l := _.letters) {
            unsafe { alloc.free(l); }
        }
    }

    /// Returns whether this rule is active in `year`.
    pub fn appliesToYear(year: i64) -> bool {
        const from_yr = _.from_year.asNumber() orelse return false;
        if (ty := _.to_year) {
            return switch (ty) {
                .Maximum => year >= from_yr,
                .Number => |to| year >= from_yr and year <= to,
                .Minimum => year == from_yr,
            };
        }
        return year == from_yr;
    }

    /// Computes the exact Unix epoch timestamp when this rule fires in `year`
    /// under the prevailing `utc_offset` and `dst_offset` (in seconds).
    pub fn absoluteDatetime(year: i64, utc_offset: i64, dst_offset: i64) -> i64 {
        const offset: i64 = switch (_.time_type) {
            .UTC => 0,
            .Standard => utc_offset,
            .Wall => utc_offset + dst_offset,
        };
        const ct = ChangeTime {
            UntilDay: UntilDayVal {
                year: Year { Number: year },
                month: _.month,
                day: _.day,
            },
        };
        return ct.toTimestamp(0, 0) + _.time - offset;
    }

    /// Returns a read-only view of the letters field if present.
    pub fn lettersSlice() -> ([]const u8)? {
        if (l := _.letters) {
            return l;
        }
        return null;
    }
}

/// Owned daylight-saving rule selector for a `ZoneInfo`.
export union(enum) Saving {
    /// No DST saving (`-`).
    NoSaving,
    /// Fixed one-off DST saving in seconds.
    OneOff: i64,
    /// Named ruleset key in `Table.rulesets`.
    Multiple: []u8,

    pub static fn fromLineSaving(alloc: std.mem.Allocator, s: LineSaving) -> !Saving {
        return switch (s) {
            .NoSaving => Saving.NoSaving,
            .OneOff => |t| Saving { OneOff: t.asSeconds() },
            .Multiple => |name| Saving { Multiple: try unsafe { alloc.dupe(u8, name) } },
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        switch (_) {
            .Multiple => |name| unsafe { alloc.free(name) },
            else => {},
        }
    }
}

/// Payload for `Format.Alternate` (`standard/dst`, e.g. `PST/PDT`).
export struct AlternateFormat {
    standard: []u8,
    dst: []u8,
}

/// Time zone abbreviation format template (`Constant`, `Alternate`, `Placeholder`, `Offset`).
export union(enum) Format {
    /// Constant abbreviation used for both standard and DST (e.g. `UTC`, `JST`).
    Constant: []u8,
    /// Slash-separated `standard/dst` pair (e.g. `GMT/BST`, `PST/PDT`).
    Alternate: AlternateFormat,
    /// `%s` placeholder replaced by `RuleInfo.letters` (e.g. `E%sT`, `CE%sT`).
    Placeholder: []u8,
    /// Special `%z` numeric offset format (`+03`, `-0530`, `+00`).
    Offset,

    /// Parses a `FORMAT` column template into a `Format`.
    pub static fn init(alloc: std.mem.Allocator, template: []const u8) -> !Format {
        if (slash_pos := std.mem.indexOfScalar(u8, template, '/')) {
            const std_part = try unsafe { alloc.dupe(u8, template[0..slash_pos]) };
            errdefer { unsafe { alloc.free(std_part); } }
            const dst_part = try unsafe { alloc.dupe(u8, template[slash_pos + 1 ..]) };
            return Format {
                Alternate: AlternateFormat { standard: std_part, dst: dst_part },
            };
        }
        if (std.mem.indexOf(u8, template, "%s") != null) {
            return Format { Placeholder: try unsafe { alloc.dupe(u8, template) } };
        }
        if (std.mem.eql(u8, template, "%z")) {
            return Format.Offset;
        }
        return Format { Constant: try unsafe { alloc.dupe(u8, template) } };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        switch (_) {
            .Constant => |s| unsafe { alloc.free(s) },
            .Placeholder => |s| unsafe { alloc.free(s) },
            .Alternate => |alt| {
                unsafe { alloc.free(alt.standard); }
                unsafe { alloc.free(alt.dst); }
            },
            .Offset => {},
        }
    }

    /// Formats the time zone abbreviation into a newly allocated UTF-8 string.
    pub fn format(
        alloc: std.mem.Allocator,
        utc_offset: i64,
        dst_offset: i64,
        letters: ([]const u8)?,
    ) -> ![]u8 {
        const l_str: []const u8 = letters orelse "";
        switch (_) {
            .Constant => |s| return try unsafe { alloc.dupe(u8, s) },
            .Placeholder => |tmpl| {
                if (idx := std.mem.indexOf(u8, tmpl, "%s")) {
                    const out_len = tmpl.len - 2 + l_str.len;
                    let out = try unsafe { alloc.alloc(u8, out_len) };
                    @memcpy(out[0..idx], tmpl[0..idx]);
                    @memcpy(out[idx .. idx + l_str.len], l_str);
                    @memcpy(out[idx + l_str.len ..], tmpl[idx + 2 ..]);
                    return out;
                }
                return try unsafe { alloc.dupe(u8, tmpl) };
            },
            .Alternate => |alt| {
                if (dst_offset == 0) {
                    return try unsafe { alloc.dupe(u8, alt.standard) };
                }
                return try unsafe { alloc.dupe(u8, alt.dst) };
            },
            .Offset => {
                const total = utc_offset + dst_offset;
                const sign: u8 = if (total < 0) '-' else '+';
                const abs_off: u64 = if (total < 0) @intCast(-total) else @intCast(total);
                const minutes = abs_off / 60;
                const mins: u8 = @intCast(minutes % 60);
                const hours: u8 = @intCast(minutes / 60);
                if (mins != 0) {
                    return try std.fmt.allocPrint(alloc, "{c}{d:0>2}{d:0>2}", .{ sign, hours, mins });
                }
                return try std.fmt.allocPrint(alloc, "{c}{d:0>2}", .{ sign, hours });
            },
        }
    }

    /// Returns a copy of the constant format string, or `TableError.InvalidFormat`.
    pub fn formatConstant(alloc: std.mem.Allocator) -> ![]u8 {
        return switch (_) {
            .Constant => |s| try unsafe { alloc.dupe(u8, s) },
            else => TableError.InvalidFormat,
        };
    }
}

/// Owned zone timespan entry inside `Table.zonesets`.
export struct ZoneInfo {
    /// Standard offset from UTC in seconds.
    offset: i64,
    /// DST rule or fixed saving.
    saving: Saving,
    /// Abbreviation format template.
    format: Format,
    /// Optional end time (`UNTIL`). `null` means valid until the end of time.
    end_time: ChangeTime?,

    pub static fn fromLineZoneInfo(alloc: std.mem.Allocator, info: LineZoneInfo) -> !ZoneInfo {
        let sav = try Saving.fromLineSaving(alloc, info.saving);
        errdefer sav.deinit(alloc);
        let fmt = try Format.init(alloc, info.format);
        return ZoneInfo {
            offset: info.utc_offset.asSeconds(),
            saving: sav,
            format: fmt,
            end_time: info.time,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        _.saving.deinit(alloc);
        _.format.deinit(alloc);
    }
}

/// Complete parsed zoneinfo database table containing rulesets, zonesets, and links.
export struct Table {
    alloc: std.mem.Allocator,
    /// Map of ruleset name -> list of `RuleInfo`.
    rulesets: std.StringHashMapUnmanaged(std.ArrayListUnmanaged(RuleInfo)),
    /// Map of zone name -> list of `ZoneInfo` timespans.
    zonesets: std.StringHashMapUnmanaged(std.ArrayListUnmanaged(ZoneInfo)),
    /// Map of link alias name -> target canonical zone name.
    links: std.StringHashMapUnmanaged([]u8),

    pub static fn init(alloc: std.mem.Allocator) -> Table {
        return Table {
            alloc: alloc,
            rulesets: std.StringHashMapUnmanaged(std.ArrayListUnmanaged(RuleInfo)).empty,
            zonesets: std.StringHashMapUnmanaged(std.ArrayListUnmanaged(ZoneInfo)).empty,
            links: std.StringHashMapUnmanaged([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        let rit = _.rulesets.iterator();
        while (entry := rit.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            for (i of 0..entry.value_ptr.items.len) {
                entry.value_ptr.items[i].deinit(_.alloc);
            }
            entry.value_ptr.deinit(_.alloc);
        }
        _.rulesets.deinit(_.alloc);

        let zit = _.zonesets.iterator();
        while (entry := zit.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            for (i of 0..entry.value_ptr.items.len) {
                entry.value_ptr.items[i].deinit(_.alloc);
            }
            entry.value_ptr.deinit(_.alloc);
        }
        _.zonesets.deinit(_.alloc);

        let lit = _.links.iterator();
        while (entry := lit.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            unsafe { _.alloc.free(entry.value_ptr.*); }
        }
        _.links.deinit(_.alloc);
    }

    /// Retrieves the zoneset for `zone_name`, automatically following `Link` aliases.
    pub fn getZoneset(zone_name: []const u8) -> ([]const ZoneInfo)? {
        if (zs := _.zonesets.get(zone_name)) {
            return zs.items;
        }
        if (target := _.links.get(zone_name)) {
            if (zs := _.zonesets.get(target)) {
                return zs.items;
            }
        }
        return null;
    }

    /// Retrieves the ruleset slice for `ruleset_name`, or `null` if undefined.
    pub fn getRuleset(ruleset_name: []const u8) -> ([]const RuleInfo)? {
        if (rs := _.rulesets.get(ruleset_name)) {
            return rs.items;
        }
        return null;
    }

    /// Resolves a link alias to its canonical target name, or `null` if not a link.
    pub fn resolveLink(alias: []const u8) -> ([]const u8)? {
        if (target := _.links.get(alias)) {
            return target;
        }
        return null;
    }

    /// Returns the number of defined canonical zonesets.
    pub fn zoneCount() -> usize {
        return _.zonesets.count();
    }

    /// Returns the number of defined rulesets.
    pub fn rulesetCount() -> usize {
        return _.rulesets.count();
    }

    /// Returns the number of defined links.
    pub fn linkCount() -> usize {
        return _.links.count();
    }
}

/// Incremental builder that constructs a `Table` from parsed `Line` values.
export struct TableBuilder {
    table: Table,
    current_zoneset_name: ([]u8)?,

    pub static fn init(alloc: std.mem.Allocator) -> TableBuilder {
        return TableBuilder {
            table: Table.init(alloc),
            current_zoneset_name: null,
        };
    }

    pub fn deinit(*_) {
        if (name := _.current_zoneset_name) {
            unsafe { _.table.alloc.free(name); }
            _.current_zoneset_name = null;
        }
        _.table.deinit();
    }

    /// Adds a single parsed `Line` to the table.
    pub fn addLine(*_, line: Line) -> !void {
        switch (line) {
            .Zone => |z| try _.addZoneLine(z),
            .Continuation => |c| try _.addContinuationLine(c),
            .Rule => |r| try _.addRuleLine(r),
            .Link => |l| try _.addLinkLine(l),
            .Space => {},
        }
    }

    /// Adds a `Zone` header line, verifying that any referenced ruleset exists
    /// and that the zone name is not duplicated.
    pub fn addZoneLine(*_, zone_line: Zone) -> !void {
        switch (zone_line.info.saving) {
            .Multiple => |rs_name| {
                if (!_.table.rulesets.contains(rs_name)) {
                    return TableError.UnknownRuleset;
                }
            },
            else => {},
        }

        if (_.table.zonesets.contains(zone_line.name)) {
            return TableError.DuplicateZone;
        }

        const alloc = _.table.alloc;
        const key = try unsafe { alloc.dupe(u8, zone_line.name) };
        errdefer { unsafe { alloc.free(key); } }

        let list = ManagedVec<ZoneInfo>.init(alloc);
        errdefer {
            for (i of 0..list.items.len) list.items[i].deinit(alloc);
            list.deinit();
        }

        let zi = try ZoneInfo.fromLineZoneInfo(alloc, zone_line.info);
        errdefer zi.deinit(alloc);
        try list.push(zi);
        try _.table.zonesets.put(alloc, key, list);

        if (prev := _.current_zoneset_name) {
            unsafe { alloc.free(prev); }
        }
        _.current_zoneset_name = try unsafe { alloc.dupe(u8, zone_line.name) };
    }

    /// Appends a continuation `ZoneInfo` line to the currently active zone.
    pub fn addContinuationLine(*_, cont_line: LineZoneInfo) -> !void {
        const cur_name = _.current_zoneset_name orelse return TableError.SurpriseContinuationLine;
        const list_ptr = _.table.zonesets.getPtr(cur_name) orelse return TableError.SurpriseContinuationLine;

        const alloc = _.table.alloc;
        let zi = try ZoneInfo.fromLineZoneInfo(alloc, cont_line);
        errdefer zi.deinit(alloc);
        try list_ptr.append(alloc, zi);
    }

    /// Adds a `Rule` line to its named ruleset (creating the ruleset if absent).
    pub fn addRuleLine(*_, rule_line: Rule) -> !void {
        const alloc = _.table.alloc;
        let ri = try RuleInfo.fromLineRule(alloc, rule_line);
        errdefer ri.deinit(alloc);

        if (existing := _.table.rulesets.getPtr(rule_line.name)) {
            try existing.append(alloc, ri);
        } else {
            const key = try unsafe { alloc.dupe(u8, rule_line.name) };
            errdefer { unsafe { alloc.free(key); } }
            let list = ManagedVec<RuleInfo>.init(alloc);
            try list.push(ri);
            try _.table.rulesets.put(alloc, key, list);
        }

        if (prev := _.current_zoneset_name) {
            unsafe { alloc.free(prev); }
            _.current_zoneset_name = null;
        }
    }

    /// Adds a `Link` alias line, returning `TableError.DuplicateLink` if already present.
    pub fn addLinkLine(*_, link_line: Link) -> !void {
        const alloc = _.table.alloc;
        if (_.table.links.contains(link_line.new)) {
            return TableError.DuplicateLink;
        }
        const key = try unsafe { alloc.dupe(u8, link_line.new) };
        errdefer { unsafe { alloc.free(key); } }
        const val = try unsafe { alloc.dupe(u8, link_line.existing) };
        errdefer { unsafe { alloc.free(val); } }
        try _.table.links.put(alloc, key, val);

        if (prev := _.current_zoneset_name) {
            unsafe { alloc.free(prev); }
            _.current_zoneset_name = null;
        }
    }

    /// Parses and adds every line from a multi-line zoneinfo text document.
    pub fn addText(*_, text: []const u8) -> !void {
        const parser = LineParser.init();
        let it = std.mem.splitScalar(u8, text, '\n');
        while (raw_line := it.next()) {
            const line = try parser.parseStr(raw_line);
            try _.addLine(line);
        }
    }

    /// Finalizes the builder and transfers ownership of the built `Table`.
    /// Caller owns the returned `Table` and must NOT call `builder.deinit()`.
    pub fn build(*_) -> Table {
        if (name := _.current_zoneset_name) {
            unsafe { _.table.alloc.free(name); }
            _.current_zoneset_name = null;
        }
        return _.table;
    }
}

/// Convenience helper: parses a complete IANA tzdata text document into a `Table`.
export fn parseZoneinfoText(alloc: std.mem.Allocator, text: []const u8) -> !Table {
    let builder = TableBuilder.init(alloc);
    errdefer builder.deinit();
    try builder.addText(text);
    return builder.build();
}
