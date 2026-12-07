// Source: npm/html-url-attributes@3.0.1 (https://github.com/rehypejs/rehype-minify, MIT) | Upstream LOC: 64 -> CP LOC: 69 (107.8%)

const std = @import("std");

pub struct UrlAttributeEntry {
    pub name: []const u8,
    pub elements: ([]const []const u8)?,
}

const ACTION_ELEMENTS: [1][]const u8 = ["form"];
const CITE_ELEMENTS: [4][]const u8 = ["blockquote", "del", "ins", "q"];
const DATA_ELEMENTS: [1][]const u8 = ["object"];
const FORM_ACTION_ELEMENTS: [2][]const u8 = ["button", "input"];
const HREF_ELEMENTS: [4][]const u8 = ["a", "area", "base", "link"];
const ICON_ELEMENTS: [1][]const u8 = ["menuitem"];
const MANIFEST_ELEMENTS: [1][]const u8 = ["html"];
const PING_ELEMENTS: [2][]const u8 = ["a", "area"];
const POSTER_ELEMENTS: [1][]const u8 = ["video"];
const SRC_ELEMENTS: [9][]const u8 = [
    "audio", "embed", "iframe", "img", "input", "script", "source", "track", "video",
];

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

pub fn getUrlAttributes() -> []const UrlAttributeEntry {
    return urlAttributes[0..11];
}

pub fn lookupUrlAttribute(attrName: []const u8) -> UrlAttributeEntry? {
    for (entry of urlAttributes) {
        if (std.mem.eql(u8, entry.name, attrName)) return entry;
    }
    return null;
}

pub fn isUrlAttributeName(attrName: []const u8) -> bool {
    return lookupUrlAttribute(attrName) != null;
}

pub fn getUrlAttributeElements(attrName: []const u8) -> ([]const []const u8)? {
    if (entry := lookupUrlAttribute(attrName)) return entry.elements;
    return null;
}

pub fn isUrlAttributeForElement(attrName: []const u8, tagName: []const u8) -> bool {
    if (tagName.len == 0) return false;
    if (entry := lookupUrlAttribute(attrName)) {
        if (elems := entry.elements) {
            for (el of elems) {
                if (std.ascii.eqlIgnoreCase(el, tagName)) return true;
            }
            return false;
        }
        return true;
    }
    return false;
}
