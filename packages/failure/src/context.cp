// failure/src/context.cp — Context<D> and StringContext mirroring crates.io/failure@0.1.8 src/context.rs
const std = @import("std");
import { BufWriter } from "cap:fmt";
import { Backtrace } from "./backtrace.cp";
import { FailNode, typeIdOf } from "./fail.cp";
import { Causes, findRootCause, iterChain, iterCauses } from "./causes.cp";

pub const CONTEXT_TYPE_NAME: []const u8 = "failure::Context";

/// Tag discriminating whether a `Context` holds only a standalone `Backtrace`
/// (`ThisBacktrace`) or wraps an underlying failure (`ThatFailure`).
pub enum ContextFailureTag: u8 {
    ThisBacktrace = 0,
    ThatFailure = 1,
}

/// Internal `Either<Backtrace, Failure>` storage mirroring `context::Either` in failure@0.1.8.
pub struct ContextFailure {
    tag: ContextFailureTag,
    bt: Backtrace,
    cause_node: (*FailNode)?,

    pub static fn fromBacktrace(bt: Backtrace): ContextFailure {
        return ContextFailure {
            tag: .ThisBacktrace,
            bt: bt,
            cause_node: null,
        };
    }

    pub static fn fromCause(cause_node: *FailNode, fallback_bt: Backtrace): ContextFailure {
        return ContextFailure {
            tag: .ThatFailure,
            bt: fallback_bt,
            cause_node: cause_node,
        };
    }

    pub fn backtrace(*_): *const Backtrace {
        if (_.tag == .ThatFailure) {
            if (node := _.cause_node) {
                if (node_bt := node.backtrace()) {
                    return node_bt;
                }
            }
        }
        return &_.bt;
    }

    pub fn asCause(): (*const FailNode)? {
        if (_.tag == .ThatFailure) {
            if (node := _.cause_node) {
                return node;
            }
        }
        return null;
    }

    pub fn hasCause(): bool {
        return _.tag == .ThatFailure && _.cause_node != null;
    }

    pub fn clone(alloc: std.mem.Allocator): !ContextFailure {
        let bt_copy = try _.bt.clone(alloc);
        errdefer bt_copy.deinit(alloc);
        if (_.tag == .ThatFailure) {
            if (node := _.cause_node) {
                const cloned_node = try node.clone(alloc);
                return ContextFailure {
                    tag: .ThatFailure,
                    bt: bt_copy,
                    cause_node: cloned_node,
                };
            }
        }
        return ContextFailure {
            tag: .ThisBacktrace,
            bt: bt_copy,
            cause_node: null,
        };
    }

    pub fn formatDebugInto(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (_.tag == .ThisBacktrace) {
            try _.bt.formatInto(alloc, out);
            return;
        }
        if (node := _.cause_node) {
            try out.appendSlice(alloc, node.debug());
            if (!_.bt.isNone()) {
                try out.appendSlice(alloc, "\n\n");
                try _.bt.formatInto(alloc, out);
            }
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (node := _.cause_node) {
            node.destroy(alloc);
            _.cause_node = null;
        }
        _.bt.deinit(alloc);
    }
}

/// Generic `Context(D)` wrapping a displayable context value of type `D` around an optional failure.
/// Mirrors `failure::Context<D>`.
pub fn Context(comptime D: type): type {
    return struct {
        context_val: D,
        failure: ContextFailure,

        /// Creates a new `Context(D)` without an underlying error, capturing a `Backtrace`.
        pub static fn new(alloc: std.mem.Allocator, ctx: D): !@This() {
            const bt = try Backtrace.new(alloc);
            return @This() {
                context_val: ctx,
                failure: ContextFailure.fromBacktrace(bt),
            };
        }

        /// Creates a `Context(D)` wrapping an owned `FailNode` and fallback `Backtrace`.
        pub static fn withCauseNode(ctx: D, cause_node: *FailNode, fallback_bt: Backtrace): @This() {
            return @This() {
                context_val: ctx,
                failure: ContextFailure.fromCause(cause_node, fallback_bt),
            };
        }

        /// Returns a pointer to the contained context value.
        pub fn getContext(*_): *const D {
            return &_.context_val;
        }

        /// Returns the name of the underlying cause if present.
        pub fn name(): ([]const u8)? {
            if (c := _.failure.asCause()) {
                return c.name();
            }
            return null;
        }

        /// Returns the underlying cause `FailNode`, if any.
        pub fn cause(): (*const FailNode)? {
            return _.failure.asCause();
        }

        /// Returns the `Backtrace` associated with this context or its cause.
        pub fn backtrace(*_): *const Backtrace {
            return _.failure.backtrace();
        }

        /// Maps `Context(D)` to `Context(T)` by applying `op` to the context value,
        /// preserving the underlying failure / backtrace (moves ownership of `self.failure`).
        pub fn map(*_, comptime T: type, op: fn (D) T): Context(T) {
            const Out = Context(T);
            const mapped_val = op(_.context_val);
            const moved_failure = _.failure;
            _.failure = ContextFailure.fromBacktrace(Backtrace.none());
            return Out {
                context_val: mapped_val,
                failure: moved_failure,
            };
        }

        /// Releases the underlying failure/backtrace resources.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.failure.deinit(alloc);
        }
    };
}

