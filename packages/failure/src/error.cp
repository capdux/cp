// failure/src/error.cp — Boxed/erased `Error` type mirroring crates.io/failure@0.1.8 src/error/
const std = @import("std");
import { BufWriter } from "cap:fmt";
import { Backtrace } from "./backtrace.cp";
import { FailNode, BoxStd, AsFail, typeIdOf, typeIdOfName } from "./fail.cp";
import { Causes, formatCauseChain } from "./causes.cp";
import { Compat } from "./compat.cp";
import { StringContext } from "./context.cp";

/// Internal boxed representation mirroring `error_impl::ErrorImpl`.
pub struct ErrorImpl {
    failure_node: *FailNode,
    bt: Backtrace,

    pub static fn fromFailNode(alloc: std.mem.Allocator, node: *FailNode): !ErrorImpl {
        let bt = Backtrace.none();
        if (node.backtrace() == null) {
            bt = try Backtrace.new(alloc);
        }
        return ErrorImpl {
            failure_node: node,
            bt: bt,
        };
    }

    pub fn failure(): *const FailNode {
        return _.failure_node;
    }

    pub fn failureMut(*_): *FailNode {
        return _.failure_node;
    }

    pub fn backtrace(*_): *const Backtrace {
        return &_.bt;
    }

    pub fn clone(alloc: std.mem.Allocator): !ErrorImpl {
        let node_copy = try _.failure_node.clone(alloc);
        errdefer node_copy.destroy(alloc);
        const bt_copy = try _.bt.clone(alloc);
        return ErrorImpl {
            failure_node: node_copy,
            bt: bt_copy,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.failure_node.destroy(alloc);
        _.bt.deinit(alloc);
    }
}

/// The `Error` type, which can contain any `Fail` value, carry a `Backtrace`,
/// walk a cause chain, wrap context, convert to `Compat`, and downcast to concrete types.
pub struct Error {
    imp: ErrorImpl,

    /// Constructs an `Error` taking ownership of a heap-allocated `FailNode`.
    pub static fn fromFailNode(alloc: std.mem.Allocator, node: *FailNode): !Error {
        return Error {
            imp: try ErrorImpl.fromFailNode(alloc, node),
        };
    }

    /// Constructs an `Error` from a plain display message and optional type name.
    pub static fn fromMessage(
        alloc: std.mem.Allocator,
        msg: []const u8,
        name_opt: ([]const u8)?,
    ): !Error {
        const tid = if (nm := name_opt) typeIdOfName(nm) else typeIdOf(Error);
        let node = try FailNode.init(alloc, tid, name_opt, msg, msg);
        errdefer node.destroy(alloc);
        return try Error.fromFailNode(alloc, node);
    }

    /// Constructs an `Error` from a concrete typed value `T` (enabling `downcastRef<T>` / `downcast<T>`).
    pub static fn fromTyped(
        comptime T: type,
        alloc: std.mem.Allocator,
        value: T,
        name_opt: ([]const u8)?,
        display_msg: []const u8,
        debug_msg: []const u8,
    ): !Error {
        let node = try FailNode.initTyped(T, alloc, value, name_opt, display_msg, debug_msg);
        errdefer node.destroy(alloc);
        return try Error.fromFailNode(alloc, node);
    }

    /// Constructs an `Error` from a `BoxStd` (mirrors `Error::from_boxed_compat`).
    pub static fn fromBoxedCompat(alloc: std.mem.Allocator, boxed: BoxStd): !Error {
        let node = try boxed.toFailNode(alloc);
        errdefer node.destroy(alloc);
        return try Error.fromFailNode(alloc, node);
    }

    /// Constructs an `Error` from a standard error message/description (mirrors `From<StdError>`).
    pub static fn fromStd(
        alloc: std.mem.Allocator,
        description: []const u8,
        source_name: []const u8,
    ): !Error {
        let boxed = try BoxStd.init(alloc, description, description, source_name);
        defer boxed.deinit(alloc);
        return try Error.fromBoxedCompat(alloc, boxed);
    }

    /// Constructs an `Error` from a `StringContext` (cloning its cause chain).
    pub static fn fromContext(alloc: std.mem.Allocator, ctx: *const StringContext): !Error {
        let node = try ctx.toFailNode(alloc);
        errdefer node.destroy(alloc);
        return try Error.fromFailNode(alloc, node);
    }

    /// Returns a read-only reference to the underlying `FailNode`.
    pub fn asFail(): *const FailNode {
        return _.imp.failure();
    }

    /// Returns an `AsFail` view over this error.
    pub fn toAsFail(): AsFail {
        return AsFail.fromNode(_.asFail());
    }

    /// Returns the name of the underlying failure, if any.
    pub fn name(): ([]const u8)? {
        return _.asFail().name();
    }

