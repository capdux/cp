// Tests for parse-zoneinfo (crates.io/parse-zoneinfo@0.5.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    FILES,
    Year,
    Month,
    Weekday,
    DaySpec,
    TimeSpec,
    TimeType,
    TimeSpecAndType,
    ChangeTime,
    isLeap,
    ymdHmsToTimestamp,
    LineParser,
    Format,
    TableBuilder,
    parseZoneinfoText,
    computeStructure,
    computeTimespans,
} from "parse-zoneinfo";

test("parse-zoneinfo: Year, Month, Weekday, DaySpec, TimeSpec, ChangeTime", () => {
    expect(FILES.len).toBe(9);
    expect(isLeap(2000)).toBe(true);
    expect(isLeap(1900)).toBe(false);
    expect(isLeap(2024)).toBe(true);
    expect(isLeap(2025)).toBe(false);

    // 1970-01-01 was a Thursday
    expect(Weekday.calculate(1970, Month.January, 1) == Weekday.Thursday).toBe(true);
    expect(ymdHmsToTimestamp(1970, 1, 1, 0, 0, 0)).toBe(0);
    expect(ymdHmsToTimestamp(1970, 1, 2, 0, 0, 0)).toBe(86400);

    // DaySpec parsing & resolution
    const d1 = try DaySpec.parse("lastSun");
    const cd1 = d1.toConcreteDay(2024, Month.March);
    expect(cd1.month == Month.March).toBe(true);
    expect(cd1.day).toBe(31);

    const d2 = try DaySpec.parse("Sun>=8");
    const cd2 = d2.toConcreteDay(2024, Month.March);
    expect(cd2.month == Month.March).toBe(true);
    expect(cd2.day).toBe(10);

    // TimeSpec parsing
    const ts1 = try TimeSpec.parse("-5:00");
    expect(ts1.asSeconds()).toBe(-18000);
    const ts2 = try TimeSpec.parse("1:30:15");
    expect(ts2.asSeconds()).toBe(5415);

    const tst = try TimeSpecAndType.parse("2:00s");
    expect(tst.spec.asSeconds()).toBe(7200);
    expect(tst.time_type == TimeType.Standard).toBe(true);
});

test("parse-zoneinfo: Format expansion (%s, alternate, %z, constant)", () => {
    const alloc = std.testing.allocator;

    let f_const = try Format.init(alloc, "UTC");
    defer f_const.deinit(alloc);
    const s1 = try f_const.format(alloc, 0, 0, null);
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "UTC")).toBe(true);

    let f_alt = try Format.init(alloc, "GMT/BST");
    defer f_alt.deinit(alloc);
    const s2 = try f_alt.format(alloc, 0, 0, null);
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "GMT")).toBe(true);
    const s3 = try f_alt.format(alloc, 0, 3600, null);
    defer alloc.free(s3);
    expect(std.mem.eql(u8, s3, "BST")).toBe(true);

    let f_ph = try Format.init(alloc, "E%sT");
    defer f_ph.deinit(alloc);
    const s4 = try f_ph.format(alloc, -18000, 3600, "D");
    defer alloc.free(s4);
    expect(std.mem.eql(u8, s4, "EDT")).toBe(true);

    let f_off = try Format.init(alloc, "%z");
    defer f_off.deinit(alloc);
    const s5 = try f_off.format(alloc, -18000, 0, null);
    defer alloc.free(s5);
    expect(std.mem.eql(u8, s5, "-05")).toBe(true);
    const s6 = try f_off.format(alloc, 19800, 0, null);
    defer alloc.free(s6);
    expect(std.mem.eql(u8, s6, "+0530")).toBe(true);
});

test("parse-zoneinfo: full tzdata parsing, structure, and UTC transitions", () => {
    const alloc = std.testing.allocator;

    const tz_text =
        "# Sample IANA tzdata\n" ++
        "Rule US 2007 max - Mar Sun>=8 2:00 1:00 D\n" ++
        "Rule US 2007 max - Nov Sun>=1 2:00 0 S\n" ++
        "Zone America/New_York -5:00 - EST 2007\n" ++
        "\t-5:00 US E%sT\n" ++
        "Zone America/Argentina/Buenos_Aires -3:00 - %z\n" ++
        "Link America/New_York US/Eastern\n";

    let table = try parseZoneinfoText(alloc, tz_text);
    defer table.deinit();

    expect(table.rulesetCount()).toBe(1);
    expect(table.zoneCount()).toBe(2);
    expect(table.linkCount()).toBe(1);
    expect(std.mem.eql(u8, table.resolveLink("US/Eastern").?, "America/New_York")).toBe(true);

    // Structure hierarchy check
    let st = try computeStructure(alloc, &table);
    defer st.deinit();
    expect(st.len()).toBe(3); // America, America/Argentina, US
    const america = st.findByName("America").?;
    expect(america.children.len).toBe(2);
    expect(america.children[0].isSubmodule()).toBe(true);
    expect(std.mem.eql(u8, america.children[0].name(), "Argentina")).toBe(true);
    expect(america.children[1].isTimeZone()).toBe(true);
    expect(std.mem.eql(u8, america.children[1].name(), "New_York")).toBe(true);

    // Transitions check for America/New_York (and via Link US/Eastern)
    let spans = (try computeTimespans(alloc, &table, "US/Eastern")).?;
    defer spans.deinit();
    expect(spans.transitionCount() > 100).toBe(true);

    // 2024-01-15 12:00:00 UTC -> EST (-5h = -18000s)
    const winter_ts = ymdHmsToTimestamp(2024, 1, 15, 12, 0, 0);
    const winter_span = spans.timespanAt(winter_ts);
    expect(winter_span.totalOffset()).toBe(-18000);
    expect(winter_span.isDst()).toBe(false);
    expect(std.mem.eql(u8, winter_span.name, "EST")).toBe(true);

    // 2024-07-15 12:00:00 UTC -> EDT (-4h = -14400s)
    const summer_ts = ymdHmsToTimestamp(2024, 7, 15, 12, 0, 0);
    const summer_span = spans.timespanAt(summer_ts);
    expect(summer_span.totalOffset()).toBe(-14400);
    expect(summer_span.isDst()).toBe(true);
    expect(std.mem.eql(u8, summer_span.name, "EDT")).toBe(true);

    // Fixed-offset %z zone check
    let ba_spans = (try computeTimespans(alloc, &table, "America/Argentina/Buenos_Aires")).?;
    defer ba_spans.deinit();
    expect(ba_spans.transitionCount()).toBe(0);
    expect(ba_spans.offsetAt(winter_ts)).toBe(-10800);
    expect(std.mem.eql(u8, ba_spans.first.name, "-03")).toBe(true);
});
