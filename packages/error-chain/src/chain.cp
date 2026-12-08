// error-chain/src/chain.cp — ChainError, DisplayChain, ChainResult, bail, ensure
const std = @import("std");
import { Backtrace, InternalBacktrace } from "./backtrace.cp";
import { ErrorKind, ErrorKindTag } from "./kind.cp";
import { ErrorNode, State, Iter } from "./state.cp";

pub const ChainRuntimeError = error {
    Bailed,
    EnsureFailed,
    UnwrapOnErr,
    UnknownVariant,
    DuplicateVariant,
    OutOfMemory,
};

/// Main chained error type implementing the full `ChainedError` contract.
pub struct ChainError {
    root: *ErrorNode,

    /// Construct an error from an `ErrorKind` and capture a backtrace if enabled.
    pub static fn fromKind(alloc: std.mem.Allocator, k: ErrorKind): !ChainError {
        const state = try State.defaultState(alloc);
        const node = try ErrorNode.create(alloc, k, state);
        return ChainError { root: node };
    }

    /// Construct an `ErrorKind::Msg` error from a string message.
    pub static fn fromMsg(alloc: std.mem.Allocator, msg: []const u8): !ChainError {
        const k = try ErrorKind.msg(alloc, msg);
        return ChainError.fromKind(alloc, k);
    }

    /// Construct a foreign-linked error.
    pub static fn fromForeign(
        alloc: std.mem.Allocator,
        link_name: []const u8,
        source_type: []const u8,
        message: []const u8,
        errno_code: i32?,
    ): !ChainError {
        const k = try ErrorKind.fromForeign(alloc, link_name, source_type, message, errno_code);
        return ChainError.fromKind(alloc, k);
    }

    /// Construct a custom variant error.
    pub static fn fromCustom(
        alloc: std.mem.Allocator,
        variant_name: []const u8,
        description_str: []const u8,
        display_str: []const u8,
        code: u32,
    ): !ChainError {
        const k = try ErrorKind.customVariant(alloc, variant_name, description_str, display_str, code);
        return ChainError.fromKind(alloc, k);
    }

    /// Construct a chained error wrapping an existing `ChainError` with a new outer `ErrorKind`.
    pub static fn withChain(alloc: std.mem.Allocator, inner: ChainError, outer_kind: ErrorKind): !ChainError {
        const state = try State.withNext(alloc, inner.root);
        const node = try ErrorNode.create(alloc, outer_kind, state);
        return ChainError { root: node };
    }

    /// Construct a chained error wrapping `inner` with an outer message.
    pub static fn withChainMsg(alloc: std.mem.Allocator, inner: ChainError, msg: []const u8): !ChainError {
        const outer_kind = try ErrorKind.msg(alloc, msg);
        return ChainError.withChain(alloc, inner, outer_kind);
    }

    /// Extend this error chain in-place with a new outer `ErrorKind`.
    pub fn chainErr(*_, alloc: std.mem.Allocator, outer_kind: ErrorKind): !void {
        const state = try State.withNext(alloc, _.root);
        const new_root = try ErrorNode.create(alloc, outer_kind, state);
        _.root = new_root;
    }

    /// Extend this error chain in-place with a new outer message.
    pub fn chainMsg(*_, alloc: std.mem.Allocator, msg: []const u8): !void {
        const outer_kind = try ErrorKind.msg(alloc, msg);
        try _.chainErr(alloc, outer_kind);
    }

    /// Extend this error chain in-place with a linked sub-chain wrapper.
    pub fn chainLinked(*_, alloc: std.mem.Allocator, link_name: []const u8, desc: []const u8): !void {
        const outer_kind = try ErrorKind.linked(alloc, link_name, desc);
        try _.chainErr(alloc, outer_kind);
    }

    pub fn kind(*_): *const ErrorKind {
        return &_.root.kind;
    }

    pub fn description(): []const u8 {
        return _.root.description();
    }

    pub fn displayText(): []const u8 {
        return _.root.displayText();
    }

    pub fn cause(): (*const ErrorNode)? {
        return _.root.cause();
    }

    pub fn source(): (*const ErrorNode)? {
        return _.root.cause();
    }

    pub fn iter(): Iter {
        return Iter.new(_.root);
    }

    pub fn backtrace(*_, alloc: std.mem.Allocator): !(*const Backtrace)? {
        return _.root.state.backtrace(alloc);
    }

    pub fn attachBacktrace(*_, alloc: std.mem.Allocator, bt: Backtrace) {
        _.root.state.internal_backtrace.deinit(alloc);
        _.root.state.internal_backtrace = InternalBacktrace.fromBacktrace(bt);
    }

    pub fn chainLen(): usize {
        let it = _.iter();
        return it.count();
    }

    pub fn rootCause(): *const ErrorNode {
        let it = _.iter();
        return it.last() orelse _.root;
    }

