// asn1.js/src/derEncoder.cp — ASN.1 DER tag, length, primitive, constructed, and value-tree encoder
const std = @import("std");
import {
    Asn1Error,
    TagClass,
    isNumstr,
    isPrintstr,
    isIa5str,
} from "./constants.cp";
import { EncoderBuffer } from "./buffer.cp";
import { Asn1Time, Asn1Value, Asn1ValueKind } from "./derDecoder.cp";

/// Encode tag class + primitive/constructed bit + tag number into `out`.
pub fn encodeTagBytes(out: *EncoderBuffer, tag_num: u32, primitive: bool, cls: TagClass): !void {
    let first: u8 = @as(u8, @intCast(@intFromEnum(cls))) << 6;
    if (!primitive) {
        first = first | 0x20;
    }
    if (tag_num < 0x1f) {
        try out.appendByte(first | @as(u8, @intCast(tag_num)));
        return;
    }
    try out.appendByte(first | 0x1f);
    // High-tag-number base-128 big-endian encoding
    let tmp: [5]u8 = undefined;
    let count: usize = 0;
    let v = tag_num;
    tmp[count] = @as(u8, @intCast(v & 0x7f));
    count += 1;
    v = v >> 7;
    while (v > 0) {
        tmp[count] = @as(u8, @intCast((v & 0x7f) | 0x80));
        count += 1;
        v = v >> 7;
    }
    while (count > 0) {
        count -= 1;
        try out.appendByte(tmp[count]);
    }
}

/// Encode DER definite length (short form `< 0x80` or long form `0x80 | N`).
pub fn encodeLengthBytes(out: *EncoderBuffer, length: usize): !void {
    if (length < 0x80) {
        try out.appendByte(@intCast(length));
        return;
    }
    let tmp: [8]u8 = undefined;
    let octets: usize = 0;
    let v = length;
    while (v > 0) {
        tmp[octets] = @as(u8, @intCast(v & 0xff));
        octets += 1;
        v = v >> 8;
    }
    try out.appendByte(@as(u8, @intCast(0x80 | octets)));
    while (octets > 0) {
        octets -= 1;
        try out.appendByte(tmp[octets]);
    }
}

/// Wrap `content` with DER tag + length header (`encodeComposite`).
pub fn encodeComposite(
    allocator: std.mem.Allocator,
    tag_num: u32,
    primitive: bool,
    cls: TagClass,
    content: []const u8,
): ![]u8 {
    let eb = EncoderBuffer.init(allocator);
    errdefer eb.deinit();
    try encodeTagBytes(&eb, tag_num, primitive, cls);
    try encodeLengthBytes(&eb, content.len);
    try eb.appendSlice(content);
    return try eb.toOwnedSlice();
}

/// Encode ASN.1 NULL (`05 00`).
pub fn encodeNull(allocator: std.mem.Allocator): ![]u8 {
    return try encodeComposite(allocator, 0x05, true, TagClass.Universal, "");
}

/// Encode ASN.1 BOOLEAN (`01 01 ff` or `01 01 00`).
pub fn encodeBool(allocator: std.mem.Allocator, val: bool): ![]u8 {
    const b: [1]u8 = [if (val) 0xff else 0x00];
    return try encodeComposite(allocator, 0x01, true, TagClass.Universal, &b);
}

/// Encode signed `i64` as minimal two's-complement ASN.1 DER INTEGER.
pub fn encodeInt(allocator: std.mem.Allocator, val: i64): ![]u8 {
    let raw: [8]u8 = undefined;
    const u: u64 = @bitCast(val);
    let i: usize = 0;
    while (i < 8) {
        const shift: u6 = @intCast((7 - i) * 8);
        raw[i] = @as(u8, @intCast((u >> shift) & 0xff));
        i += 1;
    }
    // Strip redundant leading 0x00 (positive) or 0xff (negative) bytes
    let start: usize = 0;
    while (start < 7) {
        if (raw[start] == 0x00 && (raw[start + 1] & 0x80) == 0) {
            start += 1;
        } else if (raw[start] == 0xff && (raw[start + 1] & 0x80) != 0) {
            start += 1;
        } else {
            break;
        }
    }
    return try encodeComposite(allocator, 0x02, true, TagClass.Universal, raw[start..]);
}

