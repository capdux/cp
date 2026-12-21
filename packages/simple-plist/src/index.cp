// Source: npm/simple-plist@1.3.1 (https://github.com/wollardj/simple-plist, MIT) | Upstream LOC: 286 -> CP LOC: 338 (118.2%)
const std = @import("std");
import { readFileSync as fsReadFileSync, writeFileSync as fsWriteFileSync } from "cap:fs";
import { writeU16BE, writeU32BE, writeU64BE } from "cap:bin";
import { PlistValue, DictEntry, parseBuffer as bplistParseBuffer } from "bplist-parser";

pub { PlistValue, DictEntry };

pub const SimplePlistError = error{
    UnknownFormat,
    InvalidXml,
    UnsupportedValue,
};

pub enum PlistFormat {
    Xml,
    Binary,
}

const XML_HEADER: []const u8 =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" ++
    "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n" ++
    "<plist version=\"1.0\">\n";

/// Detects whether a payload is an Apple XML plist (`<`) or binary plist (`bplist`).
pub fn detectFormat(data: []const u8): PlistFormat? {
    if (data.len == 0) return null;
    if (data[0] == '<') return PlistFormat.Xml;
    if (data[0] == 'b' and data.len >= 6 and std.mem.eql(u8, data[0..6], "bplist")) return PlistFormat.Binary;
    return null;
}

fn skipWs(src: []const u8, start: usize): usize {
    let i = start;
    while (i < src.len and (src[i] == ' ' or src[i] == '\t' or src[i] == '\n' or src[i] == '\r')) i += 1;
    return i;
}

