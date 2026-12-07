// Tests for khroma (npm/khroma@2.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    hex,
    rgb,
    rgba,
    hsl,
    hsla,
    toHex,
    toRgba,
    toHsla,
    toKeyword,
    red,
    green,
    blue,
    hue,
    saturation,
    lightness,
    alpha,
    luminance,
    contrast,
    isDark,
    isLight,
    isTransparent,
    isValid,
    lighten,
    darken,
    saturate,
    desaturate,
    fade,
    opacify,
    complement,
    grayscale,
    mix,
    invert,
    adjust,
    change,
    scale,
    ChannelPatch,
} from "khroma";

test("khroma: parsing, formatting, conversions, and channel getters", () => {
    const alloc = std.testing.allocator;

    expect(isValid("#f00")).toBe(true);
    expect(isValid("rgb(255, 0, 128)")).toBe(true);
    expect(isValid("hsl(120, 100%, 50%)")).toBe(true);
    expect(isValid("rebeccapurple")).toBe(true);
    expect(isValid("not-a-color")).toBe(false);

    const h1 = try toHex(alloc, "rgb(255, 0, 0)");
    defer alloc.free(h1);
    expect(std.mem.eql(u8, h1, "#ff0000")).toBe(true);

    const r1 = try toRgba(alloc, "#00ff00");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "rgb(0, 255, 0)")).toBe(true);

    const hsl1 = try toHsla(alloc, "#0000ff");
    defer alloc.free(hsl1);
    expect(std.mem.eql(u8, hsl1, "hsl(240, 100%, 50%)")).toBe(true);

    const kw = (try toKeyword(alloc, "#ff0000")).?;
    defer alloc.free(kw);
    expect(std.mem.eql(u8, kw, "red")).toBe(true);

    expect((try red("#ff8040")) == 255.0).toBe(true);
    expect((try green("#ff8040")) == 128.0).toBe(true);
    expect((try blue("#ff8040")) == 64.0).toBe(true);
    expect((try hue("hsl(180, 50%, 50%)")) == 180.0).toBe(true);
    expect((try saturation("hsl(180, 50%, 50%)")) == 50.0).toBe(true);
    expect((try lightness("hsl(180, 50%, 50%)")) == 50.0).toBe(true);
    expect((try alpha("rgba(0, 0, 0, 0.5)")) == 0.5).toBe(true);

    const c_rgb = try rgb(alloc, 10, 20, 30);
    defer alloc.free(c_rgb);
    expect(std.mem.eql(u8, c_rgb, "rgb(10, 20, 30)")).toBe(true);

    const c_hex = try hex(alloc, 255, 0, 0, 1.0);
    defer alloc.free(c_hex);
    expect(std.mem.eql(u8, c_hex, "#ff0000")).toBe(true);
});

test("khroma: transforms (lighten, darken, saturate, mix, invert, fade, grayscale, luminance, contrast)", () => {
    const alloc = std.testing.allocator;

    expect(try isDark("#000000")).toBe(true);
    expect(try isLight("#ffffff")).toBe(true);
    expect(try isTransparent("transparent")).toBe(true);
    expect((try luminance("#ffffff")) == 1.0).toBe(true);
    expect((try luminance("#000000")) == 0.0).toBe(true);
    expect((try contrast("#ffffff", "#000000")) == 10.0).toBe(true);

    const lit = try lighten(alloc, "hsl(0, 100%, 50%)", 20.0);
    defer alloc.free(lit);
    expect(std.mem.eql(u8, lit, "hsl(0, 100%, 70%)")).toBe(true);

    const drk = try darken(alloc, "hsl(0, 100%, 50%)", 20.0);
    defer alloc.free(drk);
    expect(std.mem.eql(u8, drk, "hsl(0, 100%, 30%)")).toBe(true);

    const sat = try saturate(alloc, "hsl(0, 40%, 50%)", 25.0);
    defer alloc.free(sat);
    expect(std.mem.eql(u8, sat, "hsl(0, 65%, 50%)")).toBe(true);

    const desat = try desaturate(alloc, "hsl(0, 40%, 50%)", 20.0);
    defer alloc.free(desat);
    expect(std.mem.eql(u8, desat, "hsl(0, 20%, 50%)")).toBe(true);

    const gray = try grayscale(alloc, "hsl(120, 80%, 50%)");
    defer alloc.free(gray);
    expect(std.mem.eql(u8, gray, "hsl(120, 0%, 50%)")).toBe(true);

    const comp = try complement(alloc, "hsl(60, 100%, 50%)");
    defer alloc.free(comp);
    expect(std.mem.eql(u8, comp, "hsl(240, 100%, 50%)")).toBe(true);

    const faded = try fade(alloc, "rgba(255, 0, 0, 1)", 0.5);
    defer alloc.free(faded);
    expect(std.mem.eql(u8, faded, "rgba(255, 0, 0, 0.5)")).toBe(true);

    const opa = try opacify(alloc, "rgba(255, 0, 0, 0.25)", 0.25);
    defer alloc.free(opa);
    expect(std.mem.eql(u8, opa, "rgba(255, 0, 0, 0.5)")).toBe(true);

    const mixed = try mix(alloc, "#ff0000", "#0000ff", 50.0);
    defer alloc.free(mixed);
    expect(std.mem.eql(u8, mixed, "rgb(128, 0, 128)")).toBe(true);

    const inv = try invert(alloc, "#ff0000", 100.0);
    defer alloc.free(inv);
    expect(std.mem.eql(u8, inv, "rgb(0, 255, 255)")).toBe(true);

    const adj = try adjust(alloc, "rgb(100, 100, 100)", ChannelPatch { r: 20.0, g: -10.0 });
    defer alloc.free(adj);
    expect(std.mem.eql(u8, adj, "rgb(120, 90, 100)")).toBe(true);

    const chg = try change(alloc, "rgb(100, 100, 100)", ChannelPatch { b: 200.0 });
    defer alloc.free(chg);
    expect(std.mem.eql(u8, chg, "rgb(100, 100, 200)")).toBe(true);

    const scl = try scale(alloc, "rgb(100, 100, 100)", ChannelPatch { r: -50.0 });
    defer alloc.free(scl);
    expect(std.mem.eql(u8, scl, "rgb(50, 100, 100)")).toBe(true);
});
