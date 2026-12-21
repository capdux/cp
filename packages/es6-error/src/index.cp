// Source: npm/es6-error@4.1.1 (https://github.com/bjyoungblood/es6-error, MIT) | Upstream LOC: 152 -> CP LOC: 135 (88.8%)

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Easily extendable Error base struct mirroring `ExtendableError` from `es6-error@4.1.1`.
///
/// Preserves:
/// - `name` (defaults to `"ExtendableError"`, customizable per subclass)
/// - `message` (defaults to `""`)
/// - `stack` (optional captured stack trace text)
/// - `cause` (optional chained parent error)
pub struct ExtendableError {
    pub name: []const u8 = "ExtendableError",
    pub message: []const u8 = "",
    pub stack: ([]const u8)? = null,
    pub cause: (*const ExtendableError)? = null,

    /// Construct a base `ExtendableError` with `message` (mirrors `new ExtendableError(message = '')`).
    pub static fn init(message: []const u8): ExtendableError {
        return ExtendableError {
            name: "ExtendableError",
            message: message,
            stack: null,
            cause: null,
        };
    }

    /// Construct a named subclass error (mirrors `class MyError extends ExtendableError`).
    pub static fn initNamed(name: []const u8, message: []const u8): ExtendableError {
        return ExtendableError {
            name: name,
            message: message,
            stack: null,
            cause: null,
        };
    }

    /// Construct a named subclass error with an explicit stack trace.
    pub static fn initWithStack(name: []const u8, message: []const u8, stack: []const u8): ExtendableError {
        return ExtendableError {
            name: name,
            message: message,
            stack: stack,
            cause: null,
        };
    }

    /// Attach a cause error and return an updated `ExtendableError`.
    pub fn withCause(cause_err: *const ExtendableError): ExtendableError {
        return ExtendableError {
            name: _.name,
            message: _.message,
            stack: _.stack,
            cause: cause_err,
        };
    }

    /// Attach a stack string and return an updated `ExtendableError`.
    pub fn withStack(stack_str: []const u8): ExtendableError {
        return ExtendableError {
            name: _.name,
            message: _.message,
            stack: stack_str,
            cause: _.cause,
        };
    }

    /// Returns `true` if `name` matches `expected_name` (mirrors `instanceof` / `err.name === ...`).
    pub fn isInstanceOf(expected_name: []const u8): bool {
        if (std.mem.eql(u8, _.name, expected_name)) return true;
        if (std.mem.eql(u8, expected_name, "ExtendableError") || std.mem.eql(u8, expected_name, "Error")) {
            return true;
        }
        return false;
    }

    /// Return the depth of the `.cause` chain (0 if no cause is attached).
    pub fn causeDepth(): usize {
        let depth: usize = 0;
        let cur = _.cause;
        while (c := cur) {
            depth += 1;
            cur = c.cause;
        }
        return depth;
    }

    /// Return the root cause error at the bottom of the `.cause` chain (or `null` if none).
    pub fn rootCause(): (*const ExtendableError)? {
        let cur = _.cause orelse return null;
        while (next := cur.cause) {
            cur = next;
        }
        return cur;
    }

    /// Format as `"<name>: <message>"` or `"<name>"` if message is empty (mirrors `Error.prototype.toString()`).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        if (_.message.len == 0) {
            return unsafe { allocator.dupe(u8, _.name) };
        }
        return std.fmt.allocPrint(allocator, "{s}: {s}", .{ _.name, _.message });
    }

    /// Format full diagnostic string including stack trace if present.
    pub fn formatWithStack(allocator: std.mem.Allocator): ![]u8 {
        const head = try _.toString(allocator);
        if (st := _.stack) {
            defer { unsafe { allocator.free(head); } }
            return std.fmt.allocPrint(allocator, "{s}\n{s}", .{ head, st });
        }
        return head;
    }

    /// Format the full error chain including all nested `Caused by:` entries.
    pub fn formatChain(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        const first = try _.formatWithStack(allocator);
        defer { unsafe { allocator.free(first); } }
        try out.appendSlice(first);
        let cur = _.cause;
        while (c := cur) {
            const part = try c.formatWithStack(allocator);
            defer { unsafe { allocator.free(part); } }
            try out.appendSlice("\nCaused by: ");
            try out.appendSlice(part);
            cur = c.cause;
        }
        return out.toOwnedSlice();
    }
}

/// Alias matching default export `Es6Error`.
pub type Es6Error = ExtendableError;