fn unescapeXml(allocator: std.mem.Allocator, raw: []const u8): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '&') {
            if (std.mem.startsWith(u8, raw[i..], "&amp;")) { try out.append(allocator, '&'); i += 5; continue; }
            if (std.mem.startsWith(u8, raw[i..], "&lt;")) { try out.append(allocator, '<'); i += 4; continue; }
            if (std.mem.startsWith(u8, raw[i..], "&gt;")) { try out.append(allocator, '>'); i += 4; continue; }
            if (std.mem.startsWith(u8, raw[i..], "&quot;")) { try out.append(allocator, '"'); i += 6; continue; }
            if (std.mem.startsWith(u8, raw[i..], "&apos;")) { try out.append(allocator, '\''); i += 6; continue; }
        }
        try out.append(allocator, raw[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

fn appendEscapedXml(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): void! {
    for (c of s) {
        if (c == '&') { try out.appendSlice(allocator, "&amp;"); }
        else if (c == '<') { try out.appendSlice(allocator, "&lt;"); }
        else if (c == '>') { try out.appendSlice(allocator, "&gt;"); }
        else if (c == '"') { try out.appendSlice(allocator, "&quot;"); }
        else { try out.append(allocator, c); }
    }
}

struct XmlCursor {
    allocator: std.mem.Allocator,
    src: []const u8,
    pos: usize = 0,

    fn skipPrelude(*_) {
        while (true) {
            _.pos = skipWs(_.src, _.pos);
            if (std.mem.startsWith(u8, _.src[_.pos..], "<?")) {
                if (end := std.mem.indexOf(u8, _.src[_.pos..], "?>")) { _.pos += end + 2; continue; }
            }
            if (std.mem.startsWith(u8, _.src[_.pos..], "<!")) {
                if (end := std.mem.indexOfScalar(u8, _.src[_.pos..], '>')) { _.pos += end + 1; continue; }
            }
            if (std.mem.startsWith(u8, _.src[_.pos..], "<plist")) {
                if (end := std.mem.indexOfScalar(u8, _.src[_.pos..], '>')) { _.pos += end + 1; continue; }
            }
            break;
        }
    }

    fn readTagText(*_, close_tag: []const u8): ([]const u8)! {
        const idx = std.mem.indexOf(u8, _.src[_.pos..], close_tag) orelse return SimplePlistError.InvalidXml;
        const inner = _.src[_.pos .. _.pos + idx];
        _.pos += idx + close_tag.len;
        return inner;
    }

    fn parseValue(*_): PlistValue! {
        _.pos = skipWs(_.src, _.pos);
        if (_.pos >= _.src.len or _.src[_.pos] != '<') return SimplePlistError.InvalidXml;
        const gt = std.mem.indexOfScalar(u8, _.src[_.pos..], '>') orelse return SimplePlistError.InvalidXml;
        const tag_raw = std.mem.trim(u8, _.src[_.pos + 1 .. _.pos + gt], " \t\r\n");
        _.pos += gt + 1;

        if (std.mem.eql(u8, tag_raw, "true/") or std.mem.eql(u8, tag_raw, "true")) return PlistValue{ Bool: true };
        if (std.mem.eql(u8, tag_raw, "false/") or std.mem.eql(u8, tag_raw, "false")) return PlistValue{ Bool: false };
        if (std.mem.eql(u8, tag_raw, "dict/")) return PlistValue{ Dict: try unsafe { _.allocator.alloc(DictEntry, 0) } };
        if (std.mem.eql(u8, tag_raw, "array/")) return PlistValue{ Array: try unsafe { _.allocator.alloc(PlistValue, 0) } };
        if (std.mem.eql(u8, tag_raw, "string/")) return PlistValue{ String: try unsafe { _.allocator.dupe(u8, "") } };

        if (std.mem.eql(u8, tag_raw, "string")) {
            return PlistValue{ String: try unescapeXml(_.allocator, try _.readTagText("</string>")) };
        }
        if (std.mem.eql(u8, tag_raw, "integer")) {
            const txt = std.mem.trim(u8, try _.readTagText("</integer>"), " \t\r\n");
            const v = std.fmt.parseInt(i128, txt, 10) catch return SimplePlistError.InvalidXml;
            return PlistValue{ Int: v };
        }
        if (std.mem.eql(u8, tag_raw, "real")) {
            const txt = std.mem.trim(u8, try _.readTagText("</real>"), " \t\r\n");
            const v = std.fmt.parseFloat(f64, txt) catch return SimplePlistError.InvalidXml;
            return PlistValue{ Real: v };
        }
        if (std.mem.eql(u8, tag_raw, "data")) {
            const txt = std.mem.trim(u8, try _.readTagText("</data>"), " \t\r\n");
            return PlistValue{ Data: try unsafe { _.allocator.dupe(u8, txt) } };
        }
        if (std.mem.eql(u8, tag_raw, "array")) {
            let items: std.ArrayList(PlistValue) = .empty;
            errdefer {
                for (it of items.items) { let elem = it; elem.deinit(_.allocator); }
                items.deinit(_.allocator);
            }
            while (true) {
                _.pos = skipWs(_.src, _.pos);
                if (std.mem.startsWith(u8, _.src[_.pos..], "</array>")) { _.pos += 8; break; }
                try items.append(_.allocator, try _.parseValue());
            }
            return PlistValue{ Array: try items.toOwnedSlice(_.allocator) };
        }
        if (std.mem.eql(u8, tag_raw, "dict")) {
            let entries: std.ArrayList(DictEntry) = .empty;
            errdefer {
                for (e of entries.items) { unsafe { _.allocator.free(e.key); } let v = e.value; v.deinit(_.allocator); }
                entries.deinit(_.allocator);
            }
            while (true) {
                _.pos = skipWs(_.src, _.pos);
                if (std.mem.startsWith(u8, _.src[_.pos..], "</dict>")) { _.pos += 7; break; }
                if (!std.mem.startsWith(u8, _.src[_.pos..], "<key>")) return SimplePlistError.InvalidXml;
                _.pos += 5;
                const key_raw = try _.readTagText("</key>");
                const key = try unescapeXml(_.allocator, key_raw);
                errdefer { unsafe { _.allocator.free(key); } }
                const val = try _.parseValue();
                try entries.append(_.allocator, DictEntry{ key: key, value: val });
            }
            return PlistValue{ Dict: try entries.toOwnedSlice(_.allocator) };
        }
        return SimplePlistError.InvalidXml;
    }
}

/// Parses an Apple XML `.plist` string into a `PlistValue`.
pub fn parseXml(allocator: std.mem.Allocator, xml: []const u8): PlistValue! {
    let cursor = XmlCursor{ allocator: allocator, src: xml };
    cursor.skipPrelude();
    return try cursor.parseValue();
}

/// Detects the format of `data` (XML or binary `bplist00`) and parses it into a `PlistValue`.
pub fn parse(allocator: std.mem.Allocator, data: []const u8): PlistValue! {
    const fmt = detectFormat(data) orelse return SimplePlistError.UnknownFormat;
    return switch (fmt) {
        PlistFormat.Xml => try parseXml(allocator, data),
        PlistFormat.Binary => try bplistParseBuffer(allocator, data),
    };
}

fn writeXmlValue(allocator: std.mem.Allocator, out: *std.ArrayList(u8), val: PlistValue, depth: usize): void! {
    for (_i of 0..depth) try out.appendSlice(allocator, "  ");
    switch (val) {
        PlistValue.Null => try out.appendSlice(allocator, "<string/>\n"),
        PlistValue.Bool => |b| try out.appendSlice(allocator, if (b) "<true/>\n" else "<false/>\n"),
        PlistValue.Int => |n| {
            const s = try std.fmt.allocPrint(allocator, "<integer>{d}</integer>\n", .{n});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        },
        PlistValue.Real => |r| {
            const s = try std.fmt.allocPrint(allocator, "<real>{d}</real>\n", .{r});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        },
        PlistValue.String => |s| {
            try out.appendSlice(allocator, "<string>");
            try appendEscapedXml(allocator, out, s);
            try out.appendSlice(allocator, "</string>\n");
        },
        PlistValue.Data => |d| {
            try out.appendSlice(allocator, "<data>");
            try out.appendSlice(allocator, d);
            try out.appendSlice(allocator, "</data>\n");
        },
        PlistValue.Array => |items| {
            try out.appendSlice(allocator, "<array>\n");
            for (item of items) try writeXmlValue(allocator, out, item, depth + 1);
            for (_i of 0..depth) try out.appendSlice(allocator, "  ");
            try out.appendSlice(allocator, "</array>\n");
        },
        PlistValue.Dict => |entries| {
            try out.appendSlice(allocator, "<dict>\n");
            for (e of entries) {
                for (_i of 0..(depth + 1)) try out.appendSlice(allocator, "  ");
                try out.appendSlice(allocator, "<key>");
                try appendEscapedXml(allocator, out, e.key);
                try out.appendSlice(allocator, "</key>\n");
                try writeXmlValue(allocator, out, e.value, depth + 1);
            }
            for (_i of 0..depth) try out.appendSlice(allocator, "  ");
            try out.appendSlice(allocator, "</dict>\n");
        },
        else => return SimplePlistError.UnsupportedValue,
    }
}

/// Serializes a `PlistValue` into an Apple XML 1.0 `.plist` document.
pub fn stringify(allocator: std.mem.Allocator, value: PlistValue): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, XML_HEADER);
    try writeXmlValue(allocator, &out, value, 0);
    try out.appendSlice(allocator, "</plist>\n");
    return try out.toOwnedSlice(allocator);
}

