// packages/asn1js/src/der.cp
// Strict DER validation rules, header/form/value checkers, and SET/SET OF ordering comparators.

const std = @import("std");
import { checkCalendarTime } from "./common.cp";

pub enum DerForm { Primitive, Constructed, Unsupported }

pub enum DerIssueCode {
    UNSUPPORTED_DER_TYPE, NON_MINIMAL_TAG, INDEFINITE_LENGTH, NON_MINIMAL_LENGTH,
    UNEXPECTED_EOC, INVALID_FORM, EMPTY_VALUE, NON_MINIMAL_INTEGER,
    BIT_STRING_UNUSED_BITS, BIT_STRING_PADDING, INVALID_OID, INVALID_STRING,
    INVALID_TIME, INVALID_BOOLEAN, INVALID_NULL, SET_OF_ORDER, SET_ORDER, TRAILING_DATA,
}

pub fn derIssueCodeName(code: DerIssueCode): string {
    return switch (code) {
        .UNSUPPORTED_DER_TYPE => "UNSUPPORTED_DER_TYPE", .NON_MINIMAL_TAG => "NON_MINIMAL_TAG",
        .INDEFINITE_LENGTH => "INDEFINITE_LENGTH", .NON_MINIMAL_LENGTH => "NON_MINIMAL_LENGTH",
        .UNEXPECTED_EOC => "UNEXPECTED_EOC", .INVALID_FORM => "INVALID_FORM",
        .EMPTY_VALUE => "EMPTY_VALUE", .NON_MINIMAL_INTEGER => "NON_MINIMAL_INTEGER",
        .BIT_STRING_UNUSED_BITS => "BIT_STRING_UNUSED_BITS", .BIT_STRING_PADDING => "BIT_STRING_PADDING",
        .INVALID_OID => "INVALID_OID", .INVALID_STRING => "INVALID_STRING",
        .INVALID_TIME => "INVALID_TIME", .INVALID_BOOLEAN => "INVALID_BOOLEAN",
        .INVALID_NULL => "INVALID_NULL", .SET_OF_ORDER => "SET_OF_ORDER",
        .SET_ORDER => "SET_ORDER", .TRAILING_DATA => "TRAILING_DATA",
    };
}

pub struct DerIssue {
    code: DerIssueCode,
    message: string,
    content_offset: usize? = null,
    element_index: usize? = null,
}

pub struct DerDiagnostic {
    code: DerIssueCode,
    message: string,
    offset: usize = 0,
    depth: usize = 0,
    byte_offset: usize? = null,
}

pub fn universalDerForm(universal_tag: i64): DerForm {
    return switch (universal_tag) {
        1, 2, 3, 4, 5, 6, 10, 12, 13, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 30 => .Primitive,
        16, 17 => .Constructed,
        else => .Unsupported,
    };
}

fn unsupportedIssue(): DerIssue {
    return DerIssue{ code: .UNSUPPORTED_DER_TYPE, message: "DER validation is not supported for this UNIVERSAL tag" };
}

pub fn checkDerHeader(identifier: []const u8, length: []const u8): DerIssue? {
    if (identifier.len >= 2 && (identifier[0] & 31) == 31) {
        if (identifier[1] == 128 || (identifier.len == 2 && identifier[1] < 31)) {
            return DerIssue{ code: .NON_MINIMAL_TAG, message: "DER requires a minimally encoded tag" };
        }
    }
    if (length.len >= 1 && length[0] == 128) {
        return DerIssue{ code: .INDEFINITE_LENGTH, message: "DER requires a definite length" };
    }
    if (length.len >= 2 && (length[0] & 128) != 0) {
        if (length[1] == 0 || (length.len == 2 && length[1] < 128)) {
            return DerIssue{ code: .NON_MINIMAL_LENGTH, message: "DER requires a minimally encoded length" };
        }
    }
    return null;
}

