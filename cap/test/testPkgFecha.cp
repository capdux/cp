// Tests for fecha (npm fecha@4.2.3 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Date,
    FechaError,
    I18nSettingsOptional,
    MaskEntry,
    defaultI18n,
    format,
    formatTimestamp,
    parse,
    pad,
    regexEscape,
    setGlobalDateI18n,
    resetGlobalDateI18n,
    setGlobalDateMasks,
    resetGlobalDateMasks,
} from "../../packages/fecha/src/index.cp";

test("1. fecha — format standard masks and tokens", () => {
    let alloc = std.testing.allocator;
    const d = Date.init(2015, 10, 20, 14, 5, 9, 42, 0);
    const no_i18n = I18nSettingsOptional{};

    const iso = try format(alloc, d, "isoDate", no_i18n);
    defer alloc.free(iso);
    expect(std.mem.eql(u8, iso, "2015-11-20")).toBe(true);

    const full = try format(alloc, d, "fullDate", no_i18n);
    defer alloc.free(full);
    expect(std.mem.eql(u8, full, "Friday, November 20, 2015")).toBe(true);

    const custom = try format(alloc, d, "YYYY/MM/DD [at] hh:mm:ss.SSS A (Do)", no_i18n);
    defer alloc.free(custom);
    expect(std.mem.eql(u8, custom, "2015/11/20 at 02:05:09.042 PM (20th)")).toBe(true);

    const z_fmt = try format(alloc, Date.init(2020, 0, 1, 12, 0, 0, 0, -120), "YYYY-MM-DD HH:mm Z ZZ", no_i18n);
    defer alloc.free(z_fmt);
    expect(std.mem.eql(u8, z_fmt, "2020-01-01 12:00 +02:00 +0200")).toBe(true);
});

test("2. fecha — parse dates, 12-hour AM/PM, ordinals, and timezones", () => {
    let alloc = std.testing.allocator;
    const no_i18n = I18nSettingsOptional{};

    const p1 = try parse(alloc, "2015-11-20", "isoDate", no_i18n);
    expect(p1 != null).toBe(true);
    if (d1 := p1) {
        expect(d1.getFullYear()).toBe(2015);
        expect(d1.getMonth()).toBe(10);
        expect(d1.getDate()).toBe(20);
    }

    const p2 = try parse(alloc, "November 20th, 2015 02:30:45 pm", "MMMM Do, YYYY hh:mm:ss a", no_i18n);
    expect(p2 != null).toBe(true);
    if (d2 := p2) {
        expect(d2.getFullYear()).toBe(2015);
        expect(d2.getMonth()).toBe(10);
        expect(d2.getDate()).toBe(20);
        expect(d2.getHours()).toBe(14);
        expect(d2.getMinutes()).toBe(30);
        expect(d2.getSeconds()).toBe(45);
    }

    // Invalid calendar date (Feb 30) returns null
    const bad = try parse(alloc, "2020-02-30", "YYYY-MM-DD", no_i18n);
    expect(bad == null).toBe(true);
});

test("3. fecha — global masks, i18n override, pad, and regexEscape", () => {
    let alloc = std.testing.allocator;
    const masks: [1]MaskEntry = [MaskEntry{ .name = "myMask", .pattern = "DD.MM.YYYY" }];
    setGlobalDateMasks(&masks);
    defer resetGlobalDateMasks();

    const d = Date.utc(2024, 5, 7, 8, 9, 10, 0);
    const out = try format(alloc, d, "myMask", I18nSettingsOptional{});
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "07.06.2024")).toBe(true);

    * = setGlobalDateI18n(I18nSettingsOptional{ .amPm = ["AM.", "PM."] });
    defer * = resetGlobalDateI18n();
    const out2 = try format(alloc, d, "h a", I18nSettingsOptional{});
    defer alloc.free(out2);
    expect(std.mem.eql(u8, out2, "8 AM.")).toBe(true);

    const p = try pad(alloc, 7, 4);
    defer alloc.free(p);
    expect(std.mem.eql(u8, p, "0007")).toBe(true);

    const esc = try regexEscape(alloc, "a+b(c).d");
    defer alloc.free(esc);
    expect(std.mem.eql(u8, esc, "a\\+b\\(c\\)\\.d")).toBe(true);
});
