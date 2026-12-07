// Source: npm/html-void-elements@3.0.0 (https://github.com/wooorm/html-void-elements, MIT) | Upstream LOC: 27 -> CP LOC: 28 (103.7%)

const std = @import("std");

pub const htmlVoidElements: [20][]const u8 = [
    "area", "base", "basefont", "bgsound", "br",
    "col", "command", "embed", "frame", "hr",
    "image", "img", "input", "keygen", "link",
    "meta", "param", "source", "track", "wbr",
];

pub fn getHtmlVoidElements() -> []const []const u8 {
    return htmlVoidElements[0..20];
}

pub fn isHtmlVoidElement(tagName: []const u8) -> bool {
    for (el of htmlVoidElements) {
        if (std.mem.eql(u8, el, tagName)) return true;
    }
    return false;
}

pub fn isHtmlVoidElementIgnoreCase(tagName: []const u8) -> bool {
    for (el of htmlVoidElements) {
        if (std.ascii.eqlIgnoreCase(el, tagName)) return true;
    }
    return false;
}
