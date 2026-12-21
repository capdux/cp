// failure/src/small_error.cp — Compact single-word `SmallError` mirroring small_error.rs & error_impl_small.rs
const std = @import("std");
import { BufWriter } from "cap:fmt";
import { Backtrace } from "./backtrace.cp";
import { FailNode, typeIdOf, typeIdOfName } from "./fail.cp";
import { Causes } from "./causes.cp";
import { Compat } from "./compat.cp";
import { StringContext } from "./context.cp";

/// Single heap-allocated inner block storing backtrace, type tag, and failure node pointer.
/// `SmallError` itself holds only a single pointer (`*SmallErrorInner`), guaranteeing one-word size.
pub struct SmallErrorInner {
    bt: Backtrace,
    type_tag: u64,
    failure_node: *FailNode,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.failure_node.destroy(alloc);
        _.bt.deinit(alloc);
    }
}

/// Compact one-word `SmallError` mirroring `failure`'s `small-error` feature (`small_error.rs`).
/// `SmallError` occupies exactly `@sizeOf(usize)` bytes on the stack, minimizing `Result<T, SmallError>` size.
pub struct SmallError {
    inner: *SmallErrorInner,

    /// Returns true if `SmallError` fits in a single machine word (`@sizeOf(SmallError) == @sizeOf(usize)`).
    pub static fn isOneWord(): bool {
        return @sizeOf(SmallError) == @sizeOf(usize);
    }

    /// Constructs a `SmallError` taking ownership of `node`.
    pub static fn fromFailNode(alloc: std.mem.Allocator, node: *FailNode): !SmallError {
        let inner_ptr = try unsafe { alloc.create(SmallErrorInner) };
        errdefer { unsafe { alloc.destroy(inner_ptr); } }

        let bt = Backtrace.none();
        if (node.backtrace() == null) {
            bt = try Backtrace.new(alloc);
        }

        inner_ptr.* = SmallErrorInner {
            bt: bt,
            type_tag: node.typeId(),
            failure_node: node,
        };
        return SmallError { inner: inner_ptr };
    }

    /// Constructs a `SmallError` from a display message and optional name.
    pub static fn fromMessage(
        alloc: std.mem.Allocator,
        msg: []const u8,
        name_opt: ([]const u8)?,
    ): !SmallError {
        const tid = if (nm := name_opt) typeIdOfName(nm) else typeIdOf(SmallError);
        let node = try FailNode.init(alloc, tid, name_opt, msg, msg);
        errdefer node.destroy(alloc);
        return try SmallError.fromFailNode(alloc, node);
    }

    /// Constructs a `SmallError` from a typed payload `T`.
    pub static fn fromTyped(
        comptime T: type,
        alloc: std.mem.Allocator,
        value: T,
        name_opt: ([]const u8)?,
        display_msg: []const u8,
        debug_msg: []const u8,
    ): !SmallError {
        let node = try FailNode.initTyped(T, alloc, value, name_opt, display_msg, debug_msg);
        errdefer node.destroy(alloc);
        return try SmallError.fromFailNode(alloc, node);
    }

    /// Returns a read-only reference to the underlying `FailNode`.
    pub fn asFail(): *const FailNode {
        return _.inner.failure_node;
    }

    /// Returns a reference to the underlying cause (`SmallError::cause`).
    pub fn cause(): *const FailNode {
        return _.inner.failure_node;
    }

    /// Returns the optional name of the underlying failure.
    pub fn name(): ([]const u8)? {
        return _.inner.failure_node.name();
    }

    /// Returns the stored type tag for fast identity checks.
    pub fn typeTag(): u64 {
        return _.inner.type_tag;
    }

    /// Returns the `Backtrace` for this `SmallError`.
    pub fn backtrace(*_): *const Backtrace {
        if (inner_bt := _.inner.failure_node.backtrace()) {
            return inner_bt;
        }
        return &_.inner.bt;
    }

    /// Wraps this `SmallError` in a `StringContext`.
    pub fn context(alloc: std.mem.Allocator, ctx_msg: []const u8): !StringContext {
        let cause_copy = try _.inner.failure_node.clone(alloc);
        errdefer cause_copy.destroy(alloc);
        const bt_copy = try _.inner.bt.clone(alloc);
        return try StringContext.withCauseNode(alloc, ctx_msg, cause_copy, bt_copy);
    }

    /// Wraps this `SmallError` in a `Compat(SmallError)`.
    pub fn compat(): Compat(SmallError) {
        return Compat(SmallError).new(_);
    }

    /// Returns the root cause of this `SmallError`.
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

    /// Iterates over causes (excluding the outermost failure).
    pub fn iterCauses(): Causes {
        return Causes.init(_.asFail().cause());
    }

    /// Iterates over the full chain starting at `asFail()`.
    pub fn iterChain(): Causes {
        return Causes.init(_.asFail());
    }

    /// Deprecated alias for `iterChain()`.
    pub fn causes(): Causes {
        return _.iterChain();
    }

    /// Attempts to downcast to concrete type `T` by value copy.
    pub fn downcastRef(comptime T: type): T? {
        return _.inner.failure_node.downcastRef(T);
    }

    /// Updates the stored typed payload `T` in-place if the type matches.
    pub fn downcastUpdate(*_, comptime T: type, value: T): bool {
        return _.inner.failure_node.updateTyped(T, value);
    }

    /// Attempts to downcast by value, freeing `SmallError` on match.
    pub fn downcast(*_, comptime T: type, alloc: std.mem.Allocator): T? {
        if (val := _.inner.failure_node.downcastRef(T)) {
            _.deinit(alloc);
            return val;
        }
        return null;
    }

    /// Returns the outermost display message.
    pub fn display(): []const u8 {
        return _.inner.failure_node.display();
    }

    /// Allocates and returns the Display string.
    pub fn formatDisplay(alloc: std.mem.Allocator): ![]u8 {
        return try unsafe { alloc.dupe(u8, _.inner.failure_node.display()) };
    }

    /// Allocates and returns the Debug string (with backtrace if present).
    pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, _.inner.failure_node.debug());
        if (!_.inner.bt.isNone()) {
            try out.appendSlice(alloc, "\n\n");
            try _.inner.bt.formatInto(alloc, &out);
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Formats the display string into a `BufWriter`.
    pub fn formatToBuf(writer: *BufWriter) {
        writer.writeStr(_.inner.failure_node.display());
    }

    pub fn clone(alloc: std.mem.Allocator): !SmallError {
        let cloned_node = try _.inner.failure_node.clone(alloc);
        errdefer cloned_node.destroy(alloc);
        return try SmallError.fromFailNode(alloc, cloned_node);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
        unsafe { alloc.destroy(_.inner); }
    }
}