/// String-backed `Context` (the most common `Context<String>` / `Context<&str>` case in failure).
/// Owns its UTF-8 context message and optional underlying failure chain.
pub struct StringContext {
    context_msg: []u8,
    failure: ContextFailure,

    /// Creates a standalone `StringContext` without an underlying error.
    pub static fn new(alloc: std.mem.Allocator, ctx_msg: []const u8): !StringContext {
        const dup = try unsafe { alloc.dupe(u8, ctx_msg) };
        errdefer { unsafe { alloc.free(dup); } }
        const bt = try Backtrace.new(alloc);
        return StringContext {
            context_msg: dup,
            failure: ContextFailure.fromBacktrace(bt),
        };
    }

    /// Creates a `StringContext` wrapping an owned cause `FailNode` and fallback `Backtrace`.
    pub static fn withCauseNode(
        alloc: std.mem.Allocator,
        ctx_msg: []const u8,
        cause_node: *FailNode,
        fallback_bt: Backtrace,
    ): !StringContext {
        const dup = try unsafe { alloc.dupe(u8, ctx_msg) };
        return StringContext {
            context_msg: dup,
            failure: ContextFailure.fromCause(cause_node, fallback_bt),
        };
    }

    /// Returns the human-readable context message.
    pub fn getContext(): []const u8 {
        return _.context_msg;
    }

    /// Maps the context message using an allocator-aware transform function.
    pub fn map(*_, alloc: std.mem.Allocator, op: fn (std.mem.Allocator, []const u8) anyerror![]u8): !StringContext {
        const new_msg = try op(alloc, _.context_msg);
        if (_.context_msg.len > 0) unsafe { alloc.free(_.context_msg); }
        _.context_msg = _.context_msg[0..0];
        const moved_failure = _.failure;
        _.failure = ContextFailure.fromBacktrace(Backtrace.none());
        return StringContext {
            context_msg: new_msg,
            failure: moved_failure,
        };
    }

    /// Returns the name of the underlying cause if present.
    pub fn name(): ([]const u8)? {
        if (c := _.failure.asCause()) {
            return c.name();
        }
        return null;
    }

    /// Returns the underlying cause `FailNode`, if any.
    pub fn cause(): (*const FailNode)? {
        return _.failure.asCause();
    }

    /// Returns true if this context wraps an underlying cause.
    pub fn hasCause(): bool {
        return _.failure.hasCause();
    }

    /// Returns the `Backtrace` carried by this context or its underlying error.
    pub fn backtrace(*_): *const Backtrace {
        return _.failure.backtrace();
    }

    /// Iterates over the underlying causes (excluding this context itself).
    pub fn iterCauses(): Causes {
        return Causes.init(_.cause());
    }

    /// Converts this `StringContext` into a heap-owned `FailNode` (cloning its message and cause).
    pub fn toFailNode(alloc: std.mem.Allocator): !*FailNode {
        const dbg = try _.formatDebug(alloc);
        defer { unsafe { alloc.free(dbg); } }
        const nm = _.name();

        if (c := _.failure.asCause()) {
            let cloned_cause = try c.clone(alloc);
            errdefer cloned_cause.destroy(alloc);
            let node = try FailNode.initWithCause(
                alloc,
                typeIdOf(StringContext),
                nm,
                _.context_msg,
                dbg,
                cloned_cause,
            );
            if (!_.failure.bt.isNone()) {
                node.setBacktrace(alloc, try _.failure.bt.clone(alloc));
            }
            return node;
        }
        let node = try FailNode.init(
            alloc,
            typeIdOf(StringContext),
            nm,
            _.context_msg,
            dbg,
        );
        if (!_.failure.bt.isNone()) {
            node.setBacktrace(alloc, try _.failure.bt.clone(alloc));
        }
        return node;
    }

    /// Display formatting prints only the user-facing context string.
    pub fn formatDisplay(alloc: std.mem.Allocator): ![]u8 {
        return try unsafe { alloc.dupe(u8, _.context_msg) };
    }

    /// Debug formatting prints the underlying failure/backtrace followed by `\n\n` and the context.
    pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try _.failure.formatDebugInto(alloc, &out);
        try out.appendSlice(alloc, "\n\n");
        try out.appendSlice(alloc, _.context_msg);
        return try out.toOwnedSlice(alloc);
    }

    /// Formats the user-facing context into a `BufWriter`.
    pub fn formatToBuf(writer: *BufWriter) {
        writer.writeStr(_.context_msg);
    }

    pub fn clone(alloc: std.mem.Allocator): !StringContext {
        const msg_copy = try unsafe { alloc.dupe(u8, _.context_msg) };
        errdefer { unsafe { alloc.free(msg_copy); } }
        const fail_copy = try _.failure.clone(alloc);
        return StringContext {
            context_msg: msg_copy,
            failure: fail_copy,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.context_msg.len > 0) unsafe { alloc.free(_.context_msg); }
        _.context_msg = _.context_msg[0..0];
        _.failure.deinit(alloc);
    }
}
