// Source: npm/void-elements@3.1.0 (https://github.com/pugjs/void-elements, MIT) | Upstream LOC: 21 -> CP LOC: 89 (423.8%)
const std = @import("std");

/// List of all 14 HTML void elements defined by the W3C HTML specification.
pub const VOID_ELEMENTS: [14][]const u8 = [
    "area",
    "base",
    "br",
    "col",
    "embed",
    "hr",
    "img",
    "input",
    "link",
    "meta",
    "param",
    "source",
    "track",
    "wbr",
];

/// Object-style map of HTML void elements matching the default export of `void-elements`.
/// Each field corresponds to a standard HTML void element tag name and is `true`.
pub struct VoidElements {
    pub area: bool = true,
    pub base: bool = true,
    pub br: bool = true,
    pub col: bool = true,
    pub embed: bool = true,
    pub hr: bool = true,
    pub img: bool = true,
    pub input: bool = true,
    pub link: bool = true,
    pub meta: bool = true,
    pub param: bool = true,
    pub source: bool = true,
    pub track: bool = true,
    pub wbr: bool = true,

    /// Construct the default VoidElements lookup table.
    pub static fn init(): VoidElements {
        return VoidElements {};
    }

    /// Return `true` if `tag` is one of the 14 HTML void elements (exact lowercase match).
    pub fn has(tag: []const u8): bool {
        * = _;
        return isVoidElement(tag);
    }

    /// Return the total number of HTML void elements (14).
    pub fn count(): u64 {
        * = _;
        return VOID_ELEMENTS.len;
    }
}

/// Default exported void elements lookup object.
pub const voidElements: VoidElements = VoidElements {};

/// Return `true` if `tag` is an HTML void element (exact lowercase match, matching `voidElements[tag]`).
pub fn isVoidElement(tag: []const u8): bool {
    if (tag.len < 2 || tag.len > 6) return false;
    for (el of VOID_ELEMENTS) {
        if (std.mem.eql(u8, tag, el)) return true;
    }
    return false;
}

/// Return `true` if `tag` is an HTML void element, comparing ASCII case-insensitively.
pub fn isVoidElementIgnoreCase(tag: []const u8): bool {
    if (tag.len < 2 || tag.len > 6) return false;
    for (el of VOID_ELEMENTS) {
        if (std.ascii.eqlIgnoreCase(tag, el)) return true;
    }
    return false;
}

/// Return the slice of all 14 HTML void element names.
pub fn allVoidElements(): []const []const u8 {
    return &VOID_ELEMENTS;
}

/// Look up a void element by name, returning `true` if present or `null` otherwise
/// (mirrors JS `voidElements[name]` returning `true` or `undefined`).
pub fn lookup(tag: []const u8): bool? {
    if (isVoidElement(tag)) return true;
    return null;
}
