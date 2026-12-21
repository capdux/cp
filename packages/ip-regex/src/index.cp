// Source: npm/ip-regex@5.0.0 (https://github.com/sindresorhus/ip-regex, MIT) | Upstream LOC: 36 -> CP LOC: 42 (116.7%)
const std = @import("std");

pub struct Options {
    pub exact: bool = false;
    pub include_boundaries: bool = false;
}

pub const WORD_CLASS = "[a-fA-F\\d:]";
pub const BOUNDARY = "(?:(?<=\\s|^)(?=" ++ WORD_CLASS ++ ")|(?<=" ++ WORD_CLASS ++ ")(?=\\s|$))";
pub const V4 = "(?:25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]\\d|\\d)(?:\\.(?:25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]\\d|\\d)){3}";
pub const V6_SEG = "[a-fA-F\\d]{1,4}";
pub const V6 = "(?:"
    ++ "(?:" ++ V6_SEG ++ ":){7}(?:" ++ V6_SEG ++ "|:)|"
    ++ "(?:" ++ V6_SEG ++ ":){6}(?:" ++ V4 ++ "|:" ++ V6_SEG ++ "|:)|"
    ++ "(?:" ++ V6_SEG ++ ":){5}(?::" ++ V4 ++ "|(?::" ++ V6_SEG ++ "){1,2}|:)|"
    ++ "(?:" ++ V6_SEG ++ ":){4}(?:(?::" ++ V6_SEG ++ "){0,1}:" ++ V4 ++ "|(?::" ++ V6_SEG ++ "){1,3}|:)|"
    ++ "(?:" ++ V6_SEG ++ ":){3}(?:(?::" ++ V6_SEG ++ "){0,2}:" ++ V4 ++ "|(?::" ++ V6_SEG ++ "){1,4}|:)|"
    ++ "(?:" ++ V6_SEG ++ ":){2}(?:(?::" ++ V6_SEG ++ "){0,3}:" ++ V4 ++ "|(?::" ++ V6_SEG ++ "){1,5}|:)|"
    ++ "(?:" ++ V6_SEG ++ ":){1}(?:(?::" ++ V6_SEG ++ "){0,4}:" ++ V4 ++ "|(?::" ++ V6_SEG ++ "){1,6}|:)|"
    ++ "(?::(?:(?::" ++ V6_SEG ++ "){0,5}:" ++ V4 ++ "|(?::" ++ V6_SEG ++ "){1,7}|:))"
    ++ ")(?:%[0-9a-zA-Z]{1,})?";

pub const V4_EXACT = "^" ++ V4 ++ "$";
pub const V6_EXACT = "^" ++ V6 ++ "$";
pub const V46_EXACT = "(?:^" ++ V4 ++ "$)|(?:^" ++ V6 ++ "$)";

fn bnd(options: Options): []const u8 {
    return if (options.include_boundaries) BOUNDARY else "";
}
pub fn ipPattern(allocator: std.mem.Allocator, options: Options): []u8! {
    if (options.exact) return unsafe { allocator.dupe(u8, V46_EXACT) };
    return std.fmt.allocPrint(allocator, "(?:{s}{s}{s})|(?:{s}{s}{s})", .{ bnd(options), V4, bnd(options), bnd(options), V6, bnd(options) });
}
pub fn v4Pattern(allocator: std.mem.Allocator, options: Options): []u8! {
    if (options.exact) return unsafe { allocator.dupe(u8, V4_EXACT) };
    return std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ bnd(options), V4, bnd(options) });
}
pub fn v6Pattern(allocator: std.mem.Allocator, options: Options): []u8! {
    if (options.exact) return unsafe { allocator.dupe(u8, V6_EXACT) };
    return std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ bnd(options), V6, bnd(options) });
}
