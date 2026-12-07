// Source: crates.io/supports-unicode@3.0.0 (https://github.com/zkat/supports-unicode, Apache-2.0) | Upstream LOC: 52 -> CP LOC: 56 (107.7%)
const std = @import("std");
const builtin = @import("builtin");
import { eqIgnoreCase } from "cap:ascii";

/// Possible stream sources.
pub enum Stream {
    Stdout,
    Stderr,
}

fn getEnv(name: [*:0]const u8): ([]const u8)? {
    if (ptr := std.c.getenv(name)) return std.mem.span(ptr);
    return null;
}

fn envEq(val: ([]const u8)?, expected: []const u8): bool {
    if (v := val) return std.mem.eql(u8, v, expected);
    return false;
}

fn endsWithIgnoreCase(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) return false;
    return eqIgnoreCase(haystack[haystack.len - suffix.len ..], suffix);
}

fn isATty(stream: Stream): bool {
    const fd: c_int = switch (stream) {
        .Stdout => 1,
        .Stderr => 2,
    };
    return std.c.isatty(fd) != 0;
}

/// Returns true if `stream` is not a TTY or the current terminal supports unicode.
pub fn on(stream: Stream): bool {
    if (!isATty(stream)) return true;
    return supportsUnicode();
}

/// Deterministic helper for evaluating unicode support from explicit environment values.
pub fn supportsUnicodeFromEnv(is_windows: bool, has_ci: bool, has_wt: bool, conemu_task: ([]const u8)?, term_program: ([]const u8)?, term: ([]const u8)?, lc_all: ([]const u8)?, lc_ctype: ([]const u8)?, lang: ([]const u8)?): bool {
    if (is_windows) {
        return has_ci || has_wt || envEq(conemu_task, "{cmd:Cmder}") || envEq(term_program, "vscode") || envEq(term, "xterm-256color") || envEq(term, "alacritty");
    } else if (envEq(term, "linux")) {
        return false;
    } else {
        const ctype = lc_all orelse lc_ctype orelse lang orelse "";
        return endsWithIgnoreCase(ctype, "UTF8") || endsWithIgnoreCase(ctype, "UTF-8");
    }
}

/// Returns true if the current terminal, detected through environment variables, supports unicode.
pub fn supportsUnicode(): bool {
    return supportsUnicodeFromEnv(builtin.os.tag == .windows, getEnv("CI") != null, getEnv("WT_SESSION") != null, getEnv("ConEmuTask"), getEnv("TERM_PROGRAM"), getEnv("TERM"), getEnv("LC_ALL"), getEnv("LC_CTYPE"), getEnv("LANG"));
}
