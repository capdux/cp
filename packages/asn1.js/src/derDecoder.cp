// asn1.js/src/derDecoder.cp — ASN.1 DER tag/length/primitive/constructed decoder
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq, isDigit } from "cap:ascii";
import {
    Asn1Error,
    TagClass,
    tagClassFromBits,
    derTagToName,
    isNumstr,
    isPrintstr,
} from "./constants.cp";
import { DecoderBuffer } from "./buffer.cp";

pub struct DecodedTag {
    pub tag_class: TagClass,
    pub primitive: bool,
    pub tag_num: u32,
    pub tag_str: ([]const u8)?,
}

pub struct BitString {
    pub unused: u8,
    pub data: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.data); }
    }
}

pub struct Asn1Time {
    pub year: u16,
    pub month: u8,
    pub day: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,
    pub is_utc: bool,
}

pub enum Asn1ValueKind {
    Null,
    Bool,
    Int,
    BigInt,
    BitStr,
    OctStr,
    ObjId,
    Utf8Str,
    PrintStr,
    Ia5Str,
    NumStr,
    BmpStr,
    UtcTime,
    GenTime,
    Seq,
    Set,
    ContextSpecific,
    Raw,
}

pub struct Asn1Value {
    pub kind: Asn1ValueKind,
    pub tag_class: TagClass = TagClass.Universal,
    pub tag_num: u32 = 0,
    pub bool_val: bool = false,
    pub int_val: i64 = 0,
    pub unused_bits: u8 = 0,
    pub bytes_val: []u8 = &.{},
    pub oid_val: []u32 = &.{},
    pub time_val: Asn1Time? = null,
    pub children: []Asn1Value = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.bytes_val.len > 0) {
            unsafe { allocator.free(_.bytes_val); }
        }
        if (_.oid_val.len > 0) {
            unsafe { allocator.free(_.oid_val); }
        }
        if (_.children.len > 0) {
            let i: usize = 0;
            while (i < _.children.len) {
                _.children[i].deinit(allocator);
                i += 1;
            }
            unsafe { allocator.free(_.children); }
        }
    }
}

/// Decode a DER tag header (supports both short-form `< 31` and high-tag-number multi-octet form).
pub fn derDecodeTag(buf: *DecoderBuffer, fail_msg: ([]const u8)?): !DecodedTag {
    let tag_byte = try buf.readUInt8(fail_msg);
    const cls = tagClassFromBits(tag_byte >> 6);
    const primitive = (tag_byte & 0x20) == 0;
    let tag_num: u32 = @as(u32, tag_byte & 0x1f);

    if (tag_num == 0x1f) {
        tag_num = 0;
        let oct: u8 = 0x80;
        while ((oct & 0x80) != 0) {
            oct = try buf.readUInt8(fail_msg);
            tag_num = (tag_num << 7) | @as(u32, oct & 0x7f);
        }
    }
    const tag_str: ([]const u8)? = if (cls == TagClass.Universal) derTagToName(tag_num) else null;
    return DecodedTag{
        tag_class: cls,
        primitive: primitive,
        tag_num: tag_num,
        tag_str: tag_str,
    };
}

/// Decode a DER length field. Returns `null` for indefinite length (`0x80` on constructed tags).
pub fn derDecodeLen(buf: *DecoderBuffer, primitive: bool, fail_msg: ([]const u8)?): !usize? {
    const first = try buf.readUInt8(fail_msg);
    if (first == 0x80) {
        if (primitive) {
            return Asn1Error.IndefiniteLengthPrimitive;
        }
        return null;
    }
    if ((first & 0x80) == 0) {
        return @as(usize, first);
    }
    const num_octets: usize = @as(usize, first & 0x7f);
    if (num_octets > 4) {
        return Asn1Error.LengthOverflow;
    }
    let len: usize = 0;
    let i: usize = 0;
    while (i < num_octets) {
        const b = try buf.readUInt8(fail_msg);
        len = (len << 8) | @as(usize, b);
        i += 1;
    }
    return len;
}

