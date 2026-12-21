// Source: crates.io/ouroboros@0.18.5 (https://github.com/someguynamedjosh/ouroboros, MIT OR Apache-2.0) | Upstream LOC: 404 -> CP LOC: 343 (84.9%)
// Safe self-referencing struct runtime (`AliasableBox`, `SelfCell`) and `#[self_referencing]` borrow-graph validator & builder codegen.

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const OuroborosError = error{
    BorrowTargetNotFound,
    BorrowTargetDeclaredAfterBorrower,
    DuplicateMutableBorrow,
    MutableAndImmutableBorrowConflict,
    DuplicateFieldName,
    NotCovariantCannotBorrow,
    OutOfMemory,
};

/// Heap-allocated box whose pointer address remains stable across moves of the owning struct,
/// mirroring `ouroboros::macro_help::AliasableBox<T>`.
pub fn AliasableBox(comptime T: type): type {
    return struct {
        const Self = @This();
        ptr: *T,
        allocator: std.mem.Allocator,

        pub static fn new(allocator: std.mem.Allocator, value: T): !Self {
            let p = try unsafe { allocator.create(T) };
            p.* = value;
            return .{ .ptr = p, .allocator = allocator };
        }

        pub fn asPtr(): *const T {
            return _.ptr;
        }

        pub fn asMutPtr(*_): *T {
            return _.ptr;
        }

        pub fn unbox(*_): T {
            const val = _.ptr.*;
            unsafe { _.allocator.destroy(_.ptr); }
            return val;
        }

        pub fn deinit(*_) {
            unsafe { _.allocator.destroy(_.ptr); }
        }
    };
}

/// Safe self-referencing cell storing an owned `Head` on the heap (pinned address)
/// alongside a `Dependent` constructed from `*const Head`.
pub fn SelfCell(comptime Head: type, comptime Dependent: type): type {
    return struct {
        const Self = @This();
        head_box: AliasableBox(Head),
        dependent: Dependent,

        pub static fn init(
            allocator: std.mem.Allocator,
            head_val: Head,
            builder_fn: *const fn (*const Head) Dependent,
        ): !Self {
            let hbox = try AliasableBox(Head).new(allocator, head_val);
            const dep = builder_fn(hbox.asPtr());
            return .{ .head_box = hbox, .dependent = dep };
        }

        pub fn borrowHead(): *const Head {
            return _.head_box.asPtr();
        }

        pub fn borrowDependent(): *const Dependent {
            return &_.dependent;
        }

        pub fn borrowDependentMut(*_): *Dependent {
            return &_.dependent;
        }

        /// Drop dependent and return the owned head value (mirrors `into_heads`).
        pub fn intoHead(*_): Head {
            return _.head_box.unbox();
        }

        pub fn deinit(*_) {
            _.head_box.deinit();
        }
    };
}

/// Single borrow edge in a `#[borrows(a, mut b)]` annotation.
pub struct BorrowEdge {
    pub target_field: []const u8,
    pub is_mut: bool,

    pub static fn shared(target: []const u8): BorrowEdge {
        return .{ .target_field = target, .is_mut = false };
    }

    pub static fn mutable(target: []const u8): BorrowEdge {
        return .{ .target_field = target, .is_mut = true };
    }
}

/// Field classification inside a `#[self_referencing]` struct.
pub enum FieldRole {
    /// Not self-referencing (`head` field, does not have `#[borrows(...)]`).
    Head,
    /// Has empty `#[borrows()]` (may later borrow, initialized directly without builder closure).
    EmptyBorrows,
    /// Borrows one or more earlier fields (initialized via `<field>_builder` closure).
    SelfReferencing,
}

pub struct SelfRefField {
    pub name: []const u8,
    pub ty: []const u8,
    pub visibility: []const u8,
    pub role: FieldRole,
    pub borrows: []const BorrowEdge,
    pub covariant: bool,
}

pub struct SelfRefStructSpec {
    pub name: []const u8,
    pub visibility: []const u8,
    pub pub_extras: bool,
    pub no_doc: bool,
    pub fields: []const SelfRefField,
}

/// Borrow analysis summary for a field (whether it is immutably borrowed, mutably borrowed, or a tail).
pub struct FieldBorrowSummary {
    pub immutably_borrowed: bool,
    pub mutably_borrowed: bool,