pub fn checkDerForm(universal_tag: i64, is_constructed: bool): DerIssue? {
    if (universal_tag == 0) return DerIssue{ code: .UNEXPECTED_EOC, message: "End-of-contents is not permitted in DER" };
    if (universal_tag == 15 || universal_tag >= 37 || universal_tag < 0) return DerIssue{ code: .INVALID_FORM, message: "UNIVERSAL tag is reserved" };
    const form = universalDerForm(universal_tag);
    if (form == .Unsupported) return unsupportedIssue();
    const expected_constructed = (form == .Constructed);
    if (is_constructed != expected_constructed) {
        return DerIssue{
            code: .INVALID_FORM,
            message: if (expected_constructed) "DER requires constructed encoding for UNIVERSAL tag" else "DER requires primitive encoding for UNIVERSAL tag",
        };
    }
    return null;
}

pub fn checkInteger(content: []const u8): DerIssue? {
    if (content.len == 0) return DerIssue{ code: .EMPTY_VALUE, message: "INTEGER and ENUMERATED contents must not be empty", content_offset: 0 };
    if (content.len > 1 && ((content[0] == 0 && (content[1] & 128) == 0) || (content[0] == 255 && (content[1] & 128) != 0))) {
        return DerIssue{ code: .NON_MINIMAL_INTEGER, message: "INTEGER and ENUMERATED require a minimal two's complement encoding", content_offset: 0 };
    }
    return null;
}

pub fn checkBitString(content: []const u8): DerIssue? {
    if (content.len == 0) return DerIssue{ code: .EMPTY_VALUE, message: "BIT STRING contents must include the unused-bits octet", content_offset: 0 };
    const unused = content[0];
    if (unused > 7 || (unused != 0 && content.len == 1)) {
        return DerIssue{ code: .BIT_STRING_UNUSED_BITS, message: "BIT STRING has an invalid unused-bit count", content_offset: 0 };
    }
    if (unused != 0) {
        const mask: u8 = (@as(u8, 1) << @as(u3, @intCast(unused))) - 1;
        if ((content[content.len - 1] & mask) != 0) {
            return DerIssue{ code: .BIT_STRING_PADDING, message: "DER requires BIT STRING padding bits to be zero", content_offset: content.len - 1 };
        }
    }
    return null;
}

pub fn checkOid(content: []const u8): DerIssue? {
    if (content.len == 0) return DerIssue{ code: .EMPTY_VALUE, message: "OBJECT IDENTIFIER and RELATIVE-OID contents must not be empty", content_offset: 0 };
    let start = true;
    let i: usize = 0; while (i < content.len) : (i += 1) {
        const octet = content[i];
        if (start && octet == 128) {
            return DerIssue{ code: .INVALID_OID, message: "OID subidentifiers must use minimal base-128 encoding", content_offset: i };
        }
        start = (octet & 128) == 0;
    }
    if (!start) return DerIssue{ code: .INVALID_OID, message: "OID subidentifier is not terminated", content_offset: content.len - 1 };
    return null;
}

fn invalidStringIssue(content_offset: usize): DerIssue {
    return DerIssue{ code: .INVALID_STRING, message: "String contents are invalid for the declared UNIVERSAL type", content_offset: content_offset };
}

pub fn checkUtf8(content: []const u8): DerIssue? {
    let i: usize = 0;
    while (i < content.len) {
        const start = i;
        const lead = content[i];
        i += 1;
        if (lead <= 127) continue;
        let count: usize = 0;
        let second_min: u8 = 128;
        let second_max: u8 = 191;
        if (lead >= 194 && lead <= 223) {
            count = 1;
        } else if (lead >= 224 && lead <= 239) {
            count = 2;
            if (lead == 224) second_min = 160;
            if (lead == 237) second_max = 159;
        } else if (lead >= 240 && lead <= 244) {
            count = 3;
            if (lead == 240) second_min = 144;
            if (lead == 244) second_max = 143;
        } else {
            return invalidStringIssue(start);
        }
        if (i + count > content.len) return invalidStringIssue(start);
        if (content[i] < second_min || content[i] > second_max) return invalidStringIssue(i);
        i += 1;
        let j: usize = 1;
        while (j < count) : (j += 1) {
            if (content[i] < 128 || content[i] > 191) return invalidStringIssue(i);
            i += 1;
        }
    }
    return null;
}

