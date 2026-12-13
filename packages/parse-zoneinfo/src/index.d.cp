// Type definitions for CP

export fn lineErrorMessage(err: LineError): &[]u8;
export fn isLeap(year: i64): bool;
export union Year {
    Minimum: void,
    Maximum: void,
    Number: i64,
    fn parse(input: &[]u8): !Year;
    fn eql(other: Year): bool;
    fn asNumber(): i64?;
}

export enum Month {
    January = 1,
    February = 2,
    March = 3,
    April = 4,
    May = 5,
    June = 6,
    July = 7,
    August = 8,
    September = 9,
    October = 10,
    November = 11,
    December = 12
}

export enum Weekday {
    Sunday = 0,
    Monday = 1,
    Tuesday = 2,
    Wednesday = 3,
    Thursday = 4,
    Friday = 5,
    Saturday = 6
}

export class ConcreteDay {
    month: Month,
    day: i8,
}

export class WeekdayDay {
    weekday: Weekday,
    day: i8,
}

export union DaySpec {
    Ordinal: i8,
    Last: Weekday,
    LastOnOrBefore: WeekdayDay,
    FirstOnOrAfter: WeekdayDay,
    fn toConcreteDay(year: i64, month: Month): ConcreteDay;
    fn parse(input: &[]u8): !DaySpec;
}

export class HoursMinutesVal {
    hours: i8,
    minutes: i8,
}

export class HoursMinutesSecondsVal {
    hours: i8,
    minutes: i8,
    seconds: i8,
}

export union TimeSpec {
    Zero: void,
    Hours: i8,
    HoursMinutes: HoursMinutesVal,
    HoursMinutesSeconds: HoursMinutesSecondsVal,
    fn asSeconds(): i64;
    fn parse(input: &[]u8): !TimeSpec;
}

export enum TimeType {
    Wall,
    Standard,
    UTC
}

export class TimeSpecAndType {
    spec: TimeSpec,
    time_type: TimeType,
    fn parse(input: &[]u8): !TimeSpecAndType;
}

export class UntilMonthVal {
    year: Year,
    month: Month,
}

export class UntilDayVal {
    year: Year,
    month: Month,
    day: DaySpec,
}

export class UntilTimeVal {
    year: Year,
    month: Month,
    day: DaySpec,
    time: TimeSpecAndType,
}

export union ChangeTime {
    UntilYear: Year,
    UntilMonth: UntilMonthVal,
    UntilDay: UntilDayVal,
    UntilTime: UntilTimeVal,
    fn toTimestamp(utc_offset: i64, dst_offset: i64): i64;
    fn year(): i64;
}

export fn ymdHmsToTimestamp(year: i64, month: i8, day: i8, hour: i8, minute: i8, second: i8): i64;
export union LineSaving {
    NoSaving: void,
    OneOff: TimeSpec,
    Multiple: &[]u8,
}

export class LineZoneInfo {
    utc_offset: TimeSpec,
    saving: LineSaving,
    format: &[]u8,
    time: ChangeTime?,
}

export class Rule {
    name: &[]u8,
    from_year: Year,
    to_year: Year?,
    rule_type: (&[]u8)?,
    month: Month,
    day: DaySpec,
    time: TimeSpecAndType,
    time_to_add: TimeSpec,
    letters: (&[]u8)?,
}

export class Zone {
    name: &[]u8,
    info: LineZoneInfo,
}

export class Link {
    existing: &[]u8,
    new: &[]u8,
}

export union Line {
    Space: void,
    Zone: Zone,
    Continuation: LineZoneInfo,
    Rule: Rule,
    Link: Link,
}

export class LineParser {
    fn init(): LineParser;
    fn parseStr(input: &[]u8): !Line;
}

export fn tableErrorMessage(err: TableError): &[]u8;
export class RuleInfo {
    from_year: Year,
    to_year: Year?,
    month: Month,
    day: DaySpec,
    time: i64,
    time_type: TimeType,
    time_to_add: i64,
    letters: ([]u8)?,
    fn fromLineRule(alloc: std.mem.Allocator, rule: Rule): !RuleInfo;
    fn deinit(alloc: std.mem.Allocator);
    fn appliesToYear(year: i64): bool;
    fn absoluteDatetime(year: i64, utc_offset: i64, dst_offset: i64): i64;
    fn lettersSlice(): (&[]u8)?;
}

