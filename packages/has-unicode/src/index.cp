// Source: npm/has-unicode@2.0.1 (https://github.com/iarna/has-unicode, ISC) | Upstream LOC: 16 -> CP LOC: 17 (106.2%)
const std = @import("std");
const builtin = @import("builtin");
import { eqIgnoreCase } from "cap:ascii";

fn getEnv(name: [:0]const u8): ([]const u8)? {
    if (p := std.c.getenv(name)) { const s = std.mem.span(p); if (s.len > 0) return s; }
    return null;
}
pub fn hasUnicodeWithEnv(is_win: bool, lc_all: ([]const u8)?, lc_ctype: ([]const u8)?, lang: ([]const u8)?): bool {
    if (is_win) return false;
    const s = (if (lc_all != null && lc_all.?.len > 0) lc_all else if (lc_ctype != null && lc_ctype.?.len > 0) lc_ctype else lang) orelse return false;
    return (s.len >= 5 && eqIgnoreCase(s[s.len - 5 ..], "UTF-8")) || (s.len >= 4 && eqIgnoreCase(s[s.len - 4 ..], "UTF8"));
}
pub fn hasUnicode(): bool {
    return hasUnicodeWithEnv(builtin.os.tag == .windows, getEnv("LC_ALL"), getEnv("LC_CTYPE"), getEnv("LANG"));
}