/// Skip an indefinite-length constructed body until matching EOC (`0x00 0x00`).
pub fn skipUntilEnd(buf: *DecoderBuffer, fail_msg: ([]const u8)?): !void {
    while (true) {
        const tag = try derDecodeTag(buf, fail_msg);
        const len_opt = try derDecodeLen(buf, tag.primitive, fail_msg);
        if (len := len_opt) {
            * = try buf.skip(len, fail_msg);
        } else {
            try skipUntilEnd(buf, fail_msg);
        }
        if (tag.tag_class == TagClass.Universal && tag.tag_num == 0x00) {
            break;
        }
    }
}

/// Peek the next DER tag without advancing `buf`.
pub fn peekTag(buf: *DecoderBuffer): !DecodedTag? {
    if (buf.isEmpty()) { return null; }
    const saved = buf.save();
    const tag = try derDecodeTag(buf, "Failed to peek tag");
    buf.restore(saved);
    return tag;
}

/// Decode a tag+length header and return a sub-`DecoderBuffer` over its content body.
pub fn decodeTagBody(buf: *DecoderBuffer, expected_tag: u32?, any_tag: bool): !struct { tag: DecodedTag, body: DecoderBuffer } {
    const tag = try derDecodeTag(buf, "Failed to decode tag");
    const len_opt = try derDecodeLen(buf, tag.primitive, "Failed to decode length");
    if (!any_tag) {
        if (exp := expected_tag) {
            if (tag.tag_num != exp) {
                return Asn1Error.TagMismatch;
            }
        }
    }
    if (len := len_opt) {
        const body = try buf.skip(len, "Failed to read DER body");
        return .{ .tag = tag, .body = body };
    }
    // Indefinite length
    const state = buf.save();
    try skipUntilEnd(buf, "Failed to skip indefinite length body");
    const total = buf.offset - state.offset;
    buf.restore(state);
    const body = try buf.skip(if (total >= 2) total - 2 else total, "Failed to slice indefinite body");
    // Consume trailing EOC 0x00 0x00
    if (total >= 2) {
        * = try buf.skip(2, "Failed to consume EOC");
    }
    return .{ .tag = tag, .body = body };
}

/// Decode ASN.1 BOOLEAN body (`0x00` -> false, non-zero -> true).
pub fn decodeBoolBody(body: *DecoderBuffer): !bool {
    const b = try body.readUInt8("Failed to read bool");
    if (!body.isEmpty()) { return Asn1Error.InvalidBoolean; }
    return b != 0;
}

/// Decode ASN.1 INTEGER body as signed `i64` (two's complement big-endian).
pub fn decodeIntBody(body: *DecoderBuffer): !i64 {
    const raw = body.readAll();
    if (raw.len == 0 || raw.len > 8) {
        return Asn1Error.InvalidInteger;
    }
    const is_neg = (raw[0] & 0x80) != 0;
    let acc: u64 = if (is_neg) 0xFFFFFFFFFFFFFFFF else 0;
    for (b of raw) {
        acc = (acc << 8) | @as(u64, b);
    }
    return @bitCast(acc);
}

/// Decode ASN.1 BIT STRING body (first byte = unused bit count `0..7`, rest = data).
pub fn decodeBitStrBody(allocator: std.mem.Allocator, body: *DecoderBuffer): !BitString {
    const unused = try body.readUInt8("Failed to read bitstr unused count");
    if (unused > 7) { return Asn1Error.InvalidBitString; }
    const data = try unsafe { allocator.dupe(u8, body.readAll()) };
    return BitString{ unused: unused, data: data };
}

/// Decode ASN.1 OBJECT IDENTIFIER (or RELATIVE-OID when `relative == true`).
pub fn decodeObjidBody(allocator: std.mem.Allocator, body: *DecoderBuffer, relative: bool): ![]u32 {
    let ids = std.ArrayList(u32).empty;
    errdefer ids.deinit(allocator);
    if (body.isEmpty()) {
        return Asn1Error.InvalidOid;
    }

    let first = true;
    while (!body.isEmpty()) {
        let subid: u32 = 0;
        let count: usize = 0;
        while (true) {
            const b = try body.readUInt8("Failed to read OID subidentifier");
            count += 1;
            if (count > 5) { return Asn1Error.InvalidOid; }
            subid = (subid << 7) | @as(u32, b & 0x7f);
            if ((b & 0x80) == 0) { break; }
        }
        if (first && !relative) {
            first = false;
            if (subid < 40) {
                try ids.append(allocator, 0);
                try ids.append(allocator, subid);
            } else if (subid < 80) {
                try ids.append(allocator, 1);
                try ids.append(allocator, subid - 40);
            } else {
                try ids.append(allocator, 2);
                try ids.append(allocator, subid - 80);
            }
        } else {
            try ids.append(allocator, subid);
        }
    }
    return try ids.toOwnedSlice(allocator);
}

