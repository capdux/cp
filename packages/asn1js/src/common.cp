// packages/asn1js/src/common.cp
// Core constants, error definitions, ViewWriter, hex/byte/base128/integer/calendar helpers.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { isDigit, isSpace } from "cap:ascii";

pub type U8List = std.ArrayListUnmanaged(u8);
pub type StrList = std.ArrayListUnmanaged(string);
pub type SliceList = std.ArrayListUnmanaged([]const u8);

pub const DEFAULT_MAX_DEPTH: usize = 100;
pub const DEFAULT_MAX_NODES: usize = 10000;
pub const DEFAULT_MAX_CONTENT_LENGTH: usize = 16777216;
pub const MAX_DEPTH_EXCEEDED_ERROR: string = "Maximum ASN.1 nesting depth exceeded";
pub const MAX_NODES_EXCEEDED_ERROR: string = "Maximum ASN.1 node count exceeded";
pub const MAX_CONTENT_LENGTH_EXCEEDED_ERROR: string = "Maximum ASN.1 content length exceeded";

pub const END_OF_CONTENT_NAME: string = "EndOfContent";
pub const OCTET_STRING_NAME: string = "OCTET STRING";
pub const BIT_STRING_NAME: string = "BIT STRING";

pub const TAG_CLASS_UNKNOWN: i32 = -1;
pub const TAG_CLASS_UNIVERSAL: i32 = 1;
pub const TAG_CLASS_APPLICATION: i32 = 2;
pub const TAG_CLASS_CONTEXT_SPECIFIC: i32 = 3;
pub const TAG_CLASS_PRIVATE: i32 = 4;

pub const TAG_END_OF_CONTENT: i64 = 0;
pub const TAG_BOOLEAN: i64 = 1;
pub const TAG_INTEGER: i64 = 2;
pub const TAG_BIT_STRING: i64 = 3;
pub const TAG_OCTET_STRING: i64 = 4;
pub const TAG_NULL: i64 = 5;
pub const TAG_OBJECT_IDENTIFIER: i64 = 6;
pub const TAG_ENUMERATED: i64 = 10;
pub const TAG_UTF8_STRING: i64 = 12;
pub const TAG_RELATIVE_OID: i64 = 13;
pub const TAG_TIME: i64 = 14;
pub const TAG_RESERVED_15: i64 = 15;
pub const TAG_SEQUENCE: i64 = 16;
pub const TAG_SET: i64 = 17;
pub const TAG_NUMERIC_STRING: i64 = 18;
pub const TAG_PRINTABLE_STRING: i64 = 19;
pub const TAG_TELETEX_STRING: i64 = 20;
pub const TAG_VIDEOTEX_STRING: i64 = 21;
pub const TAG_IA5_STRING: i64 = 22;
pub const TAG_UTC_TIME: i64 = 23;
pub const TAG_GENERALIZED_TIME: i64 = 24;
pub const TAG_GRAPHIC_STRING: i64 = 25;
pub const TAG_VISIBLE_STRING: i64 = 26;
pub const TAG_GENERAL_STRING: i64 = 27;
pub const TAG_UNIVERSAL_STRING: i64 = 28;
pub const TAG_CHARACTER_STRING: i64 = 29;
pub const TAG_BMP_STRING: i64 = 30;
pub const TAG_DATE: i64 = 31;
pub const TAG_TIME_OF_DAY: i64 = 32;
pub const TAG_DATE_TIME: i64 = 33;
pub const TAG_DURATION: i64 = 34;

pub const MAX_SAFE_SID: u128 = 9007199254740991;
pub const MAX_CODE_POINT: u32 = 0x10FFFF;
pub const REPLACEMENT_CODE_POINT: u32 = 0xFFFD;

pub const Asn1Error = error{
    OutOfMemory,
    InvalidHex,
    InvalidTagClass,
    InvalidTagNumber,
    InvalidLength,
    InvalidOid,
    InvalidTime,
    InvalidUtf8,
    InvalidInteger,
    InvalidDerOption,
    YearOutOfRange,
    BufferTooShort,
    StrictOidError,
    UnsupportedOperation,
};

