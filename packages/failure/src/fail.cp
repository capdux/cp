// failure/src/fail.cp — Fail contract, FailNode representation, TypeId, AsFail, and BoxStd
// Mirrors crates.io/failure@0.1.8 src/lib.rs, src/as_fail.rs, and src/box_std.rs.
const std = @import("std");
import { BufWriter } from "cap:fmt";
import { Backtrace } from "./backtrace.cp";

/// Computes a deterministic 64-bit FNV-1a type identifier from a type name string.
pub fn typeIdOfName(type_name: []const u8): u64 {
    let hash: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < type_name.len) : (i += 1) {
        hash = hash ^ (type_name[i] as u64);
        hash = hash *% 0x100000001b3;
    }
    return hash;
}

/// Computes a deterministic 64-bit type identifier for any compile-time type `T`.
pub fn typeIdOf(comptime T: type): u64 {
    return typeIdOfName(@typeName(T));
}

/// Core `Fail` behavior contract in CP.
/// Implementors provide display/debug formatting, optional type name, optional cause, and optional backtrace.
pub trait Fail {
    fn name(): ([]const u8)?;
    fn display(): []const u8;
    fn debug(): []const u8;
    fn cause(): (*const FailNode)?;
    fn backtrace(): (*const Backtrace)?;
}

/// Concrete heap-owned failure node forming the backbone of `Error`, `SmallError`, `Context`,
/// `Causes`, and `AsFail`. Supports cause chaining, optional backtraces, and type-safe downcasting
/// without `anyopaque`.
pub struct FailNode {
    type_id: u64,
    type_name: []u8,
    has_name: bool,
    display_msg: []u8,
    debug_msg: []u8,
    cause_node: (*FailNode)?,
    bt: Backtrace,
    has_bt: bool,
    payload: []u8,

    /// Creates a leaf `FailNode` with display and debug messages and optional name.
    pub static fn init(
        alloc: std.mem.Allocator,
        type_id: u64,
        name_opt: ([]const u8)?,
        display_msg: []const u8,
        debug_msg: []const u8,
    ): !*FailNode {
        let node = try unsafe { alloc.create(FailNode) };
        errdefer { unsafe { alloc.destroy(node); } }

        const disp_dup = try unsafe { alloc.dupe(u8, display_msg) };
        errdefer { unsafe { alloc.free(disp_dup); } }
        const dbg_dup = try unsafe { alloc.dupe(u8, debug_msg) };
        errdefer { unsafe { alloc.free(dbg_dup); } }

        let name_dup: []u8 = try unsafe { alloc.alloc(u8, 0) };
        let has_name = false;
        if (nm := name_opt) {
            name_dup = try unsafe { alloc.dupe(u8, nm) };
            has_name = true;
        }
        const empty_payload: []u8 = try unsafe { alloc.alloc(u8, 0) };

        node.* = FailNode {
            type_id: type_id,
            type_name: name_dup,
            has_name: has_name,
            display_msg: disp_dup,
            debug_msg: dbg_dup,
            cause_node: null,
            bt: Backtrace.none(),
            has_bt: false,
            payload: empty_payload,
        };
        return node;
    }

    /// Creates a `FailNode` wrapping an underlying cause `FailNode` (taking ownership of `cause_ptr`).
    pub static fn initWithCause(
        alloc: std.mem.Allocator,
        type_id: u64,
        name_opt: ([]const u8)?,
        display_msg: []const u8,
        debug_msg: []const u8,
        cause_ptr: *FailNode,
    ): !*FailNode {
        let node = try FailNode.init(alloc, type_id, name_opt, display_msg, debug_msg);
        node.cause_node = cause_ptr;
        return node;
    }