fn parse2Digits(s: []const u8, off: usize): !u8 {
    if (off + 2 > s.len || !isDigit(s[off]) || !isDigit(s[off + 1])) {
        return Asn1Error.InvalidTime;
    }
    return (s[off] - '0') * 10 + (s[off + 1] - '0');
}

/// Decode ASN.1 UTCTime (`YYMMDDHHMMSSZ`) or GeneralizedTime (`YYYYMMDDHHMMSSZ`).
pub fn decodeTimeBody(body: *DecoderBuffer, is_utc: bool): !Asn1Time {
    const raw = body.readAll();
    if (is_utc) {
        if (raw.len < 13 || raw[raw.len - 1] != 'Z') { return Asn1Error.InvalidTime; }
        const yy: u16 = @as(u16, try parse2Digits(raw, 0));
        const year: u16 = if (yy < 70) 2000 + yy else 1900 + yy;
        return Asn1Time{
            year: year,
            month: try parse2Digits(raw, 2),
            day: try parse2Digits(raw, 4),
            hour: try parse2Digits(raw, 6),
            minute: try parse2Digits(raw, 8),
            second: try parse2Digits(raw, 10),
            is_utc: true,
        };
    }
    if (raw.len < 15 || raw[raw.len - 1] != 'Z') { return Asn1Error.InvalidTime; }
    const cc: u16 = @as(u16, try parse2Digits(raw, 0));
    const yy: u16 = @as(u16, try parse2Digits(raw, 2));
    return Asn1Time{
        year: cc * 100 + yy,
        month: try parse2Digits(raw, 4),
        day: try parse2Digits(raw, 6),
        hour: try parse2Digits(raw, 8),
        minute: try parse2Digits(raw, 10),
        second: try parse2Digits(raw, 12),
        is_utc: false,
    };
}

/// Decode BMPString (UTF-16BE) into ASCII/UTF-8 bytes.
pub fn decodeBmpStrBody(allocator: std.mem.Allocator, body: *DecoderBuffer): ![]u8 {
    const raw = body.readAll();
    if (raw.len % 2 != 0) { return Asn1Error.InvalidString; }
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i + 1 < raw.len) {
        const cp: u21 = (@as(u21, raw[i]) << 8) | @as(u21, raw[i + 1]);
        let utf8_buf: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(cp, &utf8_buf) catch return Asn1Error.InvalidString;
        try out.appendSlice(utf8_buf[0..n]);
        i += 2;
    }
    return try out.toOwnedSlice();
}