pub enum EncodingRules { BER, DER }

pub enum BlockKind {
    BaseBlock, Primitive, Constructed, EndOfContent, Null, Boolean,
    Integer, Enumerated, BitString, OctetString, ObjectIdentifier,
    RelativeObjectIdentifier, Sequence, Set, Utf8String, BmpString,
    UniversalString, NumericString, PrintableString, TeletexString,
    VideotexString, IA5String, GraphicString, VisibleString,
    GeneralString, CharacterString, UTCTime, GeneralizedTime,
    DATE, TimeOfDay, DateTime, Duration, TIME,
}

pub fn blockKindName(kind: BlockKind): string {
    return switch (kind) {
        .BaseBlock => "BaseBlock", .Primitive => "PRIMITIVE",
        .Constructed => "CONSTRUCTED", .EndOfContent => END_OF_CONTENT_NAME,
        .Null => "NULL", .Boolean => "BOOLEAN", .Integer => "INTEGER",
        .Enumerated => "ENUMERATED", .BitString => BIT_STRING_NAME,
        .OctetString => OCTET_STRING_NAME, .ObjectIdentifier => "OBJECT IDENTIFIER",
        .RelativeObjectIdentifier => "RelativeObjectIdentifier",
        .Sequence => "SEQUENCE", .Set => "SET", .Utf8String => "UTF8String",
        .BmpString => "BMPString", .UniversalString => "UniversalString",
        .NumericString => "NumericString", .PrintableString => "PrintableString",
        .TeletexString => "TeletexString", .VideotexString => "VideotexString",
        .IA5String => "IA5String", .GraphicString => "GraphicString",
        .VisibleString => "VisibleString", .GeneralString => "GeneralString",
        .CharacterString => "CharacterString", .UTCTime => "UTCTime",
        .GeneralizedTime => "GeneralizedTime", .DATE => "DATE",
        .TimeOfDay => "TimeOfDay", .DateTime => "DateTime",
        .Duration => "Duration", .TIME => "TIME",
    };
}

/// Incremental byte buffer writer mirroring asn1js ViewWriter.
pub struct ViewWriter {
    buf: U8List = U8List.empty,

    pub static fn init(): ViewWriter { return ViewWriter{}; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.buf.deinit(alloc); }
    pub fn write(*_, alloc: std.mem.Allocator, data: []const u8): void! {
        if (data.len > 0) try _.buf.appendSlice(alloc, data);
    }
    pub fn writeByte(*_, alloc: std.mem.Allocator, b: u8): void! { try _.buf.append(alloc, b); }
    pub fn writeZeros(*_, alloc: std.mem.Allocator, count: usize): void! {
        let i: usize = 0;
        while (i < count) : (i += 1) try _.buf.append(alloc, 0);
    }
    pub fn len(): usize { return _.buf.items.len; }
    pub fn final(*_, alloc: std.mem.Allocator): ([]u8)! { return _.buf.toOwnedSlice(alloc); }
    pub fn slice(): []const u8 { return _.buf.items; }
}

pub fn concatBuffers(alloc: std.mem.Allocator, buffers: []const []const u8): ([]u8)! {
    let total: usize = 0;
    for (b of buffers) total += b.len;
    let out = try unsafe { alloc.alloc(u8, total) };
    let offset: usize = 0;
    for (b of buffers) {
        if (b.len > 0) {
            @memcpy(out[offset..(offset + b.len)], b);
            offset += b.len;
        }
    }
    return out;
}

pub fn bytesEqual(a: []const u8, b: []const u8): bool { return bytesEq(a, b); }

