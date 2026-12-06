// cap/test/testPkgGixDate.cp — Comprehensive tests for gix-date (crates.io/gix-date@0.19.0)
import { test, expect } from "cap:test";
const std = @import("std");
import {
    Time,
    TimeBuf,
    Format,
    CustomFormat,
    SHORT,
    RFC2822,
    GIT_RFC2822,
    ISO8601,
    ISO8601_STRICT,
    UNIX,
    RAW,
    GITOXIDE,
    DEFAULT,
    CivilDate,
    ZonedDateTime,
    parse,
    parseHeader,
    parseRaw,
    parseFromStr,
    namedTimezoneHours,
    monthName,
} from "gix-date";

test("gix-date: RFC2822, ISO8601, RAW formatting and parseHeader roundtrip", () => {
    const allocator = std.heap.page_allocator;

    const res = parse(allocator, "Thu, 18 Aug 2022 12:45:06 +0800", null);
    expect(res.isOk()).toBe(true);
    const t = res.value ?? Time.default();
    expect(t.seconds == 1660797906).toBe(true);
    expect(t.offset == 8 * 3600).toBe(true);
    expect(t.isSet()).toBe(true);

    const raw_str = t.format(allocator, RAW) catch "";
    defer allocator.free(raw_str);
    expect(std.mem.eql(u8, raw_str, "1660797906 +0800")).toBe(true);

    const iso_str = t.formatCustom(allocator, ISO8601) catch "";
    defer allocator.free(iso_str);
    expect(std.mem.eql(u8, iso_str, "2022-08-18 12:45:06 +0800")).toBe(true);

    const strict_str = t.formatCustom(allocator, ISO8601_STRICT) catch "";
    defer allocator.free(strict_str);
    expect(std.mem.eql(u8, strict_str, "2022-08-18T12:45:06+08:00")).toBe(true);

    const from_hdr = parseHeader("1660797906 +0800");
    expect(from_hdr != null).toBe(true);
    if (fh := from_hdr) {
        expect(fh.eql(t)).toBe(true);
    }

    let buf = TimeBuf.init();
    const s = t.toStr(&buf);
    expect(std.mem.eql(u8, s, "1660797906 +0800")).toBe(true);
});

test("gix-date: parseRaw valid and invalid inputs", () => {
    const ok1 = parseRaw("12345 +0000");
    expect(ok1 != null).toBe(true);
    if (t := ok1) {
        expect(t.seconds == 12345 && t.offset == 0).toBe(true);
    }

    const ok2 = parseRaw("-1234567 +0000");
    expect(ok2 != null).toBe(true);

    expect(parseRaw("123456 !0600") == null).toBe(true);
    expect(parseRaw("123456 0600") == null).toBe(true);
    expect(parseRaw("123456 +2400") == null).toBe(true);
    expect(parseRaw("123456 +0660") == null).toBe(true);
    expect(parseRaw("123456 +060010") == null).toBe(true);
    expect(parseRaw("123456 +0600 extra") == null).toBe(true);
    expect(parseRaw("++123456 +0000") == null).toBe(true);
});

test("gix-date: SHORT, unix timestamps, @epoch, compact ISO8601, textual and named tz", () => {
    const allocator = std.heap.page_allocator;

    const r_short = parse(allocator, "2018-12-24", null);
    expect(r_short.isOk()).toBe(true);

    const r_epoch = parse(allocator, "@0", null);
    expect(r_epoch.isOk()).toBe(true);
    if (t := r_epoch.value) {
        expect(t.seconds == 0 && t.offset == 0).toBe(true);
    }

    const r_neg = parse(allocator, "@-1000", null);
    expect(r_neg.isOk()).toBe(true);
    if (t := r_neg.value) {
        expect(t.seconds == -1000).toBe(true);
    }

    const r_bare = parse(allocator, "1700000000", null);
    expect(r_bare.isOk()).toBe(true);
    if (t := r_bare.value) {
        expect(t.seconds == 1700000000).toBe(true);
    }

    const r_compact = parse(allocator, "20080214T203045-05:00", null);
    expect(r_compact.isOk()).toBe(true);
    if (t := r_compact.value) {
        expect(t.offset == -5 * 3600).toBe(true);
    }

    const r_text = parse(allocator, "February 14th, 2008 20:30:45 CET", null);
    expect(r_text.isOk()).toBe(true);
    if (t := r_text.value) {
        expect(t.offset == 3600).toBe(true);
    }

    expect((namedTimezoneHours("JST") ?? 0) == 9).toBe(true);
    expect((monthName("Feb") ?? 0) == 2).toBe(true);
});

test("gix-date: relative dates and checked month subtraction", () => {
    const allocator = std.heap.page_allocator;
    // Reference: 2023-03-31 10:00:00 UTC
    const ref_date = CivilDate.new(2023, 3, 31) ?? CivilDate { year: 2023, month: 3, day: 31 };
    const now = ref_date.at(10, 0, 0, 0).toZonedDateTime(0);

    const r_min = parse(allocator, "2 minutes ago", now);
    expect(r_min.isOk()).toBe(true);
    if (t := r_min.value) {
        if (n := now) {
            expect(t.seconds == n.timestampSeconds() - 120).toBe(true);
        }
    }

    // Checked month clamping: March 31 minus 1 month -> Feb 28 (2023 is non-leap)
    const r_month = parse(allocator, "1 month ago", now);
    expect(r_month.isOk()).toBe(true);
    if (t := r_month.value) {
        const zdt = t.toZonedDateTime();
        expect(zdt != null).toBe(true);
        if (z := zdt) {
            expect(z.year() == 2023 && z.month() == 2 && z.day() == 28).toBe(true);
        }
    }

    const r_never = parse(allocator, "never", now);
    expect(r_never.isOk()).toBe(true);
    if (t := r_never.value) {
        expect(t.seconds == 0).toBe(true);
    }

    const r_future = parse(allocator, "1 hour from now", now);
    expect(r_future.isOk()).toBe(false);

    const r_from_str = parseFromStr("bad-time");
    expect(r_from_str.isOk()).toBe(false);
});