/// Encode raw big-endian unsigned integer bytes as ASN.1 INTEGER (prepending 0x00 if MSB is set).
pub fn encodeBigIntUnsigned(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let start: usize = 0;
    while (start + 1 < bytes.len && bytes[start] == 0x00) {
        start += 1;
    }
    const trimmed = if (bytes.len == 0) "\x00" else bytes[start..];
    if ((trimmed[0] & 0x80) != 0) {
        let body = try unsafe { allocator.alloc(u8, trimmed.len + 1) };
        defer { unsafe { allocator.free(body); } }
        body[0] = 0x00;
        @memcpy(body[1..], trimmed);
        return try encodeComposite(allocator, 0x02, true, TagClass.Universal, body);
    }
    return try encodeComposite(allocator, 0x02, true, TagClass.Universal, trimmed);
}

/// Encode ASN.1 BIT STRING (`unused` bits `0..7` followed by payload bytes).
pub fn encodeBitStr(allocator: std.mem.Allocator, unused: u8, data: []const u8): ![]u8 {
    if (unused > 7) { return Asn1Error.InvalidBitString; }
    let body = try unsafe { allocator.alloc(u8, 1 + data.len) };
    defer { unsafe { allocator.free(body); } }
    body[0] = unused;
    @memcpy(body[1..], data);
    return try encodeComposite(allocator, 0x03, true, TagClass.Universal, body);
}

/// Encode ASN.1 OCTET STRING.
pub fn encodeOctStr(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
    return try encodeComposite(allocator, 0x04, true, TagClass.Universal, data);
}

/// Encode ASN.1 string types (`utf8str`, `printstr`, `numstr`, `ia5str`, `bmpstr`).
pub fn encodeStr(allocator: std.mem.Allocator, tag_num: u32, text: []const u8): ![]u8 {
    if (tag_num == 0x12 && !isNumstr(text)) { return Asn1Error.InvalidString; }
    if (tag_num == 0x13 && !isPrintstr(text)) { return Asn1Error.InvalidString; }
    if (tag_num == 0x16 && !isIa5str(text)) { return Asn1Error.InvalidString; }
    if (tag_num == 0x1e) {
        // BMPString: UTF-16BE
        let eb = EncoderBuffer.init(allocator);
        defer eb.deinit();
        let i: usize = 0;
        while (i < text.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(text[i]) catch return Asn1Error.InvalidString;
            if (i + seq_len > text.len) { return Asn1Error.InvalidString; }
            const cp = std.unicode.utf8Decode(text[i .. i + seq_len]) catch return Asn1Error.InvalidString;
            if (cp > 0xffff) { return Asn1Error.InvalidString; }
            try eb.appendByte(@intCast((cp >> 8) & 0xff));
            try eb.appendByte(@intCast(cp & 0xff));
            i += seq_len;
        }
        return try encodeComposite(allocator, 0x1e, true, TagClass.Universal, eb.asSlice());
    }
    return try encodeComposite(allocator, tag_num, true, TagClass.Universal, text);
}

fn appendBase128(eb: *EncoderBuffer, subid: u32): !void {
    let tmp: [5]u8 = undefined;
    let n: usize = 0;
    let v = subid;
    tmp[n] = @as(u8, @intCast(v & 0x7f));
    n += 1;
    v = v >> 7;
    while (v > 0) {
        tmp[n] = @as(u8, @intCast((v & 0x7f) | 0x80));
        n += 1;
        v = v >> 7;
    }
    while (n > 0) {
        n -= 1;
        try eb.appendByte(tmp[n]);
    }
}

/// Encode ASN.1 OBJECT IDENTIFIER (or RELATIVE-OID when `relative == true`).
pub fn encodeObjid(allocator: std.mem.Allocator, ids: []const u32, relative: bool): ![]u8 {
    if (!relative) {
        if (ids.len < 2 || ids[0] > 2 || (ids[0] < 2 && ids[1] >= 40)) {
            return Asn1Error.InvalidOid;
        }
    } else if (ids.len == 0) {
        return Asn1Error.InvalidOid;
    }
    let eb = EncoderBuffer.init(allocator);
    defer eb.deinit();
    let start: usize = 0;
    if (!relative) {
        try appendBase128(&eb, ids[0] * 40 + ids[1]);
        start = 2;
    }
    let i = start;
    while (i < ids.len) {
        try appendBase128(&eb, ids[i]);
        i += 1;
    }
    return try encodeComposite(allocator, if (relative) 0x0d else 0x06, true, TagClass.Universal, eb.asSlice());
}

