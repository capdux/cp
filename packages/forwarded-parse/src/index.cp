// Source: npm/forwarded-parse@2.2.0 (https://github.com/lpinca/forwarded-parse, MIT) | Upstream LOC: 258 -> CP LOC: 263 (101.9%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub fn isDelimiter(code: u8): bool {
    return code == 0x22 || code == 0x28 || code == 0x29 || code == 0x2C || code == 0x2F ||
        (code >= 0x3A && code <= 0x40) || (code >= 0x5B && code <= 0x5D) || code == 0x7B || code == 0x7D;
}

pub fn isTokenChar(code: u8): bool {
    return code == 0x21 || (code >= 0x23 && code <= 0x27) || code == 0x2A || code == 0x2B ||
        code == 0x2D || code == 0x2E || (code >= 0x30 && code <= 0x39) || (code >= 0x41 && code <= 0x5A) ||
        (code >= 0x5E && code <= 0x7A) || code == 0x7C || code == 0x7E;
}

pub fn isPrint(code: u8): bool { return code >= 0x20 && code <= 0x7E; }
pub fn isExtended(code: u8): bool { return code >= 0x80 && code <= 0xFF; }

pub const ParseErr = error{ UnexpectedCharacter, UnexpectedEndOfInput, OutOfMemory };

pub struct ParseError {
    name: []const u8,
    message: []u8,
    input: []u8,

    pub static fn init(allocator: std.mem.Allocator, message: []const u8, input: []const u8) -> !ParseError {
        const msgCopy = try unsafe { allocator.dupe(u8, message) };
        errdefer { unsafe { allocator.free(msgCopy); } }
        const inputCopy = try unsafe { allocator.dupe(u8, input) };
        return ParseError{ .name = "ParseError", .message = msgCopy, .input = inputCopy };
    }

    pub fn deinit(allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.message); }
        unsafe { allocator.free(_.input); }
    }
}

pub struct ForwardedParam {
    key: []u8,
    value: []u8,
    pub fn deinit(allocator: std.mem.Allocator) { unsafe { allocator.free(_.key); } unsafe { allocator.free(_.value); } }
}

pub struct ForwardedElement {
    params: std.ArrayList(ForwardedParam),

    pub static fn init(): ForwardedElement {
        return ForwardedElement{ .params = std.ArrayList(ForwardedParam).empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.params.items) p.deinit(allocator);
        _.params.deinit(allocator);
    }

    pub fn setParam(*_, allocator: std.mem.Allocator, key: []u8, val: []u8) -> !void {
        let idx: usize = 0;
        while (idx < _.params.items.len) : (idx += 1) {
            if (std.mem.eql(u8, _.params.items[idx].key, key)) {
                unsafe { allocator.free(_.params.items[idx].value); }
                unsafe { allocator.free(key); }
                _.params.items[idx].value = val;
                return;
            }
        }
        try _.params.append(allocator, ForwardedParam{ .key = key, .value = val });
    }

    pub fn get(key: []const u8): ([]const u8)? {
        for (p of _.params.items) {
            if (std.mem.eql(u8, p.key, key)) return p.value;
        }
        return null;
    }

    pub fn len(): usize { return _.params.items.len; }
}

pub struct ForwardedList {
    items: []ForwardedElement,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) _.items[i].deinit(allocator);
        unsafe { allocator.free(_.items); }
    }

    pub fn len(): usize { return _.items.len; }
}

pub union(enum) ParseResult {
    ok: ForwardedList,
    fail: ParseError,
}

pub fn decode(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < str.len) : (i += 1) {
        if (str[i] == '\\' && (i + 1) < str.len) i += 1;
        try out.appendByte(str[i]);
    }
    return try out.toOwnedSlice();
}

pub fn unexpectedCharacterMessage(allocator: std.mem.Allocator, header: []const u8, position: usize) -> ![]u8 {
    const chSlice = if (position < header.len) header[position .. position + 1] else "";
    return try std.fmt.allocPrint(allocator, "Unexpected character '{s}' at index {d}", .{ chSlice, position });
}

fn toLowerAscii(allocator: std.mem.Allocator, src: []const u8) -> ![]u8 {
    let dst = try unsafe { allocator.alloc(u8, src.len) };
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        dst[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
    }
    return dst;
}

fn cleanupAndFail(
    allocator: std.mem.Allocator,
    parameter: ([]u8)?,
    forwarded: *ForwardedElement,
    output: *std.ArrayList(ForwardedElement),
    msg: []const u8,
    header: []const u8,
) -> !ParseResult {
    if (p := parameter) unsafe { allocator.free(p); }
    forwarded.deinit(allocator);
    let j: usize = 0;
    while (j < output.items.len) : (j += 1) output.items[j].deinit(allocator);
    output.deinit(allocator);
    return ParseResult{ .fail = try ParseError.init(allocator, msg, header) };
}

fn failAt(
    allocator: std.mem.Allocator,
    parameter: ([]u8)?,
    forwarded: *ForwardedElement,
    output: *std.ArrayList(ForwardedElement),
    header: []const u8,
    pos: usize,
) -> !ParseResult {
    const msg = try unexpectedCharacterMessage(allocator, header, pos);
    defer { unsafe { allocator.free(msg); } }
    return try cleanupAndFail(allocator, parameter, forwarded, output, msg, header);
}