    /// Creates a `FailNode` that stores a typed value payload for `downcastRef<T>` / `downcast<T>`.
    pub static fn initTyped(
        comptime T: type,
        alloc: std.mem.Allocator,
        value: T,
        name_opt: ([]const u8)?,
        display_msg: []const u8,
        debug_msg: []const u8,
    ): !*FailNode {
        let node = try FailNode.init(alloc, typeIdOf(T), name_opt, display_msg, debug_msg);
        errdefer node.destroy(alloc);
        const raw_bytes = std.mem.asBytes(&value);
        if (raw_bytes.len > 0) {
            node.payload = try unsafe { alloc.dupe(u8, raw_bytes) };
        }
        return node;
    }

    /// Attaches a `Backtrace` directly to this failure node (taking ownership).
    pub fn setBacktrace(*_, alloc: std.mem.Allocator, bt: Backtrace) {
        if (_.has_bt) {
            _.bt.deinit(alloc);
        }
        _.bt = bt;
        _.has_bt = !_.bt.isNone();
    }

    /// Attaches an underlying cause node (taking ownership).
    pub fn setCause(*_, alloc: std.mem.Allocator, cause_ptr: *FailNode) {
        if (prev := _.cause_node) {
            prev.destroy(alloc);
        }
        _.cause_node = cause_ptr;
    }

    /// Returns the optional name of this failure (typically its type name).
    pub fn name(): ([]const u8)? {
        if (!_.has_name) return null;
        return _.type_name;
    }

    /// Returns the deterministic 64-bit type ID for downcasting.
    pub fn typeId(): u64 {
        return _.type_id;
    }

    /// Returns the user-facing display string.
    pub fn display(): []const u8 {
        return _.display_msg;
    }

    /// Returns the developer-facing debug string.
    pub fn debug(): []const u8 {
        return _.debug_msg;
    }

    /// Returns a read-only pointer to the underlying cause, if any.
    pub fn cause(): (*const FailNode)? {
        if (c := _.cause_node) {
            return c;
        }
        return null;
    }

    /// Returns a mutable pointer to the underlying cause, if any.
    pub fn causeMut(*_): (*FailNode)? {
        return _.cause_node;
    }

    /// Returns a read-only pointer to the carried `Backtrace`, if this node carries one.
    pub fn backtrace(*_): (*const Backtrace)? {
        if (!_.has_bt) return null;
        return &_.bt;
    }

    /// Returns true if this node holds a payload of concrete type `T`.
    pub fn isType(comptime T: type): bool {
        return _.type_id == typeIdOf(T) && _.payload.len == @sizeOf(T);
    }

    /// Attempts to downcast this failure to a value of concrete type `T`.
    pub fn downcastRef(comptime T: type): T? {
        if (!_.isType(T)) return null;
        if (@sizeOf(T) == 0) {
            return std.mem.zeroes(T);
        }
        return std.mem.bytesToValue(T, _.payload[0..@sizeOf(T)]);
    }

    /// Updates the stored typed payload in-place if this failure matches type `T`.
    /// Returns true if the type matched and the payload was updated.
    pub fn updateTyped(*_, comptime T: type, value: T): bool {
        if (!_.isType(T)) return false;
        const raw = std.mem.asBytes(&value);
        if (raw.len > 0) {
            @memcpy(_.payload[0..raw.len], raw);
        }
        return true;
    }

    /// Returns the raw payload byte slice (empty if no typed payload was stored).
    pub fn payloadBytes(): []const u8 {
        return _.payload;
    }

    /// Walks the cause chain and returns the deepest root cause (never null).
    pub fn findRootCause(*_): *const FailNode {
        let cur: *const FailNode = _;
        while (next_c := cur.cause()) {
            cur = next_c;
        }
        return cur;
    }

    /// Deprecated alias for `findRootCause()`.
    pub fn rootCause(*_): *const FailNode {
        return _.findRootCause();
    }

    /// Formats the display string into `writer`.
    pub fn formatDisplayToBuf(writer: *BufWriter) {
        writer.writeStr(_.display_msg);
    }

    /// Formats the debug string into `writer`.
    pub fn formatDebugToBuf(writer: *BufWriter) {
        writer.writeStr(_.debug_msg);
    }

