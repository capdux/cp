// Single-pointer boxed error with chained trace frames (1:1 port of rancor/src/boxed_error.rs)
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Heap-allocated node forming a linked list of error + trace frames.
/// `BoxedError` holds a single `*ErrorNode` pointer, keeping `Result<T, BoxedError>` compact.
pub struct ErrorNode {
    /// Primary error message (owned UTF-8 slice).
    msg: []u8,
    /// Optional trace context message attached to this frame (owned UTF-8 slice).
    trace_msg: ([]u8)? = null,
    /// Optional underlying source error node.
    source_node: (*ErrorNode)? = null,

    pub static fn create(alloc: std.mem.Allocator, msg: []const u8): !*ErrorNode {
        let node = try unsafe { alloc.create(ErrorNode) };
        errdefer { unsafe { alloc.destroy(node); } }
        const dup_msg = try unsafe { alloc.dupe(u8, msg) };
        node.* = ErrorNode {
            msg: dup_msg,
            trace_msg: null,
            source_node: null,
        };
        return node;
    }

    pub static fn createWithTrace(
        alloc: std.mem.Allocator,
        inner: *ErrorNode,
        trace_text: []const u8,
    ): !*ErrorNode {
        let node = try unsafe { alloc.create(ErrorNode) };
        errdefer { unsafe { alloc.destroy(node); } }
        const dup_msg = try unsafe { alloc.dupe(u8, inner.msg) };
        errdefer { unsafe { alloc.free(dup_msg); } }
        const dup_trace = try unsafe { alloc.dupe(u8, trace_text) };
        node.* = ErrorNode {
            msg: dup_msg,
            trace_msg: dup_trace,
            source_node: inner,
        };
        return node;
    }

    /// Recursively free this node and its entire source chain.
    pub fn destroyChain(*_, alloc: std.mem.Allocator) {
        if (src := _.source_node) {
            src.destroyChain(alloc);
            _.source_node = null;
        }
        unsafe { alloc.free(_.msg); }
        if (tr := _.trace_msg) {
            unsafe { alloc.free(tr); }
            _.trace_msg = null;
        }
        unsafe { alloc.destroy(_); }
    }

    /// Primary error message of this node.
    pub fn message(): []const u8 {
        return _.msg;
    }

    /// Trace context text attached to this frame, if any.
    pub fn traceText(): ([]const u8)? {
        if (tr := _.trace_msg) {
            return tr;
        }
        return null;
    }

    /// Immediate underlying source error node, if any.
    pub fn source(): (*const ErrorNode)? {
        if (src := _.source_node) {
            return src;
        }
        return null;
    }

    /// Walk to the root cause node at the bottom of the source chain.
    pub static fn rootCauseOf(start: *const ErrorNode): *const ErrorNode {
        let cur: *const ErrorNode = start;
        while (next := cur.source_node) {
            cur = next;
        }
        return cur;
    }

    /// Number of trace frames wrapped around the root cause.
    pub fn traceDepth(): usize {
        let depth: usize = if (_.trace_msg != null && _.source_node != null) 1 else 0;
        let cur: (*const ErrorNode)? = _.source_node;
        while (n := cur) {
            if (n.trace_msg != null && n.source_node != null) {
                depth += 1;
            }
            cur = n.source_node;
        }
        return depth;
    }
}

/// An error type that preserves all detailed error messages and trace frames.
/// Optimized to fit in a single pointer (`*ErrorNode`).
pub struct BoxedError {
    node: *ErrorNode,

    /// Create a new `BoxedError` from a message string (mirrors `Source::new`).
    pub static fn new(alloc: std.mem.Allocator, msg: []const u8): !BoxedError {
        const n = try ErrorNode.create(alloc, msg);
        return BoxedError { node: n };
    }

    /// Create a new `BoxedError` from a formatted message.
    pub static fn newFmt(
        alloc: std.mem.Allocator,
        comptime fmt_str: []const u8,
        args: anytype,
    ): !BoxedError {
        const formatted = try std.fmt.allocPrint(alloc, fmt_str, args);
        defer { unsafe { alloc.free(formatted); } }
        return BoxedError.new(alloc, formatted);
    }

    /// Create a `BoxedError` wrapping a Zig/CP error name (e.g. `error.InvalidInput`).
    pub static fn fromAnyError(alloc: std.mem.Allocator, err_val: anyerror): !BoxedError {
        return BoxedError.new(alloc, @errorName(err_val));
    }

    /// Attach an additional trace frame to this error, returning a new `BoxedError`
    /// that owns the previous error as its `source` (mirrors `Trace::trace`).
    pub fn trace(alloc: std.mem.Allocator, trace_text: []const u8): !BoxedError {
        const wrapped = try ErrorNode.createWithTrace(alloc, _.node, trace_text);
        return BoxedError { node: wrapped };
    }

    /// Attach a formatted trace frame to this error.
    pub fn traceFmt(
        alloc: std.mem.Allocator,
        comptime fmt_str: []const u8,
        args: anytype,
    ): !BoxedError {
        const formatted = try std.fmt.allocPrint(alloc, fmt_str, args);
        defer { unsafe { alloc.free(formatted); } }
        return _.trace(alloc, formatted);
    }

    /// Return the inner `ErrorNode` pointer (mirrors `BoxedError::inner`).
    pub fn inner(): *const ErrorNode {
        return _.node;
    }

    /// Return the top-level error message.
    pub fn message(): []const u8 {
        return _.node.message();
    }

    /// Return the outermost trace message if present.
    pub fn traceText(): ([]const u8)? {
        return _.node.traceText();
    }

    /// Return the immediate underlying source error node, if any.
    pub fn source(): (*const ErrorNode)? {
        return _.node.source();
    }

    /// Return the root cause error message.
    pub fn rootMessage(): []const u8 {
        return ErrorNode.rootCauseOf(_.node).message();
    }

    /// Return the number of trace frames attached to this error.
    pub fn traceDepth(): usize {
        return _.node.traceDepth();
    }

    /// Format standard display string (outermost message). Caller owns returned slice.
    pub fn formatDisplay(alloc: std.mem.Allocator): ![]u8 {
        return unsafe { alloc.dupe(u8, _.node.message()) };
    }

    /// Format alternate display string including all trace frames (mirrors `{:#}` Display).
    /// Caller owns returned slice.
    pub fn formatAlternate(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(ErrorNode.rootCauseOf(_.node).message());
        let cur: (*const ErrorNode)? = _.node;
        while (n := cur) {
            if (tr := n.traceText()) {
                try out.appendSlice("\ntrace: ");
                try out.appendSlice(tr);
            }
            cur = n.source();
        }
        return out.toOwnedSlice();
    }

    /// Free this `BoxedError` and its entire trace/source chain.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.node.destroyChain(alloc);
    }
}