fn appendBplistLen(allocator: std.mem.Allocator, out: *std.ArrayList(u8), marker: u8, n: usize): void! {
    if (n < 15) {
        try out.append(allocator, marker | @as(u8, @intCast(n)));
    } else if (n <= 0xff) {
        const hdr3: [3]u8 = [marker | 0x0f, 0x10, @intCast(n)];
        try out.appendSlice(allocator, &hdr3);
    } else {
        let hdr: [4]u8 = [marker | 0x0f, 0x11, 0, 0];
        * = writeU16BE(&hdr, 2, @intCast(n));
        try out.appendSlice(allocator, &hdr);
    }
}

fn encodeBplistObj(allocator: std.mem.Allocator, out: *std.ArrayList(u8), offsets: *std.ArrayList(u32), val: PlistValue): u16! {
    const my_id: u16 = @intCast(offsets.items.len);
    try offsets.append(allocator, @intCast(out.items.len));
    switch (val) {
        PlistValue.Null => try out.append(allocator, 0x00),
        PlistValue.Bool => |b| try out.append(allocator, if (b) 0x09 else 0x08),
        PlistValue.Int => |n| {
            let buf: [9]u8 = undefined;
            buf[0] = 0x13;
            * = writeU64BE(&buf, 1, @bitCast(@as(i64, @intCast(n))));
            try out.appendSlice(allocator, &buf);
        },
        PlistValue.Real => |r| {
            let buf: [9]u8 = undefined;
            buf[0] = 0x23;
            * = writeU64BE(&buf, 1, @bitCast(r));
            try out.appendSlice(allocator, &buf);
        },
        PlistValue.String => |s| { try appendBplistLen(allocator, out, 0x50, s.len); try out.appendSlice(allocator, s); },
        PlistValue.Data => |d| { try appendBplistLen(allocator, out, 0x40, d.len); try out.appendSlice(allocator, d); },
        PlistValue.Array => |items| {
            try appendBplistLen(allocator, out, 0xa0, items.len);
            const ref_start = out.items.len;
            try out.appendNTimes(allocator, 0, items.len * 2);
            for (i of 0..items.len) {
                const cid = try encodeBplistObj(allocator, out, offsets, items[i]);
                * = writeU16BE(out.items, ref_start + i * 2, cid);
            }
        },
        PlistValue.Dict => |entries| {
            try appendBplistLen(allocator, out, 0xd0, entries.len);
            const ref_start = out.items.len;
            try out.appendNTimes(allocator, 0, entries.len * 4);
            for (i of 0..entries.len) {
                const kid = try encodeBplistObj(allocator, out, offsets, PlistValue{ String: entries[i].key });
                * = writeU16BE(out.items, ref_start + i * 2, kid);
            }
            for (i of 0..entries.len) {
                const vid = try encodeBplistObj(allocator, out, offsets, entries[i].value);
                * = writeU16BE(out.items, ref_start + entries.len * 2 + i * 2, vid);
            }
        },
        else => return SimplePlistError.UnsupportedValue,
    }
    return my_id;
}

