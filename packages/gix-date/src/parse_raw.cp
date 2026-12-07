const std = @import("std");
import { DateError, parseFixedDigitsI32, parseSignedI64 } from "./civil.cp";
import { OffsetInSeconds, SecondsSinceUnixEpoch, Time } from "./time.cp";

pub enum Sign { Plus, Minus }

pub fn parseRaw(input: []const u8): Time? {
    let iter = std.mem.tokenizeAny(u8, input, " \t\r\n");
    const sec_str = iter.next() ?? return null;
    const seconds = parseStrictSignedI64(sec_str) ?? return null;
    const offset_str = iter.next() ?? return null;
    if (iter.next() != null) return null;
    if (offset_str.len != 5 && offset_str.len != 7) return null;
    for (idx of 1..offset_str.len) { if (!std.ascii.isDigit(offset_str[idx])) return null; }
    const sign: i32 = if (offset_str[0] == '-') -1 else if (offset_str[0] == '+') 1 else return null;
    const hours = parseFixedDigitsI32(offset_str[1..3]) ?? return null;
    const minutes = parseFixedDigitsI32(offset_str[3..5]) ?? return null;
    const offset_seconds: i32 = if (offset_str.len == 7) (parseFixedDigitsI32(offset_str[5..7]) ?? return null) else 0;
    if (hours > 23 || minutes > 59 || offset_seconds != 0) return null;
    return Time { seconds: seconds, offset: sign * (hours * 3600 + minutes * 60) };
}

pub fn parseHeader(input: []const u8): Time? {
    let iter = std.mem.tokenizeAny(u8, input, " \t\r\n");
    const sec_str = iter.next() ?? return null;
    const off_str = iter.next() ?? "";
    if (std.mem.indexOfScalar(u8, sec_str, ':') != null || std.mem.indexOfScalar(u8, off_str, ':') != null) return null;
    let seconds: i64 = 0;
    if (parsed := parseStrictSignedI64(sec_str)) {
        seconds = parsed;
    } else {
        let end: usize = 0;
        while (end < sec_str.len && std.ascii.isDigit(sec_str[end])) end += 1;
        if (end == 0) return null;
        seconds = parseSignedI64(sec_str[0..end]) ?? return null;
    }
    return Time { seconds: seconds, offset: parseHeaderOffset(off_str) ?? 0 };
}

pub struct ParseTimeResult {
    pub value: Time?,
    pub err: DateError?,
    pub static fn ok(t: Time): ParseTimeResult { return ParseTimeResult { value: t, err: null }; }
    pub static fn fail(e: DateError): ParseTimeResult { return ParseTimeResult { value: null, err: e }; }
    pub fn isOk(): bool { return _.value != null; }
}

pub fn parseFromStr(input: []const u8): ParseTimeResult {
    if (t := parseHeader(input)) return ParseTimeResult.ok(t);
    return ParseTimeResult.fail(DateError.validationWithInput("invalid time", input));
}

fn parseHeaderOffset(offset: []const u8): OffsetInSeconds? {
    if (offset.len != 5 && offset.len != 7) return null;
    const sign: Sign = if (offset[0] == '-') Sign.Minus else if (offset[0] == '+') Sign.Plus else return null;
    if (!std.ascii.isDigit(offset[1])) return null;
    const hours = parseFixedDigitsI32(offset[1..3]) ?? return null;
    const minutes = parseFixedDigitsI32(offset[3..5]) ?? return null;
    const offset_seconds: i32 = if (offset.len == 7) (parseFixedDigitsI32(offset[5..7]) ?? return null) else 0;
    let offset_in_seconds = hours * 3600 + minutes * 60 + offset_seconds;
    if (sign == Sign.Minus) offset_in_seconds = -offset_in_seconds;
    return offset_in_seconds;
}

fn parseStrictSignedI64(s: []const u8): i64? {
    if (s.len == 0) return null;
    let start: usize = 0;
    if (s[0] == '+' || s[0] == '-') { start = 1; if (s.len == 1) return null; }
    for (idx of start..s.len) { if (!std.ascii.isDigit(s[idx])) return null; }
    return std.fmt.parseInt(i64, s, 10) catch return null;
}