pub fn bytesToHex(alloc: std.mem.Allocator, data: []const u8): ([]u8)! {
    const digits = "0123456789abcdef";
    let out = try unsafe { alloc.alloc(u8, data.len * 2) };
    for (i of 0..data.len) {
        out[i * 2] = digits[data[i] >> 4];
        out[i * 2 + 1] = digits[data[i] & 0x0F];
    }
    return out;
}

pub fn bytesToHexUpper(alloc: std.mem.Allocator, data: []const u8): ([]u8)! {
    const digits = "0123456789ABCDEF";
    let out = try unsafe { alloc.alloc(u8, data.len * 2) };
    for (i of 0..data.len) {
        out[i * 2] = digits[data[i] >> 4];
        out[i * 2 + 1] = digits[data[i] & 0x0F];
    }
    return out;
}

fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn hexToBytes(alloc: std.mem.Allocator, hex_str: []const u8): ([]u8)! {
    let start: usize = 0;
    if (hex_str.len >= 2 && hex_str[0] == '0' && (hex_str[1] == 'x' || hex_str[1] == 'X')) start = 2;
    let clean = U8List.empty;
    defer clean.deinit(alloc);
    let i: usize = start;
    while (i < hex_str.len) : (i += 1) {
        const ch = hex_str[i];
        if (isSpace(ch) || ch == ':' || ch == '-') continue;
        try clean.append(alloc, ch);
    }
    if (clean.items.len % 2 != 0) return Asn1Error.InvalidHex;
    const out_len = clean.items.len / 2;
    let out = try unsafe { alloc.alloc(u8, out_len) };
    errdefer { unsafe { alloc.free(out); } }
    let j: usize = 0; while (j < out_len) : (j += 1) {
        const hi = hexNibble(clean.items[j * 2]) orelse return Asn1Error.InvalidHex;
        const lo = hexNibble(clean.items[j * 2 + 1]) orelse return Asn1Error.InvalidHex;
        out[j] = (hi << 4) | lo;
    }
    return out;
}

pub fn checkBufferParams(err_out: *[]const u8, input_buffer: []const u8, input_offset: isize, input_length: isize): bool {
    if (input_buffer.len == 0) {
        err_out.* = "Wrong parameter: inputBuffer has zero length";
        return false;
    }
    if (input_offset < 0) {
        err_out.* = "Wrong parameter: inputOffset less than zero";
        return false;
    }
    if (input_length < 0) {
        err_out.* = "Wrong parameter: inputLength less than zero";
        return false;
    }
    const u_off: usize = @intCast(input_offset);
    const u_len: usize = @intCast(input_length);
    if (u_off > input_buffer.len || u_len > input_buffer.len - u_off) {
        err_out.* = "End of input reached before message was fully decoded (inconsistent offset and length values)";
        return false;
    }
    return true;
}

pub fn decodeBase128(digits: []const u8): u128? {
    if (digits.len == 0 || digits.len > 18) return null;
    let acc: u128 = 0;
    for (d of digits) {
        if (d > 127) return null;
        acc = (acc << 7) | u128(d);
    }
    return acc;
}

pub fn encodeBase128(alloc: std.mem.Allocator, value: u128): ([]u8)! {
    if (value == 0) {
        let out = try unsafe { alloc.alloc(u8, 1) };
        out[0] = 0;
        return out;
    }
    let tmp: [20]u8 = [0; 20];
    let count: usize = 0;
    let v = value;
    while (v > 0) {
        tmp[count] = u8(v & 0x7F);
        v = v >> 7;
        count += 1;
    }
    let out = try unsafe { alloc.alloc(u8, count) };
    let i: usize = 0;
    while (i < count) : (i += 1) out[i] = tmp[count - 1 - i];
    return out;
}

pub fn decodeUintBE(view: []const u8): u64? {
    if (view.len == 0 || view.len > 8) return null;
    let acc: u64 = 0;
    for (b of view) acc = (acc << 8) | u64(b);
    return acc;
}