/// Encodes a `PlistValue` into an Apple `bplist00` binary plist buffer (mirrors `bplistCreator`).
pub fn createBinary(allocator: std.mem.Allocator, value: PlistValue): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let offsets: std.ArrayList(u32) = .empty;
    defer offsets.deinit(allocator);
    try out.appendSlice(allocator, "bplist00");
    * = try encodeBplistObj(allocator, &out, &offsets, value);
    const offset_table_offset: u64 = out.items.len;
    for (off of offsets.items) {
        let be: [4]u8 = undefined;
        * = writeU32BE(&be, 0, off);
        try out.appendSlice(allocator, &be);
    }
    let trailer: [32]u8 = undefined;
    @memset(&trailer, 0);
    trailer[6] = 4; // offsetIntSize
    trailer[7] = 2; // objectRefSize
    * = writeU64BE(&trailer, 8, offsets.items.len);
    * = writeU64BE(&trailer, 16, 0);
    * = writeU64BE(&trailer, 24, offset_table_offset);
    try out.appendSlice(allocator, &trailer);
    return try out.toOwnedSlice(allocator);
}

/// Synchronously reads and parses an XML or binary `.plist` file.
pub fn readFileSync(allocator: std.mem.Allocator, file_path: []const u8): PlistValue! {
    const raw = fsReadFileSync(file_path);
    if (raw.len == 0) return PlistValue{ Dict: try unsafe { allocator.alloc(DictEntry, 0) } };
    return try parse(allocator, raw);
}

/// Synchronously serializes `value` as XML `.plist` and writes it to `file_path`.
pub fn writeFileSync(allocator: std.mem.Allocator, file_path: []const u8, value: PlistValue): void! {
    const xml = try stringify(allocator, value);
    defer { unsafe { allocator.free(xml); } }
    fsWriteFileSync(file_path, xml);
}

/// Synchronously encodes `value` as binary `bplist00` and writes it to `file_path`.
pub fn writeBinaryFileSync(allocator: std.mem.Allocator, file_path: []const u8, value: PlistValue): void! {
    const bin = try createBinary(allocator, value);
    defer { unsafe { allocator.free(bin); } }
    fsWriteFileSync(file_path, bin);
}