    pub fn containsMessage(needle: []const u8): bool {
        let it = _.iter();
        while (node := it.next()) {
            if (std.mem.indexOf(u8, node.displayText(), needle) != null) {
                return true;
            }
        }
        return false;
    }

    pub fn hasKindTag(tag: ErrorKindTag): bool {
        let it = _.iter();
        while (node := it.next()) {
            if (node.kind.tag == tag) return true;
        }
        return false;
    }

    pub fn displayChain(*_): DisplayChain {
        return DisplayChain { err_ptr: _ };
    }

    pub fn formatChainAlloc(*_, alloc: std.mem.Allocator): ![]u8 {
        let dc = _.displayChain();
        return dc.formatAlloc(alloc);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.root.destroy(alloc);
    }
}

/// Formatter object mirroring `error_chain::DisplayChain`.
pub struct DisplayChain {
    err_ptr: *ChainError,

    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.appendSlice(alloc, "Error: ");
        try out.appendSlice(alloc, _.err_ptr.displayText());
        try out.append(alloc, '\n');

        let it = _.err_ptr.iter();
        * = it.next(); // skip top-level error already printed
        while (cause_node := it.next()) {
            try out.appendSlice(alloc, "Caused by: ");
            try out.appendSlice(alloc, cause_node.displayText());
            try out.append(alloc, '\n');
        }

        if (bt_ptr := try _.err_ptr.backtrace(alloc)) {
            try bt_ptr.formatInto(alloc, out);
        }
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try _.writeTo(alloc, &out);
        return out.toOwnedSlice(alloc);
    }

    /// Format the full error chain onto a single compact line separated by `": "`.
    pub fn formatCompactAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        let it = _.err_ptr.iter();
        let first = true;
        while (node := it.next()) {
            if (!first) try out.appendSlice(alloc, ": ");
            try out.appendSlice(alloc, node.displayText());
            first = false;
        }
        return out.toOwnedSlice(alloc);
    }
}

/// Result container with ergonomic `chainErr` / `chainMsg` extension methods
/// (mirroring `error_chain`'s `ResultExt` trait).
pub struct ChainResult<T> {
    ok_val: T?,
    err_val: ChainError?,

    pub static fn ok(val: T): ChainResult<T> {
        return ChainResult<T> { ok_val: val, err_val: null };
    }

    pub static fn err(e: ChainError): ChainResult<T> {
        return ChainResult<T> { ok_val: null, err_val: e };
    }

    pub static fn errMsg(alloc: std.mem.Allocator, msg: []const u8): !ChainResult<T> {
        return ChainResult<T>.err(try ChainError.fromMsg(alloc, msg));
    }

    pub static fn bail(alloc: std.mem.Allocator, msg: []const u8): !ChainResult<T> {
        return ChainResult<T>.err(try ChainError.fromMsg(alloc, msg));
    }

    pub fn isOk(): bool { return _.ok_val != null; }
    pub fn isErr(): bool { return _.err_val != null; }

    pub fn unwrap(): !T {
        if (v := _.ok_val) return v;
        return ChainRuntimeError.UnwrapOnErr;
    }

    pub fn unwrapOr(default_val: T): T {
        if (v := _.ok_val) return v;
        return default_val;
    }

    /// Mirror of `ResultExt::chain_err` — wraps the inner error if `Err`, leaves `Ok` untouched.
    pub fn chainMsg(*_, alloc: std.mem.Allocator, msg: []const u8): !void {
        if (_.err_val != null) {
            try _.err_val.?.chainMsg(alloc, msg);
        }
    }

    pub fn chainKind(*_, alloc: std.mem.Allocator, outer_kind: ErrorKind): !void {
        if (_.err_val != null) {
            try _.err_val.?.chainErr(alloc, outer_kind);
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.err_val != null) {
            _.err_val.?.deinit(alloc);
            _.err_val = null;
        }
    }
}

/// Functional equivalent of `bail!("...")` returning a `ChainError`.
pub fn bailErr(alloc: std.mem.Allocator, msg: []const u8): !ChainError {
    return ChainError.fromMsg(alloc, msg);
}

/// Functional equivalent of `bail!(kind)` returning a `ChainError`.
pub fn bailKind(alloc: std.mem.Allocator, kind: ErrorKind): !ChainError {
    return ChainError.fromKind(alloc, kind);
}

/// Functional equivalent of `ensure!(cond, "...")` returning `null` if `cond` holds,
/// or a `ChainError` otherwise.
pub fn ensure(alloc: std.mem.Allocator, cond: bool, msg: []const u8): !ChainError? {
    if (cond) return null;
    return try ChainError.fromMsg(alloc, msg);
}

/// Functional equivalent of `ensure!(cond, kind)` returning `null` if `cond` holds,
/// or a `ChainError` constructed from `kind` otherwise.
pub fn ensureKind(alloc: std.mem.Allocator, cond: bool, kind: *const ErrorKind): !ChainError? {
    if (cond) return null;
    const cloned = try kind.clone(alloc);
    return try ChainError.fromKind(alloc, cloned);
}