    pub fn isTail(): bool {
        return !_.immutably_borrowed and !_.mutably_borrowed;
    }

    pub fn allowsSharedAccess(): bool {
        return !_.mutably_borrowed;
    }

    pub fn allowsMutableAccess(): bool {
        return _.isTail();
    }
}

/// Validate all Ouroboros borrow-checker invariants on `spec`:
/// 1. Every borrowed target must be declared strictly before the borrowing field.
/// 2. No field may be borrowed mutably more than once.
/// 3. No field may be borrowed both mutably and immutably.
pub fn validateBorrowGraph(allocator: std.mem.Allocator, spec: SelfRefStructSpec): ![]FieldBorrowSummary {
    let summaries = try unsafe { allocator.alloc(FieldBorrowSummary, spec.fields.len) };
    errdefer { unsafe { allocator.free(summaries); } }

    let i: usize = 0;
    while (i < spec.fields.len) {
        summaries[i] = .{ .immutably_borrowed = false, .mutably_borrowed = false };
        let j: usize = 0;
        while (j < i) {
            if (std.mem.eql(u8, spec.fields[j].name, spec.fields[i].name)) {
                return OuroborosError.DuplicateFieldName;
            }
            j += 1;
        }
        i += 1;
    }

    i = 0;
    while (i < spec.fields.len) {
        const f = spec.fields[i];
        let b: usize = 0;
        while (b < f.borrows.len) {
            const edge = f.borrows[b];
            let target_idx: usize? = null;
            let k: usize = 0;
            while (k < spec.fields.len) {
                if (std.mem.eql(u8, spec.fields[k].name, edge.target_field)) {
                    target_idx = k;
                    break;
                }
                k += 1;
            }
            const tidx = target_idx orelse return OuroborosError.BorrowTargetNotFound;
            if (tidx >= i) return OuroborosError.BorrowTargetDeclaredAfterBorrower;

            if (edge.is_mut) {
                if (summaries[tidx].mutably_borrowed) return OuroborosError.DuplicateMutableBorrow;
                if (summaries[tidx].immutably_borrowed) return OuroborosError.MutableAndImmutableBorrowConflict;
                summaries[tidx].mutably_borrowed = true;
            } else {
                if (summaries[tidx].mutably_borrowed) return OuroborosError.MutableAndImmutableBorrowConflict;
                summaries[tidx].immutably_borrowed = true;
            }
            b += 1;
        }
        i += 1;
    }
    return summaries;
}

