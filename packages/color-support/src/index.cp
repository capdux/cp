// Source: npm/color-support@1.1.3 (https://github.com/isaacs/color-support, ISC) | Upstream LOC: 134 -> CP LOC: 144 (107.5%)
const std = @import("std");

/// Terminal color capability level (0=none, 1=basic, 2=256, 3=16m truecolor).
pub struct ColorSupportResult {
    pub level: u8 = 0,
    pub hasBasic: bool = false,
    pub has256: bool = false,
    pub has16m: bool = false,

    pub static fn none(): ColorSupportResult { return ColorSupportResult { level: 0, hasBasic: false, has256: false, has16m: false }; }
    pub static fn basic(): ColorSupportResult { return ColorSupportResult { level: 1, hasBasic: true, has256: false, has16m: false }; }
    pub static fn color256(): ColorSupportResult { return ColorSupportResult { level: 2, hasBasic: true, has256: true, has16m: false }; }
    pub static fn color16m(): ColorSupportResult { return ColorSupportResult { level: 3, hasBasic: true, has256: true, has16m: true }; }
}

/// Environment variables inspected by `colorSupport`.
pub struct ColorSupportEnv {
    pub TERM: ([]const u8)? = null,
    pub COLORTERM: ([]const u8)? = null,
    pub TMUX: ([]const u8)? = null,
    pub CI: ([]const u8)? = null,
    pub TEAMCITY_VERSION: ([]const u8)? = null,
    pub TRAVIS: ([]const u8)? = null,
    pub TERM_PROGRAM: ([]const u8)? = null,
    pub TERM_PROGRAM_VERSION: ([]const u8)? = null,
}

/// Options accepted by `colorSupport(options)`.
pub struct ColorSupportOptions {
    pub level: u8? = null,
    pub alwaysReturn: bool = false,
    pub ignoreTTY: bool = false,
    pub ignoreDumb: bool = false,
    pub ignoreCI: bool = false,
    pub isTTY: bool = false,
    pub term: ([]const u8)? = null,
    pub platform: ([]const u8)? = null,
    pub env: ColorSupportEnv = ColorSupportEnv {},
}

fn isTruthy(val: ([]const u8)?): bool {
    if (s := val) return s.len > 0;
    return false;
}

fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    return haystack.len >= prefix.len && std.ascii.eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i <= haystack.len - needle.len) : (i += 1) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn matchesBasicTerm(term: []const u8): bool {
    return startsWithIgnoreCase(term, "screen") ||
        startsWithIgnoreCase(term, "xterm") ||
        startsWithIgnoreCase(term, "vt100") ||
        containsIgnoreCase(term, "color") ||
        containsIgnoreCase(term, "ansi") ||
        containsIgnoreCase(term, "cygwin") ||
        containsIgnoreCase(term, "linux");
}

pub fn hasNone(options: ColorSupportOptions): ColorSupportResult? {
    return if (options.alwaysReturn) ColorSupportResult.none() else null;
}

pub fn hasBasic(): ColorSupportResult { return ColorSupportResult.basic(); }
pub fn has256(): ColorSupportResult { return ColorSupportResult.color256(); }
pub fn has16m(): ColorSupportResult { return ColorSupportResult.color16m(); }

pub fn browserColorSupport(options: ColorSupportOptions): ColorSupportResult? {
    return hasNone(options);
}

/// Guess the terminal's level of color support from `options` (mirrors `color-support@1.1.3`).
pub fn colorSupport(options: ColorSupportOptions): ColorSupportResult? {
    if (lvl := options.level) {
        switch (lvl) {
            0 => return hasNone(options),
            1 => return hasBasic(),
            2 => return has256(),
            3 => return has16m(),
            else => {},
        }
    }

    const env = options.env;
    const term: []const u8 = options.term orelse (env.TERM orelse "");
    const platform: []const u8 = options.platform orelse "linux";

    if (!options.ignoreTTY && !options.isTTY) {
        return hasNone(options);
    }

    if (!options.ignoreDumb && std.mem.eql(u8, term, "dumb") && !isTruthy(env.COLORTERM)) {
        return hasNone(options);
    }

    if (std.mem.eql(u8, platform, "win32")) {
        return hasBasic();
    }

    if (isTruthy(env.TMUX)) {
        return has256();
    }

    if (!options.ignoreCI && (isTruthy(env.CI) || isTruthy(env.TEAMCITY_VERSION))) {
        return if (isTruthy(env.TRAVIS)) has256() else hasNone(options);
    }

    if (prog := env.TERM_PROGRAM) {
        if (std.mem.eql(u8, prog, "iTerm.app")) {
            const ver = env.TERM_PROGRAM_VERSION orelse "0.";
            const legacy = ver.len >= 2 && (ver[0] >= '0' && ver[0] <= '2') && ver[1] == '.';
            return if (legacy) has256() else has16m();
        } else if (std.mem.eql(u8, prog, "HyperTerm") || std.mem.eql(u8, prog, "Hyper") || std.mem.eql(u8, prog, "MacTerm")) {
            return has16m();
        } else if (std.mem.eql(u8, prog, "Apple_Terminal")) {
            return has256();
        }
    }

    if (std.mem.startsWith(u8, term, "xterm-256")) {
        return has256();
    }

    if (matchesBasicTerm(term)) {
        return hasBasic();
    }

    if (isTruthy(env.COLORTERM)) {
        return hasBasic();
    }

    return hasNone(options);
}
