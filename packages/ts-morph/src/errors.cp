// Structured error types, Zig error set, diagnostic message chains, and validation guards for ts-morph.
import { isSpace, isAlpha, isDigit, strEq } from "cap:ascii";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

/// Zig error set returned by fallible ts-morph operations.
pub err TsMorphErr {
    ArgumentError,
    ArgumentNullOrWhitespaceError,
    ArgumentOutOfRangeError,
    ArgumentTypeError,
    DirectoryNotFoundError,
    FileNotFoundError,
    InvalidOperationError,
    NotImplementedError,
    NotSupportedError,
    PathNotFoundError,
    ManipulationError,
    ParseError,
    OutOfMemory,
}

/// Discriminant matching ts-morph's `@ts-morph/common` error class hierarchy.
pub enum TsMorphErrorKind {
    ArgumentError,
    ArgumentNullOrWhitespaceError,
    ArgumentOutOfRangeError,
    ArgumentTypeError,
    DirectoryNotFoundError,
    FileNotFoundError,
    InvalidOperationError,
    NotImplementedError,
    NotSupportedError,
    PathNotFoundError,
    ManipulationError,
    ParseError,

    pub fn name(): string {
        return @tagName(_);
    }

    pub fn toErr(): TsMorphErr {
        return switch (_) {
            .ArgumentError => TsMorphErr.ArgumentError,
            .ArgumentNullOrWhitespaceError => TsMorphErr.ArgumentNullOrWhitespaceError,
            .ArgumentOutOfRangeError => TsMorphErr.ArgumentOutOfRangeError,
            .ArgumentTypeError => TsMorphErr.ArgumentTypeError,
            .DirectoryNotFoundError => TsMorphErr.DirectoryNotFoundError,
            .FileNotFoundError => TsMorphErr.FileNotFoundError,
            .InvalidOperationError => TsMorphErr.InvalidOperationError,
            .NotImplementedError => TsMorphErr.NotImplementedError,
            .NotSupportedError => TsMorphErr.NotSupportedError,
            .PathNotFoundError => TsMorphErr.PathNotFoundError,
            .ManipulationError => TsMorphErr.ManipulationError,
            .ParseError => TsMorphErr.ParseError,
        };
    }

    pub fn defaultPrefix(): string {
        return switch (_) {
            .ArgumentError => "Argument Error",
            .ArgumentNullOrWhitespaceError => "Argument Null Or Whitespace Error",
            .ArgumentOutOfRangeError => "Argument Out Of Range Error",
            .ArgumentTypeError => "Argument Type Error",
            .DirectoryNotFoundError => "Directory Not Found",
            .FileNotFoundError => "File Not Found",
            .InvalidOperationError => "Invalid Operation",
            .NotImplementedError => "Not Implemented",
            .NotSupportedError => "Not Supported",
            .PathNotFoundError => "Path Not Found",
            .ManipulationError => "Manipulation Error",
            .ParseError => "Parse Error",
        };
    }
}

/// Rich structured error payload carrying ts-morph error metadata.
pub struct TsMorphError {
    kind: TsMorphErrorKind = .InvalidOperationError,
    arg_name: string = "",
    message: string = "",
    file_path: string = "",
    old_text: string = "",
    new_text: string = "",
    line: u32 = 0,
    column: u32 = 0,
    owned_message: bool = false,

    pub static fn argumentError(arg_name: string, message: string): TsMorphError {
        return TsMorphError{
            kind: .ArgumentError,
            arg_name: arg_name,
            message: message,
        };
    }

    pub static fn argumentNullOrWhitespace(arg_name: string): TsMorphError {
        return TsMorphError{
            kind: .ArgumentNullOrWhitespaceError,
            arg_name: arg_name,
            message: "Argument cannot be empty or whitespace.",
        };
    }

    pub static fn argumentOutOfRange(arg_name: string, message: string): TsMorphError {
        return TsMorphError{
            kind: .ArgumentOutOfRangeError,
            arg_name: arg_name,
            message: message,
        };
    }

    pub static fn argumentTypeError(arg_name: string, expected_type: string): TsMorphError {
        return TsMorphError{
            kind: .ArgumentTypeError,
            arg_name: arg_name,
            message: expected_type,
        };
    }

    pub static fn directoryNotFound(dir_path: string): TsMorphError {
        return TsMorphError{
            kind: .DirectoryNotFoundError,
            file_path: dir_path,
            message: "Directory not found.",
        };
    }

