// Source: npm/html-void-elements@3.0.0 (https://github.com/wooorm/html-void-elements, MIT) | Upstream LOC: 27 -> CP LOC: 92 (340.7%)

/// List of HTML void tag names (20 elements, sorted alphabetically).
///
/// Void elements cannot have any child nodes (nested elements or text nodes)
/// and do not require closing tags in HTML.
pub const htmlVoidElements: [20][]const u8 = [
    "area",
    "base",
    "basefont",
    "bgsound",
    "br",
    "col",
    "command",
    "embed",
    "frame",
    "hr",
    "image",
    "img",
    "input",
    "keygen",
    "link",
    "meta",
    "param",
    "source",
    "track",
    "wbr",
];

fn asciiLower(c: u8) -> u8 {
    if (c >= 65 && c <= 90) {
        return c + 32;
    }
    return c;
}

fn strEq(a: []const u8, b: []const u8) -> bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn strEqIgnoreCase(a: []const u8, b: []const u8) -> bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (asciiLower(a[i]) != asciiLower(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns a slice of all 20 HTML void tag names from `html-void-elements@3.0.0`.
pub fn getHtmlVoidElements() -> []const []const u8 {
    return htmlVoidElements[0..20];
}

/// Returns `true` if `tagName` is an exact lowercase HTML void element name.
pub fn isHtmlVoidElement(tagName: []const u8) -> bool {
    let i: usize = 0;
    while (i < htmlVoidElements.len) {
        if (strEq(htmlVoidElements[i], tagName)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Returns `true` if `tagName` is an HTML void element name (ASCII case-insensitive).
pub fn isHtmlVoidElementIgnoreCase(tagName: []const u8) -> bool {
    let i: usize = 0;
    while (i < htmlVoidElements.len) {
        if (strEqIgnoreCase(htmlVoidElements[i], tagName)) {
            return true;
        }
        i += 1;
    }
    return false;
}
