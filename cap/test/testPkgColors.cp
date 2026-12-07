// Tests for colors (npm/colors@1.4.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Colors,
    DetectOptions,
    EnvEntry,
    GENERIC_LOGGING_THEME,
    StyleChain,
    ThemeRule,
    ZalgoOptions,
    america,
    bold,
    hasColors,
    rainbow,
    randomColor,
    red,
    strip,
    supportsColor,
    trap,
    zalgo,
    zebra,
} from "colors";

test("colors: basic styles, chaining, enable/disable, and cap:ansi strip", () => {
    const alloc = std.testing.allocator;
    const r = try red(alloc, "hello");
    defer alloc.free(r);
    expect(std.mem.eql(u8, r, "\x1b[31mhello\x1b[39m")).toBe(true);
    expect(hasColors(r)).toBe(true);

    const stripped = try strip(alloc, r);
    defer alloc.free(stripped);
    expect(std.mem.eql(u8, stripped, "hello")).toBe(true);

    const b = try bold(alloc, "hi\nthere");
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "\x1b[1mhi\x1b[22m\n\x1b[1mthere\x1b[22m")).toBe(true);

    const chain = StyleChain.init(true).bold().red();
    const styled = try chain.format(alloc, "alert");
    defer alloc.free(styled);
    expect(std.mem.eql(u8, styled, "\x1b[31m\x1b[1malert\x1b[22m\x1b[39m")).toBe(true);
});

test("colors: rainbow, zebra, america, random, trap, zalgo", () => {
    const alloc = std.testing.allocator;
    const rb = try rainbow(alloc, "ab c", true);
    defer alloc.free(rb);
    const rb_plain = try strip(alloc, rb);
    defer alloc.free(rb_plain);
    expect(std.mem.eql(u8, rb_plain, "ab c")).toBe(true);
    expect(hasColors(rb)).toBe(true);

    const zb = try zebra(alloc, "abcd", true);
    defer alloc.free(zb);
    expect(std.mem.eql(u8, zb, "a\x1b[7mb\x1b[27mc\x1b[7md\x1b[27m")).toBe(true);

    const us = try america(alloc, "USA", true);
    defer alloc.free(us);
    const us_plain = try strip(alloc, us);
    defer alloc.free(us_plain);
    expect(std.mem.eql(u8, us_plain, "USA")).toBe(true);

    const rnd = try randomColor(alloc, "test", 77, true);
    defer alloc.free(rnd);
    expect(hasColors(rnd)).toBe(true);

    const tr = try trap(alloc, "bass", 123);
    defer alloc.free(tr);
    expect(tr.len > 4).toBe(true);

    const zg = try zalgo(alloc, "ok", ZalgoOptions { size: .mini, seed: 9 });
    defer alloc.free(zg);
    expect(zg.len > 2).toBe(true);
});

test("colors: custom themes, disable(), and supportsColor detection", () => {
    const alloc = std.testing.allocator;
    let c = Colors.init(alloc, true);
    defer c.deinit();

    try c.setTheme(&GENERIC_LOGGING_THEME);
    const custom: [1]ThemeRule = [
        ThemeRule { name: "banner", styles: &.{ "bold", "cyan" } },
    ];
    try c.setTheme(&custom);

    const warn = try c.stylize(alloc, "careful", "warn");
    defer alloc.free(warn);
    expect(std.mem.eql(u8, warn, "\x1b[33mcareful\x1b[39m")).toBe(true);

    const ban = try c.stylize(alloc, "CP", "banner");
    defer alloc.free(ban);
    expect(std.mem.eql(u8, ban, "\x1b[36m\x1b[1mCP\x1b[22m\x1b[39m")).toBe(true);

    c.disable();
    const plain = try c.red(alloc, "plain");
    defer alloc.free(plain);
    expect(std.mem.eql(u8, plain, "plain")).toBe(true);

    const env_tc: [1]EnvEntry = [ EnvEntry { key: "COLORTERM", value: "truecolor" } ];
    const sup = supportsColor(DetectOptions { env: &env_tc, is_tty: true });
    expect(sup.level == 3 && sup.has_16m).toBe(true);

    const env_no: [1]EnvEntry = [ EnvEntry { key: "NO_COLOR", value: "1" } ];
    const no_sup = supportsColor(DetectOptions { env: &env_no, is_tty: true });
    expect(no_sup.level == 0 && !no_sup.isSupported()).toBe(true);
});