    pub static fn fileNotFound(file_path: string): TsMorphError {
        return TsMorphError{
            kind: .FileNotFoundError,
            file_path: file_path,
            message: "File not found.",
        };
    }

    pub static fn pathNotFound(path: string): TsMorphError {
        return TsMorphError{
            kind: .PathNotFoundError,
            file_path: path,
            message: "Path not found.",
        };
    }

    pub static fn invalidOperation(message: string): TsMorphError {
        return TsMorphError{
            kind: .InvalidOperationError,
            message: message,
        };
    }

    pub static fn notImplemented(message: string): TsMorphError {
        return TsMorphError{
            kind: .NotImplementedError,
            message: message,
        };
    }

    pub static fn notSupported(message: string): TsMorphError {
        return TsMorphError{
            kind: .NotSupportedError,
            message: message,
        };
    }

    pub static fn manipulationError(file_path: string, old_text: string, new_text: string, message: string): TsMorphError {
        return TsMorphError{
            kind: .ManipulationError,
            file_path: file_path,
            old_text: old_text,
            new_text: new_text,
            message: message,
        };
    }

    pub static fn parseError(file_path: string, line: u32, column: u32, message: string): TsMorphError {
        return TsMorphError{
            kind: .ParseError,
            file_path: file_path,
            line: line,
            column: column,
            message: message,
        };
    }

    pub fn format(alloc: std.mem.Allocator): string! {
        let buf = OwnedBytes.init(alloc);

        try buf.appendSlice(_.kind.name());
        if (_.arg_name.len > 0) {
            try buf.appendSlice(" (");
            try buf.appendSlice(_.arg_name);
            try buf.appendSlice(")");
        }
        try buf.appendSlice(": ");
        try buf.appendSlice(_.message);
        if (_.file_path.len > 0) {
            try buf.appendSlice(" [");
            try buf.appendSlice(_.file_path);
            if (_.line > 0) {
                const loc = try std.fmt.allocPrint(alloc, ":{d}:{d}", .{ _.line, _.column });
                defer { unsafe { alloc.free(loc); } }
                try buf.appendSlice(loc);
            }
            try buf.appendSlice("]");
        }
        return try buf.toOwnedSlice();
    }

    pub fn isFileSystemError(): bool {
        return _.kind == .FileNotFoundError or
            _.kind == .DirectoryNotFoundError or
            _.kind == .PathNotFoundError;
    }

    pub fn isArgumentError(): bool {
        return _.kind == .ArgumentError or
            _.kind == .ArgumentNullOrWhitespaceError or
            _.kind == .ArgumentOutOfRangeError or
            _.kind == .ArgumentTypeError;
    }
}

/// Collects non-fatal errors and warnings during batch operations.
pub struct ErrorBag {
    items: ManagedVec<TsMorphError> = ManagedVec<TsMorphError>.init(std.heap.page_allocator),
    owned_strings: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn init(): ErrorBag {
        return ErrorBag{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.owned_strings.items) {
            unsafe { alloc.free(s); }
        }
        _.owned_strings.deinit();
        _.items.deinit();
    }

    pub fn push(*_, alloc: std.mem.Allocator, err_val: TsMorphError): !void {
        if (_.items.buf.len == 0) {
            _.items.alloc = alloc;
        }
        try _.items.push(err_val);
    }

    pub fn pushFormatted(*_, alloc: std.mem.Allocator, kind: TsMorphErrorKind, file_path: string, line: u32, col: u32, msg: string): !void {
        if (_.items.buf.len == 0) {
            _.items.alloc = alloc;
        }
        if (_.owned_strings.buf.len == 0) {
            _.owned_strings.alloc = alloc;
        }
        const dup_msg = try unsafe { alloc.dupe(u8, msg) };
        try _.owned_strings.push(dup_msg);
        const dup_path = if (file_path.len > 0) blk: {
            const p = try unsafe { alloc.dupe(u8, file_path) };
            try _.owned_strings.push(p);
            break :blk p;
        } else "";
        try _.items.push(TsMorphError{
            kind: kind,
            file_path: dup_path,
            line: line,
            column: col,
            message: dup_msg,
            owned_message: true,
        });
    }