fn isPrintablePunctuation(octet: u8): bool {
    return switch (octet) {
        ' ', '\'', '(', ')', '+', ',', '-', '.', '/', ':', '=', '?' => true,
        else => false,
    };
}

pub fn checkAlphabet(universal_tag: i64, content: []const u8): DerIssue? {
    let i: usize = 0; while (i < content.len) : (i += 1) {
        const octet = content[i];
        const valid = switch (universal_tag) {
            18 => (octet == 32) || (octet >= 48 && octet <= 57),
            19 => (octet >= 65 && octet <= 90) || (octet >= 97 && octet <= 122) || (octet >= 48 && octet <= 57) || isPrintablePunctuation(octet),
            22 => octet <= 127,
            else => octet >= 32 && octet <= 126,
        };
        if (!valid) return invalidStringIssue(i);
    }
    return null;
}

pub fn checkWideString(content: []const u8, width: usize): DerIssue? {
    if (content.len % width != 0) return invalidStringIssue(content.len - (content.len % width));
    let i: usize = 0;
    while (i < content.len) : (i += width) {
        let cp: u32 = 0;
        let j: usize = 0; while (j < width) : (j += 1) cp = (cp << 8) | u32(content[i + j]);
        if ((cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF) return invalidStringIssue(i);
    }
    return null;
}

fn invalidTimeIssue(message: string, content_offset: usize?): DerIssue {
    return DerIssue{ code: .INVALID_TIME, message: message, content_offset: content_offset };
}

fn parseDigitsSlice(content: []const u8, start: usize, count: usize): i32 {
    let result: i32 = 0;
    let i: usize = start; while (i < start + count) : (i += 1) result = result * 10 + i32(content[i] - '0');
    return result;
}

pub fn checkTime(content: []const u8, generalized: bool): DerIssue? {
    const whole_len: usize = if (generalized) 14 else 12;
    if (content.len < whole_len + 1 || (!generalized && content.len != whole_len + 1)) {
        return invalidTimeIssue("DER time requires the complete date, hours, minutes, seconds and uppercase Z", null);
    }
    let i: usize = 0; while (i < whole_len) : (i += 1) {
        if (content[i] < '0' || content[i] > '9') return invalidTimeIssue("DER time must contain decimal date and time digits", i);
    }
    if (content[content.len - 1] != 'Z') return invalidTimeIssue("DER time must end in uppercase Z", content.len - 1);
    if (content.len != whole_len + 1) {
        if (content[whole_len] != '.') return invalidTimeIssue("DER fractional seconds require a decimal point", whole_len);
        if (content.len == whole_len + 2) return invalidTimeIssue("DER fractional seconds must contain digits", whole_len);
        let fi: usize = whole_len + 1; while (fi < content.len - 1) : (fi += 1) {
            if (content[fi] < '0' || content[fi] > '9') return invalidTimeIssue("DER fractional seconds must contain decimal digits", fi);
        }
        if (content[content.len - 2] == '0') return invalidTimeIssue("DER fractional seconds must omit trailing zeros", content.len - 2);
    }
    const year_len: usize = if (generalized) 4 else 2;
    let year: i32 = parseDigitsSlice(content, 0, year_len);
    if (!generalized) year += if (year < 50) @as(i32, 2000) else @as(i32, 1900);
    const month: u8 = @intCast(parseDigitsSlice(content, year_len, 2));
    const day: u8 = @intCast(parseDigitsSlice(content, year_len + 2, 2));
    const hour: u8 = @intCast(parseDigitsSlice(content, year_len + 4, 2));
    const minute: u8 = @intCast(parseDigitsSlice(content, year_len + 6, 2));
    const second: u8 = @intCast(parseDigitsSlice(content, year_len + 8, 2));
    if (bad := checkCalendarTime(year, month, day, hour, minute, second, generalized)) {
        if (std.mem.eql(u8, bad, "month")) return invalidTimeIssue("Time contains an invalid calendar month", year_len);
        if (std.mem.eql(u8, bad, "day")) return invalidTimeIssue("Time contains an invalid calendar day", year_len + 2);
        if (std.mem.eql(u8, bad, "hour")) return invalidTimeIssue("Time contains an invalid hour", year_len + 4);
        if (std.mem.eql(u8, bad, "minute")) return invalidTimeIssue("Time contains an invalid minute", year_len + 6);
        return invalidTimeIssue("Time contains an invalid second", year_len + 8);
    }
    return null;
}

pub fn checkPrimitiveEncoding(universal_tag: i64, is_constructed: bool, content: []const u8): DerIssue? {
    if (universal_tag == 16 || universal_tag == 17) return unsupportedIssue();
    if (form_issue := checkDerForm(universal_tag, is_constructed)) return form_issue;
    return switch (universal_tag) {
        1 => if (content.len != 1 || (content[0] != 0 && content[0] != 255))
            DerIssue{ code: .INVALID_BOOLEAN, message: "DER BOOLEAN requires exactly one octet, either 00 or FF", content_offset: 0 }
        else null,
        2, 10 => checkInteger(content),
        3 => checkBitString(content),
        5 => if (content.len == 0) null else DerIssue{ code: .INVALID_NULL, message: "NULL contents must be empty", content_offset: 0 },
        6, 13 => checkOid(content),
        12 => checkUtf8(content),
        18, 19, 22, 26 => checkAlphabet(universal_tag, content),
        23 => checkTime(content, false),
        24 => checkTime(content, true),
        28 => checkWideString(content, 4),
        30 => checkWideString(content, 2),
        4, 20, 21, 25, 27 => null,
        else => unsupportedIssue(),
    };
}

pub fn compareSetOfElements(a: []const u8, b: []const u8): i32 {
    const length = if (a.len > b.len) a.len else b.len;
    for (i of 0..length) {
        const av: i32 = if (i < a.len) i32(a[i]) else 0;
        const bv: i32 = if (i < b.len) i32(b[i]) else 0;
        if (av != bv) return av - bv;
    }
    return 0;
}

pub fn checkSetOfOrder(encodings: []const []const u8): DerIssue? {
    let i: usize = 1;
    while (i < encodings.len) : (i += 1) {
        if (compareSetOfElements(encodings[i - 1], encodings[i]) > 0) {
            return DerIssue{ code: .SET_OF_ORDER, message: "SET OF elements are not in ascending DER encoding order", element_index: i };
        }
    }
    return null;
}

pub fn compareIdentifiers(a: []const u8, b: []const u8): i32 {
    if (a.len == 0 || b.len == 0) {
        if (a.len < b.len) return -1;
        if (a.len > b.len) return 1;
        return 0;
    }
    const class_diff = i32(a[0] & 192) - i32(b[0] & 192);
    if (class_diff != 0) return class_diff;
    const a_short = (a[0] & 31) != 31;
    const b_short = (b[0] & 31) != 31;
    if (a_short && b_short) return i32(a[0] & 31) - i32(b[0] & 31);
    if (a_short != b_short) return if (a_short) -1 else 1;
    if (a.len != b.len) return if (a.len < b.len) -1 else 1;
    for (i of 1..a.len) {
        const diff = i32(a[i] & 127) - i32(b[i] & 127);
        if (diff != 0) return diff;
    }
    return 0;
}

pub fn checkSetOrder(identifiers: []const []const u8): DerIssue? {
    let i: usize = 1;
    while (i < identifiers.len) : (i += 1) {
        if (compareIdentifiers(identifiers[i - 1], identifiers[i]) > 0) {
            return DerIssue{ code: .SET_ORDER, message: "SET components are not in ascending tag order", element_index: i };
        }
    }
    return null;
}