pub fn encodeUintBE(alloc: std.mem.Allocator, value: u64): ([]u8)! {
    if (value == 0) {
        let out = try unsafe { alloc.alloc(u8, 1) };
        out[0] = 0;
        return out;
    }
    let tmp: [8]u8 = [0; 8];
    let count: usize = 0;
    let v = value;
    while (v > 0) {
        tmp[count] = u8(v & 0xFF);
        v = v >> 8;
        count += 1;
    }
    let out = try unsafe { alloc.alloc(u8, count) };
    let i: usize = 0;
    while (i < count) : (i += 1) out[i] = tmp[count - 1 - i];
    return out;
}

pub fn isMinimalSignedInt(view: []const u8): bool {
    if (view.len <= 1) return true;
    if (view[0] == 0x00 && (view[1] & 0x80) == 0) return false;
    if (view[0] == 0xFF && (view[1] & 0x80) != 0) return false;
    return true;
}

pub fn bytesToSignedI64(view: []const u8): i64? {
    if (view.len == 0) return 0;
    if (view.len > 8) return null;
    const is_neg = (view[0] & 0x80) != 0;
    let acc: u64 = if (is_neg) 0xFFFFFFFFFFFFFFFF else 0;
    for (b of view) acc = (acc << 8) | u64(b);
    return @as(i64, @bitCast(acc));
}

pub fn signedI64ToBytes(alloc: std.mem.Allocator, value: i64): ([]u8)! {
    const bits: u64 = @as(u64, @bitCast(value));
    let raw: [8]u8 = [0; 8];
    for (i of 0..8) raw[7 - i] = u8((bits >> @as(u6, @intCast(i * 8))) & 0xFF);
    let start: usize = 0;
    while (start < 7) {
        if ((raw[start] == 0x00 && (raw[start + 1] & 0x80) == 0) ||
            (raw[start] == 0xFF && (raw[start + 1] & 0x80) != 0)) {
            start += 1;
        } else {
            break;
        }
    }
    const len = 8 - start;
    let out = try unsafe { alloc.alloc(u8, len) };
    @memcpy(out, raw[start..8]);
    return out;
}

pub fn bytesToBigIntDecimal(alloc: std.mem.Allocator, view: []const u8): ([]u8)! {
    if (view.len == 0) return unsafe { alloc.dupe(u8, "0") };
    const is_neg = (view[0] & 0x80) != 0;
    let mag = try unsafe { alloc.alloc(u8, view.len) };
    defer { unsafe { alloc.free(mag); } }
    if (is_neg) {
        let carry: u16 = 1;
        let idx: usize = view.len;
        while (idx > 0) {
            idx -= 1;
            const inv: u16 = u16(~view[idx]) + carry;
            mag[idx] = u8(inv & 0xFF);
            carry = inv >> 8;
        }
    } else {
        @memcpy(mag, view);
    }

    let digits = U8List.empty;
    defer digits.deinit(alloc);
    while (true) {
        let all_zero = true;
        for (b of mag) {
            if (b != 0) { all_zero = false; break; }
        }
        if (all_zero) break;
        let rem: u16 = 0;
        for (i of 0..mag.len) {
            const cur: u16 = (rem << 8) | u16(mag[i]);
            mag[i] = u8(cur / 10);
            rem = cur % 10;
        }
        try digits.append(alloc, u8('0') + u8(rem));
    }
    if (digits.items.len == 0) return unsafe { alloc.dupe(u8, "0") };
    const total = digits.items.len + (if (is_neg) @as(usize, 1) else @as(usize, 0));
    let out = try unsafe { alloc.alloc(u8, total) };
    let pos: usize = 0;
    if (is_neg) { out[0] = '-'; pos = 1; }
    let di: usize = 0;
    while (di < digits.items.len) : (di += 1) out[pos + di] = digits.items[digits.items.len - 1 - di];
    return out;
}

