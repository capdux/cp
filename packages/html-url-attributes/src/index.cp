// Source: npm/html-url-attributes@3.0.1 (https://github.com/rehypejs/rehype-minify, MIT) | Upstream LOC: 64 -> CP LOC: 139 (217.2%)

/// Utility with info on HTML attributes that have URLs as values.
///
/// Each entry maps an HTML property name to a list of tag names it applies to,
/// or `null` if the property applies to all HTML elements (such as `itemId`).
pub struct UrlAttributeEntry {
    pub name: []const u8,
    pub elements: ([]const []const u8)?,
}

pub const ACTION_ELEMENTS: [1][]const u8 = ["form"];
pub const CITE_ELEMENTS: [4][]const u8 = ["blockquote", "del", "ins", "q"];
pub const DATA_ELEMENTS: [1][]const u8 = ["object"];
pub const FORM_ACTION_ELEMENTS: [2][]const u8 = ["button", "input"];
pub const HREF_ELEMENTS: [4][]const u8 = ["a", "area", "base", "link"];
pub const ICON_ELEMENTS: [1][]const u8 = ["menuitem"];
pub const MANIFEST_ELEMENTS: [1][]const u8 = ["html"];
pub const PING_ELEMENTS: [2][]const u8 = ["a", "area"];
pub const POSTER_ELEMENTS: [1][]const u8 = ["video"];
pub const SRC_ELEMENTS: [9][]const u8 = [
    "audio",
    "embed",
    "iframe",
    "img",
    "input",
    "script",
    "source",
    "track",
    "video",
];

/// HTML URL properties (`Record<string, Array<string> | null>`).
///
/// Each key is a property name and each value is a list of tag names it applies
/// to, or `null` if it applies to all elements.
pub const urlAttributes: [11]UrlAttributeEntry = [
    UrlAttributeEntry { name: "action", elements: ACTION_ELEMENTS[0..1] },
    UrlAttributeEntry { name: "cite", elements: CITE_ELEMENTS[0..4] },
    UrlAttributeEntry { name: "data", elements: DATA_ELEMENTS[0..1] },
    UrlAttributeEntry { name: "formAction", elements: FORM_ACTION_ELEMENTS[0..2] },
    UrlAttributeEntry { name: "href", elements: HREF_ELEMENTS[0..4] },
    UrlAttributeEntry { name: "icon", elements: ICON_ELEMENTS[0..1] },
    UrlAttributeEntry { name: "itemId", elements: null },
    UrlAttributeEntry { name: "manifest", elements: MANIFEST_ELEMENTS[0..1] },
    UrlAttributeEntry { name: "ping", elements: PING_ELEMENTS[0..2] },
    UrlAttributeEntry { name: "poster", elements: POSTER_ELEMENTS[0..1] },
    UrlAttributeEntry { name: "src", elements: SRC_ELEMENTS[0..9] },
];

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

fn asciiLower(c: u8) -> u8 {
    if (c >= 65 && c <= 90) {
        return c + 32;
    }
    return c;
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

/// Returns all 11 HTML URL attribute entries.
pub fn getUrlAttributes() -> []const UrlAttributeEntry {
    return urlAttributes[0..11];
}

/// Looks up a `UrlAttributeEntry` by its exact property name (e.g. `"formAction"`, `"href"`, `"itemId"`).
pub fn lookupUrlAttribute(attrName: []const u8) -> UrlAttributeEntry? {
    let i: usize = 0;
    while (i < urlAttributes.len) {
        if (strEq(urlAttributes[i].name, attrName)) {
            return urlAttributes[i];
        }
        i += 1;
    }
    return null;
}

/// Returns `true` if `attrName` is a known HTML URL property name.
pub fn isUrlAttributeName(attrName: []const u8) -> bool {
    return lookupUrlAttribute(attrName) != null;
}

/// Returns the list of tag names for `attrName`, or `null` if it applies to all elements
/// or if `attrName` is unknown. Use `lookupUrlAttribute` to distinguish `itemId` (`null` elements)
/// from unknown attributes.
pub fn getUrlAttributeElements(attrName: []const u8) -> ([]const []const u8)? {
    if (entry := lookupUrlAttribute(attrName)) {
        return entry.elements;
    }
    return null;
}

/// Returns `true` if `attrName` is a URL attribute on `tagName` (case-insensitive tag match).
/// For global URL attributes such as `itemId` (`elements == null`), returns `true` for any non-empty `tagName`.
pub fn isUrlAttributeForElement(attrName: []const u8, tagName: []const u8) -> bool {
    if (tagName.len == 0) {
        return false;
    }
    if (entry := lookupUrlAttribute(attrName)) {
        if (elems := entry.elements) {
            let i: usize = 0;
            while (i < elems.len) {
                if (strEqIgnoreCase(elems[i], tagName)) {
                    return true;
                }
                i += 1;
            }
            return false;
        }
        // `elements == null` means the attribute applies to all elements (e.g. `itemId`).
        return true;
    }
    return false;
}
