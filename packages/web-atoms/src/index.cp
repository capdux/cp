// Source: crates.io/web_atoms@0.3.0 (https://github.com/servo/html5ever, MIT OR Apache-2.0) | Upstream LOC: 2418 -> CP LOC: 2448 (101.2%)
// HTML5/SVG/MathML/XML namespaces, Windows-1252 C1 replacements, and complete 2,231-entry named character reference lookup.

const std = @import("std");
export * from "./entities_part1.cp";
export * from "./entities_part2.cp";

import { NamedEntityEntry, ENTITIES_PART1 } from "./entities_part1.cp";
import { ENTITIES_PART2 } from "./entities_part2.cp";

pub const TOTAL_NAMED_ENTITIES: usize = ENTITIES_PART1.len + ENTITIES_PART2.len;

/// ISO-2022 C1 control code range (U+0080 through U+009F) replacement codepoints (Windows-1252).
/// `null` indicates no replacement (keep original codepoint).
pub const C1_REPLACEMENTS: [32](u21?) = .{
    0x20ac,
    null,
    0x201a,
    0x0192,
    0x201e,
    0x2026,
    0x2020,
    0x2021,
    0x02c6,
    0x2030,
    0x0160,
    0x2039,
    0x0152,
    null,
    0x017d,
    null,
    null,
    0x2018,
    0x2019,
    0x201c,
    0x201d,
    0x2022,
    0x2013,
    0x2014,
    0x02dc,
    0x2122,
    0x0161,
    0x203a,
    0x0153,
    null,
    0x017e,
    0x0178,
};

/// Look up the HTML5 C1 replacement for a codepoint in `0x80..=0x9F`.
pub fn c1Replacement(cp: u32): (u21?) {
    if (cp < 0x80 or cp > 0x9F) return null;
    return C1_REPLACEMENTS[cp - 0x80];
}

pub const NS_EMPTY: []const u8 = "";
pub const NS_WILDCARD: []const u8 = "*";
pub const NS_HTML: []const u8 = "http://www.w3.org/1999/xhtml";
pub const NS_XML: []const u8 = "http://www.w3.org/XML/1998/namespace";
pub const NS_XMLNS: []const u8 = "http://www.w3.org/2000/xmlns/";
pub const NS_XLINK: []const u8 = "http://www.w3.org/1999/xlink";
pub const NS_SVG: []const u8 = "http://www.w3.org/2000/svg";
pub const NS_MATHML: []const u8 = "http://www.w3.org/1998/Math/MathML";

pub struct NamespaceEntry {
    pub prefix: []const u8,
    pub url: []const u8,
}

pub const NAMESPACES: [8]NamespaceEntry = .{
    .{ .prefix = "", .url = NS_EMPTY },
    .{ .prefix = "*", .url = NS_WILDCARD },
    .{ .prefix = "html", .url = NS_HTML },
    .{ .prefix = "xml", .url = NS_XML },
    .{ .prefix = "xmlns", .url = NS_XMLNS },
    .{ .prefix = "xlink", .url = NS_XLINK },
    .{ .prefix = "svg", .url = NS_SVG },
    .{ .prefix = "mathml", .url = NS_MATHML },
};

/// Map a namespace prefix (`"html"`, `"svg"`, `"mathml"`, `"xml"`, `"xmlns"`, `"xlink"`, `""`, `"*"`)
/// to its canonical namespace URL (mirrors upstream `ns!(...)` macro).
pub fn namespaceUrl(prefix: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < NAMESPACES.len) {
        if (std.mem.eql(u8, NAMESPACES[i].prefix, prefix)) return NAMESPACES[i].url;
        i += 1;
    }
    return null;
}

/// Map a canonical namespace URL back to its short prefix.
pub fn namespacePrefix(url: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < NAMESPACES.len) {
        if (std.mem.eql(u8, NAMESPACES[i].url, url)) return NAMESPACES[i].prefix;
        i += 1;
    }
    return null;
}

pub struct CodepointPair {
    pub cp1: u32,
    pub cp2: u32,

    pub fn isPrefixSentinel(): bool {
        return _.cp1 == 0 and _.cp2 == 0;
    }

    pub fn hasSecondCodepoint(): bool {
        return _.cp2 != 0;
    }
}

fn entryAt(idx: usize): NamedEntityEntry {
    if (idx < ENTITIES_PART1.len) return ENTITIES_PART1[idx];
    return ENTITIES_PART2[idx - ENTITIES_PART1.len];
}

/// Exact O(log N) lookup of a named HTML5 entity WITHOUT leading `'&'` (e.g. `"gt;"`, `"amp"`, `"acE;"`).
/// Returns `null` if not an exact entity name.
pub fn lookupNamedEntity(name_no_amp: []const u8): CodepointPair? {
    let lo: usize = 0;
    let hi: usize = TOTAL_NAMED_ENTITIES;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const entry = entryAt(mid);
        const ord = std.mem.order(u8, name_no_amp, entry.name);
        if (ord == .eq) {
            return .{ .cp1 = entry.cp1, .cp2 = entry.cp2 };
        } else if (ord == .lt) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return null;
}

/// Lookup accepting either `"&gt;"` or `"gt;"`.
pub fn lookupNamedEntityAny(name: []const u8): CodepointPair? {
    if (name.len > 0 and name[0] == '&') {
        return lookupNamedEntity(name[1..]);
    }
    return lookupNamedEntity(name);
}

/// Check whether `prefix_no_amp` is a valid prefix of at least one HTML5 named character reference.
/// Mirrors upstream `NAMED_ENTITIES` PHF table which maps proper prefixes to `(0, 0)`.
pub fn isNamedEntityPrefix(prefix_no_amp: []const u8): bool {
    if (prefix_no_amp.len == 0) return true;
    let lo: usize = 0;
    let hi: usize = TOTAL_NAMED_ENTITIES;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const entry = entryAt(mid);
        const ord = std.mem.order(u8, prefix_no_amp, entry.name);
        if (ord == .gt) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo < TOTAL_NAMED_ENTITIES) {
        return std.mem.startsWith(u8, entryAt(lo).name, prefix_no_amp);
    }
    return false;
}

/// Upstream `NAMED_ENTITIES.get(key)` semantics:
/// - Exact entity match -> `CodepointPair { cp1, cp2 }`
/// - Proper prefix of an entity (or `""`) -> `CodepointPair { cp1: 0, cp2: 0 }`
/// - Not a prefix of any entity -> `null`
pub fn getNamedEntityOrPrefix(key_no_amp: []const u8): CodepointPair? {
    if (exact := lookupNamedEntity(key_no_amp)) return exact;
    if (isNamedEntityPrefix(key_no_amp)) return .{ .cp1 = 0, .cp2 = 0 };
    return null;
}

/// Qualified HTML/XML name (`ns`, `local`, optional `prefix`).
pub struct QualName {
    pub prefix: ([]const u8)?,
    pub ns: []const u8,
    pub local: []const u8,

    pub static fn html(local: []const u8): QualName {
        return .{ .prefix = null, .ns = NS_HTML, .local = local };
    }

    pub static fn svg(local: []const u8): QualName {
        return .{ .prefix = null, .ns = NS_SVG, .local = local };
    }

    pub static fn mathml(local: []const u8): QualName {
        return .{ .prefix = null, .ns = NS_MATHML, .local = local };
    }

    pub fn eql(other: QualName): bool {
        return std.mem.eql(u8, _.ns, other.ns) and std.mem.eql(u8, _.local, other.local);
    }
}