pub fn bigIntDecimalToBytes(alloc: std.mem.Allocator, dec_str: []const u8): ([]u8)! {
    if (dec_str.len == 0) return Asn1Error.InvalidInteger;
    let idx: usize = 0;
    let is_neg = false;
    if (dec_str[0] == '-') { is_neg = true; idx = 1; } else if (dec_str[0] == '+') { idx = 1; }
    if (idx >= dec_str.len) return Asn1Error.InvalidInteger;

    let mag = U8List.empty;
    defer mag.deinit(alloc);
    try mag.append(alloc, 0);
    while (idx < dec_str.len) : (idx += 1) {
        const ch = dec_str[idx];
        if (!isDigit(ch)) return Asn1Error.InvalidInteger;
        let carry: u16 = u16(ch - '0');
        let j: usize = mag.items.len;
        while (j > 0) {
            j -= 1;
            const prod: u16 = u16(mag.items[j]) * 10 + carry;
            mag.items[j] = u8(prod & 0xFF);
            carry = prod >> 8;
        }
        while (carry > 0) {
            try mag.insert(alloc, 0, u8(carry & 0xFF));
            carry = carry >> 8;
        }
    }

    let start: usize = 0;
    while (start + 1 < mag.items.len && mag.items[start] == 0) start += 1;
    const trimmed = mag.items[start..];
    if (trimmed.len == 1 && trimmed[0] == 0) {
        let out = try unsafe { alloc.alloc(u8, 1) };
        out[0] = 0;
        return out;
    }
    if (!is_neg) {
        if ((trimmed[0] & 0x80) != 0) {
            let out = try unsafe { alloc.alloc(u8, trimmed.len + 1) };
            out[0] = 0x00;
            @memcpy(out[1..], trimmed);
            return out;
        }
        return unsafe { alloc.dupe(u8, trimmed) };
    }

    let need_sign = (trimmed[0] & 0x80) != 0;
    if (trimmed[0] == 0x80) {
        let rest_zero = true;
        for (i of 1..trimmed.len) {
            if (trimmed[i] != 0) { rest_zero = false; break; }
        }
        if (rest_zero) need_sign = false;
    }
    const out_len = trimmed.len + (if (need_sign) @as(usize, 1) else @as(usize, 0));
    let out = try unsafe { alloc.alloc(u8, out_len) };
    if (need_sign) { out[0] = 0x00; @memcpy(out[1..], trimmed); } else { @memcpy(out, trimmed); }
    let carry: u16 = 1;
    let k: usize = out.len;
    while (k > 0) {
        k -= 1;
        const inv: u16 = u16(~out[k]) + carry;
        out[k] = u8(inv & 0xFF);
        carry = inv >> 8;
    }
    return out;
}

pub fn isLeapYear(year: i32): bool {
    return (@mod(year, 4) == 0) && (@mod(year, 100) != 0 || @mod(year, 400) == 0);
}

pub fn daysInMonth(year: i32, month: u8): u8 {
    return switch (month) {
        2 => if (isLeapYear(year)) @as(u8, 29) else @as(u8, 28),
        4, 6, 9, 11 => 30,
        else => 31,
    };
}

pub fn checkCalendarTime(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8, allow_leap_second: bool): string? {
    if (month < 1 || month > 12) return "month";
    const max_days = daysInMonth(year, month);
    if (day < 1 || day > max_days) return "day";
    if (hour > 23) return "hour";
    if (minute > 59) return "minute";
    if (second > 59 && !(allow_leap_second && second == 60 && hour == 23 && minute == 59 && day == max_days)) return "second";
    return null;
}

pub fn indentLines(alloc: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = U8List.empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "  ");
    for (ch of input) {
        try out.append(alloc, ch);
        if (ch == '\n') try out.appendSlice(alloc, "  ");
    }
    return out.toOwnedSlice(alloc);
}

pub fn writeZeroPadded(buf: []u8, val: u64, width: usize) {
    let v = val;
    let i: usize = width;
    while (i > 0) {
        i -= 1;
        buf[i] = u8('0') + u8(v % 10);
        v = v / 10;
    }
}