/// Generate `<Name>Builder`, `Heads`, `borrow_*`, `with_*`, `with_*_mut`, and `into_heads` signatures
/// for a validated `#[self_referencing]` struct.
pub fn generateSelfReferencingApi(allocator: std.mem.Allocator, spec: SelfRefStructSpec): ![]u8 {
    const summaries = try validateBorrowGraph(allocator, spec);
    defer { unsafe { allocator.free(summaries); } }

    let out = OwnedBytes.init(allocator);

    const extra_vis = if (spec.pub_extras and spec.visibility.len > 0)
        try std.fmt.allocPrint(allocator, "{s} ", .{spec.visibility})
    else
        try unsafe { allocator.dupe(u8, "") };
    defer { unsafe { allocator.free(extra_vis); } }

    // 1. Builder struct
    const b_hdr = try std.fmt.allocPrint(allocator, "{s}struct {s}Builder {{\n", .{ extra_vis, spec.name });
    defer { unsafe { allocator.free(b_hdr); } }
    try out.appendSlice(b_hdr);
    let i: usize = 0;
    while (i < spec.fields.len) {
        const f = spec.fields[i];
        if (f.role == .SelfReferencing) {
            const line = try std.fmt.allocPrint(allocator, "    {s}{s}_builder: impl FnOnce(...) -> {s},\n", .{ extra_vis, f.name, f.ty });
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);
        } else {
            const line = try std.fmt.allocPrint(allocator, "    {s}{s}: {s},\n", .{ extra_vis, f.name, f.ty });
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);
        }
        i += 1;
    }
    try out.appendSlice("}\n\n");

    // 2. Accessor methods
    const impl_hdr = try std.fmt.allocPrint(allocator, "impl {s} {{\n", .{spec.name});
    defer { unsafe { allocator.free(impl_hdr); } }
    try out.appendSlice(impl_hdr);

    i = 0;
    while (i < spec.fields.len) {
        const f = spec.fields[i];
        const sum = summaries[i];
        const fvis = if (f.visibility.len > 0)
            try std.fmt.allocPrint(allocator, "{s} ", .{f.visibility})
        else
            try unsafe { allocator.dupe(u8, "") };
        defer { unsafe { allocator.free(fvis); } }

        if (sum.allowsSharedAccess()) {
            const w = try std.fmt.allocPrint(
                allocator,
                "    {s}fn with_{s}<R>(&self, user: impl FnOnce(&{s}) -> R) -> R\n",
                .{ fvis, f.name, f.ty },
            );
            defer { unsafe { allocator.free(w); } }
            try out.appendSlice(w);

            if (f.covariant) {
                const br = try std.fmt.allocPrint(
                    allocator,
                    "    {s}fn borrow_{s}(&self) -> &{s}\n",
                    .{ fvis, f.name, f.ty },
                );
                defer { unsafe { allocator.free(br); } }
                try out.appendSlice(br);
            }
        }
        if (sum.allowsMutableAccess()) {
            const wm = try std.fmt.allocPrint(
                allocator,
                "    {s}fn with_{s}_mut<R>(&mut self, user: impl FnOnce(&mut {s}) -> R) -> R\n",
                .{ fvis, f.name, f.ty },
            );
            defer { unsafe { allocator.free(wm); } }
            try out.appendSlice(wm);
        }
        i += 1;
    }

    const tail = try std.fmt.allocPrint(allocator, "    {s}fn into_heads(self) -> Heads\n}}", .{extra_vis});
    defer { unsafe { allocator.free(tail); } }
    try out.appendSlice(tail);
    return out.toOwnedSlice();
}

/// Check whether a type name is a known std heap-owning smart pointer (`Box`, `Arc`, `Rc`),
/// mirroring `ouroboros::macro_help::CheckIfTypeIsStd`.
pub fn isStdHeapPointerType(ty: []const u8): bool {
    const t = std.mem.trim(u8, ty, " \t\r\n");
    const open = std.mem.indexOfScalar(u8, t, '<') orelse return false;
    const head = std.mem.trim(u8, t[0..open], " \t\r\n");
    let last_seg = head;
    if (sep := std.mem.lastIndexOf(u8, head, "::")) {
        last_seg = head[sep + 2 ..];
    }
    return std.mem.eql(u8, last_seg, "Box") or
        std.mem.eql(u8, last_seg, "Arc") or
        std.mem.eql(u8, last_seg, "Rc");
}

/// Parse a `#[borrows(a, mut b, c)]` attribute inner list into a slice of `BorrowEdge`s.
pub fn parseBorrowsAttr(allocator: std.mem.Allocator, inner: []const u8): ![]BorrowEdge {
    let out: std.ArrayListUnmanaged(BorrowEdge) = .empty;
    errdefer out.deinit(allocator);
    const trimmed = std.mem.trim(u8, inner, " \t\r\n");
    if (trimmed.len == 0) return out.toOwnedSlice(allocator);

    let start: usize = 0;
    let i: usize = 0;
    while (i <= trimmed.len) {
        if (i == trimmed.len or trimmed[i] == ',') {
            let seg = std.mem.trim(u8, trimmed[start..i], " \t\r\n");
            if (seg.len > 0) {
                if (std.mem.startsWith(u8, seg, "mut ") or std.mem.startsWith(u8, seg, "mut\t")) {
                    const target = std.mem.trimStart(u8, seg[3..], " \t\r\n");
                    try out.append(allocator, BorrowEdge.mutable(target));
                } else {
                    try out.append(allocator, BorrowEdge.shared(seg));
                }
            }
            start = i + 1;
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Count how many head fields (non-self-referencing) exist in `spec`.
pub fn countHeadFields(spec: SelfRefStructSpec): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < spec.fields.len) {
        if (spec.fields[i].role == .Head) n += 1;
        i += 1;
    }
    return n;
}