/// Recursively decode any DER-encoded ASN.1 element into an `Asn1Value` tree.
pub fn decodeDerValue(allocator: std.mem.Allocator, buf: *DecoderBuffer): !Asn1Value {
    const res = try decodeTagBody(buf, null, true);
    let body = res.body;
    const tag = res.tag;

    if (tag.tag_class != TagClass.Universal) {
        if (!tag.primitive) {
            let children = std.ArrayList(Asn1Value).empty;
            errdefer {
                let k: usize = 0;
                while (k < children.items.len) { children.items[k].deinit(allocator); k += 1; }
                children.deinit(allocator);
            }
            while (!body.isEmpty()) {
                try children.append(allocator, try decodeDerValue(allocator, &body));
            }
            return Asn1Value{
                kind: Asn1ValueKind.ContextSpecific,
                tag_class: tag.tag_class,
                tag_num: tag.tag_num,
                children: try children.toOwnedSlice(allocator),
            };
        }
        return Asn1Value{
            kind: Asn1ValueKind.ContextSpecific,
            tag_class: tag.tag_class,
            tag_num: tag.tag_num,
            bytes_val: try unsafe { allocator.dupe(u8, body.readAll()) },
        };
    }

    if (tag.tag_num == 0x05) {
        return Asn1Value{ kind: Asn1ValueKind.Null, tag_num: 0x05 };
    }
    if (tag.tag_num == 0x01) {
        return Asn1Value{ kind: Asn1ValueKind.Bool, tag_num: 0x01, bool_val: try decodeBoolBody(&body) };
    }
    if (tag.tag_num == 0x02 || tag.tag_num == 0x0a) {
        const raw = body.raw();
        if (raw.len <= 8) {
            return Asn1Value{ kind: Asn1ValueKind.Int, tag_num: tag.tag_num, int_val: try decodeIntBody(&body) };
        }
        return Asn1Value{ kind: Asn1ValueKind.BigInt, tag_num: tag.tag_num, bytes_val: try unsafe { allocator.dupe(u8, body.readAll()) } };
    }
    if (tag.tag_num == 0x03) {
        const bs = try decodeBitStrBody(allocator, &body);
        return Asn1Value{ kind: Asn1ValueKind.BitStr, tag_num: 0x03, unused_bits: bs.unused, bytes_val: bs.data };
    }
    if (tag.tag_num == 0x04) {
        return Asn1Value{ kind: Asn1ValueKind.OctStr, tag_num: 0x04, bytes_val: try unsafe { allocator.dupe(u8, body.readAll()) } };
    }
    if (tag.tag_num == 0x06 || tag.tag_num == 0x0d) {
        const oids = try decodeObjidBody(allocator, &body, tag.tag_num == 0x0d);
        return Asn1Value{ kind: Asn1ValueKind.ObjId, tag_num: tag.tag_num, oid_val: oids };
    }
    if (tag.tag_num == 0x0c) {
        return Asn1Value{ kind: Asn1ValueKind.Utf8Str, tag_num: 0x0c, bytes_val: try unsafe { allocator.dupe(u8, body.readAll()) } };
    }
    if (tag.tag_num == 0x12) {
        const raw = body.readAll();
        if (!isNumstr(raw)) { return Asn1Error.InvalidString; }
        return Asn1Value{ kind: Asn1ValueKind.NumStr, tag_num: 0x12, bytes_val: try unsafe { allocator.dupe(u8, raw) } };
    }
    if (tag.tag_num == 0x13) {
        const raw = body.readAll();
        if (!isPrintstr(raw)) { return Asn1Error.InvalidString; }
        return Asn1Value{ kind: Asn1ValueKind.PrintStr, tag_num: 0x13, bytes_val: try unsafe { allocator.dupe(u8, raw) } };
    }
    if (tag.tag_num == 0x16) {
        return Asn1Value{ kind: Asn1ValueKind.Ia5Str, tag_num: 0x16, bytes_val: try unsafe { allocator.dupe(u8, body.readAll()) } };
    }
    if (tag.tag_num == 0x1e) {
        const s = try decodeBmpStrBody(allocator, &body);
        return Asn1Value{ kind: Asn1ValueKind.BmpStr, tag_num: 0x1e, bytes_val: s };
    }
    if (tag.tag_num == 0x17 || tag.tag_num == 0x18) {
        const tm = try decodeTimeBody(&body, tag.tag_num == 0x17);
        return Asn1Value{
            kind: if (tag.tag_num == 0x17) Asn1ValueKind.UtcTime else Asn1ValueKind.GenTime,
            tag_num: tag.tag_num,
            time_val: tm,
        };
    }
    if (tag.tag_num == 0x10 || tag.tag_num == 0x11) {
        let children = std.ArrayList(Asn1Value).empty;
        errdefer {
            let k: usize = 0;
            while (k < children.items.len) { children.items[k].deinit(allocator); k += 1; }
            children.deinit(allocator);
        }
        while (!body.isEmpty()) {
            try children.append(allocator, try decodeDerValue(allocator, &body));
        }
        return Asn1Value{
            kind: if (tag.tag_num == 0x10) Asn1ValueKind.Seq else Asn1ValueKind.Set,
            tag_num: tag.tag_num,
            children: try children.toOwnedSlice(allocator),
        };
    }
    return Asn1Value{ kind: Asn1ValueKind.Raw, tag_num: tag.tag_num, bytes_val: try unsafe { allocator.dupe(u8, body.readAll()) } };
}

/// Top-level DER decoder facade (`DERDecoder`).
pub struct DERDecoder {
    pub enc: []const u8 = "der",

    pub static fn decode(allocator: std.mem.Allocator, data: []const u8): !Asn1Value {
        let buf = DecoderBuffer.init(data);
        return try decodeDerValue(allocator, &buf);
    }
}