export union Saving {
    NoSaving: void,
    OneOff: i64,
    Multiple: []u8,
    fn fromLineSaving(alloc: std.mem.Allocator, s: LineSaving): !Saving;
    fn deinit(alloc: std.mem.Allocator);
}

export class AlternateFormat {
    standard: []u8,
    dst: []u8,
}

export union Format {
    Constant: []u8,
    Alternate: AlternateFormat,
    Placeholder: []u8,
    Offset: void,
    fn init(alloc: std.mem.Allocator, template: &[]u8): !Format;
    fn deinit(alloc: std.mem.Allocator);
    fn format(alloc: std.mem.Allocator, utc_offset: i64, dst_offset: i64, letters: (&[]u8)?): ![]u8;
    fn formatConstant(alloc: std.mem.Allocator): ![]u8;
}

export class ZoneInfo {
    offset: i64,
    saving: Saving,
    format: Format,
    end_time: ChangeTime?,
    fn fromLineZoneInfo(alloc: std.mem.Allocator, info: LineZoneInfo): !ZoneInfo;
    fn deinit(alloc: std.mem.Allocator);
}

export class Table {
    alloc: std.mem.Allocator,
    rulesets: std.StringHashMapUnmanaged(std.ArrayListUnmanaged(RuleInfo)),
    zonesets: std.StringHashMapUnmanaged(std.ArrayListUnmanaged(ZoneInfo)),
    links: std.StringHashMapUnmanaged([]u8),
    fn init(alloc: std.mem.Allocator): Table;
    fn deinit(_: auto);
    fn getZoneset(zone_name: &[]u8): (&[]ZoneInfo)?;
    fn getRuleset(ruleset_name: &[]u8): (&[]RuleInfo)?;
    fn resolveLink(alias: &[]u8): (&[]u8)?;
    fn zoneCount(): usize;
    fn rulesetCount(): usize;
    fn linkCount(): usize;
}

export class TableBuilder {
    table: Table,
    current_zoneset_name: ([]u8)?,
    fn init(alloc: std.mem.Allocator): TableBuilder;
    fn deinit(_: auto);
    fn addLine(_: auto, line: Line): !void;
    fn addZoneLine(_: auto, zone_line: Zone): !void;
    fn addContinuationLine(_: auto, cont_line: LineZoneInfo): !void;
    fn addRuleLine(_: auto, rule_line: Rule): !void;
    fn addLinkLine(_: auto, link_line: Link): !void;
    fn addText(_: auto, text: &[]u8): !void;
    fn build(_: auto): Table;
}

export fn parseZoneinfoText(alloc: std.mem.Allocator, text: &[]u8): !Table;
export union Child {
    Submodule: &[]u8,
    TimeZone: &[]u8,
    fn name(): &[]u8;
    fn isSubmodule(): bool;
    fn isTimeZone(): bool;
    fn eql(other: Child): bool;
    fn lessThan(other: Child): bool;
}

export class TableStructureEntry {
    name: &[]u8,
    children: []Child,
    fn deinit(alloc: std.mem.Allocator);
}

export class TableStructure {
    alloc: std.mem.Allocator,
    entries: []TableStructureEntry,
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): TableStructureEntry?;
    fn findByName(name: &[]u8): TableStructureEntry?;
}

export fn computeStructure(alloc: std.mem.Allocator, table: &Table): !TableStructure;
export class FixedTimespan {
    utc_offset: i64,
    dst_offset: i64,
    name: []u8,
    fn totalOffset(): i64;
    fn isDst(): bool;
    fn clone(alloc: std.mem.Allocator): !FixedTimespan;
    fn deinit(alloc: std.mem.Allocator);
    fn eql(other: FixedTimespan): bool;
}

export class Transition {
    timestamp: i64,
    timespan: FixedTimespan,
    fn deinit(alloc: std.mem.Allocator);
}

export class FixedTimespanSet {
    alloc: std.mem.Allocator,
    first: FixedTimespan,
    rest: std.ArrayListUnmanaged(Transition),
    fn deinit(_: auto);
    fn transitionCount(): usize;
    fn timespanAt(timestamp: i64): FixedTimespan;
    fn offsetAt(timestamp: i64): i64;
}

export fn computeTimespans(alloc: std.mem.Allocator, table: &Table, zone_name: &[]u8): !FixedTimespanSet?;
export fn optimise(transitions: &mut FixedTimespanSet);