    /// Deprecated alias for `asFail()`.
    pub fn cause(): *const FailNode {
        return _.asFail();
    }

    /// Returns the `Backtrace` for this `Error`:
    /// prefers the underlying failure's own backtrace if present, otherwise the backtrace
    /// captured when this `Error` was constructed.
    pub fn backtrace(*_): *const Backtrace {
        if (inner_bt := _.imp.failure_node.backtrace()) {
            return inner_bt;
        }
        return _.imp.backtrace();
    }

    /// Wraps this `Error` in a `StringContext` carrying `ctx_msg` (cloning the cause chain).
    pub fn context(*_, alloc: std.mem.Allocator, ctx_msg: []const u8): !StringContext {
        let cause_copy = try _.imp.failure().clone(alloc);
        errdefer cause_copy.destroy(alloc);
        const bt_copy = try _.imp.backtrace().clone(alloc);
        return try StringContext.withCauseNode(alloc, ctx_msg, cause_copy, bt_copy);
    }

    /// Wraps this `Error` in a new `Error` with an additional context layer on top of its cause chain.
    pub fn withContext(*_, alloc: std.mem.Allocator, ctx_msg: []const u8): !Error {
        let ctx = try _.context(alloc, ctx_msg);
        defer ctx.deinit(alloc);
        return try Error.fromContext(alloc, &ctx);
    }

    /// Wraps this `Error` in a `Compat(Error)` compatibility wrapper (by value).
    pub fn compat(): Compat(Error) {
        return Compat(Error).new(_);
    }

    /// Returns the root cause of this error (the deepest node in the cause chain).
    pub fn findRootCause(): *const FailNode {
        let cur = _.asFail();
        while (c := cur.cause()) {
            cur = c;
        }
        return cur;
    }

    /// Deprecated alias for `findRootCause()`.
    pub fn rootCause(): *const FailNode {
        return _.findRootCause();
    }

    /// Iterates over the causes of this error (starting at `asFail().cause()`, excluding outer fail).
    pub fn iterCauses(): Causes {
        return Causes.init(_.asFail().cause());
    }

    /// Iterates over the full chain starting at `asFail()` down to the root cause.
    pub fn iterChain(): Causes {
        return Causes.init(_.asFail());
    }

    /// Deprecated alias for `iterChain()`.
    pub fn causes(): Causes {
        return _.iterChain();
    }

    /// Returns true if the underlying failure holds a concrete payload of type `T`.
    pub fn isType(comptime T: type): bool {
        return _.imp.failure().isType(T);
    }

    /// Attempts to downcast this `Error` to concrete type `T` by value copy.
    pub fn downcastRef(comptime T: type): T? {
        return _.imp.failure().downcastRef(T);
    }

    /// Attempts to update the concrete typed payload `T` in-place.
    pub fn downcastUpdate(*_, comptime T: type, value: T): bool {
        return _.imp.failureMut().updateTyped(T, value);
    }

    /// Attempts to downcast by value: if the underlying failure is of type `T`,
    /// extracts `T` and frees this `Error`; otherwise returns `null` leaving `self` intact.
    pub fn downcast(*_, comptime T: type, alloc: std.mem.Allocator): T? {
        if (val := _.imp.failure().downcastRef(T)) {
            _.deinit(alloc);
            return val;
        }
        return null;
    }

    /// Returns the display string slice of the outermost failure.
    pub fn display(): []const u8 {
        return _.imp.failure().display();
    }

    /// Allocates and returns the Display representation of this `Error`.
    pub fn formatDisplay(alloc: std.mem.Allocator): ![]u8 {
        return try unsafe { alloc.dupe(u8, _.imp.failure().display()) };
    }

    /// Allocates and returns the Debug representation of this `Error`
    /// (appending `\n\n<backtrace>` if a backtrace was captured).
    pub fn formatDebug(*_, alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, _.imp.failure().debug());
        const bt = _.imp.backtrace();
        if (!bt.isNone()) {
            try out.appendSlice(alloc, "\n\n");
            try bt.formatInto(alloc, &out);
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Allocates and returns the multi-line cause chain string.
    pub fn formatChain(alloc: std.mem.Allocator): ![]u8 {
        return try formatCauseChain(alloc, _.asFail());
    }

    /// Formats the display string into a zero-heap `BufWriter`.
    pub fn formatToBuf(writer: *BufWriter) {
        writer.writeStr(_.imp.failure().display());
    }

    pub fn clone(alloc: std.mem.Allocator): !Error {
        return Error {
            imp: try _.imp.clone(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.imp.deinit(alloc);
    }
}

/// Alias for `Error` for ergonomic cross-module imports.
pub type FailureError = Error;
