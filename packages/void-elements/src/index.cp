// Source: npm/void-elements@3.1.0 (https://github.com/pugjs/void-elements, MIT) | Upstream LOC: 21 -> CP LOC: 22 (104.8%)
const std = @import("std");

/// All 14 W3C HTML void elements matching `void-elements@3.1.0`.
pub const VOID_ELEMENTS: [14][]const u8 = [
    "area", "base", "br", "col", "embed", "hr", "img",
    "input", "link", "meta", "param", "source", "track", "wbr",
];

/// Return `true` if `tag` is an HTML void element (exact lowercase match).
pub fn isVoidElement(tag: []const u8): bool {
    if (tag.len < 2 || tag.len > 6) return false;
    for (el of VOID_ELEMENTS) {
        if (std.mem.eql(u8, tag, el)) return true;
    }
    return false;
}

/// Look up a void element by name, returning `true` or `null`.
pub fn lookup(tag: []const u8): bool? {
    return if (isVoidElement(tag)) true else null;
}
