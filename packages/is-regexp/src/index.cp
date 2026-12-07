// Source: npm/is-regexp@3.1.0 (https://github.com/sindresorhus/is-regexp, MIT) | Upstream LOC: 5 -> CP LOC: 5 (100.0%)
const std = @import("std");
pub fn isRegexp(to_string_tag: []const u8) -> bool {
    return std.mem.eql(u8, to_string_tag, "[object RegExp]");
}