    /// Deep-clones this `FailNode` and its entire cause chain.
    pub fn clone(alloc: std.mem.Allocator): !*FailNode {
        const name_opt: ([]const u8)? = if (_.has_name) _.type_name else null;
        let copy = try FailNode.init(alloc, _.type_id, name_opt, _.display_msg, _.debug_msg);
        errdefer copy.destroy(alloc);

        if (_.payload.len > 0) {
            copy.payload = try unsafe { alloc.dupe(u8, _.payload) };
        }
        if (_.has_bt) {
            copy.bt = try _.bt.clone(alloc);
            copy.has_bt = !copy.bt.isNone();
        }
        if (c := _.cause_node) {
            copy.cause_node = try c.clone(alloc);
        }
        return copy;
    }

    /// Frees internal buffers and recursively destroys the cause chain, then frees `self`.
    pub fn destroy(*_, alloc: std.mem.Allocator) {
        if (c := _.cause_node) {
            c.destroy(alloc);
            _.cause_node = null;
        }
        if (_.has_bt) {
            _.bt.deinit(alloc);
            _.has_bt = false;
        }
        if (_.display_msg.len > 0) unsafe { alloc.free(_.display_msg); }
        if (_.debug_msg.len > 0) unsafe { alloc.free(_.debug_msg); }
        if (_.has_name && _.type_name.len > 0) unsafe { alloc.free(_.type_name); }
        if (_.payload.len > 0) unsafe { alloc.free(_.payload); }
        unsafe { alloc.destroy(_); }
    }
}

/// Wrapper for standard/foreign errors mirroring `failure::box_std::BoxStd`.
pub struct BoxStd {
    description_msg: []u8,
    debug_msg: []u8,
    source_name: []u8,

    pub static fn init(
        alloc: std.mem.Allocator,
        description: []const u8,
        debug_repr: []const u8,
        source_name: []const u8,
    ): !BoxStd {
        const d1 = try unsafe { alloc.dupe(u8, description) };
        errdefer { unsafe { alloc.free(d1); } }
        const d2 = try unsafe { alloc.dupe(u8, debug_repr) };
        errdefer { unsafe { alloc.free(d2); } }
        const d3 = try unsafe { alloc.dupe(u8, source_name) };
        return BoxStd {
            description_msg: d1,
            debug_msg: d2,
            source_name: d3,
        };
    }

    pub static fn fromMessage(alloc: std.mem.Allocator, msg: []const u8): !BoxStd {
        return try BoxStd.init(alloc, msg, msg, "std::error::Error");
    }

    pub fn display(): []const u8 {
        return _.description_msg;
    }

    pub fn debug(): []const u8 {
        return _.debug_msg;
    }

    pub fn name(): []const u8 {
        return _.source_name;
    }

    pub fn toFailNode(alloc: std.mem.Allocator): !*FailNode {
        const nm: ([]const u8)? = if (_.source_name.len > 0) _.source_name else null;
        return try FailNode.init(alloc, typeIdOf(BoxStd), nm, _.description_msg, _.debug_msg);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.description_msg.len > 0) unsafe { alloc.free(_.description_msg); }
        if (_.debug_msg.len > 0) unsafe { alloc.free(_.debug_msg); }
        if (_.source_name.len > 0) unsafe { alloc.free(_.source_name); }
        _.description_msg = _.description_msg[0..0];
        _.debug_msg = _.debug_msg[0..0];
        _.source_name = _.source_name[0..0];
    }
}

/// Trait-like view wrapper mirroring `failure::AsFail`.
pub struct AsFail {
    node: *const FailNode,

    pub static fn fromNode(node: *const FailNode): AsFail {
        return AsFail { node: node };
    }

    pub fn asFail(): *const FailNode {
        return _.node;
    }

    pub fn name(): ([]const u8)? {
        return _.node.name();
    }

    pub fn display(): []const u8 {
        return _.node.display();
    }

    pub fn findRootCause(): *const FailNode {
        let cur = _.node;
        while (c := cur.cause()) {
            cur = c;
        }
        return cur;
    }
}
