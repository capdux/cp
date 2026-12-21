// failure/src/error_message.cp — ErrorMessage, errMsg, formatErr, bail, and ensure helpers
// Mirrors crates.io/failure@0.1.8 src/error_message.rs & src/macros.rs.
const std = @import("std");
import { BufWriter } from "cap:fmt";
import { FailNode, typeIdOfName } from "./fail.cp";
import { FailureError } from "./error.cp";

pub const ERROR_MESSAGE_TYPE_NAME: []const u8 = "failure::ErrorMessage";

/// A `Fail` type that carries an arbitrary human-readable error message.
/// Mirrors `failure::error_message::ErrorMessage`.
pub struct ErrorMessage {
    msg: []u8,

    pub static fn init(alloc: std.mem.Allocator, text: []const u8): !ErrorMessage {
        return ErrorMessage {
            msg: try unsafe { alloc.dupe(u8, text) },
        };
    }

    pub fn name(): []const u8 {
        return ERROR_MESSAGE_TYPE_NAME;
    }

    pub fn message(): []const u8 {
        return _.msg;
    }

    pub fn formatDisplay(alloc: std.mem.Allocator): ![]u8 {
        return try unsafe { alloc.dupe(u8, _.msg) };
    }

    pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "ErrorMessage {{ msg: \"{s}\" }}", .{_.msg});
    }

    pub fn formatToBuf(writer: *BufWriter) {
        writer.writeStr(_.msg);
    }

    pub fn toFailNode(alloc: std.mem.Allocator): !*FailNode {
        const dbg = try _.formatDebug(alloc);
        defer { unsafe { alloc.free(dbg); } }
        return try FailNode.init(
            alloc,
            typeIdOfName(ERROR_MESSAGE_TYPE_NAME),
            ERROR_MESSAGE_TYPE_NAME,
            _.msg,
            dbg,
        );
    }

    pub fn toError(alloc: std.mem.Allocator): !FailureError {
        let node = try _.toFailNode(alloc);
        errdefer node.destroy(alloc);
        return try FailureError.fromFailNode(alloc, node);
    }

    pub fn clone(alloc: std.mem.Allocator): !ErrorMessage {
        return try ErrorMessage.init(alloc, _.msg);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.msg.len > 0) unsafe { alloc.free(_.msg); }
        _.msg = _.msg[0..0];
    }
}

/// Constructs an `Error` from a string message (mirrors `failure::err_msg`).
pub fn errMsg(alloc: std.mem.Allocator, msg: []const u8): !FailureError {
    let em = try ErrorMessage.init(alloc, msg);
    defer em.deinit(alloc);
    return try em.toError(alloc);
}

/// Constructs an `Error` using `std.fmt.allocPrint` formatting (mirrors `format_err!`).
pub fn formatErr(alloc: std.mem.Allocator, comptime fmt: []const u8, args: anytype): !FailureError {
    const formatted = try std.fmt.allocPrint(alloc, fmt, args);
    defer { unsafe { alloc.free(formatted); } }
    return try errMsg(alloc, formatted);
}

/// Helper mirroring `bail!(msg)` — produces an `Error` ready to wrap in `Fallible.err(...)`.
pub fn bail(alloc: std.mem.Allocator, msg: []const u8): !FailureError {
    return try errMsg(alloc, msg);
}

/// Helper mirroring `bail!(fmt, args...)` — produces a formatted `Error`.
pub fn bailFmt(alloc: std.mem.Allocator, comptime fmt: []const u8, args: anytype): !FailureError {
    return try formatErr(alloc, fmt, args);
}

/// Helper mirroring `ensure!(cond, msg)`:
/// returns `null` when `cond` is true, or an owned `Error` when `cond` is false.
pub fn ensure(alloc: std.mem.Allocator, cond: bool, msg: []const u8): !FailureError? {
    if (cond) return null;
    return try errMsg(alloc, msg);
}

/// Helper mirroring `ensure!(cond, fmt, args...)`:
/// returns `null` when `cond` is true, or a formatted `Error` when `cond` is false.
pub fn ensureFmt(alloc: std.mem.Allocator, cond: bool, comptime fmt: []const u8, args: anytype): !FailureError? {
    if (cond) return null;
    return try formatErr(alloc, fmt, args);
}