    pub fn count(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn hasErrors(): bool {
        return _.items.items.len > 0;
    }

    pub fn get(index: usize): TsMorphError? {
        if (index >= _.items.items.len) return null;
        return _.items.items[index];
    }

    pub fn last(): TsMorphError? {
        if (_.items.items.len == 0) return null;
        return _.items.items[_.items.items.len - 1];
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (s of _.owned_strings.items) {
            unsafe { alloc.free(s); }
        }
        _.owned_strings.clearRetainingCapacity();
        _.items.clearRetainingCapacity();
    }

    pub fn formatAll(alloc: std.mem.Allocator): string! {
        let buf = OwnedBytes.init(alloc);
        let i: usize = 0;

        while (i < _.items.items.len) : (i += 1) {

            const item = _.items.items[i];
            if (i > 0) try buf.appendByte('\n');
            const formatted = try item.format(alloc);
            defer { unsafe { alloc.free(formatted); } }
            try buf.appendSlice(formatted);
        }
        return try buf.toOwnedSlice();
    }
}

/// Nested diagnostic message chain matching TypeScript's DiagnosticMessageChain.
pub struct DiagnosticMessageChain {
    message_text: string = "",
    category: u8 = 1,
    code: u32 = 0,
    next: []const DiagnosticMessageChain = [],

    pub fn flatten(alloc: std.mem.Allocator, new_line: string): string! {
        let out = OwnedBytes.init(alloc);
        try flattenChainRec(_, &out, new_line, 0);
        return try out.toOwnedSlice();
    }
}

fn flattenChainRec(
    chain: DiagnosticMessageChain,
    out: *OwnedBytes,
    new_line: string,
    depth: usize,
): !void {
    if (out.items.len > 0) {
        try out.appendSlice(new_line);
    }
    let i: usize = 0;
    while (i < depth) : (i += 1) {
        try out.appendSlice("  ");
    }
    try out.appendSlice(chain.message_text);
    for (child of chain.next) {
        try flattenChainRec(child, out, new_line, depth + 1);
    }
}

/// Validation helper: checks that string is non-empty and not purely whitespace.
pub fn isBlankOrWhitespace(s: string): bool {
    if (s.len == 0) return true;
    for (ch of s) {
        if (!isSpace(ch)) return false;
    }
    return true;
}

/// Validation helper: returns ArgumentNullOrWhitespaceError if string is empty or whitespace.
pub fn assertNotBlank(s: string): TsMorphErr!void {
    if (isBlankOrWhitespace(s)) return TsMorphErr.ArgumentNullOrWhitespaceError;
}

/// Validation helper: returns ArgumentOutOfRangeError if `idx > max_inclusive`.
pub fn assertIndexInRange(idx: usize, max_inclusive: usize): TsMorphErr!void {
    if (idx > max_inclusive) return TsMorphErr.ArgumentOutOfRangeError;
}

/// Validation helper: returns ArgumentOutOfRangeError if `idx >= len`.
pub fn assertIndexStrict(idx: usize, len: usize): TsMorphErr!void {
    if (idx >= len) return TsMorphErr.ArgumentOutOfRangeError;
}

/// Validation helper: checks whether `name` is a valid TypeScript identifier.
pub fn isValidTsIdentifier(name: string): bool {
    if (name.len == 0) return false;
    const first = name[0];
    if (!(isAlpha(first) or first == '_' or first == '$' or first >= 0x80)) {
        return false;
    }
    for (ch of name[1..]) {
        if (!(isAlpha(ch) or isDigit(ch) or ch == '_' or ch == '$' or ch >= 0x80)) {
            return false;
        }
    }
    return true;
}

/// Validation helper: asserts valid TypeScript identifier name.
pub fn assertValidIdentifier(name: string): TsMorphErr!void {
    if (!isValidTsIdentifier(name)) return TsMorphErr.ArgumentError;
}

/// Helper: format a "not found" error message with a custom entity type and name.
pub fn formatNotFoundMessage(alloc: std.mem.Allocator, entity_kind: string, name: string): string! {
    return try std.fmt.allocPrint(alloc, "Expected to find {s} named '{s}'.", .{ entity_kind, name });
}

/// Helper: check if two error kinds match.
pub fn errorKindEquals(a: TsMorphErrorKind, b: TsMorphErrorKind): bool {
    return a == b;
}

/// Helper: check if a path string is non-empty and does not contain NUL bytes.
pub fn isValidFilePath(path: string): bool {
    if (isBlankOrWhitespace(path)) return false;
    for (ch of path) {
        if (ch == 0) return false;
    }
    return true;
}

/// Helper: assert a path string is valid.
pub fn assertValidFilePath(path: string): TsMorphErr!void {
    if (!isValidFilePath(path)) return TsMorphErr.ArgumentNullOrWhitespaceError;
}
