// Source: npm/color-support@1.1.3 (https://github.com/isaacs/color-support, ISC) | Upstream LOC: 134 -> CP LOC: 236 (176.1%)
const std = @import("std");

/// Result describing the terminal's level of color support.
/// Matches the object returned by `color-support`:
/// - `level`: 0 (none), 1 (basic 16 colors), 2 (256 colors), 3 (16m truecolor)
/// - `hasBasic`, `has256`, `has16m`: boolean capability flags
pub struct ColorSupportResult {
    pub level: u8 = 0,
    pub hasBasic: bool = false,
    pub has256: bool = false,
    pub has16m: bool = false,

    /// Construct a level-0 (no color) result.
    pub static fn none(): ColorSupportResult {
        return ColorSupportResult {
            level: 0,
            hasBasic: false,
            has256: false,
            has16m: false,
        };
    }

    /// Construct a level-1 (basic 16-color) result.
    pub static fn basic(): ColorSupportResult {
        return ColorSupportResult {
            level: 1,
            hasBasic: true,
            has256: false,
            has16m: false,
        };
    }

    /// Construct a level-2 (256-color) result.
    pub static fn color256(): ColorSupportResult {
        return ColorSupportResult {
            level: 2,
            hasBasic: true,
            has256: true,
            has16m: false,
        };
    }

    /// Construct a level-3 (16m truecolor) result.
    pub static fn color16m(): ColorSupportResult {
        return ColorSupportResult {
            level: 3,
            hasBasic: true,
            has256: true,
            has16m: true,
        };
    }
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
    /// Request a specific color level (0..3) directly.
    pub level: u8? = null,
    /// When `true`, return a level-0 `ColorSupportResult` instead of `null` when unsupported.
    pub alwaysReturn: bool = false,
    /// Ignore whether stdout is a TTY.
    pub ignoreTTY: bool = false,
    /// Ignore `TERM=dumb`.
    pub ignoreDumb: bool = false,
    /// Ignore CI environment variables (`CI`, `TEAMCITY_VERSION`).
    pub ignoreCI: bool = false,
    /// Override `stream.isTTY` (defaults to `false` when unset).
    pub isTTY: bool = false,
    /// Override `TERM` value.
    pub term: ([]const u8)? = null,
    /// Override `process.platform` (e.g. `"linux"`, `"darwin"`, `"win32"`).
    pub platform: ([]const u8)? = null,
    /// Environment variables to inspect.
    pub env: ColorSupportEnv = ColorSupportEnv {},
}

/// Return `true` if an optional environment variable is present and non-empty (JS truthy).
fn isTruthy(val: ([]const u8)?): bool {
    if (s := val) {
        return s.len > 0;
    }
    return false;
}

/// Return `true` if `ver` matches `/^[0-2]\./` (iTerm.app major version 0, 1, or 2).
fn isLegacyITermVersion(ver: []const u8): bool {
    return ver.len >= 2 && (ver[0] >= '0' && ver[0] <= '2') && ver[1] == '.';
}

/// Case-insensitive prefix check.
fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return std.ascii.eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

/// Case-insensitive substring search.
fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Test whether `term` matches `/^screen|^xterm|^vt100|color|ansi|cygwin|linux/i`.
fn matchesBasicTerm(term: []const u8): bool {
    if (startsWithIgnoreCase(term, "screen")) return true;
    if (startsWithIgnoreCase(term, "xterm")) return true;
    if (startsWithIgnoreCase(term, "vt100")) return true;
    if (containsIgnoreCase(term, "color")) return true;
    if (containsIgnoreCase(term, "ansi")) return true;
    if (containsIgnoreCase(term, "cygwin")) return true;
    if (containsIgnoreCase(term, "linux")) return true;
    return false;
}

/// Helper returning level-0 or `null` depending on `options.alwaysReturn`.
pub fn hasNone(options: ColorSupportOptions): ColorSupportResult? {
    if (!options.alwaysReturn) {
        return null;
    }
    return ColorSupportResult.none();
}

/// Helper returning level-1 (basic 16 colors).
pub fn hasBasic(): ColorSupportResult {
    return ColorSupportResult.basic();
}

/// Helper returning level-2 (256 colors).
pub fn has256(): ColorSupportResult {
    return ColorSupportResult.color256();
}

/// Helper returning level-3 (16m truecolor).
pub fn has16m(): ColorSupportResult {
    return ColorSupportResult.color16m();
}

/// Browser-environment shim (mirrors `browser.js`): always returns `null` unless
/// `alwaysReturn` is set, in which case returns level 0.
pub fn browserColorSupport(options: ColorSupportOptions): ColorSupportResult? {
    return hasNone(options);
}

/// Guess the terminal's level of color support from `options`.
/// Mirrors `colorSupport(options)` in `color-support@1.1.3`.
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
        if (isTruthy(env.TRAVIS)) {
            return has256();
        } else {
            return hasNone(options);
        }
    }

    if (prog := env.TERM_PROGRAM) {
        if (std.mem.eql(u8, prog, "iTerm.app")) {
            const ver = env.TERM_PROGRAM_VERSION orelse "0.";
            if (isLegacyITermVersion(ver)) {
                return has256();
            } else {
                return has16m();
            }
        } else if (std.mem.eql(u8, prog, "HyperTerm") ||
            std.mem.eql(u8, prog, "Hyper") ||
            std.mem.eql(u8, prog, "MacTerm"))
        {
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