/// Encode ASN.1 UTCTime or GeneralizedTime (`Asn1Time`).
pub fn encodeTime(allocator: std.mem.Allocator, t: Asn1Time): ![]u8 {
    if (t.is_utc) {
        const yy: u8 = @intCast(t.year % 100);
        const s = try std.fmt.allocPrint(
            allocator,
            "{d:0>2}{d:0>2}{d:0>2}{d:0>2}{d:0>2}{d:0>2}Z",
            .{ yy, t.month, t.day, t.hour, t.minute, t.second },
        );
        defer { unsafe { allocator.free(s); } }
        return try encodeComposite(allocator, 0x17, true, TagClass.Universal, s);
    }
    const s = try std.fmt.allocPrint(
        allocator,
        "{d:0>4}{d:0>2}{d:0>2}{d:0>2}{d:0>2}{d:0>2}Z",
        .{ t.year, t.month, t.day, t.hour, t.minute, t.second },
    );
    defer { unsafe { allocator.free(s); } }
    return try encodeComposite(allocator, 0x18, true, TagClass.Universal, s);
}

/// Encode an ASN.1 SEQUENCE (or SET when `is_set == true`) from pre-encoded child elements.
pub fn encodeSeqParts(allocator: std.mem.Allocator, parts: []const []const u8, is_set: bool): ![]u8 {
    let eb = EncoderBuffer.init(allocator);
    defer eb.deinit();
    for (p of parts) {
        try eb.appendSlice(p);
    }
    return try encodeComposite(allocator, if (is_set) 0x11 else 0x10, false, TagClass.Universal, eb.asSlice());
}

/// Wrap an already-encoded DER element in a context-specific EXPLICIT tag `[tag_num]`.
pub fn encodeExplicit(allocator: std.mem.Allocator, tag_num: u32, inner_der: []const u8): ![]u8 {
    return try encodeComposite(allocator, tag_num, false, TagClass.Context, inner_der);
}

/// Wrap raw content bytes in a context-specific IMPLICIT tag `[tag_num]`.
pub fn encodeImplicit(allocator: std.mem.Allocator, tag_num: u32, primitive: bool, content: []const u8): ![]u8 {
    return try encodeComposite(allocator, tag_num, primitive, TagClass.Context, content);
}

/// Recursively encode an `Asn1Value` tree to DER bytes.
pub fn encodeDerValue(allocator: std.mem.Allocator, val: *const Asn1Value): ![]u8 {
    return match (val.kind) {
        .Null => try encodeNull(allocator),
        .Bool => try encodeBool(allocator, val.bool_val),
        .Int => try encodeInt(allocator, val.int_val),
        .BigInt => try encodeComposite(allocator, 0x02, true, TagClass.Universal, val.bytes_val),
        .BitStr => try encodeBitStr(allocator, val.unused_bits, val.bytes_val),
        .OctStr => try encodeOctStr(allocator, val.bytes_val),
        .ObjId => try encodeObjid(allocator, val.oid_val, val.tag_num == 0x0d),
        .Utf8Str => try encodeStr(allocator, 0x0c, val.bytes_val),
        .NumStr => try encodeStr(allocator, 0x12, val.bytes_val),
        .PrintStr => try encodeStr(allocator, 0x13, val.bytes_val),
        .Ia5Str => try encodeStr(allocator, 0x16, val.bytes_val),
        .BmpStr => try encodeStr(allocator, 0x1e, val.bytes_val),
        .UtcTime => try encodeTime(allocator, val.time_val.?),
        .GenTime => try encodeTime(allocator, val.time_val.?),
        .Seq, .Set => blk: {
            let eb = EncoderBuffer.init(allocator);
            defer eb.deinit();
            let i: usize = 0;
            while (i < val.children.len) {
                const child_der = try encodeDerValue(allocator, &val.children[i]);
                defer { unsafe { allocator.free(child_der); } }
                try eb.appendSlice(child_der);
                i += 1;
            }
            break :blk try encodeComposite(
                allocator,
                if (val.kind == Asn1ValueKind.Set) 0x11 else 0x10,
                false,
                TagClass.Universal,
                eb.asSlice(),
            );
        },
        .ContextSpecific => blk: {
            if (val.children.len > 0) {
                let eb = EncoderBuffer.init(allocator);
                defer eb.deinit();
                let i: usize = 0;
                while (i < val.children.len) {
                    const child_der = try encodeDerValue(allocator, &val.children[i]);
                    defer { unsafe { allocator.free(child_der); } }
                    try eb.appendSlice(child_der);
                    i += 1;
                }
                break :blk try encodeComposite(allocator, val.tag_num, false, val.tag_class, eb.asSlice());
            }
            break :blk try encodeComposite(allocator, val.tag_num, true, val.tag_class, val.bytes_val);
        },
        .Raw => try encodeComposite(allocator, val.tag_num, true, val.tag_class, val.bytes_val),
    };
}

/// Top-level DER encoder facade (`DEREncoder`).
pub struct DEREncoder {
    pub enc: []const u8 = "der",

    pub static fn encode(allocator: std.mem.Allocator, val: *const Asn1Value): ![]u8 {
        return try encodeDerValue(allocator, val);
    }
}
