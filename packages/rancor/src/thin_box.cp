// Single-pointer thin heap box with inline metadata header (1:1 port of rancor/src/thin_box.rs)
const std = @import("std");

/// Layout calculation result for a `ThinBox` allocation.
pub struct ThinLayout {
    total_size: usize,
    alignment: usize,
    header_size: usize,

    pub static fn compute(value_size: usize, value_align: usize, meta_size: usize, meta_align: usize): ThinLayout {
        if (meta_size == 0) {
            return ThinLayout {
                total_size: value_size,
                alignment: if (value_align == 0) 1 else value_align,
                header_size: 0,
            };
        }
        const eff_val_align = if (value_align == 0) 1 else value_align;
        const eff_meta_align = if (meta_align == 0) 1 else meta_align;
        const max_align = if (eff_val_align > eff_meta_align) eff_val_align else eff_meta_align;
        const header = if (max_align > meta_size) max_align else meta_size;
        return ThinLayout {
            total_size: value_size + header,
            alignment: max_align,
            header_size: header,
        };
    }
}

/// Vtable stored in the inline header of a `DynThinBox`.
pub struct DynVtable {
    type_name: []const u8,
    size: usize,
    alignment: usize,
    dropFn: fn (std.mem.Allocator, *anyopaque): void,
    formatFn: fn (*const anyopaque, *std.ArrayList(u8), std.mem.Allocator): anyerror!void,
}

/// Single-pointer type-erased box storing a `DynVtable` pointer immediately before the payload.
/// Fits in a single pointer (`*anyopaque`), mirroring Rust's `ThinBox<dyn Trait>`.
pub struct DynThinBox {
    /// Points directly at the payload bytes; `vtable` is stored at `ptr - @sizeOf(*const DynVtable)`.
    data_ptr: [*]u8,
    /// Allocation base pointer offset (`header_size`).
    header_bytes: usize,
    /// Total allocated byte length (0 for zero-sized payloads with static vtable).
    alloc_bytes: usize,
    /// Backing vtable pointer for metadata & destruction.
    vtable: *const DynVtable,

    /// Allocate a `DynThinBox` for a concrete value `val` of type `T`.
    pub static fn new(
        comptime T: type,
        alloc: std.mem.Allocator,
        val: T,
        comptime vtable_ptr: *const DynVtable,
    ): !DynThinBox {
        const val_size = @sizeOf(T);
        const val_align = @alignOf(T);
        const meta_size = @sizeOf(*const DynVtable);
        const meta_align = @alignOf(*const DynVtable);
        const layout = ThinLayout.compute(val_size, val_align, meta_size, meta_align);

        const raw_slice = try unsafe { alloc.alloc(u8, layout.total_size) };
        const base_ptr = raw_slice.ptr;

        // Write vtable pointer right before payload (alignment-safe via byte copy)
        const meta_offset = layout.header_size - meta_size;
        const vt_local: *const DynVtable = vtable_ptr;
        @memcpy(raw_slice[meta_offset .. meta_offset + meta_size], std.mem.asBytes(&vt_local));

        const payload_ptr = base_ptr + layout.header_size;
        if (val_size > 0) {
            @memcpy(raw_slice[layout.header_size .. layout.header_size + val_size], std.mem.asBytes(&val));
        }

        return DynThinBox {
            data_ptr: payload_ptr,
            header_bytes: layout.header_size,
            alloc_bytes: layout.total_size,
            vtable: vtable_ptr,
        };
    }

    /// Return the raw untyped payload pointer.
    pub fn asPtr(): *anyopaque {
        return unsafe { @ptrCast(_.data_ptr) };
    }

    /// Return the const untyped payload pointer.
    pub fn asConstPtr(): *const anyopaque {
        return unsafe { @ptrCast(_.data_ptr) };
    }

    /// Return the type name recorded in the vtable.
    pub fn typeName(): []const u8 {
        return _.vtable.type_name;
    }

    /// Format the boxed value into `out` using the vtable's formatter.
    pub fn formatInto(out: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        try _.vtable.formatFn(_.asConstPtr(), out, alloc);
    }

    /// Destroy the boxed value and free its single-allocation buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.vtable.dropFn(alloc, _.asPtr());
        if (_.alloc_bytes > 0) {
            const base_ptr = _.data_ptr - _.header_bytes;
            unsafe { alloc.free(base_ptr[0.._.alloc_bytes]); }
        }
        _.alloc_bytes = 0;
    }
}

/// Typed thin heap box for a concrete value `T` with optional inline metadata `M`.
pub fn ThinBox(comptime T: type): type {
    return struct {
        const Self = @This();
        ptr: *T,

        pub static fn new(alloc: std.mem.Allocator, value: T): !Self {
            let p = try unsafe { alloc.create(T) };
            p.* = value;
            return Self { ptr: p };
        }

        pub fn deref(): *const T {
            return _.ptr;
        }

        pub fn derefMut(*_): *T {
            return _.ptr;
        }

        pub fn asPtr(): *T {
            return _.ptr;
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            unsafe { alloc.destroy(_.ptr); }
        }
    };
}

/// Default vtable helper for boxing owned `[]const u8` strings inside `DynThinBox`.
pub struct OwnedStringBox {
    buf: []u8,

    pub static fn init(alloc: std.mem.Allocator, text: []const u8): !OwnedStringBox {
        const copy = try unsafe { alloc.dupe(u8, text) };
        return OwnedStringBox { buf: copy };
    }

    pub fn asSlice(): []const u8 {
        return _.buf;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.buf.len > 0) {
            unsafe { alloc.free(_.buf); }
        }
        _.buf = &.{};
    }
}

fn dropOwnedString(alloc: std.mem.Allocator, raw: *anyopaque) {
    let copy: OwnedStringBox = undefined;
    unsafe {
        const bytes: [*]const u8 = @ptrCast(raw);
        @memcpy(std.mem.asBytes(&copy), bytes[0..@sizeOf(OwnedStringBox)]);
    }
    copy.deinit(alloc);
}

fn formatOwnedString(raw: *const anyopaque, out: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
    let copy: OwnedStringBox = undefined;
    unsafe {
        const bytes: [*]const u8 = @ptrCast(raw);
        @memcpy(std.mem.asBytes(&copy), bytes[0..@sizeOf(OwnedStringBox)]);
    }
    try out.appendSlice(alloc, copy.buf);
}

pub const OWNED_STRING_VTABLE: DynVtable = DynVtable {
    type_name: "OwnedStringBox",
    size: @sizeOf(OwnedStringBox),
    alignment: @alignOf(OwnedStringBox),
    dropFn: dropOwnedString,
    formatFn: formatOwnedString,
};

/// Create a `DynThinBox` holding an owned copy of `text`.
pub fn boxString(alloc: std.mem.Allocator, text: []const u8): !DynThinBox {
    const owned = try OwnedStringBox.init(alloc, text);
    return DynThinBox.new(OwnedStringBox, alloc, owned, &OWNED_STRING_VTABLE);
}
