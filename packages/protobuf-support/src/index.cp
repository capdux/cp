// Source: crates.io/protobuf-support@3.7.2 (https://github.com/stepancheg/rust-protobuf/, MIT) | Upstream LOC: 1346 -> CP LOC: 1439 (106.9%)
// Supporting code for protobuf: JSON field naming, text-format byte escaping, topological sort,
// and the shared Proto / TextFormat / JSON lexer & tokenizer.

const std = @import("std");
import { decodeCodepoint, encodeCodepoint } from "cap:utf8";

export {
    FIRST_LINE,
    FIRST_COL,
    Loc,
    ParserLanguage,
    NumLit,
    OverflowError,
    negU64,
    ProtobufFloatParseError,
    PROTOBUF_NAN,
    PROTOBUF_INF,
    formatProtobufFloat,
    parseProtobufFloat,
    JsonNumberLit,
    StrLitDecodeError,
    StrLit,
    LexerError,
    DecodedBytes,
    TokenKind,
    Token,
    TokenWithLocation,
} from "./lexer_types.cp";

export {
    isLetter,
    isIdentPart,
    isWhitespace,
    isAsciiHexDigit,
    isAsciiDigit,
    isAsciiPunctuation,
    Lexer,
    decodeStrLitBytes,
    decodeStrLitUtf8,
} from "./lexer_impl.cp";

export {
    TokenizerError,
    Tokenizer,
} from "./tokenizer.cp";

/// Converts a protobuf `snake_case` field name to `lowerCamelCase` JSON name,
/// matching C++ `ToJsonName()` in `descriptor.cc`.
pub fn jsonName(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, input.len);

    let capitalize_next = false;
    let i: usize = 0;
    while (i < input.len) {
        const d = decodeCodepoint(input, i);
        const step: usize = if (d.len > 0) d.len else 1;
        if (d.codepoint == '_') {
            capitalize_next = true;
        } else if (capitalize_next) {
            if (d.codepoint >= 'a' && d.codepoint <= 'z') {
                try out.append(alloc, @intCast(d.codepoint - 32));
            } else {
                let buf: [4]u8 = [0, 0, 0, 0];
                const n = encodeCodepoint(d.codepoint, &buf);
                try out.appendSlice(alloc, buf[0..n]);
            }
            capitalize_next = false;
        } else {
            try out.appendSlice(alloc, input[i .. i + step]);
        }
        i += step;
    }
    return try out.toOwnedSlice(alloc);
}

/// Escapes arbitrary bytes into protobuf text-format string escape syntax.
pub fn escapeBytesTo(alloc: std.mem.Allocator, bytes: []const u8, out: *std.ArrayList(u8)): !void {
    for (c of bytes) {
        switch (c) {
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            '\'' => try out.appendSlice(alloc, "\\'"),
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            else => {
                if (c >= 0x20 && c <= 0x7e) {
                    try out.append(alloc, c);
                } else {
                    try out.append(alloc, '\\');
                    try out.append(alloc, '0' + (c >> 6));
                    try out.append(alloc, '0' + ((c >> 3) & 7));
                    try out.append(alloc, '0' + (c & 7));
                }
            },
        }
    }
}

/// Escapes bytes and wraps them in double quotes into `out`.
pub fn quoteBytesTo(alloc: std.mem.Allocator, bytes: []const u8, out: *std.ArrayList(u8)): !void {
    try out.append(alloc, '"');
    try escapeBytesTo(alloc, bytes, out);
    try out.append(alloc, '"');
}

/// Convenience wrapper returning an allocated escaped string.
pub fn escapeBytes(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try escapeBytesTo(alloc, bytes, &out);
    return try out.toOwnedSlice(alloc);
}

/// Convenience wrapper returning an allocated quoted & escaped string.
pub fn quoteBytes(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try quoteBytesTo(alloc, bytes, &out);
    return try out.toOwnedSlice(alloc);
}

/// Error returned when `toposort` detects a dependency cycle.
pub const TopoSortError = error {
    CycleDetected,
};

/// Edge descriptor for string-keyed topological sort (`node` depends on `deps`).
pub struct TopoNode {
    key: []const u8,
    deps: []const []const u8,
}

fn topoContains(list: []const []const u8, needle: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item, needle)) return true;
    }
    return false;
}

const EMPTY_DEPS: [0][]const u8 = [];

fn topoFindDeps(nodes: []const TopoNode, key: []const u8): []const []const u8 {
    for (n of nodes) {
        if (std.mem.eql(u8, n.key, key)) return n.deps;
    }
    return &EMPTY_DEPS;
}

fn topoVisit(
    alloc: std.mem.Allocator,
    nodes: []const TopoNode,
    key: []const u8,
    result: *std.ArrayList([]const u8),
    stack: *std.ArrayList([]const u8),
): !void {
    if (topoContains(result.items, key)) {
        return;
    }
    if (topoContains(stack.items, key)) {
        return TopoSortError.CycleDetected;
    }
    try stack.append(alloc, key);
    const deps = topoFindDeps(nodes, key);
    for (dep of deps) {
        try topoVisit(alloc, nodes, dep, result, stack);
    }
    * = stack.pop();
    try result.append(alloc, key);
}

/// Performs deterministic DFS topological sort over `nodes`, returning keys in dependency-first order.
/// Returns `TopoSortError.CycleDetected` if a cycle exists.
pub fn toposort(alloc: std.mem.Allocator, nodes: []const TopoNode): ![][]const u8 {
    let result: std.ArrayList([]const u8) = .empty;
    errdefer result.deinit(alloc);
    let stack: std.ArrayList([]const u8) = .empty;
    defer stack.deinit(alloc);

    for (n of nodes) {
        try topoVisit(alloc, nodes, n.key, &result, &stack);
    }
    return try result.toOwnedSlice(alloc);
}
