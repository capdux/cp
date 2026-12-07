const std = @import("std");
import { StyleId, wrapStyle } from "./styles.cp";

const RAINBOW_COLORS: [6]StyleId = [ .red, .yellow, .green, .blue, .magenta, .cyan ];
const AMERICA_COLORS: [3]StyleId = [ .red, .white, .blue ];
const RANDOM_COLORS: [12]StyleId = [
    .underline, .inverse, .grey, .yellow, .red, .green,
    .blue, .white, .cyan, .magenta, .brightYellow, .brightRed,
];

fn nextLcg(state: *u64): u64 {
    state.* = state.* *% 6364136223846793005 +% 1442695040888963407;
    return state.*;
}

pub fn rainbow(alloc: std.mem.Allocator, text: []const u8, enabled: bool): ![]u8 {
    if (!enabled) return try alloc.dupe(u8, text);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let color_idx: usize = 0;
    for (ch of text) {
        if (ch == ' ') {
            try out.append(alloc, ' ');
        } else {
            const buf: [1]u8 = [ ch ];
            const styled = try wrapStyle(alloc, &buf, RAINBOW_COLORS[color_idx % RAINBOW_COLORS.len], true);
            defer alloc.free(styled);
            try out.appendSlice(alloc, styled);
            color_idx += 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn zebra(alloc: std.mem.Allocator, text: []const u8, enabled: bool): ![]u8 {
    if (!enabled) return try alloc.dupe(u8, text);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    for (i of 0..text.len) {
        if (i % 2 == 0) {
            try out.append(alloc, text[i]);
        } else {
            const buf: [1]u8 = [ text[i] ];
            const styled = try wrapStyle(alloc, &buf, .inverse, true);
            defer alloc.free(styled);
            try out.appendSlice(alloc, styled);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn america(alloc: std.mem.Allocator, text: []const u8, enabled: bool): ![]u8 {
    if (!enabled) return try alloc.dupe(u8, text);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    for (i of 0..text.len) {
        if (text[i] == ' ') {
            try out.append(alloc, ' ');
        } else {
            const buf: [1]u8 = [ text[i] ];
            const styled = try wrapStyle(alloc, &buf, AMERICA_COLORS[i % AMERICA_COLORS.len], true);
            defer alloc.free(styled);
            try out.appendSlice(alloc, styled);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn randomColor(alloc: std.mem.Allocator, text: []const u8, seed: u64, enabled: bool): ![]u8 {
    if (!enabled) return try alloc.dupe(u8, text);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let st: u64 = if (seed == 0) 0x9E3779B97F4A7C15 else seed;
    for (ch of text) {
        if (ch == ' ') {
            try out.append(alloc, ' ');
        } else {
            const idx: usize = @intCast((nextLcg(&st) >> 16) % RANDOM_COLORS.len);
            const buf: [1]u8 = [ ch ];
            const styled = try wrapStyle(alloc, &buf, RANDOM_COLORS[idx], true);
            defer alloc.free(styled);
            try out.appendSlice(alloc, styled);
        }
    }
    return out.toOwnedSlice(alloc);
}

fn trapChoices(c: u8): []const []const u8 {
    return switch (c) {
        'a' => &.{ "@", "Ą", "Ⱥ", "Ʌ", "Δ", "Λ", "Д" },
        'b' => &.{ "ß", "Ɓ", "Ƀ", "ɮ", "β", "฿" },
        'c' => &.{ "©", "Ȼ", "Ͼ" },
        'd' => &.{ "Ð", "Ɗ", "Ԁ", "ԁ", "Ԃ", "ԃ" },
        'e' => &.{ "Ë", "ĕ", "Ǝ", "ɘ", "Σ", "ξ", "Ҽ", "੬" },
        'f' => &.{ "Ӻ" },
        'g' => &.{ "ɢ" },
        'h' => &.{ "Ħ", "ƕ", "Ң", "Һ", "Ӈ", "Ԋ" },
        'i' => &.{ "༏" },
        'j' => &.{ "Ĵ" },
        'k' => &.{ "ĸ", "Ҡ", "Ӄ", "Ԟ" },
        'l' => &.{ "Ĺ" },
        'm' => &.{ "ʍ", "Ӎ", "ӎ", "Ԡ", "ԡ", "൩" },
        'n' => &.{ "Ñ", "ŋ", "Ɲ", "Ͷ", "Π", "Ҋ" },
        'o' => &.{ "Ø", "õ", "ø", "Ǿ", "ʘ", "Ѻ", "ם", "۝", "๏" },
        'p' => &.{ "Ƿ", "Ҏ" },
        'q' => &.{ "्" },
        'r' => &.{ "®", "Ʀ", "Ȑ", "Ɍ", "ʀ", "Я" },
        's' => &.{ "§", "Ϟ", "ϟ", "Ϩ" },
        't' => &.{ "Ł", "Ŧ", "ϳ" },
        'u' => &.{ "Ʊ", "Ս" },
        'v' => &.{ "ט" },
        'w' => &.{ "Ш", "Ѡ", "Ѽ", "൰" },
        'x' => &.{ "Ҳ", "Ӿ", "Ӽ", "ӽ" },
        'y' => &.{ "¥", "Ұ", "Ӌ" },
        'z' => &.{ "Ƶ", "ɀ" },
        else => &.{},
    };
}

pub fn trap(alloc: std.mem.Allocator, text: []const u8, seed: u64): ![]u8 {
    const src = if (text.len == 0) "Run the trap, drop the bass" else text;
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let st: u64 = if (seed == 0) 0x517CC1B727220A95 else seed;
    for (ch of src) {
        const lower = std.ascii.toLower(ch);
        const choices = trapChoices(lower);
        if (choices.len > 0) {
            const idx: usize = @intCast((nextLcg(&st) >> 16) % choices.len);
            try out.appendSlice(alloc, choices[idx]);
        } else {
            try out.append(alloc, lower);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub enum ZalgoSize { mini, normal, maxi }

pub struct ZalgoOptions {
    up: bool = true;
    mid: bool = true;
    down: bool = true;
    size: ZalgoSize = .normal;
    seed: u64 = 1337;
}

const ZALGO_UP: [20][]const u8 = [
    "\u{030D}", "\u{030E}", "\u{0304}", "\u{0305}", "\u{033F}",
    "\u{0311}", "\u{0306}", "\u{0310}", "\u{0352}", "\u{0357}",
    "\u{0351}", "\u{0307}", "\u{0308}", "\u{030A}", "\u{0342}",
    "\u{0313}", "\u{034A}", "\u{034B}", "\u{034C}", "\u{0303}",
];
const ZALGO_DOWN: [16][]const u8 = [
    "\u{0316}", "\u{0317}", "\u{0318}", "\u{0319}", "\u{031C}",
    "\u{031D}", "\u{031E}", "\u{031F}", "\u{0320}", "\u{0324}",
    "\u{0325}", "\u{0326}", "\u{0329}", "\u{032A}", "\u{032B}", "\u{032C}",
];
const ZALGO_MID: [12][]const u8 = [
    "\u{0315}", "\u{031B}", "\u{0340}", "\u{0341}", "\u{0358}",
    "\u{0321}", "\u{0322}", "\u{0327}", "\u{0328}", "\u{0334}", "\u{0335}", "\u{0336}",
];

pub fn zalgo(alloc: std.mem.Allocator, text: []const u8, opts: ZalgoOptions): ![]u8 {
    const src = if (text.len == 0) "   he is here   " else text;
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let st: u64 = if (opts.seed == 0) 0xA5A5A5A5 else opts.seed;
    for (ch of src) {
        try out.append(alloc, ch);
        const up_n: usize = switch (opts.size) {
            .mini => @intCast((nextLcg(&st) >> 16) % 4),
            .normal => @intCast(((nextLcg(&st) >> 16) % 6) + 1),
            .maxi => @intCast(((nextLcg(&st) >> 16) % 10) + 3),
        };
        const mid_n: usize = switch (opts.size) {
            .mini => @intCast((nextLcg(&st) >> 16) % 2),
            .normal => @intCast((nextLcg(&st) >> 16) % 3),
            .maxi => @intCast(((nextLcg(&st) >> 16) % 4) + 1),
        };
        const dn_n: usize = switch (opts.size) {
            .mini => @intCast((nextLcg(&st) >> 16) % 4),
            .normal => @intCast(((nextLcg(&st) >> 16) % 6) + 1),
            .maxi => @intCast(((nextLcg(&st) >> 16) % 12) + 3),
        };
        if (opts.up) {
            for (k of 0..up_n) { * = k; const idx: usize = @intCast((nextLcg(&st) >> 16) % ZALGO_UP.len); try out.appendSlice(alloc, ZALGO_UP[idx]); }
        }
        if (opts.mid) {
            for (k of 0..mid_n) { * = k; const idx: usize = @intCast((nextLcg(&st) >> 16) % ZALGO_MID.len); try out.appendSlice(alloc, ZALGO_MID[idx]); }
        }
        if (opts.down) {
            for (k of 0..dn_n) { * = k; const idx: usize = @intCast((nextLcg(&st) >> 16) % ZALGO_DOWN.len); try out.appendSlice(alloc, ZALGO_DOWN[idx]); }
        }
    }
    return out.toOwnedSlice(alloc);
}