fn extractVal(allocator: std.mem.Allocator, header: []const u8, start: i64, end_in: i64, fallback_end: usize, mustUnescape: bool) -> ![]u8 {
    if (start == -1) return try unsafe { allocator.dupe(u8, "") };
    const eIdx = if (end_in == -1) fallback_end else @as(usize, @intCast(end_in));
    const sIdx = @as(usize, @intCast(start));
    return if (mustUnescape) try decode(allocator, header[sIdx..eIdx]) else try unsafe { allocator.dupe(u8, header[sIdx..eIdx]) };
}

pub fn parseDetailed(allocator: std.mem.Allocator, header: []const u8) -> !ParseResult {
    let mustUnescape: bool = false;
    let isEscaping: bool = false;
    let inQuotes: bool = false;
    let forwarded = ForwardedElement.init();
    errdefer forwarded.deinit(allocator);

    let output = std.ArrayList(ForwardedElement).empty;
    errdefer {
        let j: usize = 0;
        while (j < output.items.len) : (j += 1) output.items[j].deinit(allocator);
        output.deinit(allocator);
    }

    let start: i64 = -1;
    let end: i64 = -1;
    let parameter: ([]u8)? = null;
    errdefer { if (p := parameter) unsafe { allocator.free(p); } }
    let code: u8 = 0;

    let i: usize = 0;
    while (i < header.len) : (i += 1) {
        code = header[i];
        if (parameter == null) {
            if (i != 0 && start == -1 && (code == 0x20 || code == 0x09)) continue;
            if (isTokenChar(code)) {
                if (start == -1) start = @as(i64, @intCast(i));
            } else if (code == 0x3D && start != -1) {
                parameter = try toLowerAscii(allocator, header[@as(usize, @intCast(start))..i]);
                start = -1;
            } else {
                return try failAt(allocator, parameter, &forwarded, &output, header, i);
            }
        } else {
            if (isEscaping && (code == 0x09 || isPrint(code) || isExtended(code))) {
                isEscaping = false;
            } else if (isTokenChar(code)) {
                if (end != -1) return try failAt(allocator, parameter, &forwarded, &output, header, i);
                if (start == -1) start = @as(i64, @intCast(i));
            } else if (isDelimiter(code) || isExtended(code)) {
                if (inQuotes) {
                    if (code == 0x22) {
                        inQuotes = false;
                        end = @as(i64, @intCast(i));
                    } else if (code == 0x5C) {
                        if (start == -1) start = @as(i64, @intCast(i));
                        isEscaping = true;
                        mustUnescape = true;
                    } else if (start == -1) {
                        start = @as(i64, @intCast(i));
                    }
                } else if (code == 0x22 && i > 0 && header[i - 1] == 0x3D) {
                    inQuotes = true;
                } else if ((code == 0x2C || code == 0x3B) && (start != -1 || end != -1)) {
                    const paramKey = parameter.?;
                    parameter = null;
                    const val = try extractVal(allocator, header, start, end, i, mustUnescape);
                    try forwarded.setParam(allocator, paramKey, val);
                    if (code == 0x2C) {
                        try output.append(allocator, forwarded);
                        forwarded = ForwardedElement.init();
                    }
                    mustUnescape = false;
                    start = -1;
                    end = -1;
                } else {
                    return try failAt(allocator, parameter, &forwarded, &output, header, i);
                }
            } else if (code == 0x20 || code == 0x09) {
                if (end != -1) continue;
                if (inQuotes) {
                    if (start == -1) start = @as(i64, @intCast(i));
                } else if (start != -1) {
                    end = @as(i64, @intCast(i));
                } else {
                    return try failAt(allocator, parameter, &forwarded, &output, header, i);
                }
            } else {
                return try failAt(allocator, parameter, &forwarded, &output, header, i);
            }
        }
    }

    if (parameter == null || inQuotes || (start == -1 && end == -1) || code == 0x20 || code == 0x09) {
        return try cleanupAndFail(allocator, parameter, &forwarded, &output, "Unexpected end of input", header);
    }

    const finalKey = parameter.?;
    parameter = null;
    const finalVal = try extractVal(allocator, header, start, end, i, mustUnescape);
    try forwarded.setParam(allocator, finalKey, finalVal);
    try output.append(allocator, forwarded);
    return ParseResult{ .ok = ForwardedList{ .items = try output.toOwnedSlice(allocator) } };
}

pub fn parse(allocator: std.mem.Allocator, header: []const u8) -> ParseErr!ForwardedList {
    const res = parseDetailed(allocator, header) catch return ParseErr.OutOfMemory;
    switch (res) {
        .ok => |list| return list,
        .fail => |errInfo| {
            const isEof = std.mem.eql(u8, errInfo.message, "Unexpected end of input");
            errInfo.deinit(allocator);
            return if (isEof) ParseErr.UnexpectedEndOfInput else ParseErr.UnexpectedCharacter;
        },
    }
}
