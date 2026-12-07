// Tests for wezterm-color-types (crates.io/wezterm-color-types@0.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    SrgbaPixel,
    SrgbaTuple,
    LinearRgba,
    linearU8ToSrgb8,
    srgb8ToLinearF32,
    ParseColorError,
} from "wezterm-color-types";

test("wezterm-color-types: named_rgb and from_hsl", () => {
    const alloc = std.testing.allocator;

    const dark_green = SrgbaTuple.fromNamed("DarkGreen").?;
    const s = try dark_green.toRgbString(alloc);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "#006400")).toBe(true);

    const hsl_c = try SrgbaTuple.fromStr("hsl:235 100  50");
    const hs = try hsl_c.toRgbString(alloc);
    defer alloc.free(hs);
    expect(std.mem.eql(u8, hs, "#0015ff")).toBe(true);
});

test("wezterm-color-types: from_rgba, from_css, and from_rgb", () => {
    const alloc = std.testing.allocator;

    const clear_c = try SrgbaTuple.fromStr("clear");
    const clear_s = try clear_c.toRgbaString(alloc);
    defer alloc.free(clear_s);
    expect(std.mem.eql(u8, clear_s, "rgba(0% 0% 0% 0%)")).toBe(true);

    const rgba_pct = try SrgbaTuple.fromStr("rgba:100% 0 0 50%");
    const rgba_pct_s = try rgba_pct.toRgbaString(alloc);
    defer alloc.free(rgba_pct_s);
    expect(std.mem.eql(u8, rgba_pct_s, "rgba(100% 0% 0% 50%)")).toBe(true);

    const css_red = try SrgbaTuple.fromStr("rgb(255,0,0)");
    const css_red_s = try css_red.toRgbString(alloc);
    defer alloc.free(css_red_s);
    expect(std.mem.eql(u8, css_red_s, "#ff0000")).toBe(true);

    const css_rgba = try SrgbaTuple.fromStr("rgba(255,0,0,1)");
    const css_rgba_s = try css_rgba.toRgbaString(alloc);
    defer alloc.free(css_rgba_s);
    expect(std.mem.eql(u8, css_rgba_s, "rgba(100% 0% 0% 100%)")).toBe(true);
    const rt = try SrgbaTuple.fromStr(css_rgba_s);
    expect(css_rgba.eql(rt)).toBe(true);

    const foo = try SrgbaTuple.fromStr("#f00f00f00");
    const foo_s = try foo.toRgbString(alloc);
    defer alloc.free(foo_s);
    expect(std.mem.eql(u8, foo_s, "#f0f0f0")).toBe(true);

    const grey = try SrgbaTuple.fromStr("rgb:D6/D6/D6");
    const grey_s = try grey.toRgbString(alloc);
    defer alloc.free(grey_s);
    expect(std.mem.eql(u8, grey_s, "#d6d6d6")).toBe(true);

    const grey16 = try SrgbaTuple.fromStr("rgb:f0f0/f0f0/f0f0");
    const grey16_s = try grey16.toRgbString(alloc);
    defer alloc.free(grey16_s);
    expect(std.mem.eql(u8, grey16_s, "#f0f0f0")).toBe(true);

    let err_empty = false;
    * = SrgbaTuple.fromStr("") catch { err_empty = true; };
    expect(err_empty).toBe(true);
});

test("wezterm-color-types: SrgbaPixel, LinearRgba, deltaE, contrastRatio, hue ops", () => {
    const px = SrgbaPixel.rgba(0x12, 0x34, 0x56, 0xff);
    const u8c = px.asRgba();
    expect(u8c.r == 0x12 && u8c.g == 0x34 && u8c.b == 0x56 && u8c.a == 0xff).toBe(true);

    const lin = px.toLinear();
    const px2 = lin.srgbaPixel();
    const u8c2 = px2.asRgba();
    expect(@abs(@as(i32, u8c2.r) - @as(i32, u8c.r)) <= 1).toBe(true);
    expect(@abs(@as(i32, u8c2.g) - @as(i32, u8c.g)) <= 1).toBe(true);
    expect(@abs(@as(i32, u8c2.b) - @as(i32, u8c.b)) <= 1).toBe(true);

    const white = SrgbaTuple.fromRgbU8(255, 255, 255);
    const black = SrgbaTuple.fromRgbU8(0, 0, 0);
    expect(white.contrastRatio(black) > 20.0).toBe(true);
    expect(white.deltaE(white) < 0.001).toBe(true);
    expect(white.deltaE(black) > 50.0).toBe(true);

    const red = SrgbaTuple.fromRgbU8(255, 0, 0);
    const comp = red.complement();
    expect(comp.asRgbaU8().r < 10 && comp.asRgbaU8().g > 240 && comp.asRgbaU8().b > 240).toBe(true);

    expect(linearU8ToSrgb8(0) == 0).toBe(true);
    expect(linearU8ToSrgb8(255) == 255).toBe(true);
    expect(srgb8ToLinearF32(0) == 0.0).toBe(true);
    expect(LinearRgba.TRANSPARENT.isFullyTransparent()).toBe(true);
});
