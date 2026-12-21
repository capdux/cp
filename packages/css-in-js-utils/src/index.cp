// Source: npm/css-in-js-utils@3.1.0 (https://github.com/robinweser/css-in-js-utils, MIT) | Upstream LOC: 189 -> CP LOC: 214 (113.2%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { toLowerByte, toUpperByte, strEq, startsWith } from "cap:ascii";
import { hyphenateStyleName } from "../../hyphenate-style-name/src/index.cp";

pub struct StyleEntry {
    key: string,
    value: string,
}

const BASE_UNITLESS: [19]string = [
    "borderImageOutset", "borderImageSlice", "borderImageWidth",
    "fontWeight", "lineHeight", "opacity", "orphans", "tabSize",
    "widows", "zIndex", "zoom",
    "fillOpacity", "floodOpacity", "stopOpacity",
    "strokeDasharray", "strokeDashoffset", "strokeMiterlimit",
    "strokeOpacity", "strokeWidth",
];

const PREFIXED_UNITLESS: [19]string = [
    "animationIterationCount", "boxFlex", "boxFlexGroup", "boxOrdinalGroup",
    "columnCount", "flex", "flexGrow", "flexPositive", "flexShrink",
    "flexNegative", "flexOrder", "gridColumn", "gridColumnEnd",
    "gridColumnStart", "gridRow", "gridRowEnd", "gridRowStart",
    "lineClamp", "order",
];

const PROP_PREFIXES: [4]string = [ "Webkit", "ms", "Moz", "O" ];
const VAL_PREFIXES: [4]string = [ "-webkit-", "-moz-", "-ms-", "-o-" ];

fn containsStr(haystack: string, needle: string): bool {
    if (needle.len == 0 || needle.len > haystack.len) return false;
    const limit = haystack.len - needle.len + 1;
    for (i of 0..limit) {
        if (strEq(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn inList(list: []const string, target: string): bool {
    for (item of list) {
        if (strEq(item, target)) return true;
    }
    return false;
}

pub fn hyphenateProperty(alloc: std.mem.Allocator, property: string): ![]u8 {
    return hyphenateStyleName(alloc, property);
}

fn camelCaseInto(property: string, buf: []u8): usize {
    let w: usize = 0;
    let i: usize = 0;
    while (i < property.len) {
        if (property[i] == '-' && i + 1 < property.len && property[i + 1] >= 'a' && property[i + 1] <= 'z') {
            if (w < buf.len) {
                buf[w] = toUpperByte(property[i + 1]);
                w += 1;
            }
            i += 2;
        } else {
            if (w < buf.len) {
                buf[w] = property[i];
                w += 1;
            }
            i += 1;
        }
    }
    if (w >= 2 && buf[0] == 'M' && buf[1] == 's') {
        buf[0] = 'm';
    }
    return w;
}

pub fn camelCaseProperty(alloc: std.mem.Allocator, property: string): ![]u8 {
    let tmp = try unsafe { alloc.alloc(u8, property.len) };
    const n = camelCaseInto(property, tmp);
    if (n == property.len) return tmp;
    let out = try unsafe { alloc.alloc(u8, n) };
    @memcpy(out, tmp[0..n]);
    unsafe { alloc.free(tmp); }
    return out;
}

pub fn isPrefixedProperty(property: string): bool {
    for (pfx of PROP_PREFIXES) {
        if (startsWith(property, pfx)) return true;
    }
    return false;
}

pub fn isPrefixedValue(value: string): bool {
    return containsStr(value, "-webkit-") || containsStr(value, "-moz-") || containsStr(value, "-ms-");
}

pub fn unprefixProperty(alloc: std.mem.Allocator, property: string): ![]u8 {
    let rest: string = property;
    for (pfx of PROP_PREFIXES) {
        if (startsWith(property, pfx)) {
            rest = property[pfx.len..];
            break;
        }
    }
    let out = try unsafe { alloc.alloc(u8, rest.len) };
    if (rest.len > 0) {
        @memcpy(out, rest);
        out[0] = toLowerByte(out[0]);
    }
    return out;
}

pub fn unprefixValue(alloc: std.mem.Allocator, value: string): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < value.len) {
        let matched: usize = 0;
        for (pfx of VAL_PREFIXES) {
            if (i + pfx.len <= value.len && strEq(value[i .. i + pfx.len], pfx)) {
                matched = pfx.len;
                break;
            }
        }
        if (matched > 0) {
            i += matched;
        } else {
            try out.appendByte(value[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

pub fn normalizeProperty(alloc: std.mem.Allocator, property: string): ![]u8 {
    const camel = try camelCaseProperty(alloc, property);
    defer { unsafe { alloc.free(camel); } }
    return unprefixProperty(alloc, camel);
}

pub fn isUnitlessProperty(property: string): bool {
    if (property.len == 0 || property.len > 64) return false;
    let buf: [64]u8 = undefined;
    const n = camelCaseInto(property, &buf);
    const camel = buf[0..n];
    if (inList(&BASE_UNITLESS, camel) || inList(&PREFIXED_UNITLESS, camel)) return true;
    for (pfx of PROP_PREFIXES) {
        if (startsWith(camel, pfx) && camel.len > pfx.len) {
            let rest_buf: [64]u8 = undefined;
            const rlen = camel.len - pfx.len;
            const first = camel[pfx.len];
            if (first < 'A' || first > 'Z') continue;
            @memcpy(rest_buf[0..rlen], camel[pfx.len..]);
            rest_buf[0] = toLowerByte(first);
            if (inList(&PREFIXED_UNITLESS, rest_buf[0..rlen])) return true;
        }
    }
    return false;
}

pub fn cssifyDeclaration(alloc: std.mem.Allocator, property: string, value: string): ![]u8 {
    const hyp = try hyphenateProperty(alloc, property);
    defer { unsafe { alloc.free(hyp); } }
    let out = try unsafe { alloc.alloc(u8, hyp.len + 1 + value.len) };
    @memcpy(out[0..hyp.len], hyp);
    out[hyp.len] = ':';
    @memcpy(out[hyp.len + 1 ..], value);
    return out;
}

pub fn resolveArrayValue(alloc: std.mem.Allocator, property: string, values: []const string): ![]u8 {
    let out = OwnedBytes.init(alloc);
    const hyp = try hyphenateProperty(alloc, property);
    defer { unsafe { alloc.free(hyp); } }
    for (i of 0..values.len) {
        if (i > 0) {
            try out.appendByte(';');
            try out.appendSlice(hyp);
            try out.appendByte(':');
        }
        try out.appendSlice(values[i]);
    }
    return out.toOwnedSlice();
}

pub fn cssifyObject(alloc: std.mem.Allocator, entries: []const StyleEntry): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (i of 0..entries.len) {
        if (i > 0) try out.appendByte(';');
        const decl = try cssifyDeclaration(alloc, entries[i].key, entries[i].value);
        defer { unsafe { alloc.free(decl); } }
        try out.appendSlice(decl);
    }
    return out.toOwnedSlice();
}

pub fn assignStyle(alloc: std.mem.Allocator, base: []const StyleEntry, overrides: []const StyleEntry): ![]StyleEntry {
    let out = std.ArrayList(StyleEntry).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, base);
    for (ov of overrides) {
        let found = false;
        for (i of 0..out.items.len) {
            if (strEq(out.items[i].key, ov.key)) {
                out.items[i].value = ov.value;
                found = true;
                break;
            }
        }
        if (!found) try out.append(alloc, ov);
    }
    return out.toOwnedSlice(alloc);
}
