// Terminfo source format parser (1:1 port of terminfo/src/parser/source.rs)

const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    isWs,
    isEol,
    isPrintableNoPipe,
    isPrintableNoComma,
    isPrintableNoControl,
    unescape,
} from "./parser_util.cp";

/// Definition header parsed from a terminfo source entry (`name|alias1|description,`).
pub struct SourceDefinition {
    pub name: []const u8,
    pub aliases: std.ArrayList([]const u8),
    pub description: []const u8,
    allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        _.aliases.deinit(_.allocator);
    }
}

/// String capability entry parsed from terminfo source.
pub struct SourceStringEntry {
    pub name: []const u8,
    pub value: []u8,
    allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.value); }
    }
}

/// Numeric capability entry parsed from terminfo source.
pub struct SourceNumberEntry {
    pub name: []const u8,
    pub value: i16,
}

/// Single parsed item from a terminfo source file.
pub union(enum) SourceItem {
    Comment: []const u8,
    Definition: SourceDefinition,
    True: []const u8,
    Number: SourceNumberEntry,
    String: SourceStringEntry,
    Disable: []const u8,

    /// Frees any owned memory held by this `SourceItem`.
    pub fn deinit(*_) {
        switch (_.*) {
            .Definition => |*d| d.deinit(),
            .String => |*s| s.deinit(),
            else => {},
        }
    }
}

/// Result of parsing one `SourceItem` from a byte slice.
pub struct SourceParseResult {
    pub rest: []const u8,
    pub item: SourceItem,
}

/// Parses the next terminfo source item (`Comment`, `Definition`, `Disable`, or capability entry).
pub fn parseSource(allocator: std.mem.Allocator, input: []const u8) -> !SourceParseResult? {
    if (input.len == 0) {
        return null;
    }
    if (input[0] == '#') {
        return parseComment(input);
    }
    if (isWs(input[0])) {
        if (dis := parseDisable(input)) {
            return dis;
        }
        return try parseEntry(allocator, input);
    }
    return try parseDefinition(allocator, input);
}

fn skipEols(input: []const u8, start: usize) -> usize {
    let pos = start;
    while (pos < input.len and isEol(input[pos])) : (pos += 1) {}
    return pos;
}

fn skipWs(input: []const u8, start: usize) -> usize {
    let pos = start;
    while (pos < input.len and isWs(input[pos])) : (pos += 1) {}
    return pos;
}

fn parseComment(input: []const u8) -> SourceParseResult? {
    const nl = std.mem.indexOfScalar(u8, input[1..], '\n') orelse return null;
    const raw_content = input[1 .. 1 + nl];
    const trimmed = std.mem.trim(u8, raw_content, " \t\r\n");
    const next_pos = skipEols(input, 1 + nl + 1);
    return SourceParseResult {
        rest: input[next_pos..],
        item: SourceItem { .Comment = trimmed },
    };
}

fn parseDefinition(allocator: std.mem.Allocator, input: []const u8) -> !SourceParseResult? {
    let pos: usize = 0;
    while (pos < input.len and isPrintableNoPipe(input[pos])) : (pos += 1) {}
    if (pos >= input.len or input[pos] != '|') {
        return null;
    }
    const name = input[0..pos];
    pos += 1;

    const content_start = pos;
    while (pos < input.len and isPrintableNoComma(input[pos])) : (pos += 1) {}
    if (pos >= input.len or input[pos] != ',') {
        return null;
    }
    const content = input[content_start..pos];
    pos += 1;
    pos = skipWs(input, pos);
    if (pos >= input.len or !isEol(input[pos])) {
        return null;
    }
    pos = skipEols(input, pos);

    let aliases = ManagedVec<[]const u8>.init(allocator);

    let it = std.mem.splitScalar(u8, content, '|');
    while (seg := it.next()) {
        try aliases.push(std.mem.trim(u8, seg, " \t"));
    }
    const desc = aliases.pop() orelse "";

    return SourceParseResult {
        rest: input[pos..],
        item: SourceItem {
            .Definition = SourceDefinition {
                name: name,
                aliases: aliases,
                description: desc,
                allocator: allocator,
            },
        },
    };
}

fn parseDisable(input: []const u8) -> SourceParseResult? {
    let pos = skipWs(input, 0);
    if (pos >= input.len or input[pos] != '@') {
        return null;
    }
    pos += 1;
    const name_start = pos;
    while (pos < input.len and isPrintableNoControl(input[pos])) : (pos += 1) {}
    if (pos >= input.len or input[pos] != ',') {
        return null;
    }
    const name = input[name_start..pos];
    pos += 1;
    pos = skipWs(input, pos);
    if (pos < input.len and !isEol(input[pos])) {
        return null;
    }
    pos = skipEols(input, pos);
    return SourceParseResult {
        rest: input[pos..],
        item: SourceItem { .Disable = name },
    };
}

fn parseEntry(allocator: std.mem.Allocator, input: []const u8) -> !SourceParseResult? {
    let pos = skipWs(input, 0);
    const name_start = pos;
    while (pos < input.len and isPrintableNoControl(input[pos])) : (pos += 1) {}
    if (pos >= input.len) {
        return null;
    }
    const name = input[name_start..pos];
    const delim = input[pos];
    pos += 1;

    let item: SourceItem = undefined;
    if (delim == ',') {
        item = SourceItem { .True = name };
    } else if (delim == '#') {
        const num_start = pos;
        while (pos < input.len and input[pos] >= '0' and input[pos] <= '9') : (pos += 1) {}
        if (pos >= input.len or input[pos] != ',') {
            return null;
        }
        const num_val = std.fmt.parseInt(i16, input[num_start..pos], 10) catch return null;
        pos += 1;
        item = SourceItem { .Number = SourceNumberEntry { name: name, value: num_val } };
    } else if (delim == '=') {
        const val_start = pos;
        while (pos < input.len and isPrintableNoComma(input[pos])) : (pos += 1) {}
        if (pos >= input.len or input[pos] != ',') {
            return null;
        }
        const raw_val = input[val_start..pos];
        pos += 1;
        const unescaped = try unescape(allocator, raw_val);
        item = SourceItem {
            .String = SourceStringEntry {
                name: name,
                value: unescaped,
                allocator: allocator,
            },
        };
    } else {
        return null;
    }

    pos = skipWs(input, pos);
    if (pos < input.len and !isEol(input[pos])) {
        item.deinit();
        return null;
    }
    pos = skipEols(input, pos);
    return SourceParseResult {
        rest: input[pos..],
        item: item,
    };
}
